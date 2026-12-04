// SPDX-License-Identifier: BSD-3-Clause
// nexiloop (W04-W06): the floating bar at the foot of a Files window, after ref-27:
// "Tags" and "Drag and Collect" buttons over a row of tag chips. A chip opens the tag as a tab
// (W05); "Tags" with files selected tags them; "Drag and Collect" shows the Collect panel,
// which is the island shelf (~/.local/share/nexiloop/shelf.json, the same list both ways).
#pragma once

#include "base/signal.h"
#include "core/common.h"

#include "ui/drag.h"
#include "ui/view.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cutefish::ui {
class Label;
class Menu;
}

namespace fm {

namespace shelf {
std::string file();
std::vector<std::string> read();
void write(const std::vector<std::string>& paths);
// Appends the paths not already there; true when the list changed.
bool add(const std::vector<std::string>& paths);
void remove(const std::string& path);
}

// The default tags of ref-27, in its order (tags::named() until the user changes the list).
const std::vector<std::string>& defaultTags();

class NewTagDialog;

class CollectPanel;

class TagBar : public ui::View
{
public:
    TagBar();
    ~TagBar() override;

    static constexpr double kHeight = 84;

    // The tag whose tab is current (its chip is drawn selected), or empty.
    void setCurrentTag(const std::string& tag);
    void setCollectOpen(bool open);
    bool collectOpen() const { return m_collectOpen; }

    std::function<void(const std::string& tag)> onTagClicked;
    // The selection's paths; with none, "Tags" opens the tag tab of the first tag.
    std::function<std::vector<std::string>()> selectedPaths;
    std::function<void(const std::string& message)> notify;
    std::function<void(bool open)> onCollectToggled;

    // The chips again from tags::named() (the list changed).
    void reloadTags();

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override;
    void paint(ui::Painter& painter) override;
    void pointerMove(const ui::PointerEvent& event) override;
    void hoverMove(const ui::PointerEvent& event) override { pointerMove(event); }
    void pointerLeave() override;
    void pointerPress(const ui::PointerEvent& event) override;
    void pointerRelease(const ui::PointerEvent& event) override;

private:
    int hitAt(ui::PointF point) const;
    void showTagMenu(ui::PointF position);

    struct Chip
    {
        std::string tag;
        ui::Label* label;
        ui::RectF rect;
    };
    ui::Label* m_tagsLabel;
    ui::Label* m_collectLabel;
    ui::RectF m_tagsRect;
    ui::RectF m_collectRect;
    std::vector<Chip> m_chips;
    std::string m_current;
    bool m_collectOpen = false;
    int m_hovered = -1;
    int m_pressed = -1;
    std::unique_ptr<ui::Menu> m_menu;
    std::unique_ptr<NewTagDialog> m_newTag;
    cutefish::base::Subscription m_namedChanged;
    void askNewTag();
};

// The Collect panel: the shelf's files, a drop zone for more, "Clear" and per-row remove.
class CollectPanel : public ui::View
{
public:
    CollectPanel();
    ~CollectPanel() override;

    static constexpr double kWidth = 260;
    void reload();
    double preferredHeight() const;

    std::function<void(const std::string& path)> onOpen;

    bool acceptsPointer() const override { return true; }
    bool canDrop(const ui::DropOffer& offer) const override;
    void dragEnter(const ui::DragEvent& event) override;
    uint32_t dragUpdate(const ui::DragEvent& event) override;
    void dragLeave() override;
    uint32_t drop(const ui::DragEvent& event) override;

protected:
    void layout() override;
    void paint(ui::Painter& painter) override;
    void pointerRelease(const ui::PointerEvent& event) override;

private:
    struct Row
    {
        std::string path;
        ui::Label* name;
        ui::RectF rect;
        ui::RectF remove;
    };
    ui::Label* m_title;
    ui::Label* m_hint;
    ui::Label* m_clear;
    ui::RectF m_clearRect;
    std::vector<Row> m_rows;
    std::vector<std::string> m_dropUrls;
    bool m_dropping = false;
    long long m_stamp = -1;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace fm
