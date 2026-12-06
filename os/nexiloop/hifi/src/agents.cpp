#include "agents.h"

#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "paths.h"

namespace hifi {

using cutefish::base::json::Value;

std::string agentsFilePath() { return runtimeFile("agents.json"); }

std::string agentsJson(const std::vector<AgentSpace>& spaces)
{
    Value list = Value(Value::Array {});
    for (const AgentSpace& s : spaces) {
        if (s.locked)
            continue;  // private spaces are nobody's business
        Value v = Value::object();
        v.insert("id", s.id);
        v.insert("name", s.name);
        v.insert("owner", s.owner);
        v.insert("state", s.state);
        v.insert("task", s.task);
        v.insert("url", s.url);
        v.insert("title", s.title);
        v.insert("lastAction", s.lastAction);
        v.insert("step", s.step);
        v.insert("steps", s.steps);
        v.insert("needsYou", s.needsYou);
        list.append(v);
    }
    Value root = Value::object();
    root.insert("spaces", list);
    return root.serialize(false);
}

std::vector<AgentSpace> parseAgentsJson(const std::string& text)
{
    std::vector<AgentSpace> out;
    const std::optional<Value> v = Value::parse(text);
    if (!v)
        return out;
    for (const Value& s : (*v)["spaces"].toArray()) {
        AgentSpace a;
        a.id = s["id"].toString();
        if (a.id.empty())
            continue;
        a.name = s["name"].toString();
        a.owner = s["owner"].toString("agent");
        a.state = s["state"].toString("idle");
        a.task = s["task"].toString();
        a.url = s["url"].toString();
        a.title = s["title"].toString();
        a.lastAction = s["lastAction"].toString();
        a.step = int(s["step"].toInt());
        a.steps = int(s["steps"].toInt());
        a.needsYou = s["needsYou"].toBool();
        out.push_back(a);
    }
    return out;
}

bool writeAgentsFile(const std::vector<AgentSpace>& spaces, const std::string& path)
{
    const std::string p = path.empty() ? agentsFilePath() : path;
    const std::string tmp = p + ".new";
    {
        std::ofstream out(tmp);
        if (!out)
            return false;
        out << agentsJson(spaces) << '\n';
    }
    std::error_code ec;
    std::filesystem::rename(tmp, p, ec);
    return !ec;
}

const std::vector<CommandInfo>& commands()
{
    static const std::vector<CommandInfo> list = {
        {"spaces", false, false, "spaces                       the spaces an agent may use"},
        {"new", false, false, "new [--name N] [--profile isolated|shared] [URL]"},
        {"open", true, true, "open SPACE URL"},
        {"snapshot", false, true, "snapshot SPACE               numbered elements of the page"},
        {"read", false, true, "read SPACE                   the page's text"},
        {"click", true, true, "click SPACE REF|TEXT"},
        {"fill", true, true, "fill SPACE REF TEXT"},
        {"select", true, true, "select SPACE REF VALUE"},
        {"type", true, true, "type SPACE TEXT                into what has focus"},
        {"press", true, true, "press SPACE KEY               Enter, Tab, Escape, Backspace, arrows"},
        {"scroll", true, true, "scroll SPACE up|down|top|bottom"},
        {"wait", false, true, "wait SPACE load|handback|text T|ref R|ms N [--timeout S]"},
        {"capture", false, true, "capture SPACE [--out FILE.png]"},
        {"back", true, true, "back SPACE"},
        {"forward", true, true, "forward SPACE"},
        {"reload", true, true, "reload SPACE"},
        {"task", false, true, "task SPACE TEXT [--steps N]    what the agent is doing, for the user"},
        {"step", false, true, "step SPACE N [TEXT]"},
        {"done", false, true, "done SPACE [TEXT]"},
        {"failed", false, true, "failed SPACE [TEXT]"},
        {"login", false, true, "login SPACE SITE              use the user's login for one site (asks)"},
        {"takeover", false, true, "takeover SPACE               the user takes control"},
        {"handback", false, true, "handback SPACE               the user gives control back"},
        {"stop", false, true, "stop SPACE                   stop the agent"},
        {"show", false, true, "show SPACE                   bring the space up in Hi-Fi"},
        {"log", false, true, "log SPACE                    the audit log"},
        {"close", false, true, "close SPACE"},
    };
    return list;
}

const CommandInfo* command(const std::string& name)
{
    for (const CommandInfo& c : commands())
        if (name == c.name)
            return &c;
    return nullptr;
}

std::string agentUsage()
{
    std::string out = "usage: hi-fi agent COMMAND …  (answers are JSON)\n";
    for (const CommandInfo& c : commands())
        out += "  " + std::string(c.usage) + "\n";
    return out;
}

std::optional<Value> parseAgentArgs(const std::vector<std::string>& args, std::string* error)
{
    const auto fail = [&](const std::string& e) -> std::optional<Value> {
        if (error)
            *error = e;
        return std::nullopt;
    };
    if (args.empty())
        return fail("no command");
    const CommandInfo* c = command(args[0]);
    if (!c)
        return fail("unknown command: " + args[0]);
    Value req = Value::object();
    req.insert("cmd", args[0]);
    std::vector<std::string> rest;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        const auto value = [&](const char* key) -> bool {
            if (i + 1 >= args.size())
                return false;
            req.insert(key, args[++i]);
            return true;
        };
        if (a == "--name") {
            if (!value("name"))
                return fail("--name needs a value");
        } else if (a == "--profile") {
            if (!value("profile"))
                return fail("--profile needs a value");
            if (req["profile"].toString() != "isolated" && req["profile"].toString() != "shared")
                return fail("--profile is isolated or shared");
        } else if (a == "--out") {
            if (!value("out"))
                return fail("--out needs a file");
        } else if (a == "--timeout") {
            if (!value("timeout"))
                return fail("--timeout needs seconds");
        } else if (a == "--steps") {
            if (!value("steps"))
                return fail("--steps needs a number");
        } else {
            rest.push_back(a);
        }
    }
    size_t at = 0;
    if (c->needsSpace) {
        if (rest.empty())
            return fail(args[0] + " needs a space");
        req.insert("space", rest[at++]);
    }
    const std::string cmd = args[0];
    const auto need = [&](size_t n) { return rest.size() >= at + n; };
    if (cmd == "new") {
        if (need(1))
            req.insert("url", rest[at]);
    } else if (cmd == "open") {
        if (!need(1))
            return fail("open needs an address");
        req.insert("url", rest[at]);
    } else if (cmd == "click") {
        if (!need(1))
            return fail("click needs a ref or text");
        req.insert("target", rest[at]);
    } else if (cmd == "fill" || cmd == "select") {
        if (!need(2))
            return fail(cmd + " needs a ref and a value");
        req.insert("target", rest[at]);
        req.insert("value", rest[at + 1]);
    } else if (cmd == "type") {
        if (!need(1))
            return fail("type needs text");
        req.insert("value", rest[at]);
    } else if (cmd == "press") {
        if (!need(1))
            return fail("press needs a key");
        req.insert("key", rest[at]);
    } else if (cmd == "scroll") {
        const std::string d = need(1) ? rest[at] : "down";
        if (d != "up" && d != "down" && d != "top" && d != "bottom")
            return fail("scroll is up, down, top or bottom");
        req.insert("direction", d);
    } else if (cmd == "wait") {
        if (!need(1))
            return fail("wait needs load, handback, text, ref or ms");
        const std::string what = rest[at];
        req.insert("for", what);
        if (what == "text" || what == "ref" || what == "ms") {
            if (!need(2))
                return fail("wait " + what + " needs a value");
            req.insert("value", rest[at + 1]);
        } else if (what != "load" && what != "handback") {
            return fail("wait needs load, handback, text, ref or ms");
        }
    } else if (cmd == "task" || cmd == "done" || cmd == "failed") {
        if (cmd == "task" && !need(1))
            return fail("task needs a description");
        if (need(1))
            req.insert("text", rest[at]);
    } else if (cmd == "step") {
        if (!need(1))
            return fail("step needs a number");
        req.insert("step", rest[at]);
        if (need(2))
            req.insert("text", rest[at + 1]);
    } else if (cmd == "login") {
        if (!need(1))
            return fail("login needs a site");
        req.insert("site", rest[at]);
    }
    return req;
}

std::string agentGate(const AgentSpace* space, const std::string& cmd)
{
    const CommandInfo* c = command(cmd);
    if (!c)
        return "unknown command";
    if (!c->needsSpace)
        return {};
    if (!space)
        return "no such space";
    if (space->locked)
        return "this is a private space";
    // The user's own spaces: an agent may only list them.
    if (space->owner != "agent")
        return "this space belongs to the user";
    // Commands the user's controls send are always allowed.
    if (cmd == "takeover" || cmd == "handback" || cmd == "stop" || cmd == "show" || cmd == "log" || cmd == "close")
        return {};
    if (space->state == "user" && c->acts)
        return "user has control";
    if (space->state == "paused" && c->acts)
        return "stopped by the user";
    return {};
}

static std::string auditDir(const std::string& dir) { return dir.empty() ? dataDir() + "/agents" : dir; }

void appendAudit(const AuditEntry& e, const std::string& dir)
{
    const std::string d = auditDir(dir) + "/" + e.space;
    std::error_code ec;
    std::filesystem::create_directories(d, ec);
    Value v = Value::object();
    v.insert("time", e.time);
    v.insert("cmd", e.cmd);
    v.insert("detail", e.detail);
    v.insert("outcome", e.outcome);
    std::ofstream(d + "/audit.jsonl", std::ios::app) << v.serialize(true) << '\n';
}

std::vector<AuditEntry> readAudit(const std::string& space, size_t limit, const std::string& dir)
{
    std::vector<AuditEntry> out;
    if (space.find('/') != std::string::npos || space.find("..") != std::string::npos)
        return out;
    std::ifstream in(auditDir(dir) + "/" + space + "/audit.jsonl");
    std::string line;
    while (std::getline(in, line)) {
        const std::optional<Value> v = Value::parse(line);
        if (!v)
            continue;
        out.push_back({(*v)["time"].toInt(), space, (*v)["cmd"].toString(), (*v)["detail"].toString(),
                       (*v)["outcome"].toString()});
    }
    if (out.size() > limit)
        out.erase(out.begin(), out.end() - long(limit));
    return out;
}

std::string agentSocketPath() { return runtimeFile("agent.sock"); }

std::string sendAgentRequest(const std::string& request, int timeoutMs, const std::string& path)
{
    const auto error = [](const std::string& e) {
        Value v = Value::object();
        v.insert("ok", false);
        v.insert("error", e);
        return v.serialize(true);
    };
    const std::string p = path.empty() ? agentSocketPath() : path;
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return error("no socket");
    sockaddr_un addr {};
    addr.sun_family = AF_UNIX;
    if (p.size() >= sizeof addr.sun_path) {
        ::close(fd);
        return error("socket path too long");
    }
    std::memcpy(addr.sun_path, p.c_str(), p.size() + 1);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        ::close(fd);
        return error("Hi-Fi is not running");
    }
    std::string line = request + "\n";
    for (size_t sent = 0; sent < line.size();) {
        const ssize_t n = ::send(fd, line.data() + sent, line.size() - sent, MSG_NOSIGNAL);
        if (n <= 0) {
            ::close(fd);
            return error("could not send the request");
        }
        sent += size_t(n);
    }
    std::string answer;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    char buf[65536];
    for (;;) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0) {
            ::close(fd);
            return error("no answer in time");
        }
        pollfd pf {fd, POLLIN, 0};
        if (::poll(&pf, 1, int(std::min<long long>(left, 1000))) <= 0)
            continue;
        const ssize_t n = ::recv(fd, buf, sizeof buf, 0);
        if (n <= 0)
            break;
        answer.append(buf, size_t(n));
        if (const size_t nl = answer.find('\n'); nl != std::string::npos) {
            answer.resize(nl);
            break;
        }
    }
    ::close(fd);
    return answer.empty() ? error("Hi-Fi closed the connection") : answer;
}

// ---- page scripts ------------------------------------------------------------------------------

const std::string& snapshotScript()
{
    static const std::string s = R"JS((() => {
  const roleOf = (el) => {
    const r = el.getAttribute('role'); if (r) return r;
    const t = el.tagName.toLowerCase();
    if (t === 'a' && el.hasAttribute('href')) return 'link';
    if (t === 'button' || t === 'summary') return 'button';
    if (t === 'select') return 'combobox';
    if (t === 'textarea') return 'textbox';
    if (t === 'img') return 'img';
    if (/^h[1-6]$/.test(t)) return 'heading';
    if (t === 'input') {
      const ty = (el.getAttribute('type') || 'text').toLowerCase();
      return ({checkbox:'checkbox', radio:'radio', submit:'button', button:'button', reset:'button', image:'button',
               range:'slider', search:'searchbox', email:'textbox', tel:'textbox', url:'textbox', number:'spinbutton',
               password:'textbox', text:'textbox', date:'textbox', file:'button'})[ty] || 'textbox';
    }
    if (el.isContentEditable) return 'textbox';
    if (el.onclick || el.getAttribute('onclick') || el.tabIndex >= 0) return 'button';
    return '';
  };
  const nameOf = (el) => {
    const l = el.getAttribute('aria-label'); if (l) return l.trim();
    const by = el.getAttribute('aria-labelledby');
    if (by) { const n = by.split(/\s+/).map(i => document.getElementById(i)).filter(Boolean).map(e => e.innerText).join(' '); if (n.trim()) return n.trim(); }
    if (el.id) { const lab = document.querySelector('label[for="' + CSS.escape(el.id) + '"]'); if (lab && lab.innerText.trim()) return lab.innerText.trim(); }
    const wrap = el.closest('label'); if (wrap && wrap !== el && wrap.innerText.trim()) return wrap.innerText.trim();
    for (const a of ['alt', 'title', 'placeholder', 'name']) { const v = el.getAttribute(a); if (v && v.trim()) return v.trim(); }
    if (el.tagName === 'INPUT' && /^(submit|button|reset)$/i.test(el.type)) return el.value || '';
    return (el.innerText || el.textContent || '').trim().replace(/\s+/g, ' ');
  };
  const visible = (el) => {
    const r = el.getBoundingClientRect();
    if (r.width < 1 || r.height < 1) return false;
    const st = getComputedStyle(el);
    return st.visibility !== 'hidden' && st.display !== 'none' && parseFloat(st.opacity || '1') > 0.05;
  };
  const sel = 'a[href],button,input:not([type=hidden]),select,textarea,summary,[role],[contenteditable=""],[contenteditable=true],[tabindex],[onclick],h1,h2,h3,img[alt]';
  document.querySelectorAll('[data-hifi-ref]').forEach(e => e.removeAttribute('data-hifi-ref'));
  const out = []; let n = 0;
  for (const el of document.querySelectorAll(sel)) {
    if (out.length >= 600) break;
    if (!visible(el)) continue;
    const role = roleOf(el); if (!role || role === 'presentation' || role === 'none') continue;
    const r = el.getBoundingClientRect();
    const ref = 'e' + (++n);
    el.setAttribute('data-hifi-ref', ref);
    const e = {ref, role, name: nameOf(el).slice(0, 160), x: Math.round(r.left), y: Math.round(r.top), w: Math.round(r.width), h: Math.round(r.height)};
    if ('value' in el && el.tagName !== 'BUTTON' && role !== 'button' && role !== 'link') e.value = String(el.type === 'password' ? (el.value ? '••••' : '') : el.value).slice(0, 200);
    if (el.type === 'checkbox' || el.type === 'radio') e.checked = !!el.checked;
    if (el.disabled) e.disabled = true;
    if (r.bottom < 0 || r.top > innerHeight) e.offscreen = true;
    if (el.tagName === 'SELECT') e.options = Array.from(el.options).slice(0, 30).map(o => o.text);
    const ac = el.getAttribute('autocomplete'); if (ac) e.autocomplete = ac;
    if (el.type) e.type = el.type;
    out.push(e);
  }
  return {url: location.href, title: document.title, scroll: Math.round(scrollY), height: document.documentElement.scrollHeight,
          viewport: innerHeight, elements: out, text: (document.body ? document.body.innerText : '').slice(0, 6000)};
})())JS";
    return s;
}

static std::string jsString(const std::string& s) { return Value(s).serialize(true); }

std::string locateScript(const std::string& target)
{
    return R"JS(((target) => {
  let el = document.querySelector('[data-hifi-ref="' + CSS.escape(target) + '"]');
  if (!el && !/^e\d+$/.test(target)) {
    const want = target.trim().toLowerCase();
    const cands = Array.from(document.querySelectorAll('a,button,input[type=submit],input[type=button],[role=button],[role=link],[role=tab],[role=menuitem],summary,label'));
    const score = (e) => { const t = (e.getAttribute('aria-label') || e.innerText || e.value || '').trim().toLowerCase(); return t === want ? 2 : t.includes(want) ? 1 : 0; };
    const ranked = cands.map(e => [score(e), e]).filter(p => p[0] > 0 && p[1].getBoundingClientRect().width > 0).sort((a, b) => b[0] - a[0]);
    if (ranked.length) { el = ranked[0][1]; if (ranked.length > 1 && ranked[0][0] === ranked[1][0]) el.__hifiAmbiguous = ranked.filter(p => p[0] === ranked[0][0]).length; }
  }
  if (!el) return {found: false};
  el.scrollIntoView({block: 'center', inline: 'nearest'});
  const r = el.getBoundingClientRect();
  const form = el.form || el.closest('form');
  const scope = form || el.closest('[role=dialog],section,article,main') || document.body;
  const fields = Array.from(scope.querySelectorAll('input,textarea,select,[contenteditable=true],[contenteditable=""]'))
      .filter(f => f.type !== 'hidden' && f.getBoundingClientRect().width > 0).slice(0, 40).map(f => {
        const editable = f.isContentEditable && !('value' in f);
        if (!f.getAttribute('data-hifi-ref')) f.setAttribute('data-hifi-ref', 'f' + Math.random().toString(36).slice(2, 8));
        return {
          name: (f.getAttribute('aria-label') || (f.labels && f.labels[0] && f.labels[0].innerText) || f.placeholder || f.name || '').trim().slice(0, 80),
          type: editable ? 'contenteditable' : (f.type || f.tagName.toLowerCase()), autocomplete: f.getAttribute('autocomplete') || '',
          value: String(f.type === 'password' ? '' : (editable ? f.innerText : (f.value || ''))).slice(0, 2000), checked: !!f.checked,
          ref: f.getAttribute('data-hifi-ref')};
      });
  const around = (el.closest('form,section,article,main,[role=dialog]') || document.body).innerText.slice(0, 2500);
  const checked = Array.from(document.querySelectorAll('input[type=checkbox]:checked,[aria-selected=true],[aria-checked=true]'))
      .slice(0, 200).map(c => (c.closest('tr,li,[role=row],[role=option],article') || c).innerText.trim().replace(/\s+/g, ' ').slice(0, 140));
  return {found: true, x: r.left + r.width / 2, y: r.top + r.height / 2, box: [r.left, r.top, r.width, r.height],
          tag: el.tagName.toLowerCase(), type: el.type || '', role: el.getAttribute('role') || '',
          text: (el.getAttribute('aria-label') || el.innerText || el.value || el.title || '').trim().replace(/\s+/g, ' ').slice(0, 200),
          href: el.href || '', ambiguous: el.__hifiAmbiguous || 0, disabled: !!el.disabled,
          formAction: form ? (form.getAttribute('action') || '') : '', fields, around, checked,
          url: location.href, title: document.title};
})()JS" + std::string("(") + jsString(target) + "))";
}

std::string fillScript(const std::string& ref, const std::string& value)
{
    return R"JS(((ref, value) => {
  const el = document.querySelector('[data-hifi-ref="' + CSS.escape(ref) + '"]');
  if (!el) return {ok: false, error: 'no element ' + ref + ' (take a new snapshot)'};
  el.scrollIntoView({block: 'center'});
  el.focus();
  if (el.isContentEditable) {
    el.textContent = value;
  } else {
    const proto = el.tagName === 'TEXTAREA' ? HTMLTextAreaElement.prototype : HTMLInputElement.prototype;
    const setter = Object.getOwnPropertyDescriptor(proto, 'value');
    if (setter && setter.set) setter.set.call(el, value); else el.value = value;
  }
  el.dispatchEvent(new InputEvent('input', {bubbles: true, data: value, inputType: 'insertText'}));
  el.dispatchEvent(new Event('change', {bubbles: true}));
  return {ok: true};
})JS" + std::string("(") + jsString(ref) + "," + jsString(value) + ")";
}

std::string selectScript(const std::string& ref, const std::string& value)
{
    return R"JS(((ref, value) => {
  const el = document.querySelector('[data-hifi-ref="' + CSS.escape(ref) + '"]');
  if (!el) return {ok: false, error: 'no element ' + ref + ' (take a new snapshot)'};
  if (el.tagName !== 'SELECT') return {ok: false, error: ref + ' is not a list'};
  const want = value.trim().toLowerCase();
  const opt = Array.from(el.options).find(o => o.value.toLowerCase() === want || o.text.trim().toLowerCase() === want)
           || Array.from(el.options).find(o => o.text.toLowerCase().includes(want));
  if (!opt) return {ok: false, error: 'no option ' + value};
  el.value = opt.value;
  el.dispatchEvent(new Event('input', {bubbles: true}));
  el.dispatchEvent(new Event('change', {bubbles: true}));
  return {ok: true, selected: opt.text};
})JS" + std::string("(") + jsString(ref) + "," + jsString(value) + ")";
}

std::string scrollScript(const std::string& direction)
{
    if (direction == "top")
        return "(scrollTo(0,0),{ok:true,scroll:scrollY})";
    if (direction == "bottom")
        return "(scrollTo(0,document.documentElement.scrollHeight),{ok:true,scroll:scrollY})";
    return std::string("(scrollBy(0,") + (direction == "up" ? "-" : "") + "Math.round(innerHeight*0.8)),{ok:true,scroll:scrollY})";
}

std::string snapshotText(const Value& snap, size_t maxElements)
{
    std::ostringstream out;
    out << "page: " << snap["title"].toString() << "\n" << snap["url"].toString() << "\n";
    size_t n = 0;
    for (const Value& e : snap["elements"].toArray()) {
        if (n++ >= maxElements) {
            out << "… " << (snap["elements"].size() - maxElements) << " more\n";
            break;
        }
        out << e["ref"].toString() << " " << e["role"].toString();
        const std::string name = e["name"].toString();
        if (!name.empty())
            out << " \"" << name << "\"";
        if (e.contains("value"))
            out << " value=\"" << e["value"].toString() << "\"";
        if (e.contains("checked"))
            out << (e["checked"].toBool() ? " [checked]" : " [unchecked]");
        if (e["disabled"].toBool())
            out << " [disabled]";
        if (e["offscreen"].toBool())
            out << " [scroll to see]";
        out << "\n";
    }
    return out.str();
}

} // namespace hifi
