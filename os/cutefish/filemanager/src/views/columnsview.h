// nexiloop: the Columns view. The folders that lead to the current one stand as columns on the
// left, each with the next folder on the path highlighted; the current folder is the full list
// view after them (selection, rename, drag and drop as in List), and a preview of the selected
// item stands on the right while the window is wide enough.

#pragma once

#include "core/common.h"
#include "base/signal.h"
#include "ui/list_view.h"

#include <functional>
#include <string>
#include <vector>

namespace fm {

namespace columns {

struct Entry
{
    std::string name;
    std::string path;
    bool isDir = false;
};

// The folders before `folder` on its path: from the home folder when it is inside home, else
// from "/". Local paths only; empty for the root, home itself, or a remote URL.
std::vector<std::string> ancestors(const std::string& folder, const std::string& home);

// A folder's entries, sorted by name without regard to case; hidden ones only when asked.
std::vector<Entry> list(const std::string& folder, bool showHidden);

// How many of `count` ancestor columns fit beside the current folder's column and, when
// `withPreview`, the preview column; the nearest ancestors are the ones kept.
int fittingAncestors(double width, int count, bool withPreview);

constexpr double kColumnWidth = 220;
constexpr double kMinCurrentWidth = 300;
constexpr double kPreviewWidth = 260;

} // namespace columns

// One folder on the path, as a column of its entries.
class AncestorColumn : public ui::ListView
{
public:
    AncestorColumn();
    void setFolder(const std::string& folder, const std::string& pathChild, bool showHidden);
    const std::string& folder() const { return m_folder; }
    // A click: a folder opens in the view, a file opens its folder with it selected.
    std::function<void(const columns::Entry& entry)> onActivated;

protected:
    void paint(ui::Painter& painter) override;

private:
    std::string m_folder;
    std::string m_pathChild;
    std::vector<columns::Entry> m_entries;
};

} // namespace fm
