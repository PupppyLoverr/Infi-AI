// Hi-Fi: what it uses in memory: itself and the WebKit processes it started.
#pragma once
#include <string>
#include <sys/types.h>
#include <vector>

namespace hifi {

struct ProcessMemory
{
    pid_t pid = 0;
    std::string name;
    long pssKb = 0;   // proportional set size: shared pages counted by their share
    long rssKb = 0;
};

// The process and every descendant of it. `proc` is /proc (a test gives its own).
std::vector<ProcessMemory> processTreeMemory(pid_t root, const std::string& proc = "/proc");
long totalPssKb(const std::vector<ProcessMemory>& processes);

} // namespace hifi
