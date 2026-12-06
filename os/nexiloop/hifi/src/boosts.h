// Hi-Fi: Boosts and the page scripts every tab gets.
//
// A Boost changes one site for the user: CSS of their own, a script of their own, elements
// "zapped" away (picked with the pointer), a font, colours turned dark. Boosts live in
// ~/.local/share/hi-fi/boosts.json and are applied by one start script, so a change reaches
// every page loaded after it (open pages are reloaded by the browser).
#pragma once
#include <string>
#include <vector>

namespace hifi {

struct Boost
{
    std::string site;              // "example.com" (and its subdomains)
    bool enabled = true;
    std::string css;
    std::string js;
    std::vector<std::string> zapped;  // CSS selectors hidden
    std::string font;              // a font family for the whole site, "" keeps the site's
    bool dark = false;             // a dark filter for sites without a dark mode
};

class Boosts
{
public:
    explicit Boosts(std::string path = {});
    const std::vector<Boost>& list() const { return m_items; }
    const Boost* find(const std::string& site) const;
    void set(const Boost& boost);   // adds or replaces by site
    bool remove(const std::string& site);
    bool zap(const std::string& site, const std::string& selector);
    bool unzap(const std::string& site, const std::string& selector);
    void save() const;
    // The start script with every enabled Boost in it.
    std::string script() const;
private:
    std::string m_path;
    std::vector<Boost> m_items;
};

// Scripts each page gets from the browser (all post to window.webkit.messageHandlers.hifi):
// media: mediaSession and <video>/<audio> state for MPRIS and picture in picture.
std::string mediaScript();
// Runs a media command in the page: "play", "pause", "toggle", "next", "previous", "seek:<s>",
// "pip".
std::string mediaCommandScript(const std::string& command);
// zap: the element picker; the next click posts its selector instead of clicking.
std::string zapPickerScript();
// The theme hints for hifi:// pages and the dither/grain overlay drawn over the sidebar.
std::string selectorEscape(const std::string& text);

} // namespace hifi
