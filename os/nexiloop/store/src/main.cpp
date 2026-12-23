// nexiloop App Store.
#include "icons.h"
#include "storewindow.h"

#include "ui/application.h"
#include "ui/icon.h"

#include <cstdio>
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
    for (const auto& [name, svg] : embeddedIcons())
        ui::Icon::registerGlyph(std::string(name), std::string(svg));

    store::Store model(app.sessionBus());
    StoreWindow window(model);
    window.window().show();
    model.start();
    return app.run();
}
