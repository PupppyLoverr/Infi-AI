// nexiloop Ask: the browser on WPE WebKit (cutefish-webkit). One field at the top takes an
// address or a question; questions go to the Ask search. The agent side panel is not here yet.

#include <WebKit/WKMainRunLoop.h>
#include <WebKit/WKRunLoop.h>

#include <sys/epoll.h>
#include <unistd.h>

#include <cstdlib>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "ask_query.h"
#include "base/event_loop.h"
#include "base/i18n.h"
#include "ui/application.h"
#include "ui/text_field.h"
#include "ui/view.h"
#include "ui/window.h"
#include "ui/window_header.h"
#include "web_area.h"

using namespace cutefish;

namespace {
constexpr double kHeader = 44;

class Root : public ui::View
{
public:
    Root()
        : header(addChild<ui::WindowHeader>(kHeader))
        , web(addChild<WebArea>())
    {
        field = header->setContent<ui::TextField>();
        field->setPlaceholder("Search, ask, or enter an address");
        field->onAccepted = [this] {
            web->load(ask::urlForInput(field->text(), ask::configuredSearch()));
            web->setFocus();
        };
    }

    void layout() override
    {
        const ui::RectF r = localRect();
        header->setGeometry({0, 0, r.width, kHeader});
        web->setGeometry({0, kHeader, r.width, std::max(0.0, r.height - kHeader)});
    }

    ui::WindowHeader* header;
    WebArea* web;
    ui::TextField* field = nullptr;
};

// WebKit's main run loop, driven from the toolkit's: its descriptor wakes us, and each
// iteration says when it next wants to run.
void driveWebKit(base::EventLoop& loop)
{
    static int timer = -1;
    static std::function<void()> iterate;
    iterate = [&loop] {
        const double next = WKMainRunLoopIterate();
        if (timer >= 0)
            loop.stopTimer(timer);
        timer = -1;
        if (next >= 0 && std::isfinite(next))
            timer = loop.startTimer(std::chrono::nanoseconds(int64_t(std::max(next, 0.001) * 1e9)), false,
                                    [] { iterate(); });
    };
    loop.watch(WKMainRunLoopGetDescriptor(), EPOLLIN, [](uint32_t) { iterate(); });
    loop.post([] { iterate(); });
}
} // namespace

// WebKit allocates its page buffers with GBM; virtual and display-only DRM drivers cannot,
// so there the web process draws into shared memory instead.
static void chooseRenderer()
{
    if (getenv("WEBKIT_WEB_RENDER_DEVICE_FILE"))
        return;
    char target[256] = {};
    const ssize_t n = readlink("/sys/class/drm/renderD128/device/driver", target, sizeof target - 1);
    const std::string driver = n > 0 ? std::string(target, size_t(n)) : std::string();
    const std::string name = driver.substr(driver.find_last_of('/') + 1);
    if (n <= 0 || name == "virtio_gpu" || name == "virtio-pci" || name == "bochs-drm" || name == "cirrus" ||
        name == "simpledrm" || name == "vkms" || name == "qxl") {
        setenv("WEBKIT_WEB_RENDER_DEVICE_FILE", "/dev/null", 1);
        setenv("ASK_SOFTWARE", "1", 0);
    }
}

int main(int argc, char** argv)
{
    chooseRenderer();
    std::string start = argc > 1 ? argv[1] : "about:blank";
    ui::Application app(argc, argv);
    app.setApplicationId("nexiloop-ask");
    WKRunLoopInitializeMain();
    driveWebKit(*base::EventLoop::current());

    ui::Window window;
    window.setTitle("Ask");
    window.resize({1100, 720});
    window.setMinimumSize({480, 320});
    auto root = std::make_unique<Root>();
    Root* view = root.get();
    window.setContentView(std::move(root));
    view->web->onFrame = [view, &window] {
        static std::string last;
        const std::string title = view->web->title();
        if (title != last) {
            last = title;
            window.setTitle(title.empty() ? "Ask" : title + " — Ask");
            const std::string url = view->web->url();
            if (!view->field->hasFocus() && !url.empty() && url != "about:blank")
                view->field->setText(url);
        }
    };
    window.show();
    if (start != "about:blank") {
        view->field->setText(start);
        view->web->load(ask::urlForInput(start, ask::configuredSearch()));
    } else {
        view->field->setFocus();
    }
    return app.run();
}
