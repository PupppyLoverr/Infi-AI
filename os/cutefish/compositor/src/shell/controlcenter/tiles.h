// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_CONTROLCENTER_TILES_H_
#define CUTEFISH_SHELL_CONTROLCENTER_TILES_H_

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "shell/controlcenter/control_center_services.h"
#include "ui/icon.h"
#include "ui/view.h"

namespace cutefish::ui {
class Animation;
class ImageView;
class Label;
} // namespace cutefish::ui

namespace cutefish::shell {

class SvgIcon : public ui::View
{
public:
    void setFile(std::string file);
    void setTint(std::optional<ui::Color> tint);

protected:
    void paint(ui::Painter &painter) override;

private:
    std::string m_file;
    std::optional<ui::Color> m_tint;
};

class DetailChevron : public ui::Icon
{
public:
    static constexpr double kSize = 12;

    DetailChevron();
    ~DetailChevron() override;

    void setShown(bool shown);

private:
    std::unique_ptr<ui::Animation> m_fade;
    double m_from = 0;
    double m_to = 0;
};

class CardItem : public ui::View
{
public:
    static constexpr double kPlateSize = 40;
    static constexpr double kIconSize = 16;
    static constexpr double kHeight = 70;

    explicit CardItem(bool round = false);
    ~CardItem() override;

    void setArtwork(std::string name);
    void setGlyph(std::string name);
    void setChecked(bool checked);
    bool isChecked() const { return m_checked; }
    void setTitle(std::string title);
    void setStatus(std::string status);
    void setHasDetail(bool detail);
    void setGrouped(bool grouped) { m_grouped = grouped; requestPaint(); }
    bool hasDetail() const { return m_hasDetail; }
    // In the card's coordinates.
    ui::RectF plateRect() const;
    DetailChevron *chevron() const { return m_chevron; }

    std::function<void()> onClicked;
    std::function<void()> onDetail;

    ui::SizeF sizeHint() const override { return {0, kHeight}; }
    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return isEnabled(); }

protected:
    void layout() override;
    void paint(ui::Painter &painter) override;
    void hoverChanged() override;
    void focusIn(ui::FocusReason) override;
    void focusOut() override;
    void enabledChanged() override;
    bool keyPress(const ui::KeyEvent &event) override;
    bool keyRelease(const ui::KeyEvent &event) override;
    void pointerPress(const ui::PointerEvent &event) override;
    void pointerRelease(const ui::PointerEvent &event) override;

private:
    void updateIcon();
    bool onPlate(const ui::PointF &point) const;

    std::string m_artwork;
    bool m_checked = false;
    bool m_pressed = false;
    bool m_keyPressed = false;
    bool m_grouped = false;
    bool m_hasDetail = false;
    bool m_platePressed = false;
    bool m_round;
    SvgIcon *m_svg;
    ui::Icon *m_glyph;
    DetailChevron *m_chevron;
    ui::Label *m_title;
    ui::Label *m_status;
};

class IconButton : public ui::View
{
public:
    explicit IconButton(bool glass = false);

    void setFile(std::string file);
    void setGlyph(std::string name);
    void setText(std::string text);
    void setHighlighted(bool highlighted);
    void setGrouped(bool grouped) { m_grouped = grouped; requestPaint(); }
    double textWidth() const;
    void setSurfaceColor(ui::Color color);

    std::function<void()> onClicked;

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

protected:
    void layout() override;
    void paint(ui::Painter &painter) override;
    void hoverChanged() override;
    void focusIn(ui::FocusReason) override;
    void focusOut() override;
    bool keyPress(const ui::KeyEvent &event) override;
    bool keyRelease(const ui::KeyEvent &event) override;
    void enabledChanged() override;
    void pointerPress(const ui::PointerEvent &event) override;
    void pointerMove(const ui::PointerEvent &event) override;
    void pointerRelease(const ui::PointerEvent &event) override;

private:
    SvgIcon *m_icon;
    ui::Icon *m_glyph = nullptr;
    ui::Label *m_label = nullptr;
    ui::Color m_surface;
    bool m_glass;
    bool m_highlighted = false;
    bool m_pressed = false;
    bool m_keyPressed = false;
    bool m_grouped = false;
    bool m_inside = false;
};

class MediaTile : public ui::View
{
public:
    static constexpr double kHeight = 150;
    static constexpr double kRadius = 18;

    MediaTile();

    void setState(const MediaState &state);
    IconButton *previousButton() const { return m_previous; }
    IconButton *playButton() const { return m_play; }
    IconButton *nextButton() const { return m_next; }

    std::function<void()> onPrevious;
    std::function<void()> onPlay;
    std::function<void()> onPause;
    std::function<void()> onNext;

    ui::SizeF sizeHint() const override { return {0, kHeight}; }

protected:
    void layout() override;
    void paint(ui::Painter &painter) override;

private:
    void updateArtwork();

    MediaState m_state;
    ui::ImageView *m_art;
    ui::Label *m_title;
    ui::Label *m_artist;
    IconButton *m_previous;
    IconButton *m_play;
    IconButton *m_next;
    bool m_artReady = false;
};

class DeviceUsersTile : public ui::View
{
public:
    static constexpr double kIconSize = 20;

    DeviceUsersTile();

    void setUsers(const std::vector<DeviceUser> &users);
    const std::vector<DeviceUser> &users() const { return m_users; }
    void retranslate();

    double heightForWidth(double width) const override;
    ui::SizeF sizeHint() const override { return {0, heightForWidth(0)}; }

protected:
    void layout() override;
    void paint(ui::Painter &painter) override;

private:
    static constexpr double kSlotSize = 28;
    struct Row {
        ui::View *icon;
        ui::Label *sentence;
        ui::Color dot;
    };

    double sentenceWidth(double width) const;
    double rowHeight(const Row &row, double width) const;
    double inset() const;

    std::vector<DeviceUser> m_users;
    std::vector<Row> m_rows;
};

std::string deviceUsageText(const DeviceUser &user);

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_CONTROLCENTER_TILES_H_
