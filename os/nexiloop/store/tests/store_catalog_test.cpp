#include "store.h"

#include "base/event_loop.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

int main()
{
    char dir[] = "/tmp/nexiloop-store-test-XXXXXX";
    if (!mkdtemp(dir))
        return 1;
    const auto dep11 = std::filesystem::path(dir) / "catalog.yml";
    std::ofstream(dep11) << R"(---
Origin: debian
---
Type: desktop-application
ID: org.example.Editor
Package: example-editor
Name:
  C: Example Editor
)";
    setenv("XDG_CACHE_HOME", dir, 1);
    setenv("NEXILOOP_STORE_DEP11", dep11.c_str(), 1);
    setenv("NEXILOOP_STORE_FLATHUB_XML", "", 1);

    cutefish::base::EventLoop loop;
    store::Store model(nullptr);
    auto subscription = model.catalogChanged.connect([&] {
        const auto catalog = model.catalog();
        loop.quit(catalog && catalog->size() == 1 && catalog->apps().front().name == "Example Editor" ? 0 : 1);
    });
    loop.startTimer(std::chrono::seconds(10), false, [&] { loop.quit(1); });
    model.start();
    const int status = loop.run();
    std::filesystem::remove_all(dir);
    return status;
}
