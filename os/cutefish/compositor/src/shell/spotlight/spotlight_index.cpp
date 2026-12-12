// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/spotlight/spotlight_index.h"

#include <dirent.h>
#include <poll.h>
#include <sys/inotify.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>
#include <fstream>

namespace cutefish::shell::spotlight {

namespace {

std::string lowerAscii(const std::string &s)
{
    std::string out = s;
    for (char &c : out)
        if (c >= 'A' && c <= 'Z')
            c = char(c + 32);
    return out;
}

} // namespace

int FileIndex::rank(const std::string &q, const std::string &text)
{
    if (q.empty())
        return 1;
    if (text.compare(0, q.size(), q) == 0)
        return 1000 - int(std::min<size_t>(text.size(), 300));
    const size_t pos = text.find(q);
    if (pos != std::string::npos) {
        const char before = pos > 0 ? text[pos - 1] : ' ';
        const bool wordStart = before == ' ' || before == '-' || before == '_' || before == '.';
        return (wordStart ? 700 : 400) - int(std::min<size_t>(pos, 300));
    }
    size_t i = 0;
    for (char c : text)
        if (i < q.size() && c == q[i])
            ++i;
    return i == q.size() ? 100 - int(std::min<size_t>(text.size() / 4, 90)) : 0;
}

FileIndex::FileIndex(std::string root, int maxFiles, int maxDepth)
    : m_root(std::move(root))
    , m_maxFiles(maxFiles)
    , m_maxDepth(maxDepth)
{
    while (m_root.size() > 1 && m_root.back() == '/')
        m_root.pop_back();
}

FileIndex::~FileIndex()
{
    m_stop = true;
    if (m_wake[1] >= 0) {
        const char b = 1;
        (void)!write(m_wake[1], &b, 1);
    }
    if (m_thread.joinable())
        m_thread.join();
    for (int fd : {m_inotify, m_wake[0], m_wake[1]})
        if (fd >= 0)
            close(fd);
}

void FileIndex::start(int delayMs)
{
    if (m_thread.joinable())
        return;
    m_delayMs = delayMs;
    if (pipe(m_wake) != 0)
        m_wake[0] = m_wake[1] = -1;
    m_thread = std::thread([this] { run(); });
}

size_t FileIndex::size() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_live;
}

bool FileIndex::excluded(const std::string &name) const
{
    static const char *names[] = {"node_modules", "target", "__pycache__", "site-packages", "venv",
                                  "snap", "lost+found", "Trash"};
    for (const char *n : names)
        if (name == n)
            return true;
    return false;
}

void FileIndex::add(const std::string &path, bool directory, int depth)
{
    const size_t slash = path.rfind('/');
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    if (path.size() > 0xFFFF || name.size() > 0xFFFF)
        return;
    std::lock_guard<std::mutex> lock(m_mutex);
    Entry e;
    e.pathOff = uint32_t(m_paths.size());
    e.lowerOff = uint32_t(m_lower.size());
    e.pathLen = uint16_t(path.size());
    e.nameLen = uint16_t(name.size());
    e.depth = uint8_t(std::min(depth, 255));
    e.flags = directory ? 1 : 0;
    m_paths += path;
    m_lower += lowerAscii(name);
    m_entries.push_back(e);
    ++m_live;
}

void FileIndex::remove(const std::string &path)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const std::string prefix = path + "/";
    for (Entry &e : m_entries) {
        if (e.flags & 2)
            continue;
        if (e.pathLen == path.size() && m_paths.compare(e.pathOff, e.pathLen, path) == 0) {
            e.flags |= 2;
            --m_live;
        } else if (e.pathLen > prefix.size() && m_paths.compare(e.pathOff, prefix.size(), prefix) == 0) {
            e.flags |= 2;
            --m_live;
        }
    }
}

void FileIndex::walk(const std::string &dir, int depth, bool watch)
{
    if (m_stop || depth > m_maxDepth)
        return;
    if (watch && m_inotify >= 0 && m_watches.size() < 8000) {
        const int wd = inotify_add_watch(m_inotify, dir.c_str(),
                                         IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO | IN_DELETE_SELF);
        if (wd >= 0)
            m_watches[wd] = dir;
    }
    DIR *d = opendir(dir.c_str());
    if (!d)
        return;
    std::vector<std::string> subdirs;
    while (dirent *ent = readdir(d)) {
        const char *n = ent->d_name;
        if (n[0] == '.' || m_stop)
            continue; // hidden entries are never indexed
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (int(m_entries.size()) >= m_maxFiles)
                break;
        }
        const std::string path = dir + "/" + n;
        bool isDir = ent->d_type == DT_DIR;
        if (ent->d_type == DT_UNKNOWN) {
            struct stat st;
            isDir = lstat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
        }
        if (ent->d_type == DT_LNK)
            isDir = false; // links are listed, never followed
        if (isDir && excluded(n))
            continue;
        add(path, isDir, depth);
        if (isDir)
            subdirs.push_back(path);
    }
    closedir(d);
    for (const std::string &sub : subdirs)
        walk(sub, depth + 1, watch);
}

void FileIndex::scanNow()
{
    walk(m_root, 1, false);
    m_ready = true;
}

void FileIndex::drainEvents()
{
    alignas(inotify_event) char buf[16384];
    for (;;) {
        const ssize_t n = read(m_inotify, buf, sizeof buf);
        if (n <= 0)
            return;
        for (char *p = buf; p < buf + n;) {
            const auto *ev = reinterpret_cast<const inotify_event *>(p);
            p += sizeof(inotify_event) + ev->len;
            auto it = m_watches.find(ev->wd);
            if (it == m_watches.end())
                continue;
            const std::string dir = it->second;
            if (ev->mask & IN_IGNORED) {
                m_watches.erase(it);
                continue;
            }
            if (ev->len == 0 || ev->name[0] == '.')
                continue;
            const std::string path = dir + "/" + ev->name;
            if (ev->mask & (IN_DELETE | IN_MOVED_FROM)) {
                remove(path);
            } else if (ev->mask & (IN_CREATE | IN_MOVED_TO)) {
                const bool isDir = ev->mask & IN_ISDIR;
                if (isDir && excluded(ev->name))
                    continue;
                int depth = 1;
                for (size_t i = m_root.size(); i < path.size(); ++i)
                    depth += path[i] == '/';
                depth = std::max(1, depth - 1);
                if (int(m_entries.size()) < m_maxFiles) {
                    add(path, isDir, depth);
                    if (isDir)
                        walk(path, depth + 1, true);
                }
            }
        }
    }
}

void FileIndex::run()
{
    // Lowest scheduling priority for this thread: the desktop never waits for the index.
    setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 19);
    // The delayed start, cut short by the destructor.
    if (m_wake[0] >= 0) {
        pollfd w {m_wake[0], POLLIN, 0};
        if (poll(&w, 1, m_delayMs) > 0 || m_stop)
            return;
    }
    m_inotify = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    walk(m_root, 1, true);
    m_ready = true;
    if (m_inotify < 0)
        return;
    for (;;) {
        pollfd fds[2] = {{m_inotify, POLLIN, 0}, {m_wake[0], POLLIN, 0}};
        if (poll(fds, 2, -1) < 0 || m_stop)
            return;
        if (fds[1].revents & POLLIN)
            return;
        if (fds[0].revents & POLLIN)
            drainEvents();
    }
}

std::vector<FileIndex::Hit> FileIndex::search(const std::string &query, size_t limit, bool directoriesOnly,
                                              bool filesOnly) const
{
    std::vector<Hit> out;
    const std::string q = lowerAscii(query);
    if (q.empty() || limit == 0)
        return out;
    struct Scored {
        int score;
        size_t index;
    };
    std::vector<Scored> best;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (size_t i = 0; i < m_entries.size(); ++i) {
            const Entry &e = m_entries[i];
            if (e.flags & 2)
                continue;
            const bool dir = e.flags & 1;
            if ((directoriesOnly && !dir) || (filesOnly && dir))
                continue;
            // Cheap reject first: the name must contain the query's first byte.
            const std::string_view lower(m_lower.data() + e.lowerOff, e.nameLen);
            if (lower.find(q[0]) == std::string_view::npos)
                continue;
            int score = rank(q, std::string(lower));
            if (score <= 0)
                continue;
            score = score * 4 - int(e.depth) * 3 + (dir ? 6 : 0);
            best.push_back({score, i});
        }
        const size_t keep = std::min(limit, best.size());
        std::partial_sort(best.begin(), best.begin() + keep, best.end(),
                          [](const Scored &a, const Scored &b) { return a.score > b.score; });
        best.resize(keep);
        for (const Scored &s : best) {
            const Entry &e = m_entries[s.index];
            out.push_back({m_paths.substr(e.pathOff, e.pathLen), bool(e.flags & 1), s.score});
        }
    }
    return out;
}

} // namespace cutefish::shell::spotlight
