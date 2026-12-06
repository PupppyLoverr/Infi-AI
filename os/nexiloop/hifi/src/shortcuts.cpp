#include "shortcuts.h"

#include <cctype>

namespace hifi {

namespace {
constexpr uint32_t kTab = 0xff09, kLeft = 0xff51, kRight = 0xff53, kPageUp = 0xff55, kPageDown = 0xff56,
                   kF5 = 0xffc2, kF6 = 0xffc3, kF11 = 0xffc8, kEscape = 0xff1b, kF3 = 0xffc0;

uint32_t k(char c) { return uint32_t((unsigned char)c); }
} // namespace

const std::vector<ActionInfo>& shortcutActions()
{
    static const std::vector<ActionInfo> list = {
            {"command-bar", "Command bar (search, ask, go)"},
            {"new-tab", "New tab"},
            {"close-tab", "Close tab"},
            {"reopen-tab", "Reopen closed tab"},
            {"switcher", "Switch to recent tab"},
            {"switcher-back", "Switch to recent tab, backwards"},
            {"next-tab", "Next tab"},
            {"prev-tab", "Previous tab"},
            {"new-window", "New window"},
            {"private-window", "New private window"},
            {"reload", "Reload"},
            {"hard-reload", "Reload, ignoring the cache"},
            {"back", "Back"},
            {"forward", "Forward"},
            {"find", "Find on page"},
            {"find-next", "Find next"},
            {"toggle-sidebar", "Show or hide the sidebar"},
            {"pin", "Pin or unpin tab"},
            {"bookmark", "Bookmark page"},
            {"split", "Split with another tab"},
            {"unsplit", "Leave split view"},
            {"ask", "Ask about the page"},
            {"tidy", "Tidy tabs"},
            {"history", "History"},
            {"downloads", "Downloads"},
            {"settings", "Settings"},
            {"copy-url", "Copy the page's address"},
            {"mute", "Mute or unmute tab"},
            {"zoom-in", "Zoom in"},
            {"zoom-out", "Zoom out"},
            {"zoom-reset", "Actual size"},
            {"fullscreen", "Full screen"},
            {"pip", "Picture in picture"},
            {"space-1", "Space 1"},
            {"space-2", "Space 2"},
            {"space-3", "Space 3"},
            {"space-4", "Space 4"},
            {"space-next", "Next space"},
            {"space-prev", "Previous space"},
            {"tab-1", "Tab 1"},
            {"tab-2", "Tab 2"},
            {"tab-3", "Tab 3"},
            {"tab-last", "Last tab"},
            {"archive", "Archive"},
            {"agents", "Agent spaces"},
            {"escape", "Close Peek, cards and bars"},
            {"scroll-down", "Scroll down"},
            {"scroll-up", "Scroll up"},
            {"scroll-top", "Scroll to the top"},
            {"scroll-bottom", "Scroll to the bottom"},
            {"half-down", "Half a page down"},
            {"half-up", "Half a page up"},
            {"hint-links", "Follow a link by its letters"},
    };
    return list;
}

const std::vector<std::string>& shortcutPresets()
{
    static const std::vector<std::string> list = {"hi-fi", "chrome", "firefox", "arc", "vim"};
    return list;
}

static std::vector<Binding> common()
{
    return {
            {"close-tab", kCtrl, k('w')},
            {"reopen-tab", kCtrl | kShift, k('t')},
            {"switcher", kCtrl, kTab},
            {"switcher-back", kCtrl | kShift, kTab},
            {"next-tab", kCtrl, kPageDown},
            {"prev-tab", kCtrl, kPageUp},
            {"new-window", kCtrl, k('n')},
            {"private-window", kCtrl | kShift, k('n')},
            {"reload", kCtrl, k('r')},
            {"reload", 0, kF5},
            {"hard-reload", kCtrl | kShift, k('r')},
            {"back", kAlt, kLeft},
            {"forward", kAlt, kRight},
            {"find", kCtrl, k('f')},
            {"find-next", kCtrl, k('g')},
            {"find-next", 0, kF3},
            {"history", kCtrl, k('h')},
            {"zoom-in", kCtrl, k('=')},
            {"zoom-in", kCtrl | kShift, k('+')},
            {"zoom-out", kCtrl, k('-')},
            {"zoom-reset", kCtrl, k('0')},
            {"fullscreen", 0, kF11},
            {"settings", kCtrl, k(',')},
            {"escape", 0, kEscape},
            {"command-bar", 0, kF6},
    };
}

std::vector<Binding> shortcutsFor(const std::string& preset)
{
    std::vector<Binding> b = common();
    const auto add = [&b](std::vector<Binding> more) { b.insert(b.end(), more.begin(), more.end()); };
    if (preset == "chrome") {
        add({{"command-bar", kCtrl, k('l')},
             {"command-bar", kAlt, k('d')},
             {"new-tab", kCtrl, k('t')},
             {"bookmark", kCtrl, k('d')},
             {"downloads", kCtrl, k('j')},
             {"toggle-sidebar", kCtrl | kShift, k('b')},
             {"tab-1", kCtrl, k('1')},
             {"tab-2", kCtrl, k('2')},
             {"tab-3", kCtrl, k('3')},
             {"tab-last", kCtrl, k('9')},
             {"ask", kCtrl, k('e')},
             {"mute", kCtrl, k('m')}});
    } else if (preset == "firefox") {
        add({{"command-bar", kCtrl, k('l')},
             {"command-bar", kCtrl, k('k')},
             {"new-tab", kCtrl, k('t')},
             {"bookmark", kCtrl, k('d')},
             {"downloads", kCtrl | kShift, k('y')},
             {"toggle-sidebar", kCtrl, k('b')},
             {"private-window", kCtrl | kShift, k('p')},
             {"tab-1", kAlt, k('1')},
             {"tab-2", kAlt, k('2')},
             {"tab-3", kAlt, k('3')},
             {"tab-last", kAlt, k('9')},
             {"mute", kCtrl, k('m')},
             {"ask", kCtrl, k('e')},
             {"pip", kCtrl | kShift, k(']')}});
    } else {
        // hi-fi, arc and vim: the command bar is the new tab; spaces on the numbers.
        add({{"command-bar", kCtrl, k('l')},
             {"new-tab", kCtrl, k('t')},
             {"toggle-sidebar", kCtrl, k('s')},
             {"pin", kCtrl, k('d')},
             {"bookmark", kCtrl | kShift, k('d')},
             {"split", kCtrl | kShift, k('=')},
             {"split", kCtrl | kShift, k('+')},
             {"unsplit", kCtrl | kShift, k('-')},
             {"copy-url", kCtrl | kShift, k('c')},
             {"downloads", kCtrl, k('j')},
             {"ask", kCtrl, k('e')},
             {"tidy", kCtrl | kShift, k('k')},
             {"mute", kCtrl, k('m')},
             {"space-1", kCtrl, k('1')},
             {"space-2", kCtrl, k('2')},
             {"space-3", kCtrl, k('3')},
             {"space-4", kCtrl, k('4')},
             {"space-next", kCtrl | kAlt, kRight},
             {"space-prev", kCtrl | kAlt, kLeft},
             {"archive", kCtrl | kShift, k('a')},
             {"agents", kCtrl | kShift, k('g')},
             {"pip", kCtrl | kAlt, k('p')}});
        if (preset == "arc")
            add({{"command-bar", kCtrl, k('t')}});
    }
    return b;
}

std::string actionFor(const std::vector<Binding>& bindings, uint32_t modifiers, uint32_t key)
{
    if (key < 0x80)
        key = uint32_t(std::tolower(int(key)));
    // Shift is part of the keysym for punctuation ("+"); try it with and without.
    for (const Binding& b : bindings)
        if (b.key == key && b.modifiers == (modifiers & (kShift | kCtrl | kAlt | kSuper)))
            return b.action;
    return {};
}

std::string describeBinding(const Binding& b)
{
    std::string out;
    if (b.modifiers & kCtrl)
        out += "Ctrl+";
    if (b.modifiers & kAlt)
        out += "Alt+";
    if (b.modifiers & kShift)
        out += "Shift+";
    if (b.modifiers & kSuper)
        out += "Super+";
    switch (b.key) {
    case kTab: return out + "Tab";
    case kLeft: return out + "Left";
    case kRight: return out + "Right";
    case kPageUp: return out + "Page Up";
    case kPageDown: return out + "Page Down";
    case kF3: return out + "F3";
    case kF5: return out + "F5";
    case kF6: return out + "F6";
    case kF11: return out + "F11";
    case kEscape: return out + "Esc";
    default: break;
    }
    if (b.key < 0x80)
        out += char(std::toupper(int(b.key)));
    return out;
}

std::string vimAction(const std::string& keys)
{
    static const std::vector<std::pair<std::string, std::string>> map = {
            {"j", "scroll-down"}, {"k", "scroll-up"},   {"d", "half-down"},    {"u", "half-up"},
            {"gg", "scroll-top"}, {"G", "scroll-bottom"}, {"H", "back"},       {"L", "forward"},
            {"J", "prev-tab"},    {"K", "next-tab"},     {"x", "close-tab"},   {"X", "reopen-tab"},
            {"o", "command-bar"}, {"t", "new-tab"},      {"r", "reload"},      {"/", "find"},
            {"n", "find-next"},   {"f", "hint-links"},   {"yy", "copy-url"},   {"p", "pin"},
            {"s", "split"},       {"a", "ask"},
    };
    for (const auto& [k, action] : map)
        if (k == keys)
            return action;
    return {};
}

std::string vimScript()
{
    // Keys typed outside editable elements go to Hi-Fi; "g" and "y" wait for a second key.
    return R"JS((function(){
if (window.top !== window) return;
let pending = '', timer = 0;
const keys = new Set(['j','k','d','u','g','G','H','L','J','K','x','X','o','t','r','/','n','f','y','p','s','a']);
function editable(e){ if(!e) return false; if(e.isContentEditable) return true;
  const t=(e.tagName||'').toLowerCase(); return t==='input'||t==='textarea'||t==='select'; }
document.addEventListener('keydown', function(ev){
  if (ev.ctrlKey||ev.altKey||ev.metaKey||editable(document.activeElement)) return;
  const k = ev.key;
  if (!keys.has(k) && pending==='') return;
  pending += k; clearTimeout(timer);
  if (pending==='g' || pending==='y') { timer=setTimeout(()=>{pending='';},800); ev.preventDefault(); return; }
  const send = pending; pending='';
  ev.preventDefault(); ev.stopPropagation();
  try { window.webkit.messageHandlers.hifi.postMessage(JSON.stringify({kind:'vim', keys: send})); } catch(e) {}
}, true);
})();)JS";
}

} // namespace hifi
