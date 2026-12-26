// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "views/foldermenu.h"
#include "core/launcher.h"
#include "model/foldermodel.h"
#include "core/tags.h"
#include "core/pathcopy.h"
#include "ui/event.h"

#include "base/i18n.h"
#include "ui/menu.h"

#include <algorithm>
#include <functional>
#include <map>
#include <utility>
#include <vector>

using cutefish::i18n::tr;

namespace fm {

void triggerAction(FolderModel& model, const std::string& name)
{
    static const std::map<std::string, std::function<void(FolderModel&)>> actions = {
        {"open", [](FolderModel& m) { m.openSelected(); }},
        {"openWith", [](FolderModel& m) { m.showOpenWithDialog(); }},
        {"showInFolder", [](FolderModel& m) { m.showInFolder(); }},
        {"compress", [](FolderModel& m) { m.compressSelected(); }},
        {"cut", [](FolderModel& m) { m.cut(); }},
        {"copy", [](FolderModel& m) { m.copy(); }},
        {"paste", [](FolderModel& m) { m.paste(); }},
        {"pasteInto", [](FolderModel& m) { m.pasteIntoSelection(); }},
        {"newFolder", [](FolderModel& m) { m.newFolder(); }},
        {"newTextFile", [](FolderModel& m) { m.newTextFile(); }},
        {"trash", [](FolderModel& m) { m.moveSelectedToTrash(); }},
        {"emptyTrash", [](FolderModel& m) { m.emptyTrash(); }},
        {"del", [](FolderModel& m) { m.openDeleteDialog(); }},
        {"rename", [](FolderModel& m) { m.requestRename.emit(); }},
        {"terminal", [](FolderModel& m) { m.openInTerminal(); }},
        {"askVouy", [](FolderModel& m) { m.askVouy(); }},
        {"wallpaper", [](FolderModel& m) { m.setWallpaperSelected(); }},
        {"properties", [](FolderModel& m) { m.openPropertiesDialog(); }},
        {"changeBackground", [](FolderModel& m) { m.openChangeWallpaperDialog(); }},
        {"restore", [](FolderModel& m) { m.restoreFromTrash(); }},
        {"showHidden", [](FolderModel& m) { m.setShowHiddenFiles(!m.showHiddenFiles()); }},
        {"openInNewWindow", [](FolderModel& m) { m.openInNewWindow(); }},
        {"openInNewTab", [](FolderModel& m) { m.openInNewTab(); }},
        {"undo", [](FolderModel& m) { m.undo(); }},
        {"redo", [](FolderModel& m) { m.redo(); }},
    };
    if (const auto found = actions.find(name); found != actions.end())
        found->second(model);
}

static uint32_t g_menuModifiers = 0;

void setMenuModifiers(uint32_t modifiers)
{
    g_menuModifiers = modifiers;
}

std::unique_ptr<ui::Menu> createFolderMenu(FolderModel& model, EditTagsHandler editTags)
{
    const uint32_t modifiers = std::exchange(g_menuModifiers, 0);
    model.prepareContextMenu();
    auto menu = std::make_unique<ui::Menu>();
    const bool selection = model.hasSelection();
    // A separator goes in only between shown rows.
    bool pendingSeparator = false;
    bool rows = false;

    const auto separator = [&](bool visible) {
        if (visible && rows)
            pendingSeparator = true;
    };
    const auto item = [&](const std::string& name, bool visible, std::string text = {}) {
        const FolderModel::Action& action = model.action(name);
        if (!visible || !action.visible)
            return false;
        if (pendingSeparator) {
            menu->addSeparator();
            pendingSeparator = false;
        }
        FolderModel* target = &model;
        const size_t index = menu->addItem(text.empty() ? action.text : text,
                                           [target, name] { triggerAction(*target, name); });
        menu->setItemEnabled(index, action.enabled);
        rows = true;
        return true;
    };

    // Without a selection: the folder.
    const bool newFolder = item("newFolder", !selection);
    bool newDocuments = false;
    if (!selection && model.action("newTextFile").visible) {
        if (pendingSeparator) {
            menu->addSeparator();
            pendingSeparator = false;
        }
        ui::Menu* documents = menu->addSubmenu(tr("New Documents"));
        const FolderModel::Action& action = model.action("newTextFile");
        FolderModel* target = &model;
        const size_t index = documents->addItem(action.text, [target] { triggerAction(*target, "newTextFile"); });
        documents->setItemEnabled(index, action.enabled);
        newDocuments = true;
        rows = true;
    }
    separator(!selection && (newFolder || newDocuments));
    item("paste", !selection);
    if (!selection) {
        if (pendingSeparator) {
            menu->addSeparator();
            pendingSeparator = false;
        }
        FolderModel* target = &model;
        menu->addItem(tr("Select All"), [target] { target->selectAll(); });
        rows = true;
    }
    separator(!selection && (model.action("terminal").visible
                             || (model.isDesktop() && model.action("changeBackground").visible)));
    item("terminal", !selection);
    item("changeBackground", !selection && model.isDesktop());
    separator(!selection && model.action("emptyTrash").visible);
    item("emptyTrash", !selection);

    // With one: the selection.
    item("restore", selection);
    item("open", selection);
    item("openInNewTab", selection);
    item("openInNewWindow", selection);
    item("showInFolder", selection);

    const FolderModel::Action& openWith = model.action("openWith");
    if (selection && openWith.visible) {
        const auto rowsSelected = model.selectedRows();
        std::vector<launcher::Application> applications;
        if (rowsSelected.size() == 1) {
            const FileItemPtr file = model.item(rowsSelected.front());
            applications = launcher::applicationsFor(file->path, file->mimeType);
        }
        if (pendingSeparator) {
            menu->addSeparator();
            pendingSeparator = false;
        }
        FolderModel* target = &model;
        if (applications.empty()) {
            const size_t index = menu->addItem(openWith.text, [target] { triggerAction(*target, "openWith"); });
            menu->setItemEnabled(index, openWith.enabled);
        } else {
            ui::Menu* submenu = menu->addSubmenu(openWith.text);
            for (const launcher::Application& application : applications) {
                const std::string desktopFile = application.desktopFile;
                const size_t index = submenu->addItem(application.name,
                                                      [target, desktopFile] { target->openWithApplication(desktopFile); });
                submenu->setItemIcon(index, application.icon);
            }
            submenu->addSeparator();
            // TRANSLATORS: the last item of the Open with submenu, which lists every application.
            submenu->addItem(tr("Other"), [target] { triggerAction(*target, "openWith"); });
        }
        rows = true;
    }
    item("compress", selection);

    separator(selection
              && (model.action("cut").visible || model.action("copy").visible || model.action("trash").visible
                  || model.action("del").visible || model.action("rename").visible));
    item("cut", selection);
    item("copy", selection);
    item("pasteInto", selection);
    // nexiloop: Copy Path (the full path), and Copy Path As… with the name and a file:// URI.
    {
        std::vector<std::string> urls;
        if (selection) {
            for (int row : model.selectedRows()) {
                if (const FileItemPtr file = model.item(row); file && file->isLocalFile())
                    urls.push_back(file->url);
            }
        } else if (const std::string folder = model.resolvedUrl(); folder.starts_with("file://")) {
            urls.push_back(folder);
        }
        if (!urls.empty()) {
            if (pendingSeparator || (!selection && rows)) {
                menu->addSeparator();
                pendingSeparator = false;
            }
            const bool alt = (modifiers & ui::AltModifier) != 0;
            menu->addItem(tr("Copy Path"), [urls] { pathcopy::copy(urls, pathcopy::Kind::Path); });
            if (alt) {
                menu->addItem(tr("Copy Name"), [urls] { pathcopy::copy(urls, pathcopy::Kind::Name); });
                menu->addItem(tr("Copy as URI"), [urls] { pathcopy::copy(urls, pathcopy::Kind::Uri); });
            } else {
                ui::Menu* as = menu->addSubmenu(tr("Copy Path As…"));
                as->addItem(tr("Full Path"), [urls] { pathcopy::copy(urls, pathcopy::Kind::Path); });
                as->addItem(tr("Name Only"), [urls] { pathcopy::copy(urls, pathcopy::Kind::Name); });
                as->addItem(tr("file:// URI"), [urls] { pathcopy::copy(urls, pathcopy::Kind::Uri); });
            }
            rows = true;
        }
    }
    item("trash", selection);
    item("del", selection);
    item("rename", selection);
    separator(selection && (model.action("terminal").visible || model.action("askVouy").visible
                             || model.action("wallpaper").visible));
    item("terminal", selection);
    item("askVouy", selection);
    item("wallpaper", selection);
    // nexiloop: colour tags on the selected local files (user.xdg.tags).
    if (selection) {
        std::vector<std::string> paths;
        for (int row : model.selectedRows()) {
            if (const FileItemPtr file = model.item(row); file && file->isLocalFile() && !file->path.empty())
                paths.push_back(file->path);
        }
        if (!paths.empty()) {
            menu->addSeparator();
            pendingSeparator = false;
            ui::Menu* tagMenu = menu->addSubmenu(tr("Tags"));
            FolderModel* target = &model;
            std::vector<std::string> offered;
            for (const tags::TagColor& color : tags::colors())
                offered.push_back(color.name);
            for (const std::string& tag : tags::namedTags())
                offered.push_back(tag);
            for (const std::string& tag : offered) {
                if (tag == tags::namedColors().front().name)
                    tagMenu->addSeparator();
                const bool all = std::all_of(paths.begin(), paths.end(),
                                             [&](const std::string& p) { return tags::has(tags::read(p), tag); });
                const size_t index = tagMenu->addItem(tr(tag.c_str()), [target, paths, tag, all] {
                    for (const std::string& p : paths) {
                        if (tags::has(tags::read(p), tag) == all)
                            tags::toggle(p, tag);
                    }
                    target->refresh();
                });
                tagMenu->setItemChecked(index, all);
            }
            if (editTags) {
                tagMenu->addSeparator();
                tagMenu->addItem(tr("Edit Tags…"), [editTags, paths] { editTags(paths); });
            }
            rows = true;
        }
    }
    separator(model.action("properties").visible);
    item("properties", true);
    return menu;
}

} // namespace fm
