// nexiloop Ask: what the one field at the top means, an address or a question.
#pragma once
#include <string>

namespace ask {
inline const std::string kDefaultSearch = "https://duckduckgo.com/html/?q=%s";
// An address as typed ("example.com", "http://…", "localhost:8080", "file:///…") becomes a URL;
// anything else is a question and becomes the Ask search for it.
// `search` holds %s where the encoded question goes.
std::string urlForInput(const std::string& input, const std::string& search = kDefaultSearch);
// ~/.config/nexiloop/ask.conf "search = https://…%s…", or the default.
std::string configuredSearch();
bool looksLikeAddress(const std::string& input);
std::string percentEncode(const std::string& text);
} // namespace ask
