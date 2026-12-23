// The App Store's window.
#include "storewindow.h"

#include "base/paths.h"
#include "base/process.h"
#include "ui/button.h"
#include "ui/file_chooser.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/list_view.h"
#include "ui/painter.h"
#include "ui/search_field.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "ui/window_header.h"

#include <algorithm>
#include <fstream>
#include <memory>
#include <sstream>

using namespace cutefish::ui;
using store::App;

namespace {

constexpr double kHeaderHeight = 44;
constexpr double kRowHeight = 64;
constexpr double kIconSize = 44;

// One app: icon, name and summary, and its buttons (Get / Open / Remove, or progress).
class AppRow : public Row
{
public:
    AppRow()
    {
        setMargins({16, 0, 16, 0});
        setSpacing(12);
        icon = addChild<ImageView>();
        icon->setCornerRadius(10);
        icon->setLayoutHints({.preferredWidth = kIconSize, .preferredHeight = kIconSize});
        auto* text = addChild<Column>();
        text->setSpacing(2);
        text->setLayoutHints({.fillWidth = true});
        name = text->addChild<Label>();
        name->setWeight(600);
        name->setElide(Label::Elide::Right);
        name->setLayoutHints({.fillWidth = true});
        summary = text->addChild<Label>();
        summary->setElide(Label::Elide::Right);
        summary->setColor(Theme::current().disabledText);
        summary->setLayoutHints({.fillWidth = true});
        secondary = addChild<Button>("Remove");
        primary = addChild<Button>("Get");
        primary->setLayoutHints({.preferredWidth = 96});
    }

    ImageView* icon;
    Label* name;
    Label* summary;
    Button* secondary;
    Button* primary;

protected:
    void paint(Painter& painter) override
    {
        painter.drawHorizontalLine(16 + kIconSize + 12, geometry().height - 1,
                                   geometry().width - 32 - kIconSize - 12, Theme::current().alternateBackground.darker(1.08));
    }
};

std::string percentText(const store::Job& job)
{
    if (job.percent < 0)
        return "Waiting…";
    return std::to_string(job.percent) + "%";
}

} // namespace

class StoreWindow::Root : public Column
{
public:
    Root()
    {
        header = addChild<WindowHeader>(kHeaderHeight);
        header->setLayoutHints({.fillWidth = true, .preferredHeight = kHeaderHeight});
        auto* title = header->setContent<Label>("App Store");
        title->setWeight(600);
        title->setTextAlignment(Label::TextAlignment::Center);
        title->setVerticallyCentered(true);

        auto* bar = addChild<Row>();
        bar->setMargins({16, 4, 16, 8});
        bar->setSpacing(8);
        bar->setLayoutHints({.fillWidth = true});
        discover = bar->addChild<Button>("Discover");
        installed = bar->addChild<Button>("Installed");
        updates = bar->addChild<Button>("Updates");
        mac = bar->addChild<Button>("Mac Apps");
        windows = bar->addChild<Button>("Windows Apps");
        bar->addStretch();
        search = bar->addChild<SearchField>("Search apps");
        search->setLayoutHints({.preferredWidth = 280});

        categories = addChild<Row>();
        categories->setMargins({16, 0, 16, 8});
        categories->setSpacing(6);
        categories->setLayoutHints({.fillWidth = true});

        auto* statusRow = addChild<Row>();
        statusRow->setMargins({16, 0, 16, 4});
        statusRow->setLayoutHints({.fillWidth = true});
        status = statusRow->addChild<Label>();
        status->setColor(Theme::current().disabledText);
        status->setLayoutHints({.fillWidth = true});
        add = statusRow->addChild<Button>("Add…");
        add->setVisible(false);

        list = addChild<ListView>();
        list->setRowHeight(kRowHeight);
        list->setLayoutHints({.fillWidth = true, .fillHeight = true});
    }

    WindowHeader* header;
    Button* discover;
    Button* installed;
    Button* updates;
    Button* mac;
    Button* windows;
    Button* add;
    SearchField* search;
    Row* categories;
    Label* status;
    ListView* list;

protected:
    void layout() override
    {
        Column::layout();
        if (Window* window = this->window())
            window->setBackgroundBlur(localRect(), Theme::current().windowRadius);
    }
};

StoreWindow::StoreWindow(store::Store& store)
    : m_store(store)
{
    m_window.setTitle("App Store");
    m_window.resize({960, 680});
    m_window.setMinimumSize({640, 420});
    auto root = std::make_unique<Root>();
    m_root = root.get();
    m_window.setContentView(std::move(root));

    m_root->discover->onClicked = [this] { setPage(Page::Discover); };
    m_root->installed->onClicked = [this] { setPage(Page::Installed); };
    m_root->updates->onClicked = [this] {
        setPage(Page::Updates);
        m_store.checkUpdates();
    };
    m_root->mac->onClicked = [this] { setPage(Page::Mac); };
    m_root->windows->onClicked = [this] { setPage(Page::Windows); };
    m_root->add->onClicked = [this] { chooseForeignApp(); };
    m_root->search->onTextChanged = [this] {
        m_query = m_root->search->text();
        if (!foreignPage() && m_page != Page::Discover)
            setPage(Page::Discover);
        else
            refill();
    };

    auto* all = m_root->categories->addChild<Button>("All");
    all->onClicked = [this] { setCategory(0); };
    for (const store::CategoryInfo& info : store::categories()) {
        auto* button = m_root->categories->addChild<Button>(info.name);
        const uint32_t bit = info.bit;
        button->onClicked = [this, bit] { setCategory(bit); };
    }

    m_root->list->createItem = [] { return std::make_unique<AppRow>(); };
    m_root->list->bindItem = [this](View* item, size_t row) { bind(item, row); };

    m_subscriptions.push_back(m_store.catalogChanged.connect([this] { refill(); }));
    m_subscriptions.push_back(m_store.installedChanged.connect([this] { refill(); }));
    m_subscriptions.push_back(m_store.updatesChanged.connect([this] { refill(); }));
    m_subscriptions.push_back(m_store.jobChanged.connect([this](const std::string&) {
        m_root->list->reload();
        updateStatus();
    }));
    m_subscriptions.push_back(m_store.imageReady.connect([this](const std::string&) { m_root->list->reload(); }));
    m_subscriptions.push_back(m_store.failed.connect([this](const std::string& error) {
        m_error = error;
        updateStatus();
    }));
    refill();
}

StoreWindow::~StoreWindow() = default;

void StoreWindow::setPage(Page page)
{
    m_page = page;
    m_error.clear();
    m_confirmRemove.clear();
    m_root->categories->setVisible(page == Page::Discover);
    m_root->add->setVisible(foreignPage());
    refill();
}

void StoreWindow::setCategory(uint32_t bit)
{
    m_category = bit;
    m_page = Page::Discover;
    refill();
}

void StoreWindow::refill()
{
    m_entries.clear();
    if (foreignPage()) {
        const std::string type = m_page == Page::Mac ? "macapps" : "winapps";
        std::ifstream in(cutefish::base::paths::dataHome() + "/nexiloop/" + type + "/installed.json");
        std::ostringstream manifest;
        manifest << in.rdbuf();
        m_foreign = store::foreignApps(manifest.str(), m_query);
        m_root->list->setRowCount(m_foreign.size());
        m_root->list->reload();
        updateStatus();
        return;
    }
    auto catalog = m_store.catalog();
    auto boost = [this](const App& app) { return m_store.popularity(app); };
    if (m_page == Page::Updates) {
        for (const store::UpdateItem& item : m_store.updates()) {
            Entry entry;
            entry.update = &item;
            if (catalog && !item.appKey.empty())
                entry.app = catalog->find(item.appKey);
            m_entries.push_back(entry);
        }
    } else if (m_page == Page::Installed) {
        for (const App* app : m_store.installedApps())
            m_entries.push_back({app, nullptr});
    } else if (catalog) {
        std::vector<const App*> apps;
        if (!m_query.empty()) {
            apps = catalog->search(m_query, 200, boost);
            if (m_category)
                std::erase_if(apps, [this](const App* a) { return !(a->categories & m_category); });
        } else if (m_category) {
            apps = catalog->inCategory(m_category, boost);
        } else {
            for (const App& app : catalog->apps())
                apps.push_back(&app);
            const size_t top = std::min<size_t>(apps.size(), 300);
            std::partial_sort(apps.begin(), apps.begin() + top, apps.end(), [this](const App* a, const App* b) {
                return m_store.popularity(*a) > m_store.popularity(*b);
            });
            apps.resize(top);
        }
        for (const App* app : apps)
            m_entries.push_back({app, nullptr});
    }
    m_root->list->setRowCount(m_entries.size());
    m_root->list->reload();
    updateStatus();
}

void StoreWindow::updateStatus()
{
    std::string text;
    if (!m_error.empty())
        text = m_error;
    else if (foreignPage())
        text = m_foreignJob && m_foreignJob->isRunning() ? "Working…"
             : m_foreign.empty() ? (m_query.empty() ? "No apps yet. Choose Add… to install one." : "No matching apps.")
             : std::to_string(m_foreign.size()) + " apps";
    else if (m_page == Page::Discover && !m_store.catalog())
        text = m_store.loadingText();
    else if (m_page == Page::Updates)
        text = m_store.checkingUpdates() ? "Checking for updates…"
             : m_entries.empty()         ? "Everything is up to date."
                                         : std::to_string(m_entries.size()) + " updates available";
    else if (m_page == Page::Installed)
        text = std::to_string(m_entries.size()) + " apps installed";
    else if (m_entries.empty())
        text = "No matching apps.";
    else
        text = std::to_string(m_entries.size()) + (m_query.empty() ? " apps" : " results");
    m_root->status->setText(text);
}

void StoreWindow::bind(View* item, size_t row)
{
    auto* view = static_cast<AppRow*>(item);
    view->primary->setEnabled(true);
    if (foreignPage()) {
        if (row >= m_foreign.size())
            return;
        const auto& app = m_foreign[row];
        view->icon->setSource(app.icon);
        view->name->setText(app.name);
        view->summary->setText(app.status);
        view->primary->setText("Open");
        view->primary->setEnabled(app.canOpen);
        view->secondary->setVisible(true);
        view->secondary->setText(m_confirmRemove == app.id ? "Confirm remove" : "Remove");
        view->primary->onClicked = [this, row] { primary(row); };
        view->secondary->onClicked = [this, row] { secondary(row); };
        return;
    }
    if (row >= m_entries.size())
        return;
    const Entry& entry = m_entries[row];
    const App* app = entry.app;
    const std::string iconSource = app ? app->icon : std::string();
    view->icon->setSource(iconSource.empty() ? std::string() : m_store.image(iconSource));

    view->primary->onClicked = [this, row] { primary(row); };
    view->secondary->onClicked = [this, row] { secondary(row); };

    if (entry.update) {
        view->name->setText(entry.update->name);
        view->summary->setText(entry.update->detail);
        view->secondary->setVisible(false);
        const store::Job* job = m_store.job("updates");
        view->primary->setText(job ? percentText(*job) : "Update All");
        return;
    }
    view->name->setText(app->name);
    view->summary->setText(app->summary.empty() ? app->developer : app->summary);
    if (const store::Job* job = m_store.job(app->key())) {
        view->primary->setText(percentText(*job));
        view->secondary->setText("Cancel");
        view->secondary->setVisible(true);
        return;
    }
    view->secondary->setText("Remove");
    const bool installed = m_store.isInstalled(*app);
    view->primary->setText(installed ? "Open" : "Get");
    view->secondary->setVisible(installed);
}

void StoreWindow::primary(size_t row)
{
    if (foreignPage()) {
        if (row < m_foreign.size() && m_foreign[row].canOpen &&
            !cutefish::base::Process::startDetached(foreignTool(), {"run", m_page == Page::Mac ? m_foreign[row].path : m_foreign[row].id})) {
            m_error = "Couldn’t open the app.";
            updateStatus();
        }
        return;
    }
    if (row >= m_entries.size())
        return;
    const Entry& entry = m_entries[row];
    m_error.clear();
    if (entry.update) {
        if (!m_store.job("updates"))
            m_store.updateAll();
        return;
    }
    const App& app = *entry.app;
    if (m_store.job(app.key()))
        return;
    if (m_store.isInstalled(app))
        m_store.launch(app);
    else
        m_store.install(app);
}

void StoreWindow::secondary(size_t row)
{
    if (foreignPage()) {
        if (row >= m_foreign.size() || (m_foreignJob && m_foreignJob->isRunning()))
            return;
        const auto& app = m_foreign[row];
        if (m_confirmRemove == app.id) {
            m_confirmRemove.clear();
            foreignAction("remove", app.id);
        } else {
            m_confirmRemove = app.id;
            m_root->list->reload();
        }
        return;
    }
    if (row >= m_entries.size() || !m_entries[row].app)
        return;
    const App& app = *m_entries[row].app;
    if (m_store.job(app.key()))
        m_store.cancel(app.key());
    else if (m_store.isInstalled(app))
        m_store.remove(app);
}

bool StoreWindow::foreignPage() const
{
    return m_page == Page::Mac || m_page == Page::Windows;
}

const char* StoreWindow::foreignTool() const
{
    return m_page == Page::Mac ? "nexiloop-macapps" : "nexiloop-winapps";
}

void StoreWindow::chooseForeignApp()
{
    if (m_foreignJob && m_foreignJob->isRunning())
        return;
    const bool mac = m_page == Page::Mac;
    const Page page = m_page;
    m_chooser = std::make_unique<FileChooser>(&m_window);
    m_chooser->setMode(FileChooser::Mode::OpenFile);
    m_chooser->setTitle(mac ? "Add a Mac App" : "Add a Windows App");
    m_chooser->setAcceptLabel("Install");
    m_chooser->setFilters({mac ? FileChooser::Filter{"Mac apps", {"*.dmg", "*.app", "*.pkg"}, {}}
                              : FileChooser::Filter{"Windows apps", {"*.exe", "*.msi"}, {}}});
    m_chooser->onAccepted = [this, page](const std::vector<std::string>& paths, const std::string&) {
        if (m_page == page && !paths.empty())
            foreignAction("install", paths.front());
    };
    m_chooser->open();
}

void StoreWindow::foreignAction(const char* verb, const std::string& value)
{
    const Page page = m_page;
    m_error.clear();
    m_foreignJob = std::make_unique<cutefish::base::Process>();
    m_foreignJob->onFinished = [this, page](int code, bool crashed) {
        if (m_page != page)
            return;
        m_error = code == 0 && !crashed ? "" : "Couldn’t complete the app operation.";
        refill();
    };
    if (!m_foreignJob->start(foreignTool(), {verb, value}))
        m_error = "App support is not installed.";
    updateStatus();
}
