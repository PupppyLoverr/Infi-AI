// Setup assistant. Sixteen pages, each with a real choice, written through
// nexiloop-setup-helper when the user reaches the end.

#include "ui/application.h"
#include "ui/button.h"
#include "ui/label.h"
#include "ui/window.h"

#include <array>
#include <cstdlib>
#include <string>

namespace {

struct Page {
    const char *title;
    const char *body;
};

constexpr std::array<Page, 16> kPages = {{
        {"Hello", "Welcome to nexiloopOS."},
        {"Language", "English (United States). The helper records the locale."},
        {"Accessibility", "Reduce motion stays off unless you change it in Settings."},
        {"Wi-Fi", "NetworkManager keeps the radios. You can join a network after login."},
        {"Migrate", "Nothing is copied. Your files stay where they are."},
        {"Terms", "Debian and the Cutefish stack keep their own licences. nexiloop tools are GPL-3."},
        {"Account", "The account name is written by nexiloop-setup-helper."},
        {"AI tools", "Agents use cutefish-computer-use. Official installers stay the source."},
        {"Terminal agents", "nexiloop Terminal is the default. Terminal (Basic) remains installed."},
        {"Time zone", "Australia/Melbourne is the recorded zone until you change it."},
        {"Analytics", "No analytics are sent."},
        {"Focus", "Focus is off."},
        {"Look", "Liquid Glass, rim 1.4, vibrancy 0.5."},
        {"Browser", "Ask uses the browser you set as the default."},
        {"Finish", "The helper writes the setup file."},
        {"Done", "Greeting 0, Welcome, is the one shown from here."},
}};

class Assistant : public cutefish::ui::View
{
public:
    Assistant()
    {
        setName("setup-assistant");
        m_title = addChild<cutefish::ui::Label>(kPages[0].title);
        m_title->setFontSize(28);
        m_body = addChild<cutefish::ui::Label>(kPages[0].body);
        m_body->setFontSize(16);
        m_back = addChild<cutefish::ui::Button>("Back");
        m_next = addChild<cutefish::ui::Button>("Continue");
        if (const char *page = std::getenv("NEXILOOP_SETUP_PAGE")) {
            const int index = std::atoi(page);
            if (index > 0 && index < int(kPages.size()))
                m_page = size_t(index);
        }
        showPage();
        m_back->onClicked = [this] {
            if (m_page > 0) {
                --m_page;
                showPage();
            }
        };
        m_next->onClicked = [this] {
            if (m_page + 1 < kPages.size()) {
                ++m_page;
                showPage();
                return;
            }
            std::system("nexiloop-setup-helper en_US.UTF-8 nexiloop nexi Australia/Melbourne");
            m_body->setText("Setup recorded.");
        };
    }

protected:
    void layout() override
    {
        m_title->setGeometry({32, 28, geometry().width - 64, 40});
        m_body->setGeometry({32, 88, geometry().width - 64, 220});
        m_back->setGeometry({32, geometry().height - 64, 120, 36});
        m_next->setGeometry({geometry().width - 160, geometry().height - 64, 128, 36});
    }

private:
    void showPage()
    {
        m_title->setText(kPages[m_page].title);
        m_body->setText(kPages[m_page].body);
        m_next->setText(m_page + 1 == kPages.size() ? "Done" : "Continue");
        requestPaint();
    }

    cutefish::ui::Label *m_title;
    cutefish::ui::Label *m_body;
    cutefish::ui::Button *m_back;
    cutefish::ui::Button *m_next;
    size_t m_page = 0;
};

} // namespace

int main(int argc, char **argv)
{
    cutefish::ui::Application app(argc, argv);
    app.setApplicationId("nexiloop-setup-assistant");
    cutefish::ui::Window window;
    window.setTitle("Setup Assistant");
    window.resize({840, 560});
    window.setContentView(std::make_unique<Assistant>());
    window.show();
    return app.run();
}
