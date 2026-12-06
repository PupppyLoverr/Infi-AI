#include "paths.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;

namespace hifi {

namespace {
std::string env(const char* name)
{
    const char* v = getenv(name);
    return v && *v ? std::string(v) : std::string();
}

std::string dataHome()
{
    const std::string d = env("XDG_DATA_HOME");
    return d.empty() ? homeDir() + "/.local/share" : d;
}

std::string configHome()
{
    const std::string d = env("XDG_CONFIG_HOME");
    return d.empty() ? homeDir() + "/.config" : d;
}

// Copies `from` to `to` when `to` is missing; the old file stays where it was.
void migrate(const std::string& from, const std::string& to)
{
    std::error_code ec;
    if (fs::exists(to, ec) || !fs::exists(from, ec))
        return;
    fs::create_directories(fs::path(to).parent_path(), ec);
    fs::copy_file(from, to, ec);
}
} // namespace

std::string homeDir()
{
    const std::string h = env("HOME");
    return h.empty() ? "/tmp" : h;
}

std::string dataDir() { return dataHome() + "/hi-fi"; }
std::string configDir() { return configHome() + "/hi-fi"; }

std::string runtimeDir()
{
    std::string base = env("XDG_RUNTIME_DIR");
    if (base.empty())
        base = "/tmp/hi-fi-" + std::to_string(getuid());
    else
        base += "/hi-fi";
    std::error_code ec;
    fs::create_directories(base, ec);
    ::chmod(base.c_str(), 0700);
    return base;
}

std::string legacyDataFile(const std::string& name) { return dataHome() + "/nexiloop/ask/" + name; }

std::string dataFile(const std::string& name)
{
    const std::string path = dataDir() + "/" + name;
    migrate(legacyDataFile(name), path);
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    return path;
}

std::string configFile()
{
    const std::string path = configDir() + "/hi-fi.conf";
    migrate(configHome() + "/nexiloop/ask.conf", path);
    return path;
}

std::string runtimeFile(const std::string& name) { return runtimeDir() + "/" + name; }

} // namespace hifi
