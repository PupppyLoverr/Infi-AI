#include "safeguards.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <regex>

#include "paths.h"

namespace hifi {

using cutefish::base::json::Value;

namespace {
std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

bool matches(const std::string& text, const char* pattern)
{
    return std::regex_search(lower(text), std::regex(pattern, std::regex::ECMAScript));
}

bool isPersonal(const Value& f)
{
    const std::string ac = lower(f["autocomplete"].toString());
    const std::string type = lower(f["type"].toString());
    const std::string name = lower(f["name"].toString());
    if (type == "email" || type == "tel")
        return true;
    static const char* kinds[] = {"name", "email", "tel", "address", "postal", "bday", "sex", "country", "street"};
    for (const char* k : kinds)
        if (ac.find(k) != std::string::npos)
            return true;
    return std::regex_search(name, std::regex("(^|\\b)(name|e-?mail|phone|mobile|address|street|city|post ?code|zip|birth|date of birth|passport|licen[cs]e|tax|ssn|medicare)(\\b|$)"));
}

bool isCardField(const Value& f)
{
    const std::string ac = lower(f["autocomplete"].toString());
    const std::string name = lower(f["name"].toString());
    return ac.rfind("cc-", 0) == 0 || std::regex_search(name, std::regex("card ?number|cvc|cvv|security code|expir"));
}
} // namespace

std::string findAmount(const std::string& text)
{
    static const std::regex money(
            "((?:[A-Z]{1,3})?[$€£¥₹]\\s?\\d{1,3}(?:[ ,.]\\d{3})*(?:[.,]\\d{2})?|\\d{1,3}(?:[ ,]\\d{3})*(?:\\.\\d{2})?\\s?(?:USD|AUD|EUR|GBP|CAD|NZD|JPY|INR))");
    std::string last, total;
    const std::string low = lower(text);
    for (auto it = std::sregex_iterator(text.begin(), text.end(), money); it != std::sregex_iterator(); ++it) {
        std::string m = (*it).str();
        while (!m.empty() && m.back() == ' ')
            m.pop_back();
        last = m;
        // An amount on a line that says "total" is the one paid.
        const size_t lineStart = text.rfind('\n', size_t(it->position())) == std::string::npos ? 0 : text.rfind('\n', size_t(it->position()));
        const std::string line = low.substr(lineStart, size_t(it->position()) - lineStart + m.size());
        if (line.find("total") != std::string::npos || line.find("pay ") != std::string::npos)
            total = m;
    }
    return total.empty() ? last : total;
}

std::string findCard(const std::string& text, const std::vector<std::pair<std::string, std::string>>& fields)
{
    static const std::regex ending("(visa|mastercard|amex|american express|card|debit|credit)[^\\n]{0,24}?(?:ending(?: in)?|••••|\\*{2,}|x{2,})\\s?(\\d{4})",
                                   std::regex::icase);
    std::smatch m;
    if (std::regex_search(text, m, ending)) {
        std::string brand = m[1].str();
        brand[0] = char(std::toupper(static_cast<unsigned char>(brand[0])));
        return brand + " ending " + m[2].str();
    }
    static const std::regex dots("(?:••••|\\*{4}|x{4})\\s?(\\d{4})", std::regex::icase);
    if (std::regex_search(text, m, dots))
        return "Card ending " + m[1].str();
    for (const auto& [name, value] : fields) {
        std::string digits;
        for (char c : value)
            if (std::isdigit(static_cast<unsigned char>(c)))
                digits += c;
        if (digits.size() >= 12 && digits.size() <= 19)
            return "Card ending " + digits.substr(digits.size() - 4);
    }
    return {};
}

bool looksImportant(const std::string& item)
{
    return matches(item, "important|starred|★|⭐|flagged|pinned|priority|urgent|keep|favou?rite|invoice|receipt|tax|contract|passport|bank|password|backup|lease|medical");
}

Review reviewStep(const std::string& cmd, const Value& located, const SafeguardSwitches& on)
{
    Review r;
    const std::string text = located["text"].toString();
    const std::string around = located["around"].toString();
    const std::string tag = located["tag"].toString();
    const std::string type = lower(located["type"].toString());
    const bool submitLike = type == "submit" || (tag == "button" && type != "button") || cmd == "press";
    std::vector<std::pair<std::string, std::string>> fieldValues;
    bool cardFields = false, personal = false, messageField = false;
    for (const Value& f : located["fields"].toArray()) {
        fieldValues.push_back({f["name"].toString(), f["value"].toString()});
        cardFields = cardFields || isCardField(f);
        personal = personal || isPersonal(f);
        const std::string ft = lower(f["type"].toString());
        messageField = messageField || ((ft == "textarea" || ft == "contenteditable") && !f["value"].toString().empty());
    }

    // Unclear: more than one thing answers to the text, or the target says nothing about itself.
    if (on.unclear && cmd == "click" &&
        (located["ambiguous"].toInt() > 1 || (text.empty() && located["href"].toString().empty()))) {
        r.kind = "unclear";
        r.title = located["ambiguous"].toInt() > 1 ? "Click this one?" : "Click this unlabelled control?";
        r.detail = located["ambiguous"].toInt() > 1
                           ? std::to_string(located["ambiguous"].toInt()) + " things on the page match; the circled one will be clicked."
                           : "It has no text or label; the circled control will be clicked.";
        r.markTarget = true;
        return r;
    }

    // Payment.
    const bool payWords = matches(text, "\\b(pay|buy|purchase|place (your )?order|checkout|check out|confirm (and )?(order|pay|purchase|booking)|complete (order|purchase|booking)|subscribe|donate|book now|reserve|rent|upgrade|start (free )?trial)\\b");
    if (on.payments && (cmd == "click" || cmd == "press") && (payWords || (cardFields && submitLike))) {
        r.kind = "payment";
        const std::string amount = findAmount(around.empty() ? text : around + "\n" + text);
        const std::string card = findCard(around, fieldValues);
        r.title = "Pay" + (amount.empty() ? std::string() : " " + amount) + (card.empty() ? "" : " with " + card) + "?";
        r.detail = "\"" + text + "\" on " + located["url"].toString();
        r.values.push_back({"Amount", amount.empty() ? "not shown on the page" : amount, false, {}});
        r.values.push_back({"Card", card.empty() ? "not shown on the page" : card, false, {}});
        r.values.push_back({"Site", located["url"].toString(), false, {}});
        r.markTarget = true;
        return r;
    }

    // Deletion: counted, with the important-looking ones set aside.
    if (on.deletions && cmd == "click" &&
        matches(text, "\\b(delete|remove|trash|erase|discard|clear( all)?|empty (the )?(trash|bin)|unsubscribe|cancel (my )?(subscription|account|order|plan)|deactivate|close (my )?account|wipe|purge)\\b")) {
        r.kind = "deletion";
        const auto& checked = located["checked"].toArray();
        r.count = std::max<int>(1, int(checked.size()));
        for (const Value& c : checked)
            if (looksImportant(c.toString()))
                r.important.push_back(c.toString());
        r.title = "\"" + text + "\": " + std::to_string(r.count) + (r.count == 1 ? " item?" : " items?");
        r.detail = r.important.empty() ? "Nothing selected looks important."
                                       : std::to_string(r.important.size()) + " look important and will be kept unless you say so.";
        for (const Value& c : checked)
            r.values.push_back({"Item", c.toString(), false, {}});
        if (!r.important.empty())
            r.values.push_back({"Keep the important ones", "yes", true, "keep-important"});
        r.markTarget = true;
        return r;
    }

    // Message: the exact text and the recipient, both editable.
    if (on.messages && (cmd == "click" || cmd == "press") &&
        (matches(text, "\\b(send|post|reply|tweet|publish|comment|share|submit|message)\\b") || cmd == "press") && messageField) {
        r.kind = "message";
        std::string recipient;
        for (const Value& f : located["fields"].toArray()) {
            const std::string n = lower(f["name"].toString());
            if (std::regex_search(n, std::regex("^(to|recipient|recipients|send to|email to|cc)\\b")) ||
                lower(f["type"].toString()) == "email")
                if (!f["value"].toString().empty())
                    r.values.push_back({"To", f["value"].toString(), true, f["ref"].toString()}), recipient = f["value"].toString();
        }
        if (recipient.empty()) {
            std::smatch m;
            if (std::regex_search(around, m, std::regex("(?:^|\\n)\\s*(?:to|reply to|replying to)[: ]+([^\\n]{1,80})", std::regex::icase)))
                recipient = m[1].str(), r.values.push_back({"To", recipient, false, {}});
        }
        for (const Value& f : located["fields"].toArray()) {
            const std::string ft = lower(f["type"].toString());
            if ((ft == "textarea" || ft == "contenteditable") && !f["value"].toString().empty())
                r.values.push_back({"Message", f["value"].toString(), true, f["ref"].toString()});
        }
        r.title = "Send this" + (recipient.empty() ? std::string() : " to " + recipient) + "?";
        r.detail = located["url"].toString();
        r.markTarget = true;
        return r;
    }

    // Personal details going out with a form.
    if (on.submit && (cmd == "click" || cmd == "press") && submitLike && personal) {
        r.kind = "submit";
        r.title = "Send these details to " + located["url"].toString() + "?";
        for (const Value& f : located["fields"].toArray())
            if (isPersonal(f) && !f["value"].toString().empty())
                r.values.push_back({f["name"].toString().empty() ? f["type"].toString() : f["name"].toString(),
                                    f["value"].toString(), true, f["ref"].toString()});
        if (r.values.empty())
            r.kind.clear();  // nothing filled in: nothing personal goes out
        return r;
    }
    return r;
}

// ---- the undo bin ------------------------------------------------------------------------------

UndoBin::UndoBin(std::string path)
    : m_path(path.empty() ? dataFile("undo-bin.jsonl") : std::move(path))
{
}

void UndoBin::add(const BinEntry& e)
{
    Value v = Value::object();
    v.insert("time", e.time);
    v.insert("space", e.space);
    v.insert("url", e.url);
    v.insert("title", e.title);
    v.insert("count", e.count);
    Value items = Value(Value::Array {});
    for (const std::string& i : e.items)
        items.append(i);
    v.insert("items", items);
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(m_path).parent_path(), ec);
    std::ofstream(m_path, std::ios::app) << v.serialize(true) << '\n';
}

std::vector<BinEntry> UndoBin::list() const
{
    std::vector<BinEntry> out;
    std::ifstream in(m_path);
    std::string line;
    while (std::getline(in, line)) {
        const std::optional<Value> v = Value::parse(line);
        if (!v)
            continue;
        BinEntry e;
        e.time = (*v)["time"].toInt();
        e.space = (*v)["space"].toString();
        e.url = (*v)["url"].toString();
        e.title = (*v)["title"].toString();
        e.count = int((*v)["count"].toInt());
        for (const Value& i : (*v)["items"].toArray())
            e.items.push_back(i.toString());
        out.push_back(e);
    }
    std::reverse(out.begin(), out.end());
    return out;
}

void UndoBin::save(const std::vector<BinEntry>& newestFirst) const
{
    std::vector<BinEntry> list(newestFirst.rbegin(), newestFirst.rend());
    const std::string tmp = m_path + ".new";
    std::ofstream(tmp, std::ios::trunc).close();
    UndoBin writer(tmp);
    for (const BinEntry& e : list)
        writer.add(e);
    std::error_code ec;
    std::filesystem::rename(tmp, m_path, ec);
}

bool UndoBin::remove(int64_t time)
{
    std::vector<BinEntry> l = list();
    const size_t before = l.size();
    l.erase(std::remove_if(l.begin(), l.end(), [&](const BinEntry& e) { return e.time == time; }), l.end());
    if (l.size() == before)
        return false;
    save(l);
    return true;
}

int UndoBin::purge(int64_t now, int days)
{
    std::vector<BinEntry> l = list();
    const size_t before = l.size();
    const int64_t keep = int64_t(days) * 24 * 3600 * 1000;
    l.erase(std::remove_if(l.begin(), l.end(), [&](const BinEntry& e) { return now - e.time > keep; }), l.end());
    if (l.size() != before)
        save(l);
    return int(before - l.size());
}

} // namespace hifi
