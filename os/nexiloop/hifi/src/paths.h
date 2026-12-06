// Hi-Fi: where its files live.
//   data     ~/.local/share/hi-fi        history, bookmarks, downloads, session, agents, memory
//   config   ~/.config/hi-fi/hi-fi.conf  settings (see settings.h)
//   runtime  $XDG_RUNTIME_DIR/hi-fi      sockets and agents.json, gone at log-out
// Hi-Fi was called Ask (nexiloop-ask). The first time a file is asked for, one kept under the
// old name (~/.local/share/nexiloop/ask, ~/.config/hi-fi/hi-fi.conf) is copied over, once.
#pragma once
#include <string>

namespace hifi {

std::string homeDir();
std::string dataDir();
std::string configDir();
std::string runtimeDir();
// dataDir()/name, made ready: its folder exists and an old Ask copy has been brought over.
std::string dataFile(const std::string& name);
// configDir()/hi-fi.conf, the same way (from ~/.config/hi-fi/hi-fi.conf).
std::string configFile();
// runtimeDir()/name; the folder exists with mode 0700.
std::string runtimeFile(const std::string& name);
// Where an old Ask kept `name`, for migration and for readers that look in both places.
std::string legacyDataFile(const std::string& name);

} // namespace hifi
