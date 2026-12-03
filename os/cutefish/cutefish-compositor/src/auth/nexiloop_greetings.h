// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_AUTH_NEXILOOP_GREETINGS_H_
#define CUTEFISH_AUTH_NEXILOOP_GREETINGS_H_

#include <string>
#include <string_view>
#include <vector>

namespace cutefish::auth {

enum class LockLayout {
    Depth,       // One-line clock over art/wallpaper
    Lyrics,      // Soft lyric/poster card + blurred clock
    PlayingNext, // Hairline up-next rows / Golden Gate poster
    Classic,     // Centered bold clock + glass pill sign-in
    Editorial,   // Large typographic date/clock editorial lock
    Glance,      // Clock + compact battery/weather glance cards
};

struct Greeting {
    int id = 0;
    std::string name;
    std::string font; // "mono" | "sans"
    std::vector<std::string> lines;
};

LockLayout parseLockLayout(std::string_view name);
const char *lockLayoutName(LockLayout layout);

// All 19 nexiloopOS rotating greetings (greeting 0 first, Fisher-Yates cycle).
class NexiloopGreetings
{
public:
    static const std::vector<Greeting> &all();
    static Greeting byId(int id);
    static Greeting nextRotating(const std::string &stateFile = {});
};

} // namespace cutefish::auth

#endif // CUTEFISH_AUTH_NEXILOOP_GREETINGS_H_
