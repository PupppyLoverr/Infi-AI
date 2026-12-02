// nexiloop: the Columns view (see columnsview.h).

#include "views/columnsview.h"

#include "ui/icon.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace fm {

using namespace cutefish;

namespace columns {

static std::string trimmed(std::string path)
{
    while (path.size() > 1 && path.back() == '/')
        path.pop_back();
    return path;
}

std::vector<std::string> ancestors(const std::string& folderIn, const std::string& homeIn)
{
    if (folderIn.empty() || folderIn.front() != '/')
        return {};
    const std::string folder = std::filesystem::path(trimmed(folderIn)).lexically_normal().string();
    const std::string home = trimmed(homeIn);
    std::string root = "/";
    if (!home.empty() && home != "/" && (folder == home || folder.starts_with(home + "/")))
        root = home;
    std::vector<std::string> chain;
    for (std::string at = folder; at != root && at.size() > root.size();) {
        const size_t slash = at.find_last_of('/');
        at = slash == 0 ? "/" : at.substr(0, slash);
        chain.push_back(at);
    }
    std::reverse(chain.begin(), chain.end());
    return chain;
}

static std::string folded(const std::string& s)
{
    std::string out = s;
    for (char& c : out)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::vector<Entry> list(const std::string& folder, bool showHidden)
{
    std::vector<Entry> entries;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        Entry e;
        e.name = it->path().filename().string();
        if (!showHidden && e.name.starts_with('.'))
            continue;
        e.path = it->path().string();
        std::error_code typeError;
        e.isDir = it->is_directory(typeError);
        entries.push_back(std::move(e));
        if (entries.size() >= 5000)
            break;  // a column is for finding the way, not for listing a huge folder whole
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        const std::string fa = folded(a.name), fb = folded(b.name);
        return fa != fb ? fa < fb : a.name < b.name;
    });
    return entries;
}

int fittingAncestors(double width, int count, bool withPreview)
{
    const double left = width - kMinCurrentWidth - (withPreview ? kPreviewWidth : 0);
    if (left <= 0)
        return 0;
    return std::clamp(int(left / kColumnWidth), 0, count);
}

} // namespace columns

namespace {

class ColumnRow : public ui::View
{
public:
    ColumnRow()
        : icon(addChild<ui::ThemeIcon>())
        , name(addChild<ui::Label>())
        , chevron(addChild<ui::ThemeIcon>())
    {
        icon->setSize(18);
        chevron->setSize(12);
        chevron->setIconName("go-next-symbolic");
        name->setElide(ui::Label::Elide::Middle);
        name->setFontSize(12.5);
    }
    bool acceptsPointer() const override { return true; }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Left && onClick)
            onClick();
    }
    void layout() override
    {
        const ui::RectF r = localRect();
        icon->setGeometry({10, (r.height - 18) / 2, 18, 18});
        name->setGeometry({34, (r.height - 18) / 2, std::max(0.0, r.width - 34 - 26), 18});
        chevron->setGeometry({r.width - 20, (r.height - 12) / 2, 12, 12});
    }
    void paint(ui::Painter& painter) override
    {
        if (onPath)
            painter.fillRoundedRect(localRect().adjusted(4, 1, -4, -1), 5, ui::Theme::current().disabledText.withAlpha(0.22));
    }
    ui::ThemeIcon* icon;
    ui::Label* name;
    ui::ThemeIcon* chevron;
    bool onPath = false;
    std::function<void()> onClick;
};

} // namespace

AncestorColumn::AncestorColumn()
{
    setRowHeight(26);
    setMargins({6, 0, 6, 0});
    createItem = [] { return std::make_unique<ColumnRow>(); };
    bindItem = [this](ui::View* item, size_t row) {
        auto* r = static_cast<ColumnRow*>(item);
        const columns::Entry& e = m_entries[row];
        r->name->setText(e.name);
        r->icon->setIconName(e.isDir ? "folder" : "text-x-generic");
        r->chevron->setVisible(e.isDir);
        r->onPath = e.name == m_pathChild;
        r->onClick = [this, row] {
            if (onActivated && row < m_entries.size())
                onActivated(m_entries[row]);
        };
        r->requestPaint();
    };
}

void AncestorColumn::setFolder(const std::string& folder, const std::string& pathChild, bool showHidden)
{
    m_folder = folder;
    m_pathChild = pathChild;
    m_entries = columns::list(folder, showHidden);
    setRowCount(m_entries.size());
    reload();
    for (size_t i = 0; i < m_entries.size(); ++i)
        if (m_entries[i].name == pathChild) {
            scrollToRow(i);
            break;
        }
}

void AncestorColumn::paint(ui::Painter& painter)
{
    const ui::RectF r = localRect();
    painter.fillRect(r, ui::Theme::current().secondBackground);
    painter.drawVerticalLine(r.width - 1, 0, r.height, ui::Theme::current().disabledText.withAlpha(0.2));
}

} // namespace fm
