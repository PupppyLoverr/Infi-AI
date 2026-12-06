// Hi-Fi: blocking ads and trackers, on by default. The rules become a WebKit content rule
// list, compiled once by the engine and kept in ~/.cache/hi-fi/rules, so blocking costs no
// script on the page and almost no memory.
//
// Rules: Hi-Fi's own list (blockedHosts(): ad and tracking servers, blocked as third parties),
// plus ~/.config/hi-fi/blocklist.txt in a small subset of the common filter syntax:
//   ||example.com^           block that host and below, everywhere
//   ||example.com^$third-party
//   example.org##.ad-banner  hide what the selector matches on that site
//   ##.sponsored             hide it on every site
//   @@||example.net^         never block that host
//   ! comment
// Sites in the allow list (settings "blockers_allow", or a click on the shield) are left alone.
#pragma once
#include <string>
#include <vector>

namespace hifi {

struct BlockRule
{
    enum Kind { BlockHost, HideElements, AllowHost } kind = BlockHost;
    std::string host;       // BlockHost, AllowHost
    bool thirdPartyOnly = false;
    std::string selector;   // HideElements
    std::string onSite;     // HideElements: empty for every site
};

const std::vector<std::string>& blockedHosts();
const std::vector<std::string>& hiddenSelectors();
// One line of the filter syntax; false for comments, blank lines and what is not understood.
bool parseFilterLine(const std::string& line, BlockRule* out);
std::vector<BlockRule> parseFilterList(const std::string& text);
// A regular expression for a host and its subdomains, for "url-filter".
std::string hostPattern(const std::string& host);
// The WebKit content rule list (JSON) for Hi-Fi's rules, the user's and the allowed sites.
std::string contentRules(const std::vector<BlockRule>& extra, const std::vector<std::string>& allowedSites);
// The hosts named by `allow` ("example.com news.example.org"), cleaned.
std::vector<std::string> splitSites(const std::string& allow);
// A short, stable name for a rule list, so the compiled copy is used again until it changes.
std::string rulesIdentifier(const std::string& json);

} // namespace hifi
