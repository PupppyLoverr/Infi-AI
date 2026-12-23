#include "foreign_apps.h"

int main()
{
    const char* records = R"([
        {"id":"notes","name":"Notes App","path":"/a.app","outcome":{"outcome":"runs","backend":"reef"}},
        {"id":"other","name":"Other App","outcome":{"outcome":"unsupported","reason":"Unsupported CPU"}},
        {"id":"linux","name":"Linux App","outcome":{"outcome":"linux-build","name":"Linux App"}},
        {"name":"Invalid"}
    ])";
    const auto all = store::foreignApps(records, {});
    const auto notes = store::foreignApps(records, "NOTES");
    return all.size() != 3 || notes.size() != 1 || !notes[0].canOpen
        || notes[0].status != "Ready to open" || notes[0].path != "/a.app"
        || all[1].canOpen || all[1].status.find("Unsupported CPU") == std::string::npos
        || all[2].canOpen || !store::foreignApps("{invalid", {}).empty();
}
