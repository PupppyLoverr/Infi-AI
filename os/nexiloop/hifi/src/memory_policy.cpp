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

} // namespace hifi
