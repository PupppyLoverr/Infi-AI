// SPDX-License-Identifier: BSD-3-Clause
// nexiloop: the "Edit Tags…" dialog of the Files right-click Tags menu. One text field of
// comma-separated tags for the selected files; OK writes them (user.xdg.tags).
#pragma once

#include "core/common.h"

#include <functional>
#include <string>
#include <vector>

namespace cutefish::ui {
class Window;
}

namespace fm {

// Opens the dialog for these local files. The tags every file has show in the field; OK removes the
// ones deleted from it and adds the ones typed, leaving a file's other tags alone. `done` runs after
// the tags were written (the folder refreshes). The dialog owns itself until it closes.
void showEditTagsDialog(ui::Window* parent, std::vector<std::string> paths, std::function<void()> done);

} // namespace fm
