// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <fstream>
#include <string>

// nexiloop: the installer names the system it installs after os-release's
// NAME (nexiloopOS on our image), keeping Cutefish's translations: the word
// "Cutefish" in a translated string is replaced after translation.
namespace installer::brand {

inline const std::string &osName()
{
    static const std::string name = [] {
        // nexiloop-branding's own file first: on the live image /etc/os-release can still be
        // Debian's (live-build writes it), which titled the installer "Debian GNU/Linux".
        std::ifstream file("/usr/lib/nexiloop/os-release");
        if (!file.is_open())
            file.open("/etc/os-release");
        std::string line;
        while (std::getline(file, line)) {
            if (line.rfind("NAME=", 0) != 0)
                continue;
            std::string value = line.substr(5);
            if (value.size() >= 2 && (value.front() == '"' || value.front() == '\''))
                value = value.substr(1, value.size() - 2);
            if (!value.empty())
                return value;
        }
        return std::string("nexiloopOS");
    }();
    return name;
}

inline std::string named(std::string text)
{
    const std::string &name = osName();
    if (name == "Cutefish")
        return text;
    for (size_t at = text.find("Cutefish"); at != std::string::npos; at = text.find("Cutefish", at + name.size()))
        text.replace(at, 8, name);
    return text;
}

} // namespace installer::brand
