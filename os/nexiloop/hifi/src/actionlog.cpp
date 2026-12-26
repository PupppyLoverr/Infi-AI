#include "actionlog.h"

#include <fstream>

#include "base/json.h"
#include "config.h"

namespace hifi {
using cutefish::base::json::Value;

namespace {
std::string line(const ActionRecord& r)
{
    return Value::object({{"id", r.id}, {"time", r.time}, {"space", r.space}, {"url", r.url}, {"action", r.action},
                          {"target", r.target}, {"ref", r.ref}, {"value", r.value}, {"category", r.category},
                          {"decision", r.decision}, {"undo", r.undo}, {"previous", r.previous},
                          {"undone", r.undone}})
        .serialize();
}
} // namespace

ActionLog::ActionLog(std::string path)
    : m_path(path.empty() ? dataDir() + "/actions.jsonl" : std::move(path))
{
    std::ifstream in(m_path);
    std::string text;
    while (std::getline(in, text)) {
        const auto v = Value::parse(text);
        if (!v || !v->isObject())
            continue;
        ActionRecord r;
        r.id = (*v)["id"].toInt();
        r.time = (*v)["time"].toInt();
        r.space = (*v)["space"].toString();
        r.url = (*v)["url"].toString();
        r.action = (*v)["action"].toString();
        r.target = (*v)["target"].toString();
        r.ref = (*v)["ref"].toString();
        r.value = (*v)["value"].toString();
        r.category = (*v)["category"].toString();
        r.decision = (*v)["decision"].toString();
        r.undo = (*v)["undo"].toString();
        r.previous = (*v)["previous"].toString();
        r.undone = (*v)["undone"].toBool();
        m_records.push_back(std::move(r));
    }
    // The log is a record, not an archive: the last 2000 actions.
    if (m_records.size() > 2000) {
        m_records.erase(m_records.begin(), m_records.end() - 2000);
        rewrite();
    }
}

int64_t ActionLog::append(ActionRecord record)
{
    record.id = m_records.empty() ? 1 : m_records.back().id + 1;
    makeDirs(m_path.substr(0, m_path.find_last_of('/')));
    std::ofstream out(m_path, std::ios::app);
    out << line(record) << "\n";
    m_records.push_back(std::move(record));
    return m_records.back().id;
}

std::vector<ActionRecord> ActionLog::recent(size_t limit, const std::string& space) const
{
    std::vector<ActionRecord> out;
    for (auto it = m_records.rbegin(); it != m_records.rend() && out.size() < limit; ++it)
        if (space.empty() || it->space == space)
            out.push_back(*it);
    return out;
}

const ActionRecord* ActionLog::find(int64_t id) const
{
    for (const ActionRecord& r : m_records)
        if (r.id == id)
            return &r;
    return nullptr;
}

void ActionLog::markUndone(int64_t id)
{
    for (ActionRecord& r : m_records)
        if (r.id == id)
            r.undone = true;
    rewrite();
}

void ActionLog::clear()
{
    m_records.clear();
    rewrite();
}

void ActionLog::rewrite() const
{
    makeDirs(m_path.substr(0, m_path.find_last_of('/')));
    const std::string tmp = m_path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        for (const ActionRecord& r : m_records)
            out << line(r) << "\n";
    }
    rename(tmp.c_str(), m_path.c_str());
}

} // namespace hifi
