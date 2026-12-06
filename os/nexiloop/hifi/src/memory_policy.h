// Hi-Fi: keeping memory low. A tab not looked at for a while goes to sleep: its page is closed,
// so its web process can go, and its address, title and last picture stay. It wakes, loading
// again, when it is shown. Which tabs sleep is decided here; the budgets are in settings.h
// (sleep_after, max_live_tabs, memory_budget) and are what CI measures (tools/ci/hifi-budget.sh).
#pragma once
#include <cstdint>
#include <string>
#include <sys/types.h>
#include <utility>
#include <vector>

namespace hifi {

struct LiveTab
{
    int64_t id = 0;
    int64_t lastActive = 0;  // ms
    bool shown = false;      // on screen (the active tab, or a pane of the split shown)
    bool audible = false;    // playing sound: it keeps playing
    bool agentBusy = false;  // an agent is working in it
    bool pinned = false;
    uint64_t pssKb = 0;      // its web process's share, 0 when not known
};

struct SleepPolicy
{
    int sleepAfterMinutes = 10;  // 0: never for being idle
    int maxLive = 6;             // tabs awake at most, shown ones included
    uint64_t budgetKb = 250 * 1024;
    bool underPressure = false;  // the system is short of memory: sleep all that may sleep
};

// The tabs to put to sleep now, least recently used first. Shown, audible and agent-busy tabs
// never sleep.
std::vector<int64_t> chooseSleepers(const std::vector<LiveTab>& tabs, int64_t now, const SleepPolicy& policy,
                                    uint64_t totalKb);

// Proportional set size of one process (/proc/PID/smaps_rollup), in KiB; 0 when unreadable.
uint64_t processPssKb(pid_t pid, const std::string& proc = "/proc");
uint64_t processRssKb(pid_t pid, const std::string& proc = "/proc");
// The process and all below it.
std::vector<pid_t> processTree(pid_t root, const std::string& proc = "/proc");
uint64_t treePssKb(pid_t root, const std::string& proc = "/proc");
// The process's name (/proc/PID/comm), "" when it has gone.
std::string processName(pid_t pid, const std::string& proc = "/proc");
// Where a process's PSS is: KiB per mapping (a library's path, "[heap]", "[anon:NAME]" for named
// regions, and anonymous memory by kind, anonymousKind), largest first, at most LIMIT of them.
std::vector<std::pair<std::string, uint64_t>> pssByMapping(pid_t pid, size_t limit = 8,
                                                           const std::string& proc = "/proc");
// What an unnamed anonymous mapping most likely is, from its place, size and permissions:
// "[anon jit]" (executable: compiled JavaScript), "[anon reserved]" (1 GiB or more: an engine's
// address-space reservation, such as JavaScriptCore's), "[anon malloc arena]" (at a 64 MiB
// boundary and no larger: a glibc arena of another thread), "[anon stack]" (8 MiB: a thread's
// stack), else "[anon]" for under 1 MiB, "[anon 1-64 MiB]" and "[anon 64 MiB-1 GiB]".
std::string anonymousKind(uint64_t start, uint64_t end, const std::string& perms);
// Threads of a process (/proc/PID/status), 0 when it has gone.
int processThreads(pid_t pid, const std::string& proc = "/proc");
// /proc/pressure/memory "some avg10", in percent; -1 when the kernel does not say.
double memoryPressure(const std::string& path = "/proc/pressure/memory");
// MemAvailable from /proc/meminfo, in KiB.
uint64_t memAvailableKb(const std::string& path = "/proc/meminfo");
// MemTotal from /proc/meminfo, in KiB.
uint64_t memTotalKb(const std::string& path = "/proc/meminfo");

// Whether the tabs of one profile share one web process (settings "page_processes"): "shared"
// does, "site" gives each site a process of its own (the most isolation, and each one costs some
// 50 MB more), "auto" shares on machines with under 8 GiB of memory. An empty or unknown mode is
// "auto". Private windows and each agent space are profiles of their own, so they never share a
// process with the user's tabs.
bool sharesPageProcesses(const std::string& mode, uint64_t memTotalKb);

// A picture at half the size each way, each pixel the mean of four (0xAARRGGBB, not
// premultiplied; colours weighted by their alpha). A sleeping tab keeps its last picture this way:
// a quarter of the memory, and the hover preview and the switcher show it smaller anyway. An odd
// last row or column is dropped; a picture under 2x2 stays as it is.
struct Pixels
{
    int width = 0;
    int height = 0;
    std::vector<uint32_t> argb;
};
Pixels halvePicture(const uint32_t* argb, int width, int height);

} // namespace hifi
