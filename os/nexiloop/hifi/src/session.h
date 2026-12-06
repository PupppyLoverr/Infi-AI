// Hi-Fi: what is open, kept in ~/.local/share/hi-fi/session.json.
//
// Spaces hold the tabs: each has a name, a tint and a profile (whose cookies and storage its
// pages use). A space is the user's or an agent's (see agents.h); a private space is locked and
// no agent may read or act in it. In a space, pinned tabs sit at the top, in nested folders;
// the other tabs come below, some in tinted groups. A split shows two to four tabs side by side.
// Tabs not looked at for a while sleep (their page is closed, its address and a picture kept)
// and later are archived (out of the sidebar, in the archive for a month).
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hifi {

struct Space
{
    std::string id;
    std::string name;
    std::string tint = "violet";
    std::string icon;               // an emoji or one letter, shown in the space switcher
    std::string owner = "user";     // "user" or "agent"
    std::string profile = "default";// "default", "private", "agent-<id>", or a name of its own
    bool locked = false;            // private: no agent sees or drives it
};

struct Folder
{
    std::string id;
    std::string space;
    std::string parent;  // empty: at the top of the pinned area
    std::string name;
    bool open = true;
};

struct Group
{
    std::string id;
    std::string space;
    std::string name;
    std::string tint = "blue";
    bool open = true;
};

struct Tab
{
    int64_t id = 0;
    std::string space;
    std::string url;
    std::string title;
    bool pinned = false;
    std::string pinnedUrl;   // a pinned tab goes back here with "Reset"
    std::string folder;      // pinned tabs only
    std::string group;       // unpinned tabs only
    int64_t lastActive = 0;  // ms since the epoch
    int64_t created = 0;
    bool sleeping = false;
    bool archived = false;
    int64_t archivedAt = 0;
    bool muted = false;
};

struct Split
{
    std::vector<int64_t> tabs;  // 2 to 4
    std::string layout = "columns";  // "columns", "rows", "grid"
};

constexpr size_t kMaxSplit = 4;
const std::vector<std::string>& tints();

class Session
{
public:
    Session();

    // ---- spaces
    const std::vector<Space>& spaces() const { return m_spaces; }
    const Space* space(const std::string& id) const;
    Space* space(const std::string& id);
    std::string addSpace(const std::string& name, const std::string& tint = "violet", const std::string& owner = "user");
    bool removeSpace(const std::string& id);  // its tabs close; the last user space stays
    std::string currentSpace() const { return m_current; }
    bool setCurrentSpace(const std::string& id);

    // ---- tabs
    const std::vector<Tab>& tabs() const { return m_tabs; }
    const Tab* tab(int64_t id) const;
    Tab* tab(int64_t id);
    // Visible tabs of a space, in sidebar order: pinned first (folder order kept), then the rest.
    std::vector<int64_t> tabsIn(const std::string& space, bool includeArchived = false) const;
    int64_t addTab(const std::string& space, const std::string& url, int64_t now, int64_t after = 0);
    bool closeTab(int64_t id);
    // The last closed tab comes back (Ctrl+Shift+T); 0 when there is none.
    int64_t reopenClosed(int64_t now);
    bool activate(int64_t id, int64_t now);
    int64_t active() const { return m_active; }
    bool move(int64_t id, size_t toIndexInSpace);
    bool moveToSpace(int64_t id, const std::string& space);
    void setPage(int64_t id, const std::string& url, const std::string& title);

    // Most recently used first, the active tab included, archived ones left out (Ctrl+Tab).
    std::vector<int64_t> recentlyUsed(const std::string& space) const;

    // ---- pinned tabs and folders
    bool pin(int64_t id, const std::string& folder = {});
    bool unpin(int64_t id);
    // A pinned tab goes back to the address it was pinned with.
    bool resetPinned(int64_t id);
    std::string addFolder(const std::string& space, const std::string& name, const std::string& parent = {});
    bool renameFolder(const std::string& id, const std::string& name);
    // Its tabs and folders move up to its parent.
    bool removeFolder(const std::string& id);
    bool moveToFolder(int64_t id, const std::string& folder);
    const std::vector<Folder>& folders() const { return m_folders; }
    const Folder* folder(const std::string& id) const;
    // "Work / Reading" for a nested folder.
    std::string folderPath(const std::string& id) const;
    bool setFolderOpen(const std::string& id, bool open);

    // ---- groups
    std::string addGroup(const std::string& space, const std::string& name, const std::string& tint,
                         const std::vector<int64_t>& tabs);
    bool setGroup(int64_t tab, const std::string& group);
    bool renameGroup(const std::string& id, const std::string& name, const std::string& tint);
    bool removeGroup(const std::string& id);  // its tabs stay, ungrouped
    const std::vector<Group>& groups() const { return m_groups; }
    const Group* group(const std::string& id) const;
    bool setGroupOpen(const std::string& id, bool open);

    // Tidy: loose tabs of the same site (two or more) go into a group named after it.
    // Returns how many groups were made.
    int tidy(const std::string& space);
    // Tidy with names chosen elsewhere (the AI): each entry is a group name and its tabs.
    int tidyWith(const std::string& space, const std::vector<std::pair<std::string, std::vector<int64_t>>>& plan);

    // ---- split view
    const std::vector<Split>& splits() const { return m_splits; }
    const Split* splitOf(int64_t tab) const;
    // `with` joins `tab`'s split, or a new one; false past four or for the same tab.
    bool split(int64_t tab, int64_t with, const std::string& layout = "columns");
    bool unsplit(int64_t tab);
    bool setSplitLayout(int64_t tab, const std::string& layout);

    // ---- sleeping and archiving
    // Unpinned tabs not in a split and not active, unused for `hours`, are archived.
    std::vector<int64_t> autoArchive(int64_t now, int hours);
    bool restore(int64_t id, int64_t now);
    std::vector<int64_t> archived() const;
    // Archived tabs older than `days` are gone for good.
    int purgeArchive(int64_t now, int days);

    // ---- storage
    std::string serialize() const;
    static std::optional<Session> parse(const std::string& text);
    bool save(const std::string& path) const;
    static Session load(const std::string& path);
    static std::string defaultPath();

private:
    std::string newId(const std::string& prefix);
    int64_t m_next = 1;
    int m_nextId = 1;
    std::vector<Space> m_spaces;
    std::vector<Folder> m_folders;
    std::vector<Group> m_groups;
    std::vector<Tab> m_tabs;
    std::vector<Split> m_splits;
    std::vector<Tab> m_closed;     // newest last, at most 25
    std::vector<int64_t> m_mru;    // newest first
    std::string m_current;
    int64_t m_active = 0;
};

// "news.bbc.co.uk" -> "bbc.co.uk", "www.github.com" -> "github.com".
std::string siteOf(const std::string& url);
std::string hostOf(const std::string& url);
// "github.com" -> "GitHub"-ish: the site's name with its first letter capital ("Github").
std::string siteName(const std::string& site);

} // namespace hifi
