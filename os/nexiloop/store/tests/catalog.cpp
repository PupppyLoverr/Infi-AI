#include "apt.h"
#include "catalog.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdlib>

int main()
{
    char dir[] = "/tmp/store-test-XXXXXX";
    if (!mkdtemp(dir))
        return 1;
    const std::string path(dir);
    store::SourceFiles sources;
    sources.flathub.push_back({path + "/apps.xml", ""});
    std::ofstream(sources.flathub.front().xml) << R"(<components>
        <component type="desktop-application">
          <id>org.example.Notes</id><name>Notebook</name><summary>Text editor</summary>
          <bundle type="flatpak">app/org.example.Notes/x86_64/stable</bundle>
          <project_license>MIT</project_license>
        </component></components>)";
    sources.debian.push_back({path + "/apps.yml", ""});
    std::ofstream(sources.debian.front().yaml)
        << "---\nFile: DEP-11\nOrigin: Debian\n---\nType: desktop-application\nID: org.example.Calc\n"
           "Package: calculator\nName:\n  C: Calculator\n";
    const bool built = store::Catalog::build(sources, path);
    auto cache = store::Catalog::load(path);
    const auto* app = cache ? cache->find(store::Source::Flathub, "org.example.Notes") : nullptr;
    std::string status;
    const bool ok = built && app && cache->size() == 2 && cache->find(store::Source::Debian, "calculator")
        && cache->search("TEXT editor") == std::vector<const store::App*>{app}
        && cache->details(*app).value_or(store::Details{}).license == "MIT"
        && store::apt::progressOf("pmstatus:calculator:50:Unpacking", &status) == 70 && status == "Unpacking"
        && store::apt::parseSimulation("Inst calculator [1] (2 Debian)\n").size() == 1;
    if (!ok)
        std::cerr << "Catalog or progress mismatch: " << (cache ? cache->size() : 0) << " apps, " << status << "\n";
    std::filesystem::remove_all(path);
    return !ok;
}
