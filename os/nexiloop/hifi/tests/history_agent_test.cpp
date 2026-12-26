#include "agent.h"
#include "history.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unistd.h>

static int failures = 0, passed = 0;
#define EXPECT(c)                                                                                                     \
    do {                                                                                                               \
        if (c)                                                                                                         \
            ++passed;                                                                                                  \
        else {                                                                                                         \
            ++failures;                                                                                                \
            std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                           \
        }                                                                                                              \
    } while (0)

int main()
{
    const std::string dir = std::filesystem::temp_directory_path() / ("ask-test-" + std::to_string(getpid()));
    {
        hifi::History h(dir + "/history.tsv");
        h.record("https://example.com/", "", 100);
        h.record("https://example.com/", "Example Domain", 101);  // title arrives later: same line
        h.record("about:blank", "", 102);                          // not kept
        h.record("https://www.bing.com/search?q=wpe", "wpe - Search", 103);
        h.record("https://example.com/", "Example Domain", 104);   // visited again
        const auto recent = h.recent();
        EXPECT(recent.size() == 2);
        EXPECT(recent.front().url == "https://example.com/" && recent.front().time == 104);
        EXPECT(recent.back().title == "wpe - Search");
        EXPECT(h.search("SEARCH").size() == 1);
    }
    {
        hifi::History again(dir + "/history.tsv");  // read back from the file
        EXPECT(again.recent().size() == 2);
        again.clear();
        EXPECT(again.recent().empty());
    }
    std::filesystem::remove_all(dir);

    EXPECT((hifi::splitCommand("claude -p") == std::vector<std::string> {"claude", "-p"}));
    EXPECT((hifi::splitCommand("llm -m 'gpt 4o' \"a b\\\"c\"") ==
            std::vector<std::string> {"llm", "-m", "gpt 4o", "a b\"c"}));

    const std::string prompt = hifi::agentPrompt("What is it for?", "Example Domain", "https://example.com/",
                                                std::string(20000, 'x'), 100);
    EXPECT(prompt.find("Question: What is it for?") != std::string::npos);
    EXPECT(prompt.find("Page address: https://example.com/") != std::string::npos);
    EXPECT(prompt.find("[…page text cut…]") != std::string::npos);
    EXPECT(prompt.size() < 1000);

    // ask.conf wins over the PATH search.
    const std::string config = std::filesystem::temp_directory_path() / ("ask-conf-" + std::to_string(getpid()));
    std::filesystem::create_directories(config + "/nexiloop");
    std::ofstream(config + "/nexiloop/ask.conf") << "search = https://www.bing.com/search?q=%s\nagent = my-agent --fast\n";
    setenv("XDG_CONFIG_HOME", config.c_str(), 1);
    const hifi::AgentCommand agent = hifi::configuredAgent();
    EXPECT(agent.program == "my-agent" && agent.arguments.size() == 1 && agent.arguments[0] == "--fast");
    std::filesystem::remove_all(config);

    std::printf("history_agent_test: %d passed, %d failed\n", passed, failures);
    return failures ? 1 : 0;
}
