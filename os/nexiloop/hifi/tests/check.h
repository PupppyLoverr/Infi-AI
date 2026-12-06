// A tiny checker for Hi-Fi's tests: CHECK(cond) and EQ(got, want) count failures; finish() reports.
#pragma once
#include <cstdio>
#include <sstream>
#include <string>

namespace check {
inline int failures = 0;
inline int passed = 0;
template<typename A, typename B>
void eq(const A& got, const B& want, const char* what, int line)
{
    std::ostringstream g, w;
    g << got;
    w << want;
    if (g.str() != w.str()) {
        std::fprintf(stderr, "FAIL line %d: %s: got [%s] want [%s]\n", line, what, g.str().c_str(), w.str().c_str());
        ++failures;
    } else {
        ++passed;
    }
}
inline void ok(bool c, const char* what, int line)
{
    if (!c) {
        std::fprintf(stderr, "FAIL line %d: %s\n", line, what);
        ++failures;
    } else {
        ++passed;
    }
}
inline int finish(const char* name)
{
    std::printf("%s: %d passed, %d failed\n", name, passed, failures);
    return failures ? 1 : 0;
}
} // namespace check
#define CHECK(c) check::ok((c), #c, __LINE__)
#define EQ(a, b) check::eq((a), (b), #a, __LINE__)
