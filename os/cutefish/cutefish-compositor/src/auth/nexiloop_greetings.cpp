// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "auth/nexiloop_greetings.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <random>

namespace cutefish::auth {

LockLayout parseLockLayout(std::string_view name)
{
    std::string low(name);
    std::transform(low.begin(), low.end(), low.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    if (low == "lyrics" || low == "poster")
        return LockLayout::Lyrics;
    if (low == "queue" || low == "playingnext" || low == "playing-next" || low == "droppy")
        return LockLayout::PlayingNext;
    if (low == "classic")
        return LockLayout::Classic;
    if (low == "editorial")
        return LockLayout::Editorial;
    if (low == "glance" || low == "weather")
        return LockLayout::Glance;
    if (low == "minimal" || low == "depth")
        return LockLayout::Depth;
    return LockLayout::Depth;
}

const char *lockLayoutName(LockLayout layout)
{
    switch (layout) {
    case LockLayout::Depth:       return "depth";
    case LockLayout::Lyrics:      return "lyrics";
    case LockLayout::PlayingNext: return "queue";
    case LockLayout::Classic:     return "classic";
    case LockLayout::Editorial:   return "editorial";
    case LockLayout::Glance:      return "glance";
    }
    return "depth";
}

const std::vector<Greeting> &NexiloopGreetings::all()
{
    static const std::vector<Greeting> kAll = {
        {0, "Favourite", "mono", {"hello, welcome to", "nexiloopOS.", "INITIALIZING A NEW EXPERIENCE..."}},
        {1, "Loop closes", "sans", {"the loop begins.", "welcome to nexiloopOS."}},
        {2, "Signal found", "mono", {"signal found", "nL · nexiloopOS", "hello. you're connected."}},
        {3, "Handshake", "mono", {"nL <-> you", "handshake complete.", "welcome to nexiloopOS."}},
        {4, "First light", "sans", {"first light.", "welcome to nexiloopOS."}},
        {5, "Compile", "mono", {"compiling you a new desktop... done.", "nL nexiloopOS", "0 errors. 1 new experience."}},
        {6, "Orbit", "sans", {"one loop around, and we're home.", "welcome to nexiloopOS."}},
        {7, "Boot poem", "sans", {"new loop.", "new look.", "nexiloopOS."}},
        {8, "Pixel rain", "sans", {"hello, world. hello, you.", "welcome to nexiloopOS."}},
        {9, "Calibration", "mono", {"[nL] calibrating · 100%", "hello, welcome to nexiloopOS.", "ready when you are."}},
        {10, "Quiet premium", "sans", {"hello."}},
        {11, "Minimal futuristic", "sans", {"hello, welcome to nexiloopOS."}},
        {12, "Cyberpunk", "mono", {"> HELLO, WELCOME TO NEXILOOP_OS"}},
        {13, "Premium OS", "sans", {"NEXILOOPOS", "hello. welcome aboard."}},
        {14, "Terminal boot", "mono", {"[nL] SYSTEM INITIALIZED", "hello, welcome to nexiloopOS."}},
        {15, "Clean aesthetic", "sans", {"hello, welcome to nexiloopOS"}},
        {16, "Sci-fi", "mono", {"NEXILOOP OS", "// HELLO, USER."}},
        {17, "Hacker", "mono", {"$ echo \"hello, welcome to nexiloopOS\"", "hello, welcome to nexiloopOS"}},
        {18, "Sleek branding", "sans", {"nL — nexiloopOS", "a new loop. a new experience."}},
    };
    return kAll;
}

Greeting NexiloopGreetings::byId(int id)
{
    const auto &list = all();
    if (id < 0 || id >= int(list.size()))
        return list.front();
    return list[size_t(id)];
}

Greeting NexiloopGreetings::nextRotating(const std::string &stateFile)
{
    const auto &list = all();
    const int n = int(list.size());
    std::string path = stateFile;
    if (path.empty()) {
        const char *home = std::getenv("HOME");
        path = (home && *home ? std::string(home) : std::string("/tmp")) + "/.local/state/nexiloop/greeting.state";
    }

    int last = -1;
    std::vector<int> order;
    size_t pos = 0;

    if (std::ifstream ifs(path); ifs) {
        ifs >> last >> pos;
        int v = 0;
        while (ifs >> v)
            order.push_back(v);
    }

    if (int(order.size()) != n || pos >= order.size()) {
        order.resize(size_t(n));
        std::iota(order.begin(), order.end(), 0);
        std::mt19937 rng(std::random_device{}());
        std::shuffle(order.begin(), order.end(), rng);
        if (order[0] == last && n > 1)
            std::swap(order[0], order[1]);
        pos = 0;
    }

    const int chosen = order[pos];
    ++pos;
    last = chosen;

    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    if (std::ofstream ofs(path, std::ios::trunc); ofs) {
        ofs << last << ' ' << pos;
        for (int v : order)
            ofs << ' ' << v;
        ofs << '\n';
    }
    return byId(chosen);
}

} // namespace cutefish::auth
