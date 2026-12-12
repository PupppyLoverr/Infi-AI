// libflatpak, opened at run time (dlopen) so the store builds without its headers and still runs
// (with Debian apps only) where Flatpak is missing. Every call blocks: run them off the UI thread.
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace store::flatpak {

bool available();

struct Installed
{
    std::string id;   // org.gnome.Calculator
    std::string ref;  // app/org.gnome.Calculator/x86_64/stable
    std::string name; // from its appdata
    std::string version;
    std::string origin;
    uint64_t size = 0;
    bool system = false;
};
// Apps (not runtimes) of the user's and the system installation.
std::vector<Installed> listInstalled();
// Installed refs (apps and runtimes) with an update on their remote; contacts the remotes.
std::vector<Installed> listUpdates(std::string* error = nullptr);

// The user's flathub remote exists (added from `flatpakrepo` when missing).
bool ensureUserRemote(const std::string& flatpakrepo, std::string* error);
// Downloads the user installation's AppStream for `remote`.
bool updateAppstream(const std::string& remote, std::string* error);

enum class Op { Install, Remove, Update };
// One transaction; `progress` gets 0-100 for the whole transaction and a short status, on the
// calling thread. `cancel` stops it at the next check.
bool run(Op op, const std::vector<std::string>& refs, bool system, const std::string& remote,
         const std::function<void(int percent, const std::string& status)>& progress, std::atomic<bool>* cancel,
         std::string* error);

} // namespace store::flatpak
