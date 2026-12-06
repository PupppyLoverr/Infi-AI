#include "session.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <utility>
#include <map>
#include <set>
#include <sstream>

#include "base/json.h"
#include "paths.h"

namespace hifi {

using cutefish::base::json::Value;

const std::vector<std::string>& tints()
{
    static const std::vector<std::string> t = {"violet", "blue", "teal", "green", "amber", "orange", "rose", "graphite"};
    return t;
}

namespace {
constexpr int64_t kHour = 3600LL * 1000;
constexpr int64_t kDay = 24 * kHour;

// Second-level parts under which sites register (bbc.co.uk, example.com.au).
bool secondLevel(const std::string& part)
{
    static const std::set<std::string> s = {"co", "com", "org", "net", "gov", "ac", "edu", "ne", "or", "go"};
    return s.count(part) > 0;
}
} // namespace

std::string hostOf(const std::string& url)
{
    size_t start = url.find("://");
    start = start == std::string::npos ? 0 : start + 3;
    size_t end = url.find_first_of("/?#", start);
    std::string host = url.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (const size_t at = host.rfind('@'); at != std::string::npos)
        host = host.substr(at + 1);
    if (!host.empty() && host[0] != '[')
        if (const size_t colon = host.find(':'); colon != std::string::npos)
            host = host.substr(0, colon);
    std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return host;
}

std::string siteOf(const std::string& url)
{
    const std::string host = hostOf(url);
    if (host.empty() || host.find_first_not_of("0123456789.") == std::string::npos || host[0] == '[')
        return host;
    std::vector<std::string> parts;
    std::stringstream ss(host);
    std::string p;
    while (std::getline(ss, p, '.'))
        parts.push_back(p);
    if (parts.size() <= 2)
        return host;
    size_t keep = 2;
    if (parts[parts.size() - 1].size() == 2 && secondLevel(parts[parts.size() - 2]))
        keep = 3;
    std::string out;
    for (size_t i = parts.size() - std::min(keep, parts.size()); i < parts.size(); ++i)
        out += (out.empty() ? "" : ".") + parts[i];
    return out;
}

std::string siteName(const std::string& site)
{
    std::string name = site.substr(0, site.find('.'));
    if (!name.empty())
        name[0] = char(std::toupper(static_cast<unsigned char>(name[0])));
    return name.empty() ? site : name;
}

Session::Session()
{
    Space s;
    s.id = "home";
    s.name = "Home";
    s.icon = "H";
    m_spaces.push_back(s);
    m_current = s.id;
}

std::string Session::newId(const std::string& prefix)
{
    for (;;) {
        std::string id = prefix + std::to_string(m_nextId++);
        const bool used = std::any_of(m_spaces.begin(), m_spaces.end(), [&](const Space& s) { return s.id == id; }) ||
                          std::any_of(m_folders.begin(), m_folders.end(), [&](const Folder& f) { return f.id == id; }) ||
                          std::any_of(m_groups.begin(), m_groups.end(), [&](const Group& g) { return g.id == id; });
        if (!used)
            return id;
    }
}

// ---- spaces ------------------------------------------------------------------------------------

const Space* Session::space(const std::string& id) const
{
    for (const Space& s : m_spaces)
        if (s.id == id)
            return &s;
    return nullptr;
}

Space* Session::space(const std::string& id) { return const_cast<Space*>(std::as_const(*this).space(id)); }

std::string Session::addSpace(const std::string& name, const std::string& tint, const std::string& owner)
{
    Space s;
    s.id = newId(owner == "agent" ? "agent" : "space");
    s.name = name.empty() ? "Space" : name;
    s.tint = std::find(tints().begin(), tints().end(), tint) != tints().end() ? tint : "violet";
    s.owner = owner == "agent" ? "agent" : "user";
    s.icon = s.name.substr(0, 1);
    if (s.owner == "agent")
        s.profile = "agent-" + s.id;
    m_spaces.push_back(s);
    return s.id;
}

bool Session::removeSpace(const std::string& id)
{
    const Space* s = space(id);
    if (!s)
        return false;
    if (s->owner == "user" &&
        std::count_if(m_spaces.begin(), m_spaces.end(), [](const Space& x) { return x.owner == "user"; }) <= 1)
        return false;
    std::vector<int64_t> gone;
    for (const Tab& t : m_tabs)
        if (t.space == id)
            gone.push_back(t.id);
    for (int64_t t : gone)
        closeTab(t);
    m_folders.erase(std::remove_if(m_folders.begin(), m_folders.end(), [&](const Folder& f) { return f.space == id; }),
                    m_folders.end());
    m_groups.erase(std::remove_if(m_groups.begin(), m_groups.end(), [&](const Group& g) { return g.space == id; }),
                   m_groups.end());
    m_spaces.erase(std::remove_if(m_spaces.begin(), m_spaces.end(), [&](const Space& x) { return x.id == id; }),
                   m_spaces.end());
    if (m_current == id)
        for (const Space& x : m_spaces)
            if (x.owner == "user") {
                m_current = x.id;
                break;
            }
    return true;
}

bool Session::setCurrentSpace(const std::string& id)
{
    if (!space(id))
        return false;
    m_current = id;
    return true;
}

// ---- tabs --------------------------------------------------------------------------------------

const Tab* Session::tab(int64_t id) const
{
    for (const Tab& t : m_tabs)
        if (t.id == id)
            return &t;
    return nullptr;
}

Tab* Session::tab(int64_t id) { return const_cast<Tab*>(std::as_const(*this).tab(id)); }

std::vector<int64_t> Session::tabsIn(const std::string& space, bool includeArchived) const
{
    std::vector<int64_t> pinned, rest;
    // Pinned tabs: loose ones first, then each folder's in folder order (depth first).
    std::function<void(const std::string&)> walk = [&](const std::string& folder) {
        for (const Tab& t : m_tabs)
            if (t.space == space && t.pinned && t.folder == folder && (includeArchived || !t.archived))
                pinned.push_back(t.id);
        for (const Folder& f : m_folders)
            if (f.space == space && f.parent == folder)
                walk(f.id);
    };
    for (const Tab& t : m_tabs)
        if (t.space == space && t.pinned && t.folder.empty() && (includeArchived || !t.archived))
            pinned.push_back(t.id);
    for (const Folder& f : m_folders)
        if (f.space == space && f.parent.empty())
            walk(f.id);
    for (const Tab& t : m_tabs)
        if (t.space == space && !t.pinned && (includeArchived || !t.archived))
            rest.push_back(t.id);
    pinned.insert(pinned.end(), rest.begin(), rest.end());
    return pinned;
}

int64_t Session::addTab(const std::string& spaceId, const std::string& url, int64_t now, int64_t after)
{
    Tab t;
    t.id = m_next++;
    t.space = space(spaceId) ? spaceId : m_current;
    t.url = url;
    t.created = now;
    t.lastActive = now;
    auto at = m_tabs.end();
    if (after)
        for (auto it = m_tabs.begin(); it != m_tabs.end(); ++it)
            if (it->id == after) {
                at = it + 1;
                break;
            }
    m_tabs.insert(at, t);
    return t.id;
}

bool Session::closeTab(int64_t id)
{
    auto it = std::find_if(m_tabs.begin(), m_tabs.end(), [&](const Tab& t) { return t.id == id; });
    if (it == m_tabs.end())
        return false;
    unsplit(id);
    m_closed.push_back(*it);
    if (m_closed.size() > 25)
        m_closed.erase(m_closed.begin());
    m_tabs.erase(it);
    m_mru.erase(std::remove(m_mru.begin(), m_mru.end(), id), m_mru.end());
    if (m_active == id) {
        m_active = 0;
        for (int64_t m : m_mru)
            if (const Tab* t = tab(m); t && !t->archived && t->space == m_current) {
                m_active = m;
                break;
            }
    }
    return true;
}

int64_t Session::reopenClosed(int64_t now)
{
    while (!m_closed.empty()) {
        Tab t = m_closed.back();
        m_closed.pop_back();
        if (!space(t.space))
            t.space = m_current;
        if (!t.folder.empty() && !folder(t.folder))
            t.folder.clear();
        if (!t.group.empty() && !group(t.group))
            t.group.clear();
        t.id = m_next++;
        t.lastActive = now;
        t.archived = false;
        t.sleeping = true;  // it wakes when shown
        m_tabs.push_back(t);
        return t.id;
    }
    return 0;
}

bool Session::activate(int64_t id, int64_t now)
{
    Tab* t = tab(id);
    if (!t)
        return false;
    t->lastActive = now;
    t->archived = false;
    m_active = id;
    m_current = t->space;
    m_mru.erase(std::remove(m_mru.begin(), m_mru.end(), id), m_mru.end());
    m_mru.insert(m_mru.begin(), id);
    return true;
}

bool Session::move(int64_t id, size_t toIndex)
{
    const Tab* t = tab(id);
    if (!t)
        return false;
    const std::vector<int64_t> order = tabsIn(t->space);
    if (toIndex >= order.size())
        toIndex = order.size() - 1;
    if (order[toIndex] == id)
        return true;
    Tab moving = *t;
    m_tabs.erase(std::find_if(m_tabs.begin(), m_tabs.end(), [&](const Tab& x) { return x.id == id; }));
    // Before the tab now at that place (after it when moving down).
    const auto pos = std::find(order.begin(), order.end(), id) - order.begin();
    const int64_t anchor = order[toIndex];
    auto it = std::find_if(m_tabs.begin(), m_tabs.end(), [&](const Tab& x) { return x.id == anchor; });
    if (size_t(pos) < toIndex && it != m_tabs.end())
        ++it;
    if (const Tab* a = tab(anchor)) {
        moving.pinned = a->pinned;
        moving.folder = a->pinned ? a->folder : std::string();
        moving.group = a->pinned ? std::string() : a->group;
    }
    m_tabs.insert(it, moving);
    return true;
}

bool Session::moveToSpace(int64_t id, const std::string& spaceId)
{
    Tab* t = tab(id);
    if (!t || !space(spaceId))
        return false;
    unsplit(id);
    t->space = spaceId;
    t->folder.clear();
    t->group.clear();
    t->pinned = false;
    return true;
}

void Session::setPage(int64_t id, const std::string& url, const std::string& title)
{
    if (Tab* t = tab(id)) {
        if (!url.empty())
            t->url = url;
        if (!title.empty())
            t->title = title;
    }
}

std::vector<int64_t> Session::recentlyUsed(const std::string& spaceId) const
{
    std::vector<int64_t> out;
    for (int64_t id : m_mru)
        if (const Tab* t = tab(id); t && !t->archived && t->space == spaceId)
            out.push_back(id);
    // Tabs never shown yet come last, newest first.
    std::vector<const Tab*> rest;
    for (const Tab& t : m_tabs)
        if (t.space == spaceId && !t.archived && std::find(out.begin(), out.end(), t.id) == out.end())
            rest.push_back(&t);
    std::stable_sort(rest.begin(), rest.end(), [](const Tab* a, const Tab* b) { return a->lastActive > b->lastActive; });
    for (const Tab* t : rest)
        out.push_back(t->id);
    return out;
}

// ---- pinned tabs and folders -------------------------------------------------------------------

bool Session::pin(int64_t id, const std::string& folderId)
{
    Tab* t = tab(id);
    if (!t)
        return false;
    if (!folderId.empty()) {
        const Folder* f = folder(folderId);
        if (!f || f->space != t->space)
            return false;
    }
    t->pinned = true;
    t->pinnedUrl = t->url;
    t->folder = folderId;
    t->group.clear();
    t->archived = false;
    return true;
}

bool Session::unpin(int64_t id)
{
    Tab* t = tab(id);
    if (!t || !t->pinned)
        return false;
    t->pinned = false;
    t->folder.clear();
    t->pinnedUrl.clear();
    return true;
}

bool Session::resetPinned(int64_t id)
{
    Tab* t = tab(id);
    if (!t || !t->pinned || t->pinnedUrl.empty())
        return false;
    t->url = t->pinnedUrl;
    return true;
}

std::string Session::addFolder(const std::string& spaceId, const std::string& name, const std::string& parent)
{
    if (!space(spaceId))
        return {};
    if (!parent.empty()) {
        const Folder* p = folder(parent);
        if (!p || p->space != spaceId)
            return {};
    }
    Folder f;
    f.id = newId("folder");
    f.space = spaceId;
    f.parent = parent;
    f.name = name.empty() ? "Folder" : name;
    m_folders.push_back(f);
    return f.id;
}

const Folder* Session::folder(const std::string& id) const
{
    for (const Folder& f : m_folders)
        if (f.id == id)
            return &f;
    return nullptr;
}

bool Session::renameFolder(const std::string& id, const std::string& name)
{
    for (Folder& f : m_folders)
        if (f.id == id && !name.empty()) {
            f.name = name;
            return true;
        }
    return false;
}

bool Session::setFolderOpen(const std::string& id, bool open)
{
    for (Folder& f : m_folders)
        if (f.id == id) {
            f.open = open;
            return true;
        }
    return false;
}

bool Session::removeFolder(const std::string& id)
{
    const Folder* f = folder(id);
    if (!f)
        return false;
    const std::string parent = f->parent;
    for (Folder& c : m_folders)
        if (c.parent == id)
            c.parent = parent;
    for (Tab& t : m_tabs)
        if (t.folder == id)
            t.folder = parent;
    m_folders.erase(std::remove_if(m_folders.begin(), m_folders.end(), [&](const Folder& x) { return x.id == id; }),
                    m_folders.end());
    return true;
}

bool Session::moveToFolder(int64_t id, const std::string& folderId)
{
    Tab* t = tab(id);
    if (!t)
        return false;
    if (!folderId.empty()) {
        const Folder* f = folder(folderId);
        if (!f || f->space != t->space)
            return false;
    }
    if (!t->pinned)
        return pin(id, folderId);
    t->folder = folderId;
    return true;
}

std::string Session::folderPath(const std::string& id) const
{
    std::string out;
    int depth = 0;
    for (const Folder* f = folder(id); f && depth < 32; f = folder(f->parent), ++depth)
        out = f->name + (out.empty() ? "" : " / " + out);
    return out;
}

// ---- groups ------------------------------------------------------------------------------------

std::string Session::addGroup(const std::string& spaceId, const std::string& name, const std::string& tint,
                              const std::vector<int64_t>& members)
{
    if (!space(spaceId))
        return {};
    Group g;
    g.id = newId("group");
    g.space = spaceId;
    g.name = name.empty() ? "Group" : name;
    g.tint = std::find(tints().begin(), tints().end(), tint) != tints().end() ? tint : "blue";
    m_groups.push_back(g);
    // Members are drawn together: they move next to the first of them.
    int64_t anchor = 0;
    for (int64_t id : members) {
        Tab* t = tab(id);
        if (!t || t->space != spaceId || t->pinned)
            continue;
        t->group = g.id;
        if (!anchor) {
            anchor = id;
            continue;
        }
        Tab moving = *t;
        m_tabs.erase(std::find_if(m_tabs.begin(), m_tabs.end(), [&](const Tab& x) { return x.id == id; }));
        auto it = std::find_if(m_tabs.begin(), m_tabs.end(), [&](const Tab& x) { return x.id == anchor; });
        while (it != m_tabs.end() && it->group == g.id)
            ++it;
        m_tabs.insert(it, moving);
    }
    return g.id;
}

const Group* Session::group(const std::string& id) const
{
    for (const Group& g : m_groups)
        if (g.id == id)
            return &g;
    return nullptr;
}

bool Session::setGroup(int64_t id, const std::string& groupId)
{
    Tab* t = tab(id);
    if (!t || t->pinned)
        return false;
    if (!groupId.empty()) {
        const Group* g = group(groupId);
        if (!g || g->space != t->space)
            return false;
    }
    t->group = groupId;
    return true;
}

bool Session::renameGroup(const std::string& id, const std::string& name, const std::string& tint)
{
    for (Group& g : m_groups)
        if (g.id == id) {
            if (!name.empty())
                g.name = name;
            if (std::find(tints().begin(), tints().end(), tint) != tints().end())
                g.tint = tint;
            return true;
        }
    return false;
}

bool Session::setGroupOpen(const std::string& id, bool open)
{
    for (Group& g : m_groups)
        if (g.id == id) {
            g.open = open;
            return true;
        }
    return false;
}

bool Session::removeGroup(const std::string& id)
{
    if (!group(id))
        return false;
    for (Tab& t : m_tabs)
        if (t.group == id)
            t.group.clear();
    m_groups.erase(std::remove_if(m_groups.begin(), m_groups.end(), [&](const Group& g) { return g.id == id; }),
                   m_groups.end());
    return true;
}

int Session::tidy(const std::string& spaceId)
{
    std::map<std::string, std::vector<int64_t>> bySite;
    std::vector<std::string> order;
    for (const Tab& t : m_tabs) {
        if (t.space != spaceId || t.pinned || t.archived || !t.group.empty())
            continue;
        const std::string site = siteOf(t.url);
        if (site.empty() || t.url.rfind("hifi:", 0) == 0)
            continue;
        if (!bySite.count(site))
            order.push_back(site);
        bySite[site].push_back(t.id);
    }
    std::vector<std::pair<std::string, std::vector<int64_t>>> plan;
    for (const std::string& site : order)
        if (bySite[site].size() >= 2)
            plan.push_back({siteName(site), bySite[site]});
    return tidyWith(spaceId, plan);
}

int Session::tidyWith(const std::string& spaceId,
                      const std::vector<std::pair<std::string, std::vector<int64_t>>>& plan)
{
    int made = 0;
    size_t tint = m_groups.size();
    for (const auto& [name, members] : plan) {
        std::vector<int64_t> loose;
        for (int64_t id : members)
            if (const Tab* t = tab(id); t && t->space == spaceId && !t->pinned)
                loose.push_back(id);
        if (loose.empty())
            continue;
        addGroup(spaceId, name, tints()[tint++ % tints().size()], loose);
        ++made;
    }
    return made;
}

// ---- split view --------------------------------------------------------------------------------

const Split* Session::splitOf(int64_t id) const
{
    for (const Split& s : m_splits)
        if (std::find(s.tabs.begin(), s.tabs.end(), id) != s.tabs.end())
            return &s;
    return nullptr;
}

bool Session::split(int64_t id, int64_t with, const std::string& layout)
{
    if (id == with || !tab(id) || !tab(with))
        return false;
    if (splitOf(with))
        unsplit(with);
    for (Split& s : m_splits)
        if (std::find(s.tabs.begin(), s.tabs.end(), id) != s.tabs.end()) {
            if (s.tabs.size() >= kMaxSplit)
                return false;
            s.tabs.push_back(with);
            if (s.tabs.size() == 4 && layout == "columns" && s.layout == "columns")
                s.layout = "grid";
            return true;
        }
    Split s;
    s.tabs = {id, with};
    s.layout = layout == "rows" || layout == "grid" ? layout : "columns";
    m_splits.push_back(s);
    return true;
}

bool Session::unsplit(int64_t id)
{
    for (auto it = m_splits.begin(); it != m_splits.end(); ++it) {
        auto t = std::find(it->tabs.begin(), it->tabs.end(), id);
        if (t == it->tabs.end())
            continue;
        it->tabs.erase(t);
        if (it->tabs.size() < 2)
            m_splits.erase(it);
        return true;
    }
    return false;
}

bool Session::setSplitLayout(int64_t id, const std::string& layout)
{
    if (layout != "columns" && layout != "rows" && layout != "grid")
        return false;
    for (Split& s : m_splits)
        if (std::find(s.tabs.begin(), s.tabs.end(), id) != s.tabs.end()) {
            s.layout = layout;
            return true;
        }
    return false;
}

// ---- sleeping and archiving --------------------------------------------------------------------

std::vector<int64_t> Session::autoArchive(int64_t now, int hours)
{
    std::vector<int64_t> out;
    if (hours <= 0)
        return out;
    for (Tab& t : m_tabs) {
        if (t.pinned || t.archived || t.id == m_active || splitOf(t.id))
            continue;
        if (now - t.lastActive >= int64_t(hours) * kHour) {
            t.archived = true;
            t.archivedAt = now;
            t.sleeping = true;
            out.push_back(t.id);
        }
    }
    return out;
}

bool Session::restore(int64_t id, int64_t now)
{
    Tab* t = tab(id);
    if (!t || !t->archived)
        return false;
    t->archived = false;
    t->archivedAt = 0;
    t->lastActive = now;
    if (!space(t->space))
        t->space = m_current;
    return true;
}

std::vector<int64_t> Session::archived() const
{
    std::vector<const Tab*> a;
    for (const Tab& t : m_tabs)
        if (t.archived)
            a.push_back(&t);
    std::stable_sort(a.begin(), a.end(), [](const Tab* x, const Tab* y) { return x->archivedAt > y->archivedAt; });
    std::vector<int64_t> out;
    for (const Tab* t : a)
        out.push_back(t->id);
    return out;
}

int Session::purgeArchive(int64_t now, int days)
{
    const size_t before = m_tabs.size();
    m_tabs.erase(std::remove_if(m_tabs.begin(), m_tabs.end(),
                                [&](const Tab& t) { return t.archived && now - t.archivedAt >= int64_t(days) * kDay; }),
                 m_tabs.end());
    m_mru.erase(std::remove_if(m_mru.begin(), m_mru.end(), [&](int64_t id) { return !tab(id); }), m_mru.end());
    if (m_active && !tab(m_active))
        m_active = 0;
    return int(before - m_tabs.size());
}

// ---- storage -----------------------------------------------------------------------------------

std::string Session::serialize() const
{
    Value root = Value::object();
    root.insert("version", 1);
    root.insert("current", m_current);
    root.insert("active", m_active);
    root.insert("next", m_next);
    root.insert("nextId", m_nextId);
    Value spaces = Value(Value::Array {});
    for (const Space& s : m_spaces) {
        Value v = Value::object();
        v.insert("id", s.id);
        v.insert("name", s.name);
        v.insert("tint", s.tint);
        v.insert("icon", s.icon);
        v.insert("owner", s.owner);
        v.insert("profile", s.profile);
        v.insert("locked", s.locked);
        spaces.append(v);
    }
    root.insert("spaces", spaces);
    Value folders = Value(Value::Array {});
    for (const Folder& f : m_folders) {
        Value v = Value::object();
        v.insert("id", f.id);
        v.insert("space", f.space);
        v.insert("parent", f.parent);
        v.insert("name", f.name);
        v.insert("open", f.open);
        folders.append(v);
    }
    root.insert("folders", folders);
    Value groups = Value(Value::Array {});
    for (const Group& g : m_groups) {
        Value v = Value::object();
        v.insert("id", g.id);
        v.insert("space", g.space);
        v.insert("name", g.name);
        v.insert("tint", g.tint);
        v.insert("open", g.open);
        groups.append(v);
    }
    root.insert("groups", groups);
    Value tabs = Value(Value::Array {});
    for (const Tab& t : m_tabs) {
        Value v = Value::object();
        v.insert("id", t.id);
        v.insert("space", t.space);
        v.insert("url", t.url);
        v.insert("title", t.title);
        v.insert("pinned", t.pinned);
        v.insert("pinnedUrl", t.pinnedUrl);
        v.insert("folder", t.folder);
        v.insert("group", t.group);
        v.insert("lastActive", t.lastActive);
        v.insert("created", t.created);
        v.insert("archived", t.archived);
        v.insert("archivedAt", t.archivedAt);
        v.insert("muted", t.muted);
        tabs.append(v);
    }
    root.insert("tabs", tabs);
    Value splits = Value(Value::Array {});
    for (const Split& s : m_splits) {
        Value v = Value::object();
        Value ids = Value(Value::Array {});
        for (int64_t id : s.tabs)
            ids.append(id);
        v.insert("tabs", ids);
        v.insert("layout", s.layout);
        splits.append(v);
    }
    root.insert("splits", splits);
    Value mru = Value(Value::Array {});
    for (int64_t id : m_mru)
        mru.append(id);
    root.insert("mru", mru);
    return root.serialize(false);
}

std::optional<Session> Session::parse(const std::string& text)
{
    const std::optional<Value> parsed = Value::parse(text);
    if (!parsed || !parsed->isObject())
        return std::nullopt;
    const Value& root = *parsed;
    Session s;
    s.m_spaces.clear();
    for (const Value& v : root["spaces"].toArray()) {
        Space x;
        x.id = v["id"].toString();
        if (x.id.empty())
            continue;
        x.name = v["name"].toString("Space");
        x.tint = v["tint"].toString("violet");
        x.icon = v["icon"].toString();
        x.owner = v["owner"].toString("user") == "agent" ? "agent" : "user";
        x.profile = v["profile"].toString("default");
        x.locked = v["locked"].toBool();
        s.m_spaces.push_back(x);
    }
    if (std::none_of(s.m_spaces.begin(), s.m_spaces.end(), [](const Space& x) { return x.owner == "user"; }))
        s.m_spaces.insert(s.m_spaces.begin(), Session().m_spaces.front());
    for (const Value& v : root["folders"].toArray()) {
        Folder f;
        f.id = v["id"].toString();
        f.space = v["space"].toString();
        f.parent = v["parent"].toString();
        f.name = v["name"].toString("Folder");
        f.open = v["open"].toBool(true);
        if (!f.id.empty() && s.space(f.space))
            s.m_folders.push_back(f);
    }
    for (const Value& v : root["groups"].toArray()) {
        Group g;
        g.id = v["id"].toString();
        g.space = v["space"].toString();
        g.name = v["name"].toString("Group");
        g.tint = v["tint"].toString("blue");
        g.open = v["open"].toBool(true);
        if (!g.id.empty() && s.space(g.space))
            s.m_groups.push_back(g);
    }
    int64_t maxId = 0;
    for (const Value& v : root["tabs"].toArray()) {
        Tab t;
        t.id = v["id"].toInt();
        t.space = v["space"].toString();
        t.url = v["url"].toString();
        t.title = v["title"].toString();
        t.pinned = v["pinned"].toBool();
        t.pinnedUrl = v["pinnedUrl"].toString();
        t.folder = v["folder"].toString();
        t.group = v["group"].toString();
        t.lastActive = v["lastActive"].toInt();
        t.created = v["created"].toInt();
        t.archived = v["archived"].toBool();
        t.archivedAt = v["archivedAt"].toInt();
        t.muted = v["muted"].toBool();
        t.sleeping = true;  // nothing is loaded until it is shown
        if (t.id <= 0 || s.tab(t.id))
            continue;
        if (!s.space(t.space))
            t.space = s.m_spaces.front().id;
        if (!t.folder.empty() && !s.folder(t.folder))
            t.folder.clear();
        if (!t.group.empty() && !s.group(t.group))
            t.group.clear();
        maxId = std::max(maxId, t.id);
        s.m_tabs.push_back(t);
    }
    for (const Value& v : root["splits"].toArray()) {
        Split sp;
        for (const Value& id : v["tabs"].toArray())
            if (s.tab(id.toInt()) && sp.tabs.size() < kMaxSplit && !s.splitOf(id.toInt()))
                sp.tabs.push_back(id.toInt());
        sp.layout = v["layout"].toString("columns");
        if (sp.tabs.size() >= 2)
            s.m_splits.push_back(sp);
    }
    for (const Value& id : root["mru"].toArray())
        if (s.tab(id.toInt()))
            s.m_mru.push_back(id.toInt());
    s.m_next = std::max(root["next"].toInt(1), maxId + 1);
    s.m_nextId = int(std::max<int64_t>(root["nextId"].toInt(1), 1));
    s.m_current = s.space(root["current"].toString()) ? root["current"].toString() : s.m_spaces.front().id;
    s.m_active = s.tab(root["active"].toInt()) ? root["active"].toInt() : 0;
    return s;
}

std::string Session::defaultPath() { return dataFile("session.json"); }

bool Session::save(const std::string& path) const
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    const std::string tmp = path + ".new";
    {
        std::ofstream out(tmp);
        if (!out)
            return false;
        out << serialize() << '\n';
    }
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

Session Session::load(const std::string& path)
{
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    if (std::optional<Session> s = parse(ss.str()))
        return *s;
    return Session();
}

} // namespace hifi
