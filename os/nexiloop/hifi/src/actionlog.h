// Hi-Fi: every action an agent took in a page, appended to
// ~/.local/share/nexiloop/hifi/actions.jsonl, with what is needed to take it back where it can be.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hifi {

struct ActionRecord
{
    int64_t id = 0;
    int64_t time = 0;
    std::string space;
    std::string url;
    std::string action;     // navigate | click | type | press | submit | open | close
    std::string target;     // the element's label
    std::string ref;
    std::string value;
    std::string category;   // the policy's category, "" when none
    std::string decision;   // auto | approved | denied
    std::string undo;       // "" | "value" (put `previous` back in `ref`) | "back" | "reopen" (`previous` is the URL)
    std::string previous;
    bool undone = false;
};

class ActionLog
{
public:
    explicit ActionLog(std::string path = {});
    // Gives the record its id and writes it.
    int64_t append(ActionRecord record);
    std::vector<ActionRecord> recent(size_t limit = 100, const std::string& space = {}) const;
    const ActionRecord* find(int64_t id) const;
    void markUndone(int64_t id);
    void clear();

private:
    void rewrite() const;
    std::string m_path;
    std::vector<ActionRecord> m_records;
};

} // namespace hifi
