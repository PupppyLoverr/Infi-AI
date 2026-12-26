#include "policy.h"

#include <algorithm>
#include <initializer_list>

namespace hifi {
namespace {
std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

// A whole word or phrase of `words` in `text`.
const char* hit(const std::string& text, std::initializer_list<const char*> words)
{
    for (const char* w : words) {
        const std::string word = w;
        size_t at = 0;
        while ((at = text.find(word, at)) != std::string::npos) {
            const bool left = at == 0 || !std::isalnum(static_cast<unsigned char>(text[at - 1]));
            const size_t end = at + word.size();
            const bool right = end >= text.size() || !std::isalnum(static_cast<unsigned char>(text[end]));
            if (left && right)
                return w;
            at = end;
        }
    }
    return nullptr;
}

bool hasMoney(const std::string& text)
{
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if ((c == '$' || text.compare(i, 2, "\xC2\xA3") == 0 || text.compare(i, 3, "\xE2\x82\xAC") == 0) &&
            text.find_first_of("0123456789", i) != std::string::npos)
            return true;
    }
    return false;
}
} // namespace

bool agentMayOpen(const std::string& url)
{
    const std::string u = lower(url);
    return u.rfind("https://", 0) == 0 || u.rfind("http://", 0) == 0 || u == "about:blank";
}

Verdict classify(const std::string& action, const Target& t, const std::string& value, const std::string& pageUrl)
{
    const std::string label = lower(t.text + " " + t.name);
    const std::string where = lower(t.form + " " + t.href + " " + pageUrl);
    const std::string around = lower(t.context);

    if (action == "read" || action == "scroll")
        return {};
    if (action == "navigate") {
        if (!agentMayOpen(value))
            return {true, "uncertain", "Opens an address that is not a web page: " + value};
        return {};
    }
    if (action == "type") {
        const std::string type = lower(t.type);
        if (type == "password" || hit(label, {"password", "passcode", "pin", "otp", "security code", "2fa"}))
            return {true, "credentials", "Types into a password or security-code field."};
        if (hit(label, {"card number", "cardnumber", "cc-number", "cvv", "cvc", "expiry", "iban", "account number",
                        "routing", "ssn", "social security"}))
            return {true, "payment", "Types payment or identity details."};
        return {};
    }
    // click, press and submit: what the control says it does.
    if (const char* w = hit(label, {"pay", "pay now", "buy", "buy now", "purchase", "place order", "place your order",
                                    "order now", "checkout", "check out", "complete order", "complete purchase",
                                    "confirm order", "subscribe", "donate", "book now", "confirm booking",
                                    "confirm and pay", "transfer", "send money", "withdraw", "place bid", "upgrade"}))
        return {true, "payment", std::string("\"") + w + "\" can spend money."};
    if (const char* w = hit(label, {"delete", "remove", "erase", "discard", "destroy", "cancel subscription",
                                    "cancel order", "close account", "deactivate", "unsubscribe", "empty trash",
                                    "revoke", "wipe", "reset", "clear all"}))
        return {true, "delete", std::string("\"") + w + "\" can remove something for good."};
    if (const char* w = hit(label, {"sign out", "log out", "logout", "sign in", "log in", "login", "register",
                                    "sign up", "create account", "change password", "allow", "authorize",
                                    "authorise", "grant", "install", "download"}))
        return {true, std::string(w) == "download" || std::string(w) == "install" ? "download" : "account",
                std::string("\"") + w + "\" changes an account or what is on this computer."};
    if (const char* w = hit(label, {"send", "post", "publish", "reply", "tweet", "share", "submit", "comment",
                                    "invite", "forward", "apply", "sign", "accept", "agree", "confirm"}))
        return {true, "send", std::string("\"") + w + "\" sends or commits something in your name."};
    if (hit(where, {"checkout", "payment", "billing", "cart/confirm"}) && (action == "submit" || t.role == "button"))
        return {true, "payment", "A button on a checkout or payment page."};
    if (action == "submit") {
        if (hit(lower(t.form + " " + t.name + " " + t.text), {"search", "q", "query", "find", "filter"}))
            return {};
        return {true, "send", "Submits a form."};
    }
    if (t.role == "button" && hasMoney(around) && hit(around, {"total", "order", "amount due", "subtotal"}))
        return {true, "payment", "A button beside an order total."};
    if ((t.role == "button" || t.role == "other") && label.find_first_not_of(" ") == std::string::npos)
        return {true, "uncertain", "A control with no label: it is not clear what it does."};
    return {};
}

} // namespace hifi
