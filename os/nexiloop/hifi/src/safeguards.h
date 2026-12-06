// Hi-Fi: what an agent's step could cost, decided before it is taken. A step that pays, deletes,
// sends a message, submits personal details, or clicks something unclear stops for the user's
// answer (in Hi-Fi's card and in the notch); everything else goes ahead without a question.
// Each kind can be turned off in Settings > Safeguards.
//
// The decision is made from what the page shows around the target (locateScript() in agents.h):
// the target's text, its form's fields, the text around it and what is selected.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "base/json.h"

namespace hifi {

struct ReviewValue
{
    std::string label;
    std::string value;
    bool editable = false;
    std::string ref;   // the field it goes back into when edited
};

struct Review
{
    std::string kind;     // "" (no question), "payment", "deletion", "message", "submit", "unclear"
    std::string title;    // "Pay $42.10 with Visa ending 4242?"
    std::string detail;
    std::vector<ReviewValue> values;
    int count = 0;                       // deletion: how many
    std::vector<std::string> important;  // deletion: what looks important, set aside unless kept
    bool markTarget = false;             // the card shows a picture with the target circled
    bool needsAnswer() const { return !kind.empty(); }
};

struct SafeguardSwitches
{
    bool payments = true, deletions = true, messages = true, submit = true, unclear = true;
};

// `cmd` is "click", "press" (Enter in a form) or "fill"; `located` is locateScript()'s result.
Review reviewStep(const std::string& cmd, const cutefish::base::json::Value& located, const SafeguardSwitches& on);

// Money in text: "$42.10", "A$ 1,200", "€9,99", "42.10 USD"; the last one before "total" wins.
std::string findAmount(const std::string& text);
// "Visa ending 4242", "•••• 4242": how the card is shown; empty when there is none.
std::string findCard(const std::string& text, const std::vector<std::pair<std::string, std::string>>& fields);
bool looksImportant(const std::string& item);

// The undo bin: what an agent deleted, with where, kept for `days` (Settings: undo_days). A web
// page's own deletion cannot be reversed by the browser; the record says what went and links
// back to the page (most sites keep a trash of their own).
struct BinEntry
{
    int64_t time = 0;
    std::string space, url, title;
    std::vector<std::string> items;
    int count = 0;
};
class UndoBin
{
public:
    explicit UndoBin(std::string path = {});
    void add(const BinEntry& entry);
    std::vector<BinEntry> list() const;  // newest first
    bool remove(int64_t time);
    int purge(int64_t now, int days);
private:
    void save(const std::vector<BinEntry>& list) const;
    std::string m_path;
};

} // namespace hifi
