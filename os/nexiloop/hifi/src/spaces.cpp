#include "spaces.h"

#include <fstream>
#include <random>
#include <sstream>

#include "base/json.h"
#include "config.h"

namespace hifi {
using cutefish::base::json::Value;

const std::vector<std::string>& spaceColors()
{
    static const std::vector<std::string> colors = {"blue", "purple", "pink", "orange", "green", "teal", "graphite"};
    return colors;
}

SpaceStore::SpaceStore(std::string path)
    : m_path(path.empty() ? dataDir() + "/spaces.json" : std::move(path))
{
    std::ifstream in(m_path);
    std::stringstream text;
    text << in.rdbuf();
    if (const auto root = Value::parse(text.str()); root && root->isObject()) {
        for (const Value& v : (*root)["spaces"].toArray()) {
            Space s;
            s.id = v["id"].toString();
            s.name = v["name"].toString();
            s.color = v["color"].toString("blue");
            s.agent = v["agent"].toBool();
            s.isolated = v["isolated"].toBool();
            s.owner = v["owner"].toString();
            s.status = v["status"].toString();
            s.created = v["created"].toInt();
            s.used = v["used"].toInt();
            s.current = int(v["current"].toInt());
            for (const Value& t : v["tabs"].toArray())
                s.tabs.push_back({t["url"].toString(), t["title"].toString(), t["pinned"].toBool()});
            if (!s.id.empty())
                m_spaces.push_back(std::move(s));
        }
    }
    bool user = false;
    for (const Space& s : m_spaces)
        user = user || !s.agent;
    if (!user) {
        Space personal;
        personal.id = "personal";
        personal.name = "Personal";
        personal.color = "blue";
        m_spaces.insert(m_spaces.begin(), personal);
    }
}

Space* SpaceStore::find(const std::string& id)
{
    for (Space& s : m_spaces)
        if (s.id == id)
            return &s;
    return nullptr;
}

Space& SpaceStore::create(const std::string& name, bool agent, bool isolated, const std::string& owner, int64_t now)
{
    static const char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
    std::random_device rd;
    Space s;
    do {
        s.id = "sp-";
        for (int i = 0; i < 6; ++i)
            s.id += alphabet[rd() % (sizeof alphabet - 1)];
    } while (find(s.id));
    s.name = name.empty() ? (agent ? "Agent" : "Space") : name;
    s.color = spaceColors()[m_spaces.size() % spaceColors().size()];
    s.agent = agent;
    s.isolated = isolated;
    s.owner = owner;
    s.created = s.used = now;
    m_spaces.push_back(std::move(s));
    return m_spaces.back();
}

bool SpaceStore::remove(const std::string& id)
{
    int users = 0;
    for (const Space& s : m_spaces)
        users += s.agent ? 0 : 1;
    for (size_t i = 0; i < m_spaces.size(); ++i) {
        if (m_spaces[i].id != id)
            continue;
        if (!m_spaces[i].agent && users <= 1)
            return false;
        m_spaces.erase(m_spaces.begin() + long(i));
        return true;
    }
    return false;
}

void SpaceStore::save() const
{
    Value::Array spaces;
    for (const Space& s : m_spaces) {
        Value::Array tabs;
        for (const TabState& t : s.tabs)
            tabs.push_back(Value::object({{"url", t.url}, {"title", t.title}, {"pinned", t.pinned}}));
        spaces.push_back(Value::object({{"id", s.id}, {"name", s.name}, {"color", s.color}, {"agent", s.agent},
                                        {"isolated", s.isolated}, {"owner", s.owner}, {"status", s.status},
                                        {"created", s.created}, {"used", s.used}, {"current", s.current},
                                        {"tabs", Value(std::move(tabs))}}));
    }
    makeDirs(m_path.substr(0, m_path.find_last_of('/')));
    const std::string tmp = m_path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        out << Value::object({{"version", 1}, {"spaces", Value(std::move(spaces))}}).serialize(false);
    }
    rename(tmp.c_str(), m_path.c_str());
}

std::string SpaceStore::profileDir(const std::string& id)
{
    return dataDir() + "/profiles/" + id;
}

} // namespace hifi
