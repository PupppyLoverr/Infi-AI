// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_INDEX_H_
#define CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_INDEX_H_

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace cutefish::shell::spotlight {

// A small file-name index of one folder tree (the home folder), kept by a single low-priority
// thread: a delayed first walk, then inotify keeps it current. Names live in two packed pools,
// about 120 bytes a file, so 60 000 files cost under 8 MB; the search reads under a mutex and
// never touches the disk.
class FileIndex
{
public:
    struct Hit {
        std::string path;
        bool directory = false;
        int score = 0;
    };

    explicit FileIndex(std::string root, int maxFiles = 60000, int maxDepth = 7);
    ~FileIndex();
    FileIndex(const FileIndex &) = delete;
    FileIndex &operator=(const FileIndex &) = delete;

    // Starts the thread; the walk begins after `delayMs` so session start-up is not slowed.
    void start(int delayMs = 8000);

    // Best `limit` entries whose name matches, by the rank of Spotlight::match (prefix > word
    // start > substring > in order), shallower and shorter names winning ties.
    std::vector<Hit> search(const std::string &query, size_t limit, bool directoriesOnly = false,
                            bool filesOnly = false) const;

    size_t size() const;
    bool ready() const { return m_ready.load(); }
    // For tests: runs the walk now on the caller's thread (no inotify).
    void scanNow();

    static int rank(const std::string &lowerQuery, const std::string &lowerText);

private:
    struct Entry {
        uint32_t pathOff = 0;
        uint32_t lowerOff = 0;
        uint16_t pathLen = 0;
        uint16_t nameLen = 0;
        uint8_t depth = 0;
        uint8_t flags = 0; // 1 directory, 2 removed
    };

    void run();
    void walk(const std::string &dir, int depth, bool watch);
    void add(const std::string &path, bool directory, int depth);
    void remove(const std::string &path);
    void drainEvents();
    bool excluded(const std::string &name) const;

    std::string m_root;
    int m_maxFiles, m_maxDepth;
    int m_delayMs = 8000;
    mutable std::mutex m_mutex;
    std::vector<Entry> m_entries;
    std::string m_paths, m_lower;
    size_t m_live = 0;
    std::atomic<bool> m_ready {false};
    std::atomic<bool> m_stop {false};
    std::thread m_thread;
    int m_inotify = -1;
    int m_wake[2] = {-1, -1};
    std::unordered_map<int, std::string> m_watches;
};

} // namespace cutefish::shell::spotlight

#endif
