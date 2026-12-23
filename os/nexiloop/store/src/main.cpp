// nexiloop App Store.
#include "icons.h"
#include "storewindow.h"

#include "base/dbus.h"
#include "ui/application.h"
#include "ui/icon.h"

#include <cstdio>
#include <memory>
#include <string>

using namespace cutefish;

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-v" || a == "--version") {
            std::printf("nexiloop-store 1.0\n");
            return 0;
        }
        if (a == "-h" || a == "--help") {
            std::printf("Usage: %s\nApp Store: Flathub, Debian, Mac and Windows apps.\n", argv[0]);
            return 0;
        }
    }
    ui::Application app(argc, argv);
    app.setApplicationId("nexiloop-store");
    auto* bus = app.sessionBus();
    constexpr auto service = "org.nexiloop.AppStore";
    constexpr auto path = "/org/nexiloop/AppStore";
    StoreWindow* primary = nullptr;
    std::unique_ptr<base::dbus::Object> activation;
    if (bus) {
        activation = std::make_unique<base::dbus::Object>(bus, path, service);
        activation->addMethod("Activate", [&primary](const std::string& token) {
            if (primary) {
                primary->window().show();
                primary->window().activate(token);
            }
        });
        if (!activation->publish())
            return 1;
        if (!bus->requestName(service)) {
            base::dbus::Proxy existing(bus, service, path, service);
            return existing.call("Activate", app.takeActivationToken()) ? 0 : 1;
        }
    }
    for (const auto& [name, svg] : embeddedIcons())
        ui::Icon::registerGlyph(std::string(name), std::string(svg));

    store::Store model(bus);
    StoreWindow window(model);
    primary = &window;
    window.window().show();
    model.start();
    const int status = app.run();
    activation.reset();
    return status;
}
