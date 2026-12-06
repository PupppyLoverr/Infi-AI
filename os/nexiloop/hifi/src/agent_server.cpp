#include "agent_server.h"

#include <poll.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>

#include "agents.h"
#include "app.h"
#include "base/event_loop.h"
#include "browser.h"
#include "paths.h"
#include "safeguards.h"
#include "settings.h"
#include "ui/image.h"
#include "web_area.h"

namespace hifi {

namespace base = cutefish::base;
namespace ui = cutefish::ui;
using base::json::Value;

struct AgentServer::Client
{
    int fd = -1;
    int watch = 0;
    std::string in;
    bool answered = false;
};

namespace {

Value ok(Value v = Value::object())
{
    if (!v.isObject())
        v = Value::object();
    v.insert("ok", true);
    return v;
}

std::string fail(const std::string& error)
{
    Value v = Value::object();
    v.insert("ok", false);
    v.insert("error", error);
    return v.serialize(true);
}

uint32_t keysymFor(const std::string& name, uint32_t* mods)
{
    std::string k = name;
    *mods = 0;
    // "Ctrl+a", "Shift+Tab".
    for (;;) {
        const size_t plus = k.find('+');
        if (plus == std::string::npos || plus == 0 || plus + 1 >= k.size())
            break;
        std::string m = k.substr(0, plus);
        for (char& c : m)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (m == "ctrl" || m == "control")
            *mods |= 2;
        else if (m == "shift")
            *mods |= 1;
        else if (m == "alt")
            *mods |= 4;
        else
            break;
        k = k.substr(plus + 1);
    }
    std::string low = k;
    for (char& c : low)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    static const std::map<std::string, uint32_t> named = {
            {"enter", 0xff0d},    {"return", 0xff0d}, {"tab", 0xff09},     {"escape", 0xff1b},   {"esc", 0xff1b},
            {"backspace", 0xff08}, {"delete", 0xffff}, {"up", 0xff52},      {"down", 0xff54},     {"left", 0xff51},
            {"right", 0xff53},     {"home", 0xff50},   {"end", 0xff57},     {"pageup", 0xff55},   {"pagedown", 0xff56},
            {"space", 0x20},       {"arrowup", 0xff52}, {"arrowdown", 0xff54}, {"arrowleft", 0xff51}, {"arrowright", 0xff53},
    };
    if (auto it = named.find(low); it != named.end())
        return it->second;
    if (k.size() == 1)
        return uint32_t(static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(k[0]))));
    return 0;
}

std::string describeStep(const Value& req)
{
    const std::string cmd = req["cmd"].toString();
    if (cmd == "open")
        return "Opening " + hostOf(req["url"].toString());
    if (cmd == "click")
        return "Clicking “" + req["target"].toString() + "”";
    if (cmd == "fill")
        return "Filling in " + req["target"].toString();
    if (cmd == "select")
        return "Choosing “" + req["value"].toString() + "”";
    if (cmd == "type")
        return "Typing";
    if (cmd == "press")
        return "Pressing " + req["key"].toString();
    if (cmd == "scroll")
        return "Scrolling " + req["direction"].toString();
    if (cmd == "back")
        return "Going back";
    if (cmd == "forward")
        return "Going forward";
    if (cmd == "reload")
        return "Reloading";
    return cmd;
}

// Unticks the ticked rows whose text starts like one of `keep` (set aside from a deletion).
std::string untickScript(const std::vector<std::string>& keep)
{
    Value list = Value(Value::Array {});
    for (const std::string& k : keep)
        list.append(k);
    return R"JS(((keep) => {
  let n = 0;
  const boxes = Array.from(document.querySelectorAll('input[type=checkbox]:checked,[aria-checked=true],[aria-selected=true]'));
  for (const c of boxes) {
    const row = (c.closest('tr,li,[role=row],[role=option],article') || c).innerText.trim().replace(/\s+/g, ' ').slice(0, 140);
    if (keep.some(k => row.startsWith(k.slice(0, 60)))) { c.click(); n++; }
  }
  return {ok: true, unticked: n};
})()JS" + std::string("(") + list.serialize(true) + ")";
}

} // namespace

AgentServer::AgentServer() = default;

AgentServer::~AgentServer()
{
    if (m_watch)
        base::EventLoop::current()->unwatch(m_watch);
    if (m_fd >= 0) {
        ::close(m_fd);
        ::unlink(m_path.c_str());
    }
}

bool AgentServer::listen(const std::string& path)
{
    m_path = path.empty() ? agentSocketPath() : path;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(m_path).parent_path(), ec);
    ::chmod(std::filesystem::path(m_path).parent_path().c_str(), 0700);
    m_fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (m_fd < 0)
        return false;
    sockaddr_un addr {};
    addr.sun_family = AF_UNIX;
    if (m_path.size() >= sizeof addr.sun_path)
        return false;
    std::memcpy(addr.sun_path, m_path.c_str(), m_path.size() + 1);
    ::unlink(m_path.c_str());
    if (::bind(m_fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || ::listen(m_fd, 16) != 0) {
        ::close(m_fd);
        m_fd = -1;
        return false;
    }
    ::chmod(m_path.c_str(), 0600);
    m_watch = base::EventLoop::current()->watch(m_fd, EPOLLIN, [this](uint32_t) { accept(); });
    return m_watch != 0;
}

void AgentServer::accept()
{
    for (;;) {
        const int fd = ::accept4(m_fd, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
        if (fd < 0)
            return;
        // Only this user's programs.
        ucred cred {};
        socklen_t len = sizeof cred;
        if (::getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &cred, &len) != 0 || cred.uid != ::getuid()) {
            ::close(fd);
            continue;
        }
        auto c = std::make_shared<Client>();
        c->fd = fd;
        c->watch = base::EventLoop::current()->watch(fd, EPOLLIN | EPOLLHUP | EPOLLRDHUP, [this, c](uint32_t) { read(c); });
    }
}

void AgentServer::read(const std::shared_ptr<Client>& c)
{
    char buf[16384];
    for (;;) {
        const ssize_t n = ::recv(c->fd, buf, sizeof buf, 0);
        if (n > 0) {
            c->in.append(buf, size_t(n));
            if (c->in.size() > (4u << 20))
                break;
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            break;
        // The client went away: whatever it waits for is answered to no one.
        base::EventLoop::current()->unwatch(c->watch);
        c->watch = 0;
        if (!c->answered) {
            c->answered = true;
            ::close(c->fd);
            c->fd = -1;
        }
        return;
    }
    const size_t nl = c->in.find('\n');
    if (nl == std::string::npos || c->answered || c->in == "\x01")
        return;
    const std::string line = c->in.substr(0, nl);
    c->in = "\x01";  // one request per connection
    base::EventLoop::current()->unwatch(c->watch);
    c->watch = 0;
    handle(line, [c](const std::string& json) {
        if (c->answered || c->fd < 0)
            return;
        c->answered = true;
        const std::string out = json + "\n";
        size_t sent = 0;
        while (sent < out.size()) {
            const ssize_t n = ::send(c->fd, out.data() + sent, out.size() - sent, MSG_NOSIGNAL);
            if (n > 0) {
                sent += size_t(n);
                continue;
            }
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                pollfd pf {c->fd, POLLOUT, 0};
                ::poll(&pf, 1, 200);
                continue;
            }
            break;
        }
        ::close(c->fd);
        c->fd = -1;
    });
}

void AgentServer::handle(const std::string& requestJson, Reply reply)
{
    const auto req = Value::parse(requestJson);
    if (!req || !req->isObject()) {
        reply(fail("the request is not a JSON object"));
        return;
    }
    run(*req, std::move(reply));
}

void AgentServer::describe(const std::string& space, const std::string& action)
{
    App& app = App::get();
    auto it = app.agents.find(space);
    if (it == app.agents.end())
        return;
    it->second.lastAction = action;
    if (it->second.state == "idle" || it->second.state == "done" || it->second.state == "failed")
        it->second.state = "running";
    app.agentsChanged();
}

WebArea* AgentServer::pageOf(const std::string& space, int64_t* tabOut)
{
    App& app = App::get();
    Session& s = app.session;
    int64_t tab = 0;
    for (int64_t id : s.recentlyUsed(space))
        if (const Tab* t = s.tab(id); t && t->space == space && !t->archived) {
            tab = id;
            break;
        }
    if (!tab) {
        const auto list = s.tabsIn(space);
        tab = list.empty() ? s.addTab(space, "about:blank", app.now()) : list.front();
    }
    if (tabOut)
        *tabOut = tab;
    Browser* host = app.mainWindow();
    if (!host)
        host = app.newWindow(false);
    WebArea* web = app.ensurePage(tab, host, true);
    if (web) {
        web->setShown(true);  // an agent's page draws even when nobody looks at it
        if (!web->isAwake())
            if (const Tab* t = s.tab(tab))
                web->load(t->url.empty() ? "about:blank" : t->url);
    }
    return web;
}

void AgentServer::handedBack(const std::string& space)
{
    auto it = m_handbackWaits.find(space);
    if (it == m_handbackWaits.end())
        return;
    auto waits = std::move(it->second);
    m_handbackWaits.erase(it);
    for (auto& w : waits)
        w();
}

std::string AgentServer::picturePath(const std::string& space, WebArea* web, const Value* located)
{
    const ui::Image& src = web->picture();
    if (src.isNull())
        return {};
    ui::Image img = src;
    if (located) {
        // A ring around the target, in the picture's pixels.
        const double scale = web->geometry().width > 0 ? img.width() / web->geometry().width : 1.0;
        const Value& box = (*located)["box"];
        const double x = box[size_t(0)].toDouble() * scale, y = box[size_t(1)].toDouble() * scale;
        const double w = box[size_t(2)].toDouble() * scale, h = box[size_t(3)].toDouble() * scale;
        const double cx = x + w / 2, cy = y + h / 2;
        const double rx = w / 2 + 12 * scale, ry = h / 2 + 12 * scale;
        const double thick = 3.5 * scale;
        const ui::Color ring = ui::Color::rgb(0xff3b30);
        const int x0 = std::max(0, int(cx - rx - thick)), x1 = std::min(img.width() - 1, int(cx + rx + thick));
        const int y0 = std::max(0, int(cy - ry - thick)), y1 = std::min(img.height() - 1, int(cy + ry + thick));
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px) {
                const double dx = (px - cx) / rx, dy = (py - cy) / ry;
                const double d = std::sqrt(dx * dx + dy * dy);
                if (std::abs(d - 1.0) * std::min(rx, ry) <= thick)
                    img.setPixel(px, py, ring);
            }
    }
    const std::string path = runtimeFile("review-" + space + "-" + std::to_string(App::get().now()) + ".png");
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    return img.savePng(path) ? path : std::string();
}

void AgentServer::run(const Value& req, Reply reply)
{
    App& app = App::get();
    const std::string cmd = req["cmd"].toString();
    const std::string space = req["space"].toString();
    const CommandInfo* info = command(cmd);
    if (!info) {
        reply(fail("unknown command: " + cmd));
        return;
    }
    // The gate: agents see only agent spaces.
    AgentSpace* agent = nullptr;
    if (info->needsSpace) {
        if (auto it = app.agents.find(space); it != app.agents.end())
            agent = &it->second;
        if (!agent) {
            const Space* s = app.session.space(space);
            AgentSpace view;
            if (s) {
                view.id = s->id;
                view.owner = s->owner;
                view.locked = s->locked;
            }
            const std::string why = agentGate(s ? &view : nullptr, cmd);
            appendAudit({app.now(), space.empty() ? "unknown" : space, cmd, req.serialize(true).substr(0, 300), "refused: " + why});
            reply(fail(why.empty() ? "no such agent space" : why));
            return;
        }
    }
    if (const std::string why = agentGate(agent, cmd); !why.empty()) {
        appendAudit({app.now(), space, cmd, req.serialize(true).substr(0, 300), "refused: " + why});
        reply(fail(why));
        return;
    }
    // Every answer is audited.
    Reply audited = [reply, space, cmd, detail = req.serialize(true).substr(0, 300)](const std::string& json) {
        const auto v = Value::parse(json);
        std::string outcome = v && (*v)["ok"].toBool() ? "ok" : "error";
        if (v && !(*v)["ok"].toBool())
            outcome += ": " + (*v)["error"].toString();
        if (!space.empty())
            appendAudit({App::get().now(), space, cmd, detail, outcome});
        reply(json);
    };

    if (cmd == "spaces") {
        Value list = Value(Value::Array {});
        for (const Space& s : app.session.spaces()) {
            Value e = Value::object();
            e.insert("id", s.id);
            e.insert("name", s.name);
            e.insert("owner", s.owner);
            e.insert("usable", s.owner == "agent" && !s.locked);
            if (auto it = app.agents.find(s.id); it != app.agents.end()) {
                e.insert("state", it->second.state);
                e.insert("url", it->second.url);
                e.insert("task", it->second.task);
            }
            list.append(e);
        }
        Value v = Value::object();
        v.insert("spaces", list);
        reply(ok(v).serialize(true));
        return;
    }
    if (cmd == "new") {
        std::string profile = req["profile"].toString();
        if (profile.empty())
            profile = Settings::shared().value("agent_profile") == "shared" ? "shared" : "isolated";
        std::string name = req["name"].toString();
        if (name.empty())
            name = "Agent " + std::to_string(app.agents.size() + 1);
        const std::string id = app.newAgentSpace(name, profile, req["url"].toString());
        Value v = Value::object();
        v.insert("space", id);
        v.insert("name", name);
        v.insert("profile", profile);
        appendAudit({app.now(), id, "new", req.serialize(true).substr(0, 300), "ok"});
        reply(ok(v).serialize(true));
        return;
    }
    if (cmd == "takeover" || cmd == "handback" || cmd == "stop") {
        app.setAgentState(space, cmd == "takeover" ? "user" : cmd == "handback" ? "running" : "paused");
        audited(ok().serialize(true));
        return;
    }
    if (cmd == "show") {
        Browser* b = app.mainWindow();
        if (!b)
            b = app.newWindow(false);
        b->showSpace(space);
        b->window().activate();
        audited(ok().serialize(true));
        return;
    }
    if (cmd == "log") {
        Value list = Value(Value::Array {});
        for (const AuditEntry& e : readAudit(space)) {
            Value x = Value::object();
            x.insert("time", e.time);
            x.insert("cmd", e.cmd);
            x.insert("detail", e.detail);
            x.insert("outcome", e.outcome);
            list.append(x);
        }
        Value v = Value::object();
        v.insert("log", list);
        reply(ok(v).serialize(true));
        return;
    }
    if (cmd == "close") {
        app.closeAgentSpace(space);
        audited(ok().serialize(true));
        return;
    }
    if (cmd == "task") {
        agent->task = req["text"].toString();
        agent->steps = int(std::atoi(req["steps"].toString("0").c_str()));
        if (req["steps"].isNumber())
            agent->steps = int(req["steps"].toInt());
        agent->step = 0;
        agent->state = "running";
        agent->lastAction.clear();
        app.agentsChanged();
        audited(ok().serialize(true));
        return;
    }
    if (cmd == "step") {
        agent->step = std::atoi(req["step"].toString(std::to_string(req["step"].toInt())).c_str());
        if (req.contains("text"))
            agent->lastAction = req["text"].toString();
        app.agentsChanged();
        audited(ok().serialize(true));
        return;
    }
    if (cmd == "done" || cmd == "failed") {
        agent->state = cmd;
        agent->needsYou = false;
        if (req.contains("text"))
            agent->lastAction = req["text"].toString();
        if (cmd == "done" && agent->steps > 0)
            agent->step = agent->steps;
        app.agentsChanged();
        app.notify(agent->name + (cmd == "done" ? " finished" : " failed"),
                   agent->lastAction.empty() ? agent->task : agent->lastAction);
        audited(ok().serialize(true));
        return;
    }
    if (cmd == "login") {
        const std::string site = siteOf(req["site"].toString().find("://") == std::string::npos ? "https://" + req["site"].toString()
                                                                                                 : req["site"].toString());
        const std::string mode = Settings::shared().value("agent_share_logins");
        const std::string profile = app.profileFor(space);
        if (mode == "never") {
            audited(fail("sharing logins with agents is off (Settings › Agents)"));
            return;
        }
        auto share = [audited, site, profile, space]() {
            WebArea::shareLogins(site, "default", profile, [audited, site, space](int copied) {
                if (copied <= 0) {
                    audited(fail("you are not signed in to " + site + " in Hi-Fi"));
                    return;
                }
                Value v = Value::object();
                v.insert("site", site);
                v.insert("cookies", copied);
                audited(ok(v).serialize(true));
            });
        };
        if (mode == "always") {
            share();
            return;
        }
        PendingReview r;
        r.space = space;
        r.cmd = "login";
        r.review.kind = "login";
        r.review.title = "Let " + agent->name + " use your " + site + " login?";
        r.review.detail = "Your cookies for " + site + " (and only that site) are copied into the agent space. "
                          "It can then act as you there. Close the space to take them away.";
        r.review.values.push_back({"Site", site, false, {}});
        r.answer = [share, audited](bool allow, const std::map<std::string, std::string>&) {
            if (allow)
                share();
            else
                audited(fail("the user said no"));
        };
        app.addReview(std::move(r));
        return;
    }

    // Commands on the space's page.
    int64_t tab = 0;
    WebArea* web = pageOf(space, &tab);
    if (!web) {
        audited(fail("the space has no page"));
        return;
    }
    if (info->acts)
        describe(space, describeStep(req));

    if (cmd == "open") {
        std::string url = req["url"].toString();
        if (url.find("://") == std::string::npos && url.rfind("about:", 0) != 0)
            url = "https://" + url;
        if (url.rfind("hifi://", 0) == 0 || url.rfind("file://", 0) == 0) {
            audited(fail("agents may open web pages only"));
            return;
        }
        if (Tab* t = app.session.tab(tab))
            t->url = url;
        web->load(url);
        Value w = Value::object();
        w.insert("cmd", "wait");
        w.insert("for", "load");
        w.insert("timeout", req["timeout"].toString("30"));
        waitFor(w, web, space, audited);
        return;
    }
    if (cmd == "snapshot") {
        web->evaluate(snapshotScript(), [audited](bool good, std::string json) {
            const auto snap = good ? Value::parse(json) : std::nullopt;
            if (!snap) {
                audited(fail("the page could not be read"));
                return;
            }
            Value v = Value::object();
            v.insert("snapshot", *snap);
            v.insert("text", snapshotText(*snap));
            audited(ok(v).serialize(true));
        });
        return;
    }
    if (cmd == "read") {
        const std::string title = web->title(), url = web->url();
        web->pageText([audited, title, url](std::string text) {
            Value v = Value::object();
            v.insert("title", title);
            v.insert("url", url);
            v.insert("text", text.substr(0, 200000));
            audited(ok(v).serialize(true));
        });
        return;
    }
    if (cmd == "capture") {
        std::string out = req["out"].toString();
        if (out.empty())
            out = runtimeFile("capture-" + space + "-" + std::to_string(app.now()) + ".png");
        if (web->picture().isNull()) {
            audited(fail("the page has not drawn yet"));
            return;
        }
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(out).parent_path(), ec);
        if (!web->picture().savePng(out)) {
            audited(fail("could not write " + out));
            return;
        }
        Value v = Value::object();
        v.insert("path", out);
        v.insert("width", web->picture().width());
        v.insert("height", web->picture().height());
        audited(ok(v).serialize(true));
        return;
    }
    if (cmd == "wait") {
        waitFor(req, web, space, audited);
        return;
    }
    if (cmd == "back" || cmd == "forward" || cmd == "reload") {
        if (cmd == "back")
            web->back();
        else if (cmd == "forward")
            web->forward();
        else
            web->reload();
        Value w = Value::object();
        w.insert("for", "load");
        w.insert("timeout", "20");
        waitFor(w, web, space, audited);
        return;
    }
    if (cmd == "fill" || cmd == "select") {
        const std::string script = cmd == "fill" ? fillScript(req["target"].toString(), req["value"].toString())
                                                 : selectScript(req["target"].toString(), req["value"].toString());
        web->evaluate(script, [audited](bool good, std::string json) {
            const auto v = good ? Value::parse(json) : std::nullopt;
            if (!v || !(*v)["ok"].toBool()) {
                audited(fail(v ? (*v)["error"].toString("could not fill it") : "the page did not answer"));
                return;
            }
            audited(ok(*v).serialize(true));
        });
        return;
    }
    if (cmd == "type") {
        web->setFocus();
        web->typeText(req["value"].toString());
        audited(ok().serialize(true));
        return;
    }
    if (cmd == "scroll") {
        web->evaluate(scrollScript(req["direction"].toString()), [audited](bool good, std::string json) {
            const auto v = good ? Value::parse(json) : std::nullopt;
            audited(v ? ok(*v).serialize(true) : fail("the page did not scroll"));
        });
        return;
    }
    if (cmd == "click" || cmd == "press") {
        act(req, web, space, audited);
        return;
    }
    audited(fail("not handled: " + cmd));
}

void AgentServer::act(const Value& req, WebArea* web, const std::string& space, Reply reply)
{
    const std::string cmd = req["cmd"].toString();
    if (cmd == "press") {
        uint32_t mods = 0;
        const uint32_t key = keysymFor(req["key"].toString(), &mods);
        if (!key) {
            reply(fail("unknown key: " + req["key"].toString()));
            return;
        }
        // Only Enter can send or submit: it is looked at first.
        if (key != 0xff0d) {
            web->setFocus();
            web->pressKey(key, mods);
            reply(ok().serialize(true));
            return;
        }
        web->evaluate("(()=>{const e=document.activeElement;if(e&&e!==document.body){e.setAttribute('data-hifi-ref','hififocus');return true}return false})()",
                      [this, req, web, space, reply](bool good, std::string json) {
                          if (!good || json != "true") {
                              web->setFocus();
                              web->pressKey(0xff0d, 0);
                              reply(ok().serialize(true));
                              return;
                          }
                          web->evaluate(locateScript("hififocus"), [this, req, web, space, reply](bool g, std::string j) {
                              const auto located = g ? Value::parse(j) : std::nullopt;
                              if (!located || !(*located)["found"].toBool()) {
                                  web->setFocus();
                                  web->pressKey(0xff0d, 0);
                                  reply(ok().serialize(true));
                                  return;
                              }
                              Value r = req;
                              r.insert("target", "hififocus");
                              afterReview(r, web, space, *located, {}, reply);
                          });
                      });
        return;
    }
    web->evaluate(locateScript(req["target"].toString()), [this, req, web, space, reply](bool good, std::string json) {
        const auto located = good ? Value::parse(json) : std::nullopt;
        if (!located || !(*located)["found"].toBool()) {
            reply(fail("nothing on the page matches “" + req["target"].toString() + "” (take a new snapshot)"));
            return;
        }
        if ((*located)["disabled"].toBool()) {
            reply(fail("“" + (*located)["text"].toString() + "” is disabled"));
            return;
        }
        afterReview(req, web, space, *located, {}, reply);
    });
}

void AgentServer::afterReview(const Value& req, WebArea* web, const std::string& space, const Value& located,
                              const std::map<std::string, std::string>&, Reply reply)
{
    App& app = App::get();
    const std::string cmd = req["cmd"].toString();
    Settings& st = Settings::shared();
    SafeguardSwitches on;
    on.payments = st.flag("safeguard_payments");
    on.deletions = st.flag("safeguard_deletions");
    on.messages = st.flag("safeguard_messages");
    on.submit = st.flag("safeguard_submit");
    on.unclear = st.flag("safeguard_unclear");
    const Review review = reviewStep(cmd, located, on);

    // The step itself, once allowed (with the user's changed values put back into the page).
    auto perform = [web, cmd, located, reply, space](const Review& rv, const std::map<std::string, std::string>& values) {
        std::string prelude;
        for (const ReviewValue& v : rv.values) {
            if (!v.editable || v.ref.empty())
                continue;
            auto it = values.find(v.label);
            if (it != values.end() && it->second != v.value)
                prelude += fillScript(v.ref, it->second) + ";";
        }
        std::vector<std::string> keep;
        if (auto it = values.find("keep"); it != values.end()) {
            std::string k = it->second;
            size_t i = 0;
            while (i < k.size()) {
                const size_t j = k.find('\n', i);
                const std::string item = k.substr(i, j == std::string::npos ? std::string::npos : j - i);
                if (!item.empty())
                    keep.push_back(item);
                if (j == std::string::npos)
                    break;
                i = j + 1;
            }
        }
        // Important items not kept by the user are set aside: unticked before deleting.
        std::vector<std::string> setAside;
        for (const std::string& imp : rv.important)
            if (std::find(keep.begin(), keep.end(), imp) == keep.end())
                setAside.push_back(imp);
        if (!setAside.empty())
            prelude += untickScript(setAside) + ";";
        const auto doIt = [web, cmd, located, reply, rv, setAside, space]() {
            // Deletions go in the undo bin (what, where, when).
            if (rv.kind == "deletion") {
                BinEntry e;
                e.time = App::get().now();
                e.space = space;
                e.url = located["url"].toString();
                e.title = located["title"].toString();
                for (const Value& c : located["checked"].toArray())
                    if (std::find(setAside.begin(), setAside.end(), c.toString()) == setAside.end())
                        e.items.push_back(c.toString());
                e.count = rv.count > 0 ? rv.count - int(setAside.size()) : int(e.items.size());
                App::get().undoBin.add(e);
            }
            if (cmd == "press") {
                web->setFocus();
                web->pressKey(0xff0d, 0);
            } else {
                web->clickAt(located["x"].toDouble(), located["y"].toDouble());
            }
            Value v = Value::object();
            v.insert("did", cmd == "press" ? std::string("pressed Enter") : "clicked “" + located["text"].toString() + "”");
            if (!rv.kind.empty())
                v.insert("approved", rv.kind);
            if (!setAside.empty())
                v.insert("setAside", int(setAside.size()));
            reply(ok(v).serialize(true));
        };
        if (prelude.empty())
            doIt();
        else
            web->evaluate("(()=>{" + prelude + "return true})()", [doIt](bool, std::string) {
                // Clicking again needs the element where it now is: a short pause for the page.
                base::EventLoop::current()->startTimer(std::chrono::milliseconds(150), false, doIt);
            });
    };

    if (!review.needsAnswer()) {
        perform(review, {});
        return;
    }
    // Ask the user: a card in the window, and the notch.
    PendingReview r;
    r.space = space;
    r.cmd = cmd;
    r.review = review;
    r.located = located;
    if (review.markTarget)
        r.picture = picturePath(space, web, &located);
    else if (review.kind == "deletion" || review.kind == "payment" || review.kind == "message")
        r.picture = picturePath(space, web, nullptr);
    r.answer = [perform, review, reply, space](bool allow, const std::map<std::string, std::string>& values) {
        auto it = App::get().agents.find(space);
        if (it != App::get().agents.end() && it->second.state == "user") {
            reply(fail("user has control"));
            return;
        }
        if (!allow) {
            reply(fail("the user said no"));
            return;
        }
        perform(review, values);
    };
    app.addReview(std::move(r));
}

void AgentServer::waitFor(const Value& req, WebArea* web, const std::string& space, Reply reply)
{
    const std::string what = req["for"].toString();
    const std::string value = req["value"].toString();
    double seconds = std::atof(req["timeout"].toString("30").c_str());
    if (req["timeout"].isNumber())
        seconds = req["timeout"].toDouble();
    if (seconds <= 0)
        seconds = 30;
    seconds = std::min(seconds, what == "handback" ? 3600.0 : 600.0);
    base::EventLoop* loop = base::EventLoop::current();
    if (what == "ms") {
        const int ms = std::clamp(std::atoi(value.c_str()), 0, 600000);
        loop->startTimer(std::chrono::milliseconds(ms), false, [reply] { reply(ok().serialize(true)); });
        return;
    }
    if (what == "handback") {
        auto it = App::get().agents.find(space);
        if (it == App::get().agents.end() || it->second.state != "user") {
            reply(ok().serialize(true));
            return;
        }
        auto done = std::make_shared<bool>(false);
        m_handbackWaits[space].push_back([reply, done] {
            if (!*done) {
                *done = true;
                reply(ok().serialize(true));
            }
        });
        loop->startTimer(std::chrono::milliseconds(int(seconds * 1000)), false, [reply, done] {
            if (!*done) {
                *done = true;
                reply(fail("still not handed back"));
            }
        });
        return;
    }
    struct Poll
    {
        int timer = -1;
        int64_t deadline = 0;
        bool busy = false;
        bool done = false;
    };
    auto p = std::make_shared<Poll>();
    p->deadline = App::get().now() + int64_t(seconds * 1000);
    p->timer = loop->startTimer(std::chrono::milliseconds(250), true, [p, web, what, value, reply, loop] {
        if (p->done || p->busy)
            return;
        const auto finish = [p, loop, reply](const std::string& json) {
            if (p->done)
                return;
            p->done = true;
            loop->stopTimer(p->timer);
            reply(json);
        };
        if (App::get().now() > p->deadline) {
            finish(fail("timed out waiting for " + what));
            return;
        }
        // The page may have gone (the space closed).
        if (std::find(WebArea::all().begin(), WebArea::all().end(), web) == WebArea::all().end()) {
            finish(fail("the page went away"));
            return;
        }
        if (what == "load") {
            if (web->isAwake() && web->progress() >= 1.0) {
                Value v = Value::object();
                v.insert("url", web->url());
                v.insert("title", web->title());
                finish(ok(v).serialize(true));
            }
            return;
        }
        if (what == "text") {
            p->busy = true;
            web->pageText([p, value, finish](std::string text) {
                p->busy = false;
                if (text.find(value) != std::string::npos)
                    finish(ok().serialize(true));
            });
            return;
        }
        if (what == "ref") {
            p->busy = true;
            const std::string js = "!!document.querySelector('[data-hifi-ref=\"'+CSS.escape(" + Value(value).serialize(true) + ")+'\"]')";
            web->evaluate(js, [p, finish](bool good, std::string json) {
                p->busy = false;
                if (good && json == "true")
                    finish(ok().serialize(true));
            });
            return;
        }
        finish(fail("wait needs load, handback, text, ref or ms"));
    });
}

} // namespace hifi
