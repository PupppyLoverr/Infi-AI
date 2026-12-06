#include "memory_policy.h"

#include <dirent.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace hifi {

std::vector<int64_t> chooseSleepers(const std::vector<LiveTab>& tabs, int64_t now, const SleepPolicy& policy,
                                    uint64_t totalKb)
{
    std::vector<const LiveTab*> candidates;
    for (const LiveTab& t : tabs)
        if (!t.shown && !t.audible && !t.agentBusy)
            candidates.push_back(&t);
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const LiveTab* a, const LiveTab* b) { return a->lastActive < b->lastActive; });
    std::vector<int64_t> out;
    size_t live = tabs.size();
    uint64_t total = totalKb;
    const uint64_t average = tabs.empty() ? 0 : totalKb / tabs.size();
    for (const LiveTab* t : candidates) {
        const bool idle = policy.sleepAfterMinutes > 0 &&
                          now - t->lastActive >= int64_t(policy.sleepAfterMinutes) * 60 * 1000;
        const bool tooMany = policy.maxLive > 0 && live > size_t(policy.maxLive);
        const bool tooBig = policy.budgetKb > 0 && total > policy.budgetKb;
        if (!(idle || tooMany || tooBig || policy.underPressure))
            continue;
        out.push_back(t->id);
        --live;
        const uint64_t freed = t->pssKb ? t->pssKb : average;
        total = total > freed ? total - freed : 0;
    }
    return out;
}

static uint64_t field(const std::string& path, const std::string& name)
{
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line))
        if (line.compare(0, name.size(), name) == 0 && line.size() > name.size() && line[name.size()] == ':')
            return std::strtoull(line.c_str() + name.size() + 1, nullptr, 10);
    return 0;
}

uint64_t processPssKb(pid_t pid, const std::string& proc)
{
    const std::string base = proc + "/" + std::to_string(pid);
    if (const uint64_t v = field(base + "/smaps_rollup", "Pss"))
        return v;
    // Older kernels: sum smaps.
    std::ifstream in(base + "/smaps");
    std::string line;
    uint64_t sum = 0;
    while (std::getline(in, line))
        if (line.compare(0, 4, "Pss:") == 0)
            sum += std::strtoull(line.c_str() + 4, nullptr, 10);
    return sum;
}

uint64_t processRssKb(pid_t pid, const std::string& proc)
{
    return field(proc + "/" + std::to_string(pid) + "/status", "VmRSS");
}

std::string processName(pid_t pid, const std::string& proc)
{
    std::ifstream in(proc + "/" + std::to_string(pid) + "/comm");
    std::string name;
    std::getline(in, name);
    return name;
}

std::vector<std::pair<std::string, uint64_t>> pssByMapping(pid_t pid, size_t limit, const std::string& proc)
{
    // smaps: a header line per mapping ("start-end perms offset dev inode [path]"), then its fields.
    std::ifstream in(proc + "/" + std::to_string(pid) + "/smaps");
    std::map<std::string, uint64_t> by;
    std::string line, name = "[anon]";
    while (std::getline(in, line)) {
        if (line.compare(0, 4, "Pss:") == 0) {
            by[name] += std::strtoull(line.c_str() + 4, nullptr, 10);
            continue;
        }
        // A header starts with a hexadecimal range; field lines start with a capital name and ':'.
        const size_t dash = line.find('-');
        if (dash == 0 || dash == std::string::npos || line.find(':') < dash)
            continue;
        std::istringstream fields(line);
        std::string range, perms, offset, dev, inode, path;
        fields >> range >> perms >> offset >> dev >> inode;
        std::getline(fields >> std::ws, path);
        if (path.empty()) {
            const uint64_t start = std::strtoull(range.c_str(), nullptr, 16);
            const uint64_t end = std::strtoull(range.c_str() + range.find('-') + 1, nullptr, 16);
            name = anonymousKind(start, end, perms);
        } else {
            name = path;
        }
    }
    std::vector<std::pair<std::string, uint64_t>> out(by.begin(), by.end());
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (out.size() > limit)
        out.resize(limit);
    return out;
}

std::vector<pid_t> processTree(pid_t root, const std::string& proc)
{
    std::multimap<pid_t, pid_t> children;
    if (DIR* d = opendir(proc.c_str())) {
        while (dirent* e = readdir(d)) {
            const pid_t pid = pid_t(std::atoi(e->d_name));
            if (pid <= 0)
                continue;
            std::ifstream in(proc + "/" + e->d_name + "/stat");
            std::string stat;
            std::getline(in, stat);
            // "pid (comm) state ppid …": the name may hold spaces and parentheses.
            const size_t close = stat.rfind(')');
            if (close == std::string::npos)
                continue;
            std::istringstream rest(stat.substr(close + 1));
            std::string state;
            pid_t ppid = 0;
            rest >> state >> ppid;
            children.emplace(ppid, pid);
        }
        closedir(d);
    }
    std::vector<pid_t> out {root};
    for (size_t i = 0; i < out.size() && out.size() < 4096; ++i) {
        auto [a, b] = children.equal_range(out[i]);
        for (auto it = a; it != b; ++it)
            out.push_back(it->second);
    }
    return out;
}

uint64_t treePssKb(pid_t root, const std::string& proc)
{
    uint64_t sum = 0;
    for (pid_t p : processTree(root, proc))
        sum += processPssKb(p, proc);
    return sum;
}

std::string anonymousKind(uint64_t start, uint64_t end, const std::string& perms)
{
    constexpr uint64_t MiB = 1024 * 1024;
    const uint64_t size = end > start ? end - start : 0;
    if (perms.find('x') != std::string::npos)
        return "[anon jit]";
    if (size >= 1024 * MiB)
        return "[anon reserved]";
    if (start % (64 * MiB) == 0 && size <= 64 * MiB)
        return "[anon malloc arena]";
    if (size >= 8 * MiB - 64 * 1024 && size <= 8 * MiB + 64 * 1024)
        return "[anon stack]";
    if (size < MiB)
        return "[anon]";
    return size < 64 * MiB ? "[anon 1-64 MiB]" : "[anon 64 MiB-1 GiB]";
}

int processThreads(pid_t pid, const std::string& proc)
{
    return int(field(proc + "/" + std::to_string(pid) + "/status", "Threads"));
}

double memoryPressure(const std::string& path)
{
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.compare(0, 5, "some ") != 0)
            continue;
        const size_t at = line.find("avg10=");
        if (at != std::string::npos)
            return std::strtod(line.c_str() + at + 6, nullptr);
    }
    return -1;
}

uint64_t memAvailableKb(const std::string& path) { return field(path, "MemAvailable"); }

uint64_t memTotalKb(const std::string& path) { return field(path, "MemTotal"); }

Pixels halvePicture(const uint32_t* argb, int width, int height)
{
    Pixels out;
    if (width < 2 || height < 2) {
        out.width = std::max(width, 0);
        out.height = std::max(height, 0);
        out.argb.assign(argb, argb + size_t(out.width) * out.height);
        return out;
    }
    out.width = width / 2;
    out.height = height / 2;
    out.argb.resize(size_t(out.width) * out.height);
    for (int y = 0; y < out.height; ++y) {
        const uint32_t* row0 = argb + size_t(2 * y) * width;
        const uint32_t* row1 = row0 + width;
        uint32_t* dst = out.argb.data() + size_t(y) * out.width;
        for (int x = 0; x < out.width; ++x) {
            const uint32_t p[4] = {row0[2 * x], row0[2 * x + 1], row1[2 * x], row1[2 * x + 1]};
            uint32_t a = 0, r = 0, g = 0, b = 0;
            for (uint32_t q : p) {
                const uint32_t qa = q >> 24;
                a += qa;
                r += ((q >> 16) & 0xFF) * qa;
                g += ((q >> 8) & 0xFF) * qa;
                b += (q & 0xFF) * qa;
            }
            if (a == 0) {
                dst[x] = 0;
                continue;
            }
            const auto mean = [a](uint32_t sum) { return std::min<uint32_t>(255, (sum + a / 2) / a); };
            dst[x] = (a + 2) / 4 << 24 | mean(r) << 16 | mean(g) << 8 | mean(b);
        }
    }
    return out;
}

bool sharesPageProcesses(const std::string& mode, uint64_t totalKb)
{
    if (mode == "shared")
        return true;
    if (mode == "site")
        return false;
    // Unknown memory counts as little.
    return totalKb < uint64_t(8) * 1024 * 1024;
}

} // namespace hifi
