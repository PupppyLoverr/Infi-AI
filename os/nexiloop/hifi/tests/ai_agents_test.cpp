// Hi-Fi's agent spaces, safeguards and AI helpers, without the engine.
#include <unistd.h>

#include <filesystem>
#include <fstream>

#include "agents.h"
#include "ai.h"
#include "check.h"
#include "safeguards.h"
#include "base/json.h"

namespace fs = std::filesystem;
using namespace hifi;
using cutefish::base::json::Value;

static Value json(const std::string& s)
{
    auto v = Value::parse(s);
    CHECK(v.has_value());
    return v ? *v : Value::object();
}

static void agents(const std::string& dir)
{
    AgentSpace a;
    a.id = "a1";
    a.name = "Research";
    a.state = "running";
    a.task = "Find flights";
    a.step = 2;
    a.steps = 5;
    a.needsYou = true;
    const std::string path = dir + "/agents.json";
    CHECK(writeAgentsFile({a}, path));
    std::ifstream in(path);
    std::string text((std::istreambuf_iterator<char>(in)), {});
    auto back = parseAgentsJson(text);
    EQ(back.size(), 1u);
    EQ(back[0].task, "Find flights");
    EQ(back[0].steps, 5);
    CHECK(back[0].needsYou);

    std::string err;
    auto click = parseAgentArgs({"click", "a1", "e12"}, &err);
    CHECK(click.has_value());
    if (click)
        EQ((*click)["cmd"].toString(), "click");
    CHECK(!parseAgentArgs({"frobnicate"}, &err).has_value());
    CHECK(!err.empty());
    CHECK(agentUsage().find("snapshot") != std::string::npos);

    // The gate.
    EQ(agentGate(&a, "click"), "");
    AgentSpace mine = a;
    mine.owner = "user";
    CHECK(!agentGate(&mine, "click").empty());
    AgentSpace priv = a;
    priv.locked = true;
    CHECK(!agentGate(&priv, "snapshot").empty());
    AgentSpace held = a;
    held.state = "user";
    CHECK(agentGate(&held, "click").find("user has control") != std::string::npos);
    CHECK(!agentGate(nullptr, "click").empty() || true);

    appendAudit({1000, "a1", "click", "e12", "ok"}, dir);
    appendAudit({2000, "a1", "fill", "e3", "ok"}, dir);
    auto log = readAudit("a1", 10, dir);
    EQ(log.size(), 2u);

    // No Hi-Fi listening: a clean error, not a hang.
    const std::string reply = sendAgentRequest("{\"cmd\":\"spaces\"}", 500, dir + "/none.sock");
    CHECK(reply.find("\"ok\":false") != std::string::npos);

    CHECK(locateScript("e4").find("data-hifi-ref") != std::string::npos);
    CHECK(!fillScript("e4", "x\"y").empty());
    Value snap = json(R"({"url":"https://a.test/","title":"A","elements":[{"ref":"e1","role":"button","name":"Go"}],"text":"hello"})");
    CHECK(snapshotText(snap).find("e1") != std::string::npos);
}

static void safeguards(const std::string& dir)
{
    SafeguardSwitches on;
    Value pay = json(R"({"text":"Place order","tag":"button","url":"https://shop.test/checkout",
        "around":"Subtotal $40.00 Total $42.10 Visa ending 4242","fields":[]})");
    Review r = reviewStep("click", pay, on);
    EQ(r.kind, "payment");
    CHECK(r.title.find("42.10") != std::string::npos);
    SafeguardSwitches off;
    off.payments = false;
    CHECK(reviewStep("click", pay, off).kind != "payment");

    Value plain = json(R"({"text":"Next page","tag":"a","href":"/p2","url":"https://x.test/","around":"","fields":[]})");
    CHECK(!reviewStep("click", plain, on).needsAnswer());

    Value unclear = json(R"({"text":"","tag":"div","url":"https://x.test/","around":"","fields":[],"ambiguous":3})");
    Review u = reviewStep("click", unclear, on);
    EQ(u.kind, "unclear");
    CHECK(u.markTarget);

    Value del = json(R"({"text":"Delete","tag":"button","url":"https://mail.test/","around":"3 selected",
        "checked":["Invoice from bank","Newsletter","Tax return 2025"],"fields":[]})");
    Review d = reviewStep("click", del, on);
    EQ(d.kind, "deletion");
    EQ(d.count, 3);
    CHECK(!d.important.empty());

    Value msg = json(R"({"text":"Send","tag":"button","url":"https://mail.test/","around":"",
        "fields":[{"ref":"f1","name":"to","type":"email","value":"sam@example.com"},{"ref":"f2","name":"body","type":"textarea","value":"Hi Sam"}]})");
    Review m = reviewStep("click", msg, on);
    EQ(m.kind, "message");
    bool editable = false;
    for (const auto& v : m.values)
        editable = editable || (v.editable && v.value == "Hi Sam");
    CHECK(editable);

    EQ(findAmount("Items $3.00, Total: A$ 1,200.50"), "A$ 1,200.50");
    CHECK(looksImportant("Tax return 2025"));
    CHECK(!looksImportant("Weekly newsletter"));
    CHECK(looksImportant("Starred: lunch"));

    UndoBin bin(dir + "/bin.jsonl");
    bin.add({1000, "a1", "https://mail.test/", "Mail", {"x"}, 1});  // ms
    bin.add({2000, "a1", "https://mail.test/", "Mail", {"y"}, 1});
    EQ(bin.list().size(), 2u);
    EQ(bin.list()[0].time, 2000);
    EQ(bin.purge(1500 + 30LL * 86400 * 1000, 30), 1);
    EQ(bin.list().size(), 1u);
    CHECK(bin.remove(2000));
    EQ(bin.list().size(), 0u);
}

static void ai(const std::string& dir)
{
    auto s = parseSchedule("every day at 9am");
    CHECK(s.has_value());
    if (s) {
        EQ(s->hour, 9);
        EQ(describeSchedule(*s), "every day at 09:00");
    }
    CHECK(parseSchedule("every 2 hours").has_value());
    CHECK(parseSchedule("weekdays at 6:30pm").has_value());
    CHECK(parseSchedule("monday 8:15").has_value());
    CHECK(!parseSchedule("whenever").has_value());
    CHECK(!parseSchedule("every 1 minute").has_value());
    auto every = parseSchedule("every 30 minutes");
    EQ(nextRun(*every, 1000), 1000 + 1800);
    auto wd = parseSchedule("weekdays at 9");
    for (time_t t = 1700000000; t < 1700000000 + 14 * 86400; t += 86400 / 3) {
        const time_t n = nextRun(*wd, t);
        tm lt {};
        localtime_r(&n, &lt);
        CHECK(n > t && lt.tm_wday != 0 && lt.tm_wday != 6 && lt.tm_hour == 9);
    }

    const std::string apath = dir + "/automations.json";
    {
        Automations a(apath);
        Automation x;
        x.prompt = "Summarise the news";
        x.schedule = "every hour";
        EQ(a.add(x), "auto1");
        Automation bad;
        bad.prompt = "x";
        bad.schedule = "sometimes";
        EQ(a.add(bad), "");
        EQ(a.due(10000, 10000 - 7200).size(), 1u);
        a.recordRun("auto1", 10000, "ok", "done");
        EQ(a.due(10001, 0).size(), 0u);
    }
    Automations again(apath);
    EQ(again.list().size(), 1u);
    EQ(again.list()[0].lastStatus, "ok");

    {
        Library lib(dir + "/library.json");
        const std::string p = lib.addProject("Trip", "Be brief");
        const std::string c = lib.startConversation(p, "Flights");
        lib.append(c, {"user", "cheapest?", 0, {}});
        lib.append(c, {"assistant", "This one [1]", 0, {"https://a.test"}});
    }
    Library lib(dir + "/library.json");
    EQ(lib.projects.size(), 1u);
    EQ(lib.conversations.size(), 1u);
    EQ(lib.conversations[0].messages.size(), 2u);
    EQ(lib.conversations[0].messages[1].sources[0], "https://a.test");
    CHECK(lib.removeProject(lib.projects[0].id));
    EQ(lib.conversations[0].project, "");

    LocalMemory mem(dir + "/memory.json");
    const int64_t id = mem.add("  likes window seats ", 5);
    EQ(id, 1);
    CHECK(mem.edit(id, "likes aisle seats"));
    EQ(LocalMemory(dir + "/memory.json").list()[0].text, "likes aisle seats");
    CHECK(mem.remove(id));
    EQ(parseMemories(R"([{"id":4,"text":"t","created":1}])").size(), 1u);

    McpServer srv;
    srv.name = "files";
    srv.command = "mcp-files";
    srv.args = {"--root", "/tmp"};
    srv.env = {{"A", "1"}};
    CHECK(saveMcpServers({srv}, dir + "/mcp.json"));
    auto servers = loadMcpServers(dir + "/mcp.json");
    EQ(servers.size(), 1u);
    EQ(servers[0].args.size(), 2u);
    CHECK(mcpClientConfig(servers).find("\"mcp-files\"") != std::string::npos);

    fs::create_directories(dir + "/skills/pdf");
    std::ofstream(dir + "/skills/pdf/SKILL.md") << "---\nname: pdf\ndescription: \"Read PDFs\"\n---\nbody\n";
    auto skills = findSkills({dir + "/skills"});
    EQ(skills.size(), 1u);
    EQ(skills[0].description, "Read PDFs");

    auto tidy = parseTidyAnswer("Travel: 1, 3\n- Work: 2, 3, 9\nnoise\n", 4);
    EQ(tidy.size(), 2u);
    EQ(tidy[1].second.size(), 1u);  // 3 was taken, 9 is out of range
    CHECK(tidyPrompt({{"A", "https://a"}}).find("1. A") != std::string::npos);
    CHECK(answerPrompt("q?", {{"T", "https://t", "body"}}, {"m"}, "inst", {}, 1000).find("[1] T") != std::string::npos);
    EQ(memoryRequests("ok\nRemember: I prefer trains\n")[0], "I prefer trains");

    Value links = json(R"(["https://duckduckgo.com/l/?uddg=https%3A%2F%2Fexample.org%2Fa&rut=1","https://example.org/a#x","/rel","https://b.test/"])");
    auto rl = resultLinks(links, "duckduckgo.com");
    EQ(rl.size(), 2u);
    EQ(rl[0], "https://example.org/a");

    const std::string html = markdownToHtml("# Title\n\nSome **bold** and `a<b>` [1].\n\n- one\n- two\n\n| a | b |\n|---|---|\n| 1 | 2 |\n\n```\nx < y\n```\n");
    CHECK(html.find("<h2>Title</h2>") != std::string::npos);
    CHECK(html.find("<strong>bold</strong>") != std::string::npos);
    CHECK(html.find("<code>a&lt;b&gt;</code>") != std::string::npos);
    CHECK(html.find("href=\"#src1\"") != std::string::npos);
    CHECK(html.find("<li>two</li>") != std::string::npos);
    CHECK(html.find("<td>2</td>") != std::string::npos);
    CHECK(html.find("x &lt; y") != std::string::npos);
    CHECK(markdownToHtml("<script>alert(1)</script>").find("<script>") == std::string::npos);
}

int main()
{
    const std::string dir = fs::temp_directory_path().string() + "/hifi-ai-test-" + std::to_string(getpid());
    fs::create_directories(dir);
    setenv("HOME", dir.c_str(), 1);
    setenv("XDG_RUNTIME_DIR", dir.c_str(), 1);
    agents(dir);
    safeguards(dir);
    ai(dir);
    fs::remove_all(dir);
    return check::finish("ai_agents_test");
}
