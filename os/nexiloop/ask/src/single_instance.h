// nexiloop Ask: one Ask per user session. A second `nexiloop-ask URL` (a link opened from
// another app) hands its addresses, its question and its activation token to the running Ask
// over a Unix socket in $XDG_RUNTIME_DIR, which opens each in a new tab and raises its window.

#pragma once

#include <functional>
#include <string>
#include <vector>

namespace ask {

struct Handoff
{
    std::string token;                    // xdg-activation token, may be empty
    std::vector<std::string> addresses;   // each opens in a new tab
    std::string question;                 // --ask
    bool newWindowOnly = false;           // no address: just bring the window up with a new tab
};

std::string encodeHandoff(const Handoff& handoff);
Handoff decodeHandoff(const std::string& text);

std::string socketPath();

// Sends the handoff to a running Ask; false when none answers (stale socket or none).
bool sendToRunning(const Handoff& handoff, const std::string& path = socketPath());

// Listens for later instances; -1 when the socket cannot be made. The caller watches the fd and
// calls acceptHandoff() when it is readable.
int listenForHandoffs(const std::string& path = socketPath());
bool acceptHandoff(int listenFd, Handoff* out);

} // namespace ask
