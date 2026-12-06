#include "stats.h"

#include <dirent.h>

#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace hifi {
namespace {
long field(const std::string& file, const std::string& key)
{
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line))
        if (line.rfind(key, 0) == 0)
            return atol(line.c_str() + key.size());
    return 0;
}
} // namespace

std::vector<ProcessMemory> processTreeMemory(pid_t root, const std::string& proc)
{
    std::map<pid_t, pid_t> parent;
    std::map<pid_t, std::string> names;
    if (DIR* d = opendir(proc.c_str())) {
        while (dirent* e = readdir(d)) {
            const pid_t pid = pid_t(atol(e->d_name));
            if (pid <= 0)
                continue;
            // "pid (name) state ppid …": the name may hold spaces and brackets.
            std::ifstream in(proc + "/" + e->d_name + "/stat");
            std::stringstream text;
            text << in.rdbuf();
            const std::string stat = text.str();
            const size_t open = stat.find('('), close = stat.rfind(')');
            if (open == std::string::npos || close == std::string::npos || close + 4 > stat.size())
                continue;
            names[pid] = stat.substr(open + 1, close - open - 1);
            parent[pid] = pid_t(atol(stat.c_str() + close + 4));
        }
        closedir(d);
    }
    std::vector<ProcessMemory> out;
    for (const auto& [pid, name] : names) {
        pid_t p = pid;
        int depth = 0;
        while (p != root && p > 1 && depth++ < 64) {
            const auto it = parent.find(p);
            if (it == parent.end())
                break;
            p = it->second;
        }
        if (p != root)
            continue;
        const std::string dir = proc + "/" + std::to_string(pid);
        ProcessMemory m {pid, name, field(dir + "/smaps_rollup", "Pss:"), field(dir + "/status", "VmRSS:")};
        if (m.pssKb == 0)
            m.pssKb = m.rssKb;  // smaps_rollup is not readable everywhere
        out.push_back(std::move(m));
    }
    return out;
}

long totalPssKb(const std::vector<ProcessMemory>& processes)
{
    long total = 0;
    for (const ProcessMemory& p : processes)
        total += p.pssKb;
    return total;
}

} // namespace hifi
