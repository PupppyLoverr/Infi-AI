// Hi-Fi: the agent side of agent spaces. `hi-fi agent …` (and D-Bus org.nexiloop.HiFi Agent) send
// one JSON request per connection to a Unix socket in $XDG_RUNTIME_DIR/hi-fi; the answer is one
// JSON object. Every request is checked (agents.h agentGate: never the user's spaces or a
// private one, nothing while the user has control or has stopped it), steps that pay, delete,
// send or submit, or click something unclear wait for the user's approval (safeguards.h), and
// everything is written to the space's audit log.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "base/json.h"

class WebArea;

namespace hifi {

class AgentServer
{
public:
    AgentServer();
    ~AgentServer();
    bool listen(const std::string& path = {});
    using Reply = std::function<void(const std::string& json)>;
    void handle(const std::string& requestJson, Reply reply);
    // The user handed a space back (wait handback).
    void handedBack(const std::string& space);

private:
    struct Client;
    using Value = cutefish::base::json::Value;
    void accept();
    void read(const std::shared_ptr<Client>& c);
    void run(const Value& req, Reply reply);
    WebArea* pageOf(const std::string& space, int64_t* tab = nullptr);
    void act(const Value& req, WebArea* web, const std::string& space, Reply reply);
    void afterReview(const Value& req, WebArea* web, const std::string& space, const Value& located,
                     const std::map<std::string, std::string>& values, Reply reply);
    void waitFor(const Value& req, WebArea* web, const std::string& space, Reply reply);
    void describe(const std::string& space, const std::string& action);
    std::string picturePath(const std::string& space, WebArea* web, const Value* located);

    int m_fd = -1;
    int m_watch = 0;
    std::string m_path;
    std::map<std::string, std::vector<std::function<void()>>> m_handbackWaits;
};

} // namespace hifi
