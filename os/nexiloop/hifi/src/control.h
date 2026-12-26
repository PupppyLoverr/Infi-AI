// Hi-Fi: the control channel the `hifi-browser` command speaks. One JSON object per line each
// way over a Unix socket in $XDG_RUNTIME_DIR; a connection carries one request and its reply
// (which may wait on the page, or on the user's approval).
#pragma once
#include <string>

namespace hifi {

std::string controlSocketPath();
// -1 when the socket cannot be made (another Hi-Fi holds it).
int listenControl(const std::string& path = controlSocketPath());
// The next waiting client, -1 when none.
int acceptControl(int listenFd);
// What has arrived on the client so far is added to `buffer`; true once a whole line is there
// (the line is moved to `line`). `closed` is set when the client went away.
bool readControlLine(int fd, std::string* buffer, std::string* line, bool* closed);
void replyControl(int fd, const std::string& json);
// The client: sends the request and waits for the reply ("" when no Hi-Fi answers).
std::string controlRequest(const std::string& json, int timeoutMs, const std::string& path = controlSocketPath());

} // namespace hifi
