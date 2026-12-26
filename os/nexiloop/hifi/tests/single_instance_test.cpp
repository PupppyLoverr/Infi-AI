// nexiloop Ask: the handoff between instances.

#include "single_instance.h"

#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <string>

static int failures = 0;
#define EXPECT(c)                                                                                  \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            std::fprintf(stderr, "%s:%d: EXPECT(%s) failed\n", __FILE__, __LINE__, #c);            \
            ++failures;                                                                            \
        }                                                                                          \
    } while (0)

int main()
{
    hifi::Handoff h;
    h.token = "tok\t1";
    h.addresses = {"https://example.com/a b", "line\nbreak"};
    h.question = "what is\\this?";
    const hifi::Handoff back = hifi::decodeHandoff(hifi::encodeHandoff(h));
    EXPECT(back.token == h.token);
    EXPECT(back.addresses == h.addresses);
    EXPECT(back.question == h.question);
    EXPECT(!back.newWindowOnly);
    EXPECT(hifi::decodeHandoff("garbage\nopen\tx\n").addresses.empty());

    // A real socket: nobody listening, then a listener in a child process.
    char dir[] = "/tmp/ask-si-XXXXXX";
    EXPECT(mkdtemp(dir));
    const std::string path = std::string(dir) + "/s.sock";
    EXPECT(!hifi::sendToRunning(h, path));
    const int listener = hifi::listenForHandoffs(path);
    EXPECT(listener >= 0);
    const pid_t child = fork();
    if (child == 0) {
        hifi::Handoff got;
        for (int i = 0; i < 300 && !hifi::acceptHandoff(listener, &got); ++i)
            usleep(10000);
        _exit(got.addresses == h.addresses && got.question == h.question ? 0 : 1);
    }
    EXPECT(hifi::sendToRunning(h, path));
    int status = 0;
    waitpid(child, &status, 0);
    EXPECT(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    close(listener);
    // The listener is gone: the stale socket answers no one.
    EXPECT(!hifi::sendToRunning(h, path));
    unlink(path.c_str());
    rmdir(dir);
    if (failures == 0)
        std::printf("single_instance_test: all passed\n");
    return failures ? 1 : 0;
}
