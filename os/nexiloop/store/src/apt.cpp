#include "apt.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace store::apt {

std::unordered_map<std::string, std::string> installedPackages(const std::string& statusFile)
{
    std::unordered_map<std::string, std::string> out;
    std::ifstream in(statusFile);
    std::string line, package, version;
    bool installed = false;
    auto flush = [&] {
        if (installed && !package.empty())
            out[package] = version;
        package.clear(), version.clear();
        installed = false;
    };
    while (std::getline(in, line)) {
        if (line.empty()) {
            flush();
        } else if (line.starts_with("Package: ")) {
            package = line.substr(9);
        } else if (line.starts_with("Version: ")) {
            version = line.substr(9);
        } else if (line.starts_with("Status: ")) {
            installed = line.ends_with(" installed") && line.find("install ok") != std::string::npos;
        }
    }
    flush();
    return out;
}

std::vector<Upgrade> parseSimulation(std::string_view output)
{
    std::vector<Upgrade> out;
    size_t at = 0;
    while (at < output.size()) {
        size_t end = output.find('\n', at);
        if (end == std::string_view::npos)
            end = output.size();
        const std::string_view line = output.substr(at, end - at);
        at = end + 1;
        // Inst libfoo [1.0-1] (1.0-2 Debian:13.3/stable [amd64])
        if (!line.starts_with("Inst "))
            continue;
        Upgrade u;
        const size_t nameEnd = line.find(' ', 5);
        u.package = std::string(line.substr(5, nameEnd - 5));
        const size_t lb = line.find('[', nameEnd);
        const size_t lp = line.find('(', nameEnd);
        if (lb == std::string_view::npos || (lp != std::string_view::npos && lb > lp))
            continue; // a new package, not an upgrade
        const size_t rb = line.find(']', lb);
        u.from = std::string(line.substr(lb + 1, rb - lb - 1));
        if (lp != std::string_view::npos) {
            const size_t sp = line.find(' ', lp);
            u.to = std::string(line.substr(lp + 1, sp - lp - 1));
        }
        out.push_back(std::move(u));
    }
    return out;
}

std::vector<Upgrade> upgradable()
{
    std::string output;
    FILE* p = ::popen("LC_ALL=C /usr/bin/apt-get -s -q -o Debug::NoLocking=1 --no-remove upgrade 2>/dev/null", "r");
    if (!p)
        return {};
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, p)) > 0)
        output.append(buf, n);
    ::pclose(p);
    return parseSimulation(output);
}

int progressOf(std::string_view line, std::string* status)
{
    const bool dl = line.starts_with("dlstatus:");
    const bool pm = line.starts_with("pmstatus:");
    if (!dl && !pm)
        return -1;
    // kind:package:percent:description
    const size_t a = line.find(':');
    const size_t b = line.find(':', a + 1);
    const size_t c = b == std::string_view::npos ? b : line.find(':', b + 1);
    if (b == std::string_view::npos || c == std::string_view::npos)
        return -1;
    const double percent = std::atof(std::string(line.substr(b + 1, c - b - 1)).c_str());
    if (status)
        *status = std::string(line.substr(c + 1));
    return dl ? int(percent * 0.4) : 40 + int(percent * 0.6);
}

} // namespace store::apt
