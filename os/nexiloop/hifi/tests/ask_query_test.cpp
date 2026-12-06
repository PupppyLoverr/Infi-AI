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
    expect(hifi::urlForInput("example.com"), "https://example.com");
    expect(hifi::urlForInput("  http://10.0.2.2:8765/x "), "http://10.0.2.2:8765/x");
    expect(hifi::urlForInput("localhost:8080"), "https://localhost:8080");
    expect(hifi::urlForInput("what is nexiloop?"), "https://duckduckgo.com/html/?q=what+is+nexiloop%3F");
    expect(hifi::urlForInput("e.g."), "https://duckduckgo.com/html/?q=e.g.");
    expect(hifi::urlForInput(""), "about:blank");
    expect(hifi::urlForInput("wpe webkit", "https://www.bing.com/search?q=%s"), "https://www.bing.com/search?q=wpe+webkit");
    std::printf("%s\n", failures ? "FAILED" : "ask_query_test: 7 passed");
    return failures ? 1 : 0;
}
