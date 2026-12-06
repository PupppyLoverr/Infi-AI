// Hi-Fi: keyboard shortcuts, as presets that feel like the browser someone comes from
// (Settings > General > Shortcuts): "hi-fi", "chrome", "firefox", "arc" and "vim". Each preset
// maps keys to actions; the browser runs the action. "vim" adds single keys on the page itself
// (j, k, H, L, …), sent by a page script only while no text field has the focus.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hifi {

// The same values as the toolkit's modifiers and xkb keysyms, so the core needs no UI.
enum : uint32_t { kShift = 1, kCtrl = 2, kAlt = 4, kSuper = 8 };

struct Binding
{
    std::string action;
    uint32_t modifiers = 0;
    uint32_t key = 0;  // an xkb keysym; letters lower case
};

struct ActionInfo
{
    const char* id;
    const char* label;
};
// Every action a key can run, in the order Settings and the help page list them.
const std::vector<ActionInfo>& shortcutActions();
const std::vector<std::string>& shortcutPresets();
std::vector<Binding> shortcutsFor(const std::string& preset);
// The action for a key press, "" for none.
std::string actionFor(const std::vector<Binding>& bindings, uint32_t modifiers, uint32_t key);
// "Ctrl+Shift+T".
std::string describeBinding(const Binding& binding);
// What the vim preset's page script sends: the key as typed ("j", "G", "gg") to an action.
std::string vimAction(const std::string& keys);
// The page script for the vim preset (single keys outside text fields).
std::string vimScript();

} // namespace hifi
