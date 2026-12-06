// Hi-Fi: the hifi:// pages (new tab, settings, history, bookmarks, downloads, archive, agents,
// automations, memory, projects, answer, undo, import, boosts, shortcuts).
//
// Each page is one HTML document: the browser hands it the page's data as JSON and the page
// draws itself from that. What the user does on it goes back as
// window.webkit.messageHandlers.hifi.postMessage({page, action, …}); the browser accepts such
// messages from hifi:// pages only.
#pragma once
#include <string>

#include "base/json.h"

namespace hifi {

struct PageLook
{
    bool dark = false;
    std::string accent = "#7c5cff";
    std::string density = "cozy";
    std::string font = "system";
    int fontSize = 13;
};

// "violet" -> "#7c5cff"; the tints groups and spaces use as well.
std::string tintColor(const std::string& tint);
PageLook pageLook(const std::string& theme, bool systemDark, const std::string& accent, const std::string& density,
                  const std::string& font, int fontSize);

// The page name of an address: "hifi://settings/ai" -> "settings"; "" when it is not one of ours.
std::string pageName(const std::string& url);
// The part after the name: "hifi://answer?c=chat3" -> "c=chat3"; "hifi://settings/ai" -> "ai".
std::string pageArgument(const std::string& url);
// The value of one argument: queryValue("c=chat3&x=1", "c") -> "chat3".
std::string queryValue(const std::string& query, const std::string& key);

// The document for `page` with `data`; an unknown page gives the "not found" page.
std::string renderPage(const std::string& page, const cutefish::base::json::Value& data, const PageLook& look);
// The list of pages, for the command bar ("hifi://…").
const std::vector<std::pair<std::string, std::string>>& pageList();

} // namespace hifi
