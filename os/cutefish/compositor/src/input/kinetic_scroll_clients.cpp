// Copyright 2026 nexiloopOS
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "input/kinetic_scroll_clients.h"

#include <algorithm>
#include <climits>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace cutefish::input {

namespace {

bool contains(const std::string &text, const char *part)
{
    return text.find(part) != std::string::npos;
}

} // namespace

bool clientScrollsKinetically(const ClientFacts &facts)
{
    const std::string name = std::filesystem::path(facts.executable).filename().string();
    for (const char *kinetic : {"firefox", "firefox-bin", "chrome", "chromium", "electron",
                                "brave", "Xwayland"}) {
        if (name == kinetic)
            return true;
    }
    // Chromium and Electron ship these beside the binary; Firefox its engine.
    for (const std::string &sibling : facts.siblings) {
        if (sibling == "icudtl.dat" || sibling == "v8_context_snapshot.bin"
            || sibling == "snapshot_blob.bin" || sibling == "chrome_100_percent.pak"
            || sibling == "libxul.so" || sibling == "libcef.so")
            return true;
    }
    for (const std::string &library : facts.libraries) {
        if (contains(library, "/libgtk-3.so") || contains(library, "/libgtk-4.so")
            || contains(library, "/libxul.so") || contains(library, "/libcef.so")
            || contains(library, "WebEngineCore") || contains(library, "/libwebkit2gtk")
            || contains(library, "/libelectron"))
            return true;
    }
    return false;
}

bool clientScrollsKinetically(const std::string &procDirectory)
{
    namespace fs = std::filesystem;
    std::error_code error;
    ClientFacts facts;
    const fs::path exe = fs::read_symlink(fs::path(procDirectory) / "exe", error);
    if (error)
        return true;
    facts.executable = exe.string();
    for (const auto &entry : fs::directory_iterator(exe.parent_path(), error)) {
        facts.siblings.push_back(entry.path().filename().string());
        if (facts.siblings.size() > 4096)
            break;
    }
    std::ifstream maps(fs::path(procDirectory) / "maps");
    if (!maps)
        return true;
    std::string line;
    std::string last;
    while (std::getline(maps, line)) {
        const auto slash = line.find('/');
        if (slash == std::string::npos)
            continue;
        std::string path = line.substr(slash);
        if (path != last && contains(path, ".so"))
            facts.libraries.push_back(path);
        last = std::move(path);
    }
    return clientScrollsKinetically(facts);
}

} // namespace cutefish::input
