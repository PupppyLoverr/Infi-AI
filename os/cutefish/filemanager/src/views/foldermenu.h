// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/common.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cutefish::ui {
class Menu;
}

namespace fm {

class FolderModel;

// What a model action of FolderModel::action() does.
void triggerAction(FolderModel& model, const std::string& name);

// nexiloop: the keyboard modifiers of the right-click that opens the next menu (Alt/Option adds
// the Copy Name and Copy as URI rows next to Copy Path). The views set it as they press.
void setMenuModifiers(uint32_t modifiers);

// nexiloop: how the menu reaches the window's "Edit Tags…" dialog for these local files.
using EditTagsHandler = std::function<void(std::vector<std::string> paths)>;

// The folder's menu without a selection, the
// selection's with one. The model's actions are prepared first.
std::unique_ptr<ui::Menu> createFolderMenu(FolderModel& model, EditTagsHandler editTags = {});

} // namespace fm
