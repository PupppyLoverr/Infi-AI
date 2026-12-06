// Hi-Fi: Spaces. A Space is a group of tabs; the user's Spaces are theirs, an agent's Space is
// where one agent works, apart from the user's tabs and (when isolated) with cookies of its own.
// Kept in ~/.local/share/nexiloop/hifi/spaces.json so a Space is resumed by its id.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hifi {

struct TabState
{
    std::string url;
    std::string title;
    bool pinned = false;
};

struct Space
{
    std::string id;       // "personal", or "sp-" and six characters
    std::string name;
    std::string color;    // one of spaceColors()
    bool agent = false;
    bool isolated = false;
    std::string owner;    // the agent program that made it
    std::string status;   // what the agent last did ("Reading example.com")
    int64_t created = 0;
    int64_t used = 0;
    int current = 0;
    std::vector<TabState> tabs;
};

const std::vector<std::string>& spaceColors();

class SpaceStore
{
public:
    explicit SpaceStore(std::string path = {});
    const std::vector<Space>& spaces() const { return m_spaces; }
    Space* find(const std::string& id);
    Space& create(const std::string& name, bool agent, bool isolated, const std::string& owner, int64_t now);
    bool remove(const std::string& id);  // not the last user Space
    void save() const;
    const std::string& path() const { return m_path; }
    // Where an isolated Space keeps its cookies and site data.
    static std::string profileDir(const std::string& id);

private:
    std::string m_path;
    std::vector<Space> m_spaces;
};

} // namespace hifi
