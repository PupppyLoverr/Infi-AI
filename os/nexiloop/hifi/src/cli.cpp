// hifi-browser: how an agent (or the user, from a terminal) drives Hi-Fi. Each call is one
// request to the running Hi-Fi over its control socket; the reply is printed as JSON and the
// exit status says whether it worked. An agent works in a Space of its own:
//
//   id=$(hifi-browser new "Flight search")        # prints the Space's id
//   hifi-browser open $id https://example.com
//   hifi-browser snapshot $id                     # the page's text and its elements, with refs
//   hifi-browser click $id e12
//   hifi-browser type $id e4 "hello"
//
// The same id resumes the Space later, also after Hi-Fi was restarted.

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "base/json.h"
#include "config.h"
#include "control.h"

using cutefish::base::json::Value;

namespace {
const char* kUsage =
    "usage: hifi-browser COMMAND [ARGS]\n"
    "\n"
    "Spaces (an agent's own group of tabs; the user's tabs are never touched):\n"
    "  new [NAME] [--shared-logins] [--owner WHO]   make a Space; prints its id\n"
    "  spaces                                       list Spaces and what waits for approval\n"
    "  tabs SPACE                                   the Space's tabs\n"
    "  close SPACE                                  close the Space (an isolated one forgets its logins)\n"
    "\n"
    "In a Space:\n"
    "  open SPACE URL            load an address (or a search) in the current tab\n"
    "  snapshot SPACE            the page: text, and elements with the refs the commands below take\n"
    "  read SPACE                the page's text only\n"
    "  click SPACE REF           click an element\n"
    "  type SPACE REF TEXT       put text in a field\n"
    "  submit SPACE REF          submit the form the element is in\n"
    "  scroll SPACE [PIXELS]     scroll down (negative: up)\n"
    "  back SPACE                go back one page\n"
    "  screenshot SPACE FILE.png save what the page looks like\n"
    "  tab-new SPACE | tab-select SPACE N | tab-close SPACE N\n"
    "\n"
    "Payments, deletions, sending and sign-ins wait for the user's approval in Hi-Fi; the\n"
    "command returns when they decide (exit status 3 when denied).\n"
    "\n"
    "For the user:\n"
    "  watch SPACE               show the Space in the Hi-Fi window\n"
    "  pending                   what waits for approval\n"
    "  approve ID | deny ID      decide\n"
    "  log [SPACE]               what agents did\n"
    "  undo ID                   take an action back where that is possible\n"
    "  stats                     memory in use, tabs, sleeping tabs\n"
    "  sleep                     put background tabs to sleep now\n"
    "\n"
    "  --raw                     print the whole JSON reply\n";

std::string request(const Value& value, int timeoutMs)
{
    std::string reply = hifi::controlRequest(value.serialize(), timeoutMs);
    if (!reply.empty())
        return reply;
    // No Hi-Fi is running: one is started without a window, so the agent takes no focus.
    const pid_t pid = fork();
    if (pid == 0) {
        setsid();
        if (!freopen("/dev/null", "r", stdin) || !freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr))
            _exit(127);
        execlp("hifi", "hifi", "--background", static_cast<char*>(nullptr));
        _exit(127);
    }
    for (int i = 0; i < 50 && reply.empty(); ++i) {
        usleep(200 * 1000);
        if (access(hifi::controlSocketPath().c_str(), F_OK) == 0)
            reply = hifi::controlRequest(value.serialize(), timeoutMs);
    }
    return reply;
}
} // namespace

int main(int argc, char** argv)
{
    std::vector<std::string> args;
    bool raw = false, shared = false;
    std::string owner;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--raw")
            raw = true;
        else if (arg == "--shared-logins")
            shared = true;
        else if (arg == "--owner" && i + 1 < argc)
            owner = argv[++i];
        else if (arg == "--help" || arg == "-h") {
            std::fputs(kUsage, stdout);
            return 0;
        } else
            args.push_back(arg);
    }
    if (args.empty()) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    const std::string command = args[0];
    const auto arg = [&args](size_t i) { return i < args.size() ? args[i] : std::string(); };
    const auto need = [&args](size_t count) {
        if (args.size() >= count + 1)
            return true;
        std::fprintf(stderr, "hifi-browser %s: missing argument (see --help)\n", args[0].c_str());
        return false;
    };

    Value body = Value::object();
    int timeout = 30 * 1000;
    if (command == "new") {
        body.insert("op", "space.new");
        body.insert("name", arg(1).empty() ? std::string("Agent") : arg(1));
        if (owner.empty())
            if (const char* who = getenv("HIFI_AGENT"))
                owner = who;
        body.insert("owner", owner);
        if (shared)
            body.insert("isolated", false);
    } else if (command == "spaces" || command == "pending") {
        body.insert("op", "status");
    } else if (command == "stats" || command == "sleep") {
        body.insert("op", command);
    } else if (command == "approve" || command == "deny" || command == "undo") {
        if (!need(1))
            return 2;
        body.insert("op", command);
        body.insert("id", int64_t(atoll(arg(1).c_str())));
    } else if (command == "log") {
        body.insert("op", "log");
        body.insert("space", arg(1));
    } else {
        static const char* const spaceOps[] = {"tabs", "close", "open", "snapshot", "read", "click", "type", "submit",
                                               "scroll", "back", "screenshot", "tab-new", "tab-select", "tab-close",
                                               "watch"};
        bool known = false;
        for (const char* op : spaceOps)
            known = known || command == op;
        if (!known) {
            std::fprintf(stderr, "hifi-browser: unknown command %s (see --help)\n", command.c_str());
            return 2;
        }
        if (!need(1))
            return 2;
        body.insert("space", arg(1));
        std::string op = command;
        if (command == "close")
            op = "space.close";
        else if (command.rfind("tab-", 0) == 0)
            op = "tab." + command.substr(4);
        body.insert("op", op);
        if (command == "open") {
            if (!need(2))
                return 2;
            body.insert("url", arg(2));
        } else if (command == "click" || command == "submit") {
            if (!need(2))
                return 2;
            body.insert("ref", arg(2));
        } else if (command == "type") {
            if (!need(3))
                return 2;
            body.insert("ref", arg(2));
            body.insert("text", arg(3));
        } else if (command == "scroll") {
            body.insert("dy", arg(2).empty() ? 600.0 : atof(arg(2).c_str()));
        } else if (command == "screenshot") {
            if (!need(2))
                return 2;
            std::string path = arg(2);
            if (!path.empty() && path[0] != '/') {
                char cwd[4096];
                if (getcwd(cwd, sizeof cwd))
                    path = std::string(cwd) + "/" + path;
            }
            body.insert("path", path);
        } else if (command == "tab-select" || command == "tab-close") {
            if (!need(2))
                return 2;
            body.insert("tab", atoi(arg(2).c_str()));
        }
        // These may wait on the user's approval.
        if (command == "open" || command == "click" || command == "type" || command == "submit")
            timeout = 15 * 60 * 1000;
    }

    const std::string text = request(body, timeout);
    if (text.empty()) {
        std::fprintf(stderr, "hifi-browser: Hi-Fi is not running and could not be started\n");
        return 1;
    }
    const auto reply = Value::parse(text);
    if (!reply || !reply->isObject()) {
        std::fprintf(stderr, "hifi-browser: a reply that is not JSON\n");
        return 1;
    }
    const bool ok = (*reply)["ok"].toBool();
    if (!ok) {
        std::fprintf(stderr, "hifi-browser: %s\n", (*reply)["error"].toString().c_str());
        if (raw)
            std::printf("%s\n", reply->serialize(false).c_str());
        return (*reply)["denied"].toBool() ? 3 : 1;
    }
    if (raw)
        std::printf("%s\n", reply->serialize(false).c_str());
    else if (command == "new")
        std::printf("%s\n", (*reply)["space"].toString().c_str());
    else if (command == "read")
        std::printf("%s\n", (*reply)["text"].toString().c_str());
    else if (command == "pending")
        std::printf("%s\n", (*reply)["pending"].serialize(false).c_str());
    else if (command == "snapshot")
        std::printf("%s\n", (*reply)["snapshot"].serialize(false).c_str());
    else
        std::printf("%s\n", reply->serialize(false).c_str());
    return 0;
}
