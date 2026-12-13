#include "store.h"
#include "base/json.h"
#include "base/paths.h"
#include "base/process.h"
#include "ui/application.h"
#include "ui/button.h"
#include "ui/combo_box.h"
#include "ui/file_chooser.h"
#include "ui/icon_image.h"
#include "ui/label.h"
#include "ui/text_field.h"
#include "ui/window.h"
#include "ui/window_header.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <sstream>

using namespace cutefish;

namespace store {
class Browser final : public ui::View
{
    struct Row {
        ui::IconImage* icon;
        ui::Label* name;
        ui::Label* summary;
        ui::Button* open;
        ui::Button* action;
    };
    Store model{base::dbus::Connection::session()};
    ui::WindowHeader* header = addChild<ui::WindowHeader>(44);
    ui::Label* title = addChild<ui::Label>("App Store");
    ui::TextField* query = addChild<ui::TextField>();
    ui::ComboBox* category = addChild<ui::ComboBox>();
    ui::Button* installed = addChild<ui::Button>("Installed");
    ui::Button* updates = addChild<ui::Button>("Check updates");
    ui::Button* back = addChild<ui::Button>("Previous");
    ui::Button* next = addChild<ui::Button>("Next");
    ui::Label* status = addChild<ui::Label>();
    std::array<Row, 7> rows;
    std::vector<base::Subscription> subscriptions;
    std::shared_ptr<const Catalog> catalog;
    std::vector<const App*> results;
    size_t offset = 0;
    bool installedOnly = false;
    uint32_t categoryMask = 0;
    std::string confirm;
    std::string message;

    // Mac and Windows apps: what the two installers have recorded, shown in place of the catalog.
    struct Foreign {
        std::string id;
        std::string name;
        std::string path;
        std::string icon;
        std::string note;
        bool runs = false;
    };
    enum class Layer { None, Mac, Windows };
    Layer layer = Layer::None;
    std::vector<Foreign> foreign;
    ui::Button* add = addChild<ui::Button>("Add…");
    std::unique_ptr<ui::FileChooser> chooser;
    std::unique_ptr<base::Process> installer;

    const char* layerTool() const { return layer == Layer::Mac ? "nexiloop-macapps" : "nexiloop-winapps"; }

    void loadForeign()
    {
        foreign.clear();
        std::ifstream in(base::paths::dataHome() + "/nexiloop/" + (layer == Layer::Mac ? "macapps" : "winapps") + "/installed.json");
        std::stringstream text;
        text << in.rdbuf();
        const auto json = base::json::Value::parse(text.str());
        if (!json || !json->isArray())
            return;
        const std::string needle = lower(query->text());
        for (const auto& row : json->toArray()) {
            if (!row.isObject())
                continue;
            Foreign app{row["id"].toString(), row["name"].toString(), row["path"].toString(), row["icon"].toString()};
            const auto& outcome = row["outcome"];
            const std::string kind = outcome["outcome"].toString();
            app.runs = kind == "runs";
            app.note = app.runs ? (layer == Layer::Mac ? "Mac app · ready to open" : "Windows app · ready to open") :
                kind == "linux-build" ? "A Linux version is available: " + outcome["name"].toString() :
                "Can’t run here: " + outcome["reason"].toString();
            if (!app.id.empty() && (needle.empty() || lower(app.name).find(needle) != std::string::npos))
                foreign.push_back(std::move(app));
        }
    }

    static std::string lower(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });
        return text;
    }

    void install(const std::string& file)
    {
        const std::string name = file.substr(file.rfind('/') + 1);
        installer = std::make_unique<base::Process>();
        installer->onFinished = [this, name](int code, bool crashed) {
            message = code == 0 && !crashed ? name + " is installed" : "Couldn’t install " + name;
            add->setEnabled(true);
            search();
        };
        if (!installer->start(layerTool(), {"install", file})) {
            message = "The installer for this kind of app is missing";
            installer.reset();
        } else {
            // The first app of a kind also fetches what it needs to run.
            message = "Installing " + name + "… the first one can take a few minutes";
            add->setEnabled(false);
        }
        refresh();
    }

    void chooseFile()
    {
        chooser = std::make_unique<ui::FileChooser>(window());
        chooser->setMode(ui::FileChooser::Mode::OpenFile);
        chooser->setTitle(layer == Layer::Mac ? "Add a Mac App" : "Add a Windows App");
        chooser->setAcceptLabel("Install");
        chooser->setFilters({layer == Layer::Mac
            ? ui::FileChooser::Filter{"Mac apps", {"*.dmg", "*.pkg", "*.app"}, {}}
            : ui::FileChooser::Filter{"Windows apps", {"*.exe", "*.msi"}, {}}});
        chooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) {
            if (!paths.empty())
                install(paths.front());
        };
        chooser->open();
    }

    void changeForeign(size_t index)
    {
        if (index >= foreign.size())
            return;
        const Foreign app = foreign[index];
        if (confirm != "remove:" + app.id) {
            confirm = "remove:" + app.id;
            message = "Remove " + app.name + "?";
            refresh();
            return;
        }
        confirm.clear();
        base::Process remove;
        const bool gone = remove.start(layerTool(), {"remove", app.id}) && remove.waitForFinished(std::chrono::seconds(20));
        message = gone ? app.name + " was removed" : "Couldn’t remove " + app.name;
        search();
    }

    void refreshForeign()
    {
        const auto end = std::min(offset + rows.size(), foreign.size());
        back->setEnabled(offset != 0);
        next->setEnabled(end < foreign.size());
        const std::string kind = layer == Layer::Mac ? "Mac" : "Windows";
        status->setText(!message.empty() ? message : foreign.empty()
            ? "No " + kind + " apps yet. Choose Add… or open one from Files."
            : std::to_string(offset + 1) + "–" + std::to_string(end) + " of " + std::to_string(foreign.size()));
        for (size_t i = 0; i < rows.size(); ++i) {
            auto& row = rows[i];
            const bool show = i + offset < end;
            row.icon->setVisible(show);
            row.name->setVisible(show);
            row.summary->setVisible(show);
            row.action->setVisible(show);
            row.open->setVisible(show && foreign[i + offset].runs);
            if (!show)
                continue;
            const Foreign& app = foreign[i + offset];
            row.icon->setName(app.icon.empty() ? "system-software-install" : app.icon);
            row.name->setText(app.name);
            row.summary->setText(app.note);
            row.action->setEnabled(true);
            row.action->setText(confirm == "remove:" + app.id ? "Confirm" : "Remove");
        }
    }

    void search()
    {
        if (layer != Layer::None) {
            loadForeign();
            if (offset >= foreign.size())
                offset = 0;
            refresh();
            return;
        }
        catalog = model.catalog();
        results.clear();
        if (catalog) {
            if (query->text().empty()) {
                if (installedOnly)
                    results = model.installedApps();
                else
                    for (const auto& app : catalog->apps())
                        results.push_back(&app);
            } else {
                results = catalog->search(query->text(), catalog->size(),
                                          [this](const App& a) { return model.popularity(a); });
                if (installedOnly)
                    std::erase_if(results, [this](const App* app) { return !model.isInstalled(*app); });
            }
            if (categoryMask)
                std::erase_if(results, [this](const App* app) { return !(app->categories & categoryMask); });
        }
        if (offset >= results.size())
            offset = 0;
        refresh();
    }

    void change(size_t index)
    {
        if (index >= results.size())
            return;
        const App& app = *results[index];
        message.clear();
        if (model.job(app.key())) {
            model.cancel(app.key());
            return;
        }
        bool remove = model.isInstalled(app);
        const std::string id = (remove ? "remove:" : "install:") + app.key();
        if (confirm != id) {
            confirm = id;
            message = (remove ? "Remove " : "Install ") + app.name + " · " + app.key() + "?";
            refresh();
            return;
        }
        confirm.clear();
        if (remove)
            model.remove(app);
        else
            model.install(app);
    }

    void refresh()
    {
        add->setVisible(layer != Layer::None);
        installed->setVisible(layer == Layer::None);
        updates->setVisible(layer == Layer::None);
        if (layer != Layer::None) {
            refreshForeign();
            return;
        }
        const auto end = std::min(offset + rows.size(), results.size());
        back->setEnabled(offset != 0);
        next->setEnabled(end < results.size());
        installed->setText(installedOnly ? "All apps" : "Installed");
        const auto* job = model.job("updates");
        if (!job)
            job = model.job("refresh");
        updates->setEnabled(!model.checkingUpdates() && !model.busy());
        updates->setText(job ? job->status : model.checkingUpdates() ? "Checking…" :
                         model.updates().empty() ? "Check updates" :
                         "Update all (" + std::to_string(model.updates().size()) + ")");
        std::string text = !catalog ? model.loadingText() : results.empty() ? "No matching apps" :
            std::to_string(offset + 1) + "–" + std::to_string(end) + " of " + std::to_string(results.size());
        status->setText(message.empty() ? text : message);
        for (size_t i = 0; i < rows.size(); ++i) {
            auto& row = rows[i];
            const bool show = i + offset < end;
            row.icon->setVisible(show);
            row.name->setVisible(show);
            row.summary->setVisible(show);
            row.action->setVisible(show);
            row.open->setVisible(false);
            if (!show)
                continue;
            const App& app = *results[i + offset];
            std::string icon = app.icon;
            if (icon.starts_with("https://"))
                icon = model.image(icon);
            row.icon->setName(icon.empty() ? app.id : icon);
            const bool present = model.isInstalled(app);
            std::string caption = app.name + "   ·   " + sourceName(app.source);
            if (const auto rating = model.rating(app); rating && rating->total > 0)
                caption += "   ·   " + std::to_string(rating->average).substr(0, 3) + "/5";
            row.name->setText(caption);
            row.summary->setText(app.summary);
            row.action->setEnabled(true);
            if (const auto* current = model.job(app.key())) {
                row.summary->setText(current->status);
                const bool canCancel = current->percent < 0 || app.source == Source::Flathub;
                row.action->setEnabled(canCancel);
                row.action->setText(current->percent < 0 ? "Unqueue" :
                    (canCancel ? "Cancel " : "") + std::to_string(current->percent) + "%");
            } else {
                row.open->setVisible(present);
                const bool asking = confirm == (present ? "remove:" : "install:") + app.key();
                row.action->setText(asking ? "Confirm" : present ? "Remove" : "Install");
            }
        }
    }

    void layout() override
    {
        const auto r = localRect();
        header->setGeometry({0, 0, r.width, 44});
        title->setGeometry({r.width / 2 - 40, 6, 120, 32});
        query->setGeometry({22, 55, r.width - 470, 34});
        category->setGeometry({r.width - 438, 55, 150, 34});
        installed->setGeometry({r.width - 278, 55, 102, 34});
        updates->setGeometry({r.width - 166, 55, 144, 34});
        add->setGeometry({r.width - 278, 55, 256, 34});
        const auto step = (r.height - 165) / rows.size();
        for (size_t i = 0; i < rows.size(); ++i) {
            const auto y = 105 + i * step + (step - 44) / 2;
            rows[i].icon->setGeometry({26, y + 2, 40, 40});
            rows[i].name->setGeometry({80, y, r.width - 310, 22});
            rows[i].summary->setGeometry({80, y + 22, r.width - 310, 22});
            rows[i].open->setGeometry({r.width - 218, y + 6, 80, 32});
            rows[i].action->setGeometry({r.width - 128, y + 6, 106, 32});
        }
        status->setGeometry({24, r.height - 50, r.width - 240, 36});
        back->setGeometry({r.width - 208, r.height - 50, 94, 32});
        next->setGeometry({r.width - 104, r.height - 50, 82, 32});
    }

public:
    Browser()
    {
        title->setWeight(650);
        query->setPlaceholder("Search for apps");
        query->onTextChanged = [this] { offset = 0; confirm.clear(); message.clear(); search(); };
        std::vector<std::string> options{"Categories"};
        for (const auto& item : categories())
            options.emplace_back(item.name);
        const int native = static_cast<int>(options.size());
        options.emplace_back("Mac Apps");
        options.emplace_back("Windows Apps");
        category->setItems(std::move(options));
        add->onClicked = [this] { chooseFile(); };
        category->onActivated = [this, native](int index) {
            layer = index == native ? Layer::Mac : index == native + 1 ? Layer::Windows : Layer::None;
            add->setText(layer == Layer::Mac ? "Add a Mac App…" : "Add a Windows App…");
            categoryMask = index > 0 && index < native ? categories().at(index - 1).bit : 0;
            query->onTextChanged();
        };
        installed->onClicked = [this] { installedOnly = !installedOnly; query->onTextChanged(); };
        back->onClicked = [this] { offset -= rows.size(); confirm.clear(); message.clear(); refresh(); };
        next->onClicked = [this] { offset += rows.size(); confirm.clear(); message.clear(); refresh(); };
        updates->onClicked = [this] {
            message.clear();
            if (model.updates().empty()) {
                model.refreshSources();
            } else if (confirm == "updates") {
                confirm.clear();
                model.updateAll();
            } else {
                confirm = "updates";
                message = "Update all apps and system packages? Click Update all again to confirm.";
                refresh();
            }
        };
        for (size_t i = 0; i < rows.size(); ++i) {
            auto& row = rows[i];
            row = {addChild<ui::IconImage>(), addChild<ui::Label>(), addChild<ui::Label>(),
                   addChild<ui::Button>("Open"), addChild<ui::Button>()};
            row.icon->setPixels(64);
            row.icon->setFallbackName("system-software-install");
            row.name->setWeight(600);
            row.summary->setFontSize(13);
            row.action->onClicked = [this, i] {
                if (layer != Layer::None)
                    changeForeign(i + offset);
                else
                    change(i + offset);
            };
            row.open->onClicked = [this, i] {
                if (layer != Layer::None) {
                    if (offset + i < foreign.size()) {
                        const Foreign& app = foreign[offset + i];
                        base::Process::startDetached(layerTool(), {"run", layer == Layer::Mac ? app.path : app.id});
                    }
                    return;
                }
                if (offset + i < results.size())
                    model.launch(*results[offset + i]);
            };
        }
        subscriptions.push_back(model.catalogChanged.connect([this] { search(); }));
        subscriptions.push_back(model.imageReady.connect([this](const auto& source) {
            for (size_t i = 0; i < rows.size() && i + offset < results.size(); ++i)
                if (results[i + offset]->icon == source)
                    rows[i].icon->setName(model.image(source));
        }));
        subscriptions.push_back(model.installedChanged.connect([this] { search(); }));
        subscriptions.push_back(model.jobChanged.connect([this](const auto&) { refresh(); }));
        subscriptions.push_back(model.updatesChanged.connect([this] {
            if (!model.checkingUpdates() && model.updates().empty())
                message = "No updates found";
            refresh();
        }));
        subscriptions.push_back(model.failed.connect([this](const auto& reason) { message = reason; refresh(); }));
        model.start();
        refresh();
    }

    bool busy() const { return model.busy() || (installer && installer->isRunning()); }
};
}

int main(int argc, char** argv)
{
    ui::Application app(argc, argv);
    app.setApplicationId("nexiloop-store");
    ui::Window window;
    window.setTitle("App Store");
    window.resize({860, 670});
    window.setMinimumSize({650, 560});
    auto browser = std::make_unique<store::Browser>();
    window.onCloseRequested = [view = browser.get(), &app] {
        if (!view->busy())
            app.quit();
    };
    window.setContentView(std::move(browser));
    window.show();
    return app.run();
}
