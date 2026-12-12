#include "apt.h"
#include "catalog.h"
#include "worker_command.h"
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
    sources.debian.push_back({path + "/main_dep11_Components-amd64.yml", path + "/icons"});
    std::ofstream(sources.debian.front().yaml)
        << "---\nFile: DEP-11\nOrigin: Debian\n---\nType: desktop-application\nID: org.example.Calc\n"
           "Package: calculator\nName:\n  C: Calculator\n"
           "Icon:\n  cached:\n  - name: calculator.png\n    width: 64\n    height: 64\n";
    const bool built = store::Catalog::build(sources, path);
    auto cache = store::Catalog::load(path);
    std::ofstream(path + "/calculator.png") << "icon fixture";
    const bool archived = store::workerCommand({"/usr/bin/tar", "-czf", path + "/main_dep11_icons-64x64.tar.gz",
                                                "-C", path, "calculator.png"});
    const bool stale = cache && cache->stamp() != sources.stamp();
    const bool refreshed = archived && stale && store::Catalog::build(sources, path);
    cache = store::Catalog::load(path);
    const auto* app = cache ? cache->find(store::Source::Flathub, "org.example.Notes") : nullptr;
    const auto* calc = cache ? cache->find(store::Source::Debian, "calculator") : nullptr;
    std::string status;
    const bool ok = built && refreshed && app && cache->stamp() == sources.stamp()
        && cache->size() == 2 && calc && calc->icon == path + "/icons/64x64/calculator.png"
        && cache->search("TEXT editor") == std::vector<const store::App*>{app}
        && cache->details(*app).value_or(store::Details{}).license == "MIT"
        && store::apt::progressOf("pmstatus:calculator:50:Unpacking", &status) == 70 && status == "Unpacking"
        && store::apt::parseSimulation("Inst calculator [1] (2 Debian)\n").size() == 1;
    if (!ok)
        std::cerr << "Catalog or progress mismatch: " << (cache ? cache->size() : 0) << " apps, " << status << "\n";
    std::filesystem::remove_all(path);
    return !ok;
}
