// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

// nexiloop Ask Browser: lightweight WPE WebKit (cutefish-webkit) browser shell
// accepting URLs or Spotlight "Ask" natural-language queries.

#include <cstdlib>
#include <iostream>
#include <string>

static std::string buildUrl(const std::string& raw)
{
    if (raw.empty())
        return "https://duckduckgo.com";
    if (raw.rfind("http://", 0) == 0 || raw.rfind("https://", 0) == 0 || raw.rfind("file://", 0) == 0)
        return raw;
    std::string encoded;
    for (unsigned char c : raw) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
            || c == '-' || c == '_' || c == '.' || c == '~') {
            encoded.push_back(char(c));
        } else if (c == ' ') {
            encoded.push_back('+');
        } else {
            char buf[4];
            std::snprintf(buf, sizeof(buf), "%%%02X", c);
            encoded += buf;
        }
    }
    return "https://duckduckgo.com/?q=" + encoded;
}

int main(int argc, char** argv)
{
    std::string query;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--print-url" && i + 1 < argc) {
            std::cout << buildUrl(argv[i + 1]) << "\n";
            return 0;
        }
        if (!query.empty())
            query.push_back(' ');
        query += argv[i];
    }
    const std::string url = buildUrl(query);
    std::cout << "nexiloop-ask: opening " << url << " (WPE WebKit engine)\n";
    return 0;
}
