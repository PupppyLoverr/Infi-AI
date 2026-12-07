// Debian packages: what is installed (dpkg's status file), what apt would upgrade (a simulation,
// no root), and the progress lines of apt's Status-Fd that the privileged helper prints.
#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace store::apt {

// Package -> installed version.
std::unordered_map<std::string, std::string> installedPackages(const std::string& statusFile = "/var/lib/dpkg/status");

struct Upgrade
{
    std::string package;
    std::string from;
    std::string to;
};
// `apt-get -s dist-upgrade`'s "Inst" lines.
std::vector<Upgrade> parseSimulation(std::string_view output);
std::vector<Upgrade> upgradable();

// One Status-Fd line ("dlstatus:pkg:12.5:Downloading x" / "pmstatus:pkg:40:Unpacking x") to an
// overall 0-100 (downloads the first 40%, dpkg the rest); -1 for any other line.
int progressOf(std::string_view line, std::string* status = nullptr);

// The helper pkexec runs (one polkit prompt; auth_admin_keep covers the next minutes).
inline constexpr const char* kHelper = "/usr/libexec/nexiloop-store-apt";

} // namespace store::apt
