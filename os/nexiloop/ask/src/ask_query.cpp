#include "ask_query.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace ask {

static std::string trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\n");
    if (a == std::string::npos)
        return {};
    const size_t b = s.find_last_not_of(" \t\n");
    return s.substr(a, b - a + 1);
}

bool looksLikeAddress(const std::string& raw)
{
    const std::string s = trimmed(raw);
    if (s.empty() || s.find(' ') != std::string::npos)
        return false;
    for (const char* scheme : {"http://", "https://", "file://", "about:", "data:"})
        if (s.rfind(scheme, 0) == 0)
            return true;
    if (s.rfind("localhost", 0) == 0)
        return true;
    const size_t dot = s.find('.');
    // "example.com", "10.0.2.2:8765/x"; not "e.g." or a trailing dot.
    return dot != std::string::npos && dot > 0 && dot + 1 < s.size() && std::isalnum((unsigned char)s[dot + 1]) &&
           s.back() != '.';
}

std::string percentEncode(const std::string& text)
{
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += char(c);
        } else if (c == ' ') {
            out += '+';
        } else {
            char buf[4];
            std::snprintf(buf, sizeof buf, "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

std::string urlForInput(const std::string& raw, const std::string& search)
{
    const std::string s = trimmed(raw);
    if (s.empty())
        return "about:blank";
    if (looksLikeAddress(s)) {
        if (s.find("://") != std::string::npos || s.rfind("about:", 0) == 0 || s.rfind("data:", 0) == 0)
            return s;
        return "https://" + s;
    }
    std::string url = search;
    const size_t at = url.find("%s");
    if (at == std::string::npos)
        return url + percentEncode(s);
    return url.replace(at, 2, percentEncode(s));
}

std::string configuredSearch()
{
    const char* config = getenv("XDG_CONFIG_HOME");
    const char* home = getenv("HOME");
    const std::string path = (config && *config ? std::string(config) : std::string(home ? home : "") + "/.config") +
                             "/nexiloop/ask.conf";
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos || trimmed(line.substr(0, eq)) != "search")
            continue;
        const std::string value = trimmed(line.substr(eq + 1));
        if (value.rfind("https://", 0) == 0 || value.rfind("http://", 0) == 0)
            return value;
    }
    return kDefaultSearch;
}

} // namespace ask
