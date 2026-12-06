// Hi-Fi: what an agent may do on its own, and what stops for the user. The verdict comes from
// the action and the element it touches, never from what the agent says about it.
#pragma once
#include <string>

namespace hifi {

struct Target
{
    std::string role;     // button | link | input | textarea | select | checkbox | radio | other
    std::string text;     // its visible label
    std::string name;     // name/id/aria-label/placeholder
    std::string type;     // an input's type
    std::string href;     // a link's address
    std::string form;     // the action of the form it is in
    std::string context;  // text around it (the form or dialog), cut short
};

struct Verdict
{
    bool needsApproval = false;
    std::string category;  // payment | delete | send | account | credentials | download | uncertain | ""
    std::string reason;    // one sentence for the approval card
};

// action: navigate | click | type | press | submit | scroll | read
Verdict classify(const std::string& action, const Target& target, const std::string& value,
                 const std::string& pageUrl);
// Only http(s), about:blank and file: of the user's own asking are addresses an agent may open.
bool agentMayOpen(const std::string& url);

} // namespace hifi
