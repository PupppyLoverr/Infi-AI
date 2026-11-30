// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_AUTH_NEXILOOP_GREETINGS_H_
#define CUTEFISH_AUTH_NEXILOOP_GREETINGS_H_

#include <string>
#include <string_view>
#include <vector>

namespace cutefish::auth {

enum class LockLayout {
    Depth,       // One-line clock over full album art
    Lyrics,      // Soft album art fade + blurred upcoming lyrics
    PlayingNext, // Hairline up-next queue rows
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

// Manages all 19 nexiloopOS rotating greetings (greeting 0 on install/first boot,
// non-repeating Fisher-Yates shuffle across subsequent boots/logins/unlocks).
class NexiloopGreetings
{
public:
    static const std::vector<Greeting> &all();
    static Greeting byId(int id);
    static Greeting nextRotating(const std::string &stateFile = {});
};

} // namespace cutefish::auth

#endif // CUTEFISH_AUTH_NEXILOOP_GREETINGS_H_
