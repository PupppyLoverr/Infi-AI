#include "ask_query.h"
#include <cstdio>
#include <string>

static int failures = 0;
static void expect(const std::string& got, const std::string& want)
{
    if (got != want) {
        std::fprintf(stderr, "FAIL: got %s want %s\n", got.c_str(), want.c_str());
        ++failures;
    }
}

int main()
{
    expect(ask::urlForInput("example.com"), "https://example.com");
    expect(ask::urlForInput("  http://10.0.2.2:8765/x "), "http://10.0.2.2:8765/x");
    expect(ask::urlForInput("localhost:8080"), "https://localhost:8080");
    expect(ask::urlForInput("what is nexiloop?"), "https://duckduckgo.com/html/?q=what+is+nexiloop%3F");
    expect(ask::urlForInput("e.g."), "https://duckduckgo.com/html/?q=e.g.");
    expect(ask::urlForInput(""), "about:blank");
    expect(ask::urlForInput("wpe webkit", "https://www.bing.com/search?q=%s"), "https://www.bing.com/search?q=wpe+webkit");
    std::printf("%s\n", failures ? "FAILED" : "ask_query_test: 7 passed");
    return failures ? 1 : 0;
}
