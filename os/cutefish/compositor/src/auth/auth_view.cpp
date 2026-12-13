// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <pwd.h>
#include <sys/stat.h>
#include "auth/auth_view.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include <xkbcommon/xkbcommon-keysyms.h>

#include "auth/auth_controller.h"
#include "auth/lock_media_scene.h"
#include "shell/island/island_kit.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/desktopwidgets/desktop_widgets.h"
#include "base/json.h"
#include "base/i18n.h"
#include "base/locale.h"
#include "cutefish/accounts/account_picture.h"
#include "ui/animation.h"
#include "ui/application.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/cell_layout.h"
#include "ui/styled_label.h"
#include "ui/text_field.h"
#include "ui/window.h"

using cutefish::i18n::tr;

namespace cutefish::auth {

namespace {

using ui::rounding::centeredStart;

constexpr ui::Color kWhite {255, 255, 255, 255};
constexpr ui::Color kBlack {0, 0, 0, 255};
constexpr double kTimeLetterSpacing = 3.5;

ui::Color white(double alpha)
{
    return kWhite.withAlpha(alpha);
}

ui::Color mix(ui::Color from, ui::Color to, double t)
{
    const auto channel = [t](uint8_t a, uint8_t b) {
        return uint8_t(std::lround(a + (double(b) - a) * t));
    };
    return {channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b),
            channel(from.a, to.a)};
}

template<typename T>
class Behavior
{
public:
    Behavior(ui::Window *window, int milliseconds, ui::Animation::Easing easing,
             std::function<T(T, T, double)> interpolate, std::function<void()> changed)
        : m_animation(window)
        , m_interpolate(std::move(interpolate))
        , m_changed(std::move(changed))
    {
        m_animation.setDuration(std::chrono::milliseconds(milliseconds));
        m_animation.setEasing(easing);
        m_animation.onUpdate = [this](double t) {
            m_value = m_interpolate(m_from, m_to, t);
            m_changed();
        };
    }

    T value() const { return m_value; }

    void setTarget(T target)
    {
        if (!m_initialized) {
            m_initialized = true;
            m_value = m_to = target;
            m_changed();
            return;
        }
        if (target == m_to)
            return;
        m_from = m_value;
        m_to = target;
        m_animation.stop();
        m_animation.start();
    }

    // Without animating, as for a change nobody sees.
    void setValue(T value)
    {
        m_initialized = true;
        m_animation.stop();
        m_value = m_to = value;
        m_changed();
    }

private:
    ui::Animation m_animation;
    std::function<T(T, T, double)> m_interpolate;
    std::function<void()> m_changed;
    bool m_initialized = false;
    T m_value {};
    T m_from {};
    T m_to {};
};

using ColorBehavior = Behavior<ui::Color>;
using NumberBehavior = Behavior<double>;

std::function<ui::Color(ui::Color, ui::Color, double)> colorInterpolation()
{
    return mix;
}

std::function<double(double, double, double)> numberInterpolation()
{
    return [](double from, double to, double t) { return from + (to - from) * t; };
}

// Snapped to device pixels, with a border of whole device pixels inside the outline.
void drawPanelRect(ui::Painter &painter, const ui::RectF &rect, double radius, ui::Color fill,
                   double border = 0, ui::Color borderColor = {})
{
    painter.drawRoundedRect(rect, {radius, 0, ui::Corners::Circular}, fill, border, borderColor);
}

} // namespace

class RaisedLabel final : public ui::StyledLabel
{
public:
    RaisedLabel(double size, int weight, ui::Color color, ui::Color styleColor)
    {
        setFontSize(size);
        setWeight(weight);
        setColor(color);
        setStyle(Style::Raised, styleColor);
        setElide(Elide::None);
        setFadesWhenDisabled(false);
    }

    void setElidedCentred()
    {
        setElide(Elide::Right);
        setTextAlignment(TextAlignment::Center);
    }
};

class Clickable : public ui::View
{
public:
    bool acceptsPointer() const override { return true; }
    bool containsMouse() const { return m_hovered; }
    bool isPressed() const { return m_pressed; }

    std::function<void()> onClicked;
    std::function<void()> onHoverChanged;
    std::function<void()> onPressedChanged;

protected:
    void pointerEnter() override { setHovered(true); }
    void pointerLeave() override { setHovered(false); }
    void enabledChanged() override
    {
        if (!isEnabled()) {
            setHovered(false);
            setPressed(false);
        }
    }
    void pointerPress(const ui::PointerEvent &event) override
    {
        setPressed(event.button == ui::MouseButton::Left);
    }
    void pointerRelease(const ui::PointerEvent &event) override
    {
        const bool clicked = m_pressed && localRect().contains(event.position);
        setPressed(false);
        if (clicked && onClicked)
            onClicked();
    }

private:
    void setPressed(bool pressed)
    {
        if (pressed == m_pressed)
            return;
        m_pressed = pressed;
        if (onPressedChanged)
            onPressedChanged();
    }

    void setHovered(bool hovered)
    {
        if (hovered == m_hovered)
            return;
        m_hovered = hovered;
        if (onHoverChanged)
            onHoverChanged();
    }

    bool m_hovered = false;
    bool m_pressed = false;
};

class Avatar final : public Clickable
{
public:
    static constexpr double kSize = 64;

    explicit Avatar(ui::Window *window)
        : m_hover(window, 140, ui::Animation::Easing::Linear, numberInterpolation(), [this] {
            m_overlay->requestPaint();
        })
    {
        m_disc = addChild<Disc>();
        m_picture = addChild<ui::ImageView>();
        m_picture->setFillMode(ui::ImageView::FillMode::PreserveAspectCrop);
        m_picture->setCornerRadius(kSize / 2);
        m_overlay = addChild<SwapOverlay>(this);
        onHoverChanged = [this] { updateHover(); };
        m_hover.setTarget(0);
    }

    void setUser(const std::string &userName, const std::string &icon)
    {
        m_disc->setColor(ui::Color::rgb(accounts::pictureColor(userName)));
        m_picture->setSource(icon);
    }

    void setSwappable(bool swappable)
    {
        if (swappable == m_swappable)
            return;
        m_swappable = swappable;
        setCursorShape(swappable ? ui::CursorShape::Pointer : ui::CursorShape::Default);
        updateHover();
    }

    bool acceptsPointer() const override { return m_swappable; }

    ui::SizeF sizeHint() const override { return {kSize, kSize}; }

protected:
    void layout() override
    {
        const ui::RectF rect = localRect();
        m_disc->setGeometry(rect);
        m_picture->setGeometry(rect);
        m_overlay->setGeometry(rect);
    }

private:
    class Disc final : public ui::View
    {
    public:
        void setColor(ui::Color color)
        {
            if (color == m_color)
                return;
            m_color = color;
            requestPaint();
        }

    protected:
        void paint(ui::Painter &painter) override
        {
            drawPanelRect(painter, localRect(), geometry().width / 2, m_color);
        }

    private:
        ui::Color m_color;
    };

    class SwapOverlay final : public ui::View
    {
    public:
        explicit SwapOverlay(Avatar *avatar)
            : m_avatar(avatar)
        {
        }

    protected:
        void paint(ui::Painter &painter) override
        {
            const double t = m_avatar->m_hover.value();
            if (t <= 0)
                return;
            drawPanelRect(painter, localRect(), geometry().width / 2, kBlack.withAlpha(0.35 * t));
            const double x = centeredStart(geometry().width, 24);
            const double y = centeredStart(geometry().height, 24);
            ui::Path arrows;
            arrows.moveTo({x + 20.5, y + 14.99});
            arrows.lineTo({x + 15.49, y + 20.01});
            arrows.moveTo({x + 3.5, y + 14.99});
            arrows.lineTo({x + 20.5, y + 14.99});
            arrows.moveTo({x + 3.5, y + 9.01});
            arrows.lineTo({x + 8.51, y + 3.99});
            arrows.moveTo({x + 20.5, y + 9.01});
            arrows.lineTo({x + 3.5, y + 9.01});
            painter.strokePath(arrows, white(t), 1.5, ui::LineCap::Round, ui::LineJoin::Round);
        }

    private:
        Avatar *m_avatar;
    };

    void updateHover()
    {
        m_hover.setTarget(m_swappable && containsMouse() ? 1 : 0);
    }

    NumberBehavior m_hover;
    Disc *m_disc;
    ui::ImageView *m_picture;
    SwapOverlay *m_overlay;
    bool m_swappable = false;
};

class UserView final : public ui::View
{
public:
    explicit UserView(ui::Window *window)
    {
        m_avatar = addChild<Avatar>(window);
        m_avatar->setName("user-avatar");
        m_name = addChild<RaisedLabel>(16, 600, kWhite, kBlack.withAlpha(0.3));
    }

    Avatar *avatar() const { return m_avatar; }

    void setUser(const std::string &displayName, const std::string &userName, const std::string &icon)
    {
        m_name->setText(displayName);
        m_avatar->setUser(userName, icon);
        requestLayout();
    }

    ui::SizeF sizeHint() const override
    {
        return {std::max(Avatar::kSize, m_name->sizeHint().width),
                Avatar::kSize + 10 + m_name->sizeHint().height};
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        m_avatar->setGeometry({centeredStart(width, Avatar::kSize), 0, Avatar::kSize, Avatar::kSize});
        const ui::SizeF name = m_name->sizeHint();
        m_name->setGeometry({centeredStart(width, name.width), Avatar::kSize + 10, name.width,
                             name.height});
    }

private:
    Avatar *m_avatar;
    RaisedLabel *m_name;
};

class UserTile final : public Clickable
{
public:
    static constexpr double kWidth = 96;
    static constexpr double kHalo = 6;

    UserTile(ui::Window *window, const std::string &displayName, const std::string &userName,
             const std::string &icon)
    {
        setCursorShape(ui::CursorShape::Pointer);
        m_avatar = addChild<Avatar>(window);
        m_avatar->setUser(userName, icon);
        m_name = addChild<RaisedLabel>(13, 400, kWhite, kBlack.withAlpha(0.3));
        m_name->setText(displayName);
        m_name->setElidedCentred();
        onHoverChanged = [this] { requestPaint(); };
    }

    void setCurrent(bool current)
    {
        m_current = current;
        requestPaint();
    }

    void setHighlighted(bool highlighted)
    {
        m_highlighted = highlighted;
        requestPaint();
    }

    ui::SizeF sizeHint() const override
    {
        return {kWidth, Avatar::kSize + 2 * kHalo + 6 + m_name->sizeHint().height};
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        m_avatar->setGeometry({centeredStart(width, Avatar::kSize), kHalo, Avatar::kSize, Avatar::kSize});
        const double nameHeight = m_name->sizeHint().height;
        m_name->setGeometry({0, Avatar::kSize + 2 * kHalo + 6, width, nameHeight});
    }

    void paint(ui::Painter &painter) override
    {
        const double alpha = containsMouse() || m_highlighted ? 0.24 : m_current ? 0.12 : 0;
        if (alpha <= 0)
            return;
        const double diameter = Avatar::kSize + 2 * kHalo;
        drawPanelRect(painter, {centeredStart(geometry().width, diameter), 0, diameter, diameter},
                      diameter / 2, white(alpha));
    }

private:
    Avatar *m_avatar;
    RaisedLabel *m_name;
    bool m_current = false;
    bool m_highlighted = false;
};

class UserGrid final : public ui::View
{
public:
    explicit UserGrid(ui::Window *window)
        : m_window(window)
    {
        setClickFocusOnly(true);
    }

    std::function<void(int index)> onActivated;
    std::function<void()> onCancelled;

    void setUsers(const std::vector<std::string> &names, const std::vector<std::string> &logins,
                  const std::vector<std::string> &icons)
    {
        while (!children().empty())
            takeChild(children().back().get());
        m_tiles.clear();
        for (size_t i = 0; i < names.size(); ++i) {
            auto *tile = addChild<UserTile>(m_window, names[i], i < logins.size() ? logins[i] : std::string(),
                                            i < icons.size() ? icons[i] : std::string());
            tile->setName("user-tile-" + std::to_string(i));
            tile->onClicked = [this, i] {
                if (onActivated)
                    onActivated(int(i));
            };
            m_tiles.push_back(tile);
        }
        setCurrentIndex(m_current);
        requestLayout();
    }

    void setCurrentIndex(int index)
    {
        m_current = index;
        for (size_t i = 0; i < m_tiles.size(); ++i)
            m_tiles[i]->setCurrent(int(i) == index);
    }

    void reset()
    {
        m_highlight = std::clamp(m_current, 0, std::max(0, int(m_tiles.size()) - 1));
        m_keyboard = false;
        updateHighlight();
    }

    ui::SizeF sizeFor(double width) const
    {
        const int count = int(m_tiles.size());
        if (count == 0)
            return {};
        const int columns = columnsFor(width);
        const int rows = (count + columns - 1) / columns;
        return {columns * UserTile::kWidth + (columns - 1) * kColumnGap,
                rows * tileHeight() + (rows - 1) * kRowGap};
    }

    bool acceptsFocus() const override { return true; }

protected:
    void layout() override
    {
        const int count = int(m_tiles.size());
        const int columns = columnsFor(geometry().width);
        const double height = tileHeight();
        for (int i = 0; i < count; ++i) {
            const int row = i / columns;
            const int inRow = std::min(columns, count - row * columns);
            const double rowWidth = inRow * UserTile::kWidth + (inRow - 1) * kColumnGap;
            const double x = centeredStart(geometry().width, rowWidth)
                    + (i % columns) * (UserTile::kWidth + kColumnGap);
            m_tiles[size_t(i)]->setGeometry({x, row * (height + kRowGap), UserTile::kWidth, height});
        }
    }

    bool keyPress(const ui::KeyEvent &event) override
    {
        const int count = int(m_tiles.size());
        const int columns = columnsFor(geometry().width);
        const auto move = [&](int to) {
            m_highlight = std::clamp(to, 0, std::max(0, count - 1));
            m_keyboard = true;
            updateHighlight();
        };
        switch (event.key) {
        case XKB_KEY_Left:
            move(m_highlight - 1);
            return true;
        case XKB_KEY_Right:
            move(m_highlight + 1);
            return true;
        case XKB_KEY_Up:
            move(m_highlight - columns >= 0 ? m_highlight - columns : m_highlight);
            return true;
        case XKB_KEY_Down:
            move(m_highlight + columns < count ? m_highlight + columns : m_highlight);
            return true;
        case XKB_KEY_Return:
        case XKB_KEY_KP_Enter:
            if (count > 0 && onActivated)
                onActivated(m_keyboard ? m_highlight : m_current);
            return true;
        case XKB_KEY_Escape:
            if (onCancelled)
                onCancelled();
            return true;
        default:
            return false;
        }
    }

private:
    static constexpr double kColumnGap = 8;
    static constexpr double kRowGap = 16;

    int columnsFor(double width) const
    {
        const int fit = int(std::floor((width + kColumnGap) / (UserTile::kWidth + kColumnGap)));
        return std::clamp(fit, 1, std::max(1, int(m_tiles.size())));
    }

    double tileHeight() const { return m_tiles.empty() ? 0 : m_tiles.front()->sizeHint().height; }

    void updateHighlight()
    {
        for (size_t i = 0; i < m_tiles.size(); ++i)
            m_tiles[i]->setHighlighted(m_keyboard && int(i) == m_highlight);
    }

    ui::Window *m_window;
    std::vector<UserTile *> m_tiles;
    int m_current = -1;
    int m_highlight = 0;
    bool m_keyboard = false;
};

class ChoiceMenu final : public ui::View
{
public:
    // The list goes on `layer`, over everything else in the panel.
    ChoiceMenu(const std::string &name, ui::View *layer)
    {
        setName(name);
        m_button = addChild<Button>(this);
        m_button->setName(name + "-button");
        m_popup = layer->addChild<Popup>(this);
        m_popup->setName(name + "-list");
        m_popup->setVisible(false);
    }

    std::function<void(int index)> onActivated;

    void placeList()
    {
        m_popup->place();
    }

    void setNames(const std::vector<std::string> &names)
    {
        m_names = names;
        m_popup->rebuild();
        m_button->setCurrent(currentName());
        requestLayout();
    }

    void setCurrentIndex(int index)
    {
        m_current = index;
        m_popup->rebuild();
        m_button->setCurrent(currentName());
        requestLayout();
    }

    void setOpen(bool open)
    {
        if (open == m_open)
            return;
        m_open = open;
        m_popup->setVisible(open && isVisible());
        m_button->requestPaint();
    }

    void pressedAt(ui::PointF windowPosition)
    {
        if (!m_open)
            return;
        const auto inside = [&](const ui::View *view) {
            const ui::PointF local = view->mapFromWindow(windowPosition);
            return view->isVisible() && view->localRect().contains(local);
        };
        if (!inside(m_button) && !inside(m_popup))
            setOpen(false);
    }

    void setMenuEnabled(bool enabled)
    {
        setEnabled(enabled);
        if (!enabled)
            setOpen(false);
    }

    void setMenuVisible(bool visible)
    {
        setVisible(visible);
        m_popup->setVisible(visible && m_open);
    }

    ui::SizeF sizeHint() const override { return {std::max(m_button->sizeHint().width, 120.0), 30}; }

protected:
    void layout() override
    {
        const ui::SizeF button = m_button->sizeHint();
        m_button->setGeometry({centeredStart(geometry().width, button.width), 0, button.width, 30});
        m_popup->place();
    }

private:
    class Button final : public Clickable
    {
    public:
        explicit Button(ChoiceMenu *menu)
            : m_menu(menu)
        {
            m_label = addChild<ui::Label>();
            m_label->setFontSize(13);
            m_label->setColor(kWhite);
            m_label->setElide(ui::Label::Elide::None);
            m_label->setFadesWhenDisabled(false);
            onHoverChanged = [this] { requestPaint(); };
            onClicked = [this] {
                if (!m_menu->m_open) {
                    const double bottom = m_menu->mapToWindow({0, m_menu->geometry().height}).y;
                    const ui::View *root = m_menu;
                    while (root->parent())
                        root = root->parent();
                    m_menu->m_upward =
                            bottom + m_menu->m_popup->sizeHint().height + 6 > root->geometry().height;
                }
                m_menu->setOpen(!m_menu->m_open);
                m_menu->requestLayout();
            };
        }

        void setCurrent(const std::string &name)
        {
            m_label->setText(name);
            requestLayout();
        }

        ui::SizeF sizeHint() const override { return {m_label->sizeHint().width + 28, 30}; }

    protected:
        void layout() override
        {
            const ui::SizeF label = m_label->sizeHint();
            m_label->setGeometry({centeredStart(geometry().width, label.width),
                                  centeredStart(geometry().height, label.height), label.width,
                                  label.height});
        }

        void paint(ui::Painter &painter) override
        {
            drawPanelRect(painter, localRect(), geometry().height / 2,
                          white(containsMouse() || m_menu->m_open ? 0.24 : 0.16));
        }

    private:
        ChoiceMenu *m_menu;
        ui::Label *m_label;
    };

    class Entry final : public Clickable
    {
    public:
        Entry(const std::string &name, bool current)
        {
            m_label = addChild<ui::Label>();
            m_label->setText(name);
            m_label->setFontSize(13);
            m_label->setWeight(current ? 600 : 400);
            m_label->setColor(kWhite);
            m_label->setElide(ui::Label::Elide::None);
            onHoverChanged = [this] { requestPaint(); };
        }

    protected:
        void layout() override
        {
            const ui::SizeF label = m_label->sizeHint();
            m_label->setGeometry({12, centeredStart(geometry().height, label.height), label.width,
                                  label.height});
        }

        void paint(ui::Painter &painter) override
        {
            if (containsMouse())
                drawPanelRect(painter, localRect(), 8, white(0.16));
        }

    private:
        ui::Label *m_label;
    };

    class Popup final : public ui::View
    {
    public:
        explicit Popup(ChoiceMenu *menu)
            : m_menu(menu)
        {
        }

        void rebuild()
        {
            while (!children().empty())
                takeChild(children().back().get());
            double widest = 0;
            for (const std::string &name : m_menu->m_names) {
                ui::Label measure;
                measure.setTextLayoutMode(textLayoutMode());
                measure.setText(name);
                measure.setFontSize(13);
                measure.setWeight(600);
                widest = std::max(widest, measure.sizeHint().width);
            }
            m_entryWidth = std::max(160.0, std::ceil(widest) + 24);
            for (size_t i = 0; i < m_menu->m_names.size(); ++i) {
                auto *entry = addChild<Entry>(m_menu->m_names[i], int(i) == m_menu->m_current);
                entry->onClicked = [this, i] {
                    m_menu->setOpen(false);
                    if (m_menu->onActivated)
                        m_menu->onActivated(int(i));
                };
            }
            requestLayout();
        }

        ui::SizeF sizeHint() const override
        {
            return {m_entryWidth + 12, 30.0 * double(m_menu->m_names.size()) + 12};
        }

        // In the coordinates of the layer the list is on.
        void place()
        {
            const ui::SizeF size = sizeHint();
            const double menuWidth = m_menu->geometry().width;
            const ui::PointF origin = parent()->mapFromWindow(m_menu->mapToWindow({0, 0}));
            const double y = m_menu->m_upward ? -size.height - 6 : m_menu->geometry().height + 6;
            setGeometry({origin.x + centeredStart(menuWidth, size.width), origin.y + y, size.width,
                         size.height});
        }

        bool acceptsPointer() const override { return true; }

    protected:
        void layout() override
        {
            const double listHeight = 30.0 * double(children().size());
            const double x = centeredStart(geometry().width, m_entryWidth);
            const double top = centeredStart(geometry().height, listHeight);
            for (size_t i = 0; i < children().size(); ++i)
                children()[i]->setGeometry({x, top + 30.0 * double(i), m_entryWidth, 30});
        }

        void paint(ui::Painter &painter) override
        {
            drawPanelRect(painter, localRect(), 12, kBlack.withAlpha(0.55));
        }

    private:
        ChoiceMenu *m_menu;
        double m_entryWidth = 160;
    };

    std::string currentName() const
    {
        return m_current >= 0 && m_current < int(m_names.size()) ? m_names[size_t(m_current)]
                                                                 : std::string();
    }

    Button *m_button;
    Popup *m_popup;
    std::vector<std::string> m_names;
    int m_current = -1;
    bool m_open = false;
    bool m_upward = false;
};

// No clipboard and no undo: each would be a copy of the credential.
class PasswordInput final : public ui::TextField
{
public:
    PasswordInput()
    {
        setFrameVisible(false);
        setTextMargins(0, 0);
        setFadesWhenDisabled(false);
        setEchoMode(EchoMode::Password);
        setPasswordCharacter("\u2022");
        setFontFamily("DejaVu Sans Mono");
        setFontSize(13);
        setSelectionColors(white(0.35), kWhite);
        setCaretWidth(2);
        setClipboardEnabled(false);
        setContextMenuEnabled(false);
        updateColor();
    }

    void updateColor() { setTextColor(isEnabled() ? kWhite : white(0.45)); }

protected:
    void enabledChanged() override
    {
        ui::TextField::enabledChanged();
        updateColor();
    }

    bool keyPress(const ui::KeyEvent &event) override
    {
        switch (event.key) {
        case XKB_KEY_XF86Copy:
        case XKB_KEY_XF86Cut:
        case XKB_KEY_XF86Paste:
            return true;
        case XKB_KEY_Insert:
            if (event.modifiers & (ui::ControlModifier | ui::ShiftModifier))
                return true;
            break;
        default:
            break;
        }
        return ui::TextField::keyPress(event);
    }
};

class NameInput final : public ui::TextField
{
public:
    NameInput()
    {
        setFrameVisible(false);
        setTextMargins(0, 0);
        setFadesWhenDisabled(false);
        setFontSize(12);
        setTextColor(kWhite);
        setSelectionColors(white(0.35), kWhite);
        setCaretWidth(2);
        setContextMenuEnabled(false);
    }
};

class UserNameField final : public ui::View
{
public:
    UserNameField()
    {
        m_placeholder = addChild<ui::Label>();
        m_placeholder->setText(tr("User name"));
        m_placeholder->setFontSize(12);
        m_placeholder->setColor(ui::Color::fromArgb(0xaaffffff));
        m_placeholder->setElide(ui::Label::Elide::None);
        m_input = addChild<NameInput>();
        m_input->onTextChanged = [this] { m_placeholder->setVisible(m_input->text().empty()); };
    }

    NameInput *input() const { return m_input; }

    void retranslate()
    {
        m_placeholder->setText(tr("User name"));
        requestLayout();
    }

    ui::SizeF sizeHint() const override { return {0, 40}; }

protected:
    void layout() override
    {
        const ui::RectF inner {10, 10, geometry().width - 20, geometry().height - 20};
        m_input->setGeometry({inner.x, inner.y, inner.width, m_input->sizeHint().height});
        const ui::SizeF placeholder = m_placeholder->sizeHint();
        m_placeholder->setGeometry({inner.x + centeredStart(inner.width, placeholder.width),
                                    inner.y + centeredStart(inner.height, placeholder.height),
                                    placeholder.width, placeholder.height});
    }

    void paint(ui::Painter &painter) override
    {
        drawPanelRect(painter, localRect(), 20, white(0.16));
    }

private:
    ui::Label *m_placeholder;
    NameInput *m_input;
};

class PasswordField final : public ui::View
{
public:
    explicit PasswordField(ui::Window *window)
        : m_fill(window, 140, ui::Animation::Easing::Linear, colorInterpolation(),
                 [this] { m_pill->requestPaint(); })
        , m_border(window, 140, ui::Animation::Easing::Linear, colorInterpolation(),
                   [this] { m_pill->requestPaint(); })
        , m_reveal(window, 180, ui::Animation::Easing::OutCubic, numberInterpolation(), [this] {
            m_pill->setOpacity(m_reveal.value());
            m_caption->setOpacity(1 - m_reveal.value());
            // Over the input, so it must not take the pointer once gone.
            m_caption->setVisible(m_reveal.value() < 1);
        })
        , m_shake(window)
    {
        m_pill = addChild<Pill>(this);
        m_prompt = m_pill->addChild<ui::Label>();
        m_prompt->setFontSize(13);
        m_prompt->setColor(white(0.72));
        // The pill is sized for a password, not a sentence: a long prompt ends
        // in an ellipsis inside the field instead of running past its edge.
        m_prompt->setElide(ui::Label::Elide::Right);
        m_prompt->setFadesWhenDisabled(false);
        m_input = m_pill->addChild<PasswordInput>();
        m_input->onTextChanged = [this] { update(); };
        m_input->onTextEdited = [this] {
            if (onEdited)
                onEdited();
        };
        m_input->onAccepted = [this] {
            if (m_input->text().empty() || !onAccepted)
                return;
            onAccepted(m_input->text());
        };
        m_go = m_pill->addChild<GoButton>(window, this);
        m_caption = addChild<RaisedLabel>(13, 400, white(0.76), kBlack.withAlpha(0.35));
        m_caption->setName("fingerprint-caption");
        m_caption->setElidedCentred();
        m_cover = addChild<Clickable>();
        m_cover->onClicked = [this] {
            if (onRevealRequested)
                onRevealRequested();
        };

        m_shake.setDuration(std::chrono::milliseconds(400));
        m_shake.setEasing(ui::Animation::Easing::Linear);
        m_shake.onUpdate = [this](double t) { setShakeOffset(shakeAt(t * 400)); };
        m_shake.onFinished = [this] { setShakeOffset(0); };
    }

    std::function<void(const std::string &password)> onAccepted;
    std::function<void()> onEdited;
    std::function<void()> onRevealRequested;

    PasswordInput *input() const { return m_input; }

    // Held back until it is asked for: the pill gives its slot to the caption,
    // so nothing around it moves, and the input keeps the keyboard so the
    // first key typed is not lost. The first call sets the state at once.
    void setCollapsed(bool collapsed, bool animated)
    {
        m_cover->setVisible(collapsed);
        if (animated)
            m_reveal.setTarget(collapsed ? 0 : 1);
        else
            m_reveal.setValue(collapsed ? 0 : 1);
    }

    void setCaption(const std::string &text)
    {
        m_caption->setText(text);
        requestLayout();
    }

    double revealOpacity() const { return m_reveal.value(); }

    void setPlaceholder(const std::string &text)
    {
        m_prompt->setText(text);
        m_pill->requestLayout();
    }

    void setFieldEnabled(bool enabled)
    {
        m_input->setEnabled(enabled);
        m_enabled = enabled;
        update();
    }

    void setKeyboardFocused(bool focused)
    {
        m_keyboardFocused = focused;
        update();
    }

    void clear()
    {
        m_input->setText({});
        update();
    }

    void shake()
    {
        m_shakeFrom = m_shakeOffset;
        m_shake.stop();
        m_shake.start();
    }

    ui::RectF pillRect() const { return m_pill->geometry(); }

    void update()
    {
        const bool focused = m_input->hasFocus() && m_keyboardFocused;
        m_fill.setTarget(white(!m_enabled ? 0.12 : focused ? 0.26 : 0.20));
        m_border.setTarget(white(!m_enabled ? 0.16 : focused ? 0.50 : 0.32));
        m_prompt->setVisible(m_input->text().empty());
        m_go->update();
    }

    ui::SizeF sizeHint() const override { return {0, 32}; }

protected:
    void layout() override
    {
        const ui::RectF rect = localRect();
        m_pill->setGeometry({rect.x + m_shakeOffset, rect.y, rect.width, rect.height});
        const ui::SizeF prompt = m_prompt->sizeHint();
        // The text stops where the input stops, before the button.
        const double promptSpace = std::max(0.0, rect.width - 14.0 - 40.0);
        m_prompt->setGeometry({14, centeredStart(rect.height, prompt.height),
                               std::min(prompt.width, promptSpace), prompt.height});
        m_input->setGeometry({14, 0, rect.width - 14 - 40, rect.height});
        m_go->setGeometry({rect.width - 4 - 24, centeredStart(rect.height, 24), 24, 24});
        const double caption = m_caption->sizeHint().height;
        m_caption->setGeometry({rect.x, rect.y + centeredStart(rect.height, caption), rect.width, caption});
        m_cover->setGeometry(rect);
    }

private:
    class Pill final : public ui::View
    {
    public:
        explicit Pill(PasswordField *field)
            : m_field(field)
        {
        }

    protected:
        void paint(ui::Painter &painter) override
        {
            const double border = std::max(1.0, std::floor(painter.scale() + 1e-3)) / painter.scale();
            drawPanelRect(painter, localRect(), geometry().height / 2, m_field->m_fill.value(),
                          border, m_field->m_border.value());
        }

    private:
        PasswordField *m_field;
    };

    class GoButton final : public Clickable
    {
    public:
        GoButton(ui::Window *window, PasswordField *field)
            : m_field(field)
            , m_opacity(window, 140, ui::Animation::Easing::Linear, numberInterpolation(), [this] {
                setOpacity(m_opacity.value());
                setVisible(m_opacity.value() > 0);
            })
        {
            onHoverChanged = [this] { update(); };
            onPressedChanged = [this] { update(); };
            onClicked = [this] { m_field->m_input->onAccepted(); };
        }

        void update()
        {
            const bool active = m_field->m_enabled && !m_field->m_input->text().empty();
            setEnabled(active);
            const bool hovered = containsMouse() && active;
            m_color = white(hovered && isPressed() ? 0.14 : hovered ? 0.32 : 0.22);
            requestPaint();
            m_opacity.setTarget(active ? 1 : 0.35);
        }

    protected:
        void paint(ui::Painter &painter) override
        {
            drawPanelRect(painter, localRect(), geometry().width / 2, m_color);
            const double cx = geometry().width / 2;
            const double cy = geometry().height / 2;
            ui::Path arrow;
            arrow.moveTo({cx - 4, cy});
            arrow.lineTo({cx + 4, cy});
            arrow.moveTo({cx + 1, cy - 3});
            arrow.lineTo({cx + 4, cy});
            arrow.lineTo({cx + 1, cy + 3});
            painter.strokePath(arrow, kWhite, 1.5, ui::LineCap::Round, ui::LineJoin::Round);
        }

    private:
        PasswordField *m_field;
        ui::Color m_color = white(0.22);
        NumberBehavior m_opacity;
    };

    double shakeAt(double milliseconds) const
    {
        const bool first = milliseconds < 200;
        const double t = first ? milliseconds : milliseconds - 200;
        const double start = first ? m_shakeFrom : 0;
        const auto outQuad = [](double x) { return 1 - (1 - x) * (1 - x); };
        const auto inQuad = [](double x) { return x * x; };
        const auto inOutQuad = [](double x) {
            return x < 0.5 ? 2 * x * x : 1 - std::pow(-2 * x + 2, 2) / 2;
        };
        if (t < 50)
            return start + (-8 - start) * outQuad(t / 50);
        if (t < 150)
            return -8 + 16 * inOutQuad((t - 50) / 100);
        return 8 - 8 * inQuad(std::min(1.0, (t - 150) / 50));
    }

    void setShakeOffset(double offset)
    {
        if (offset == m_shakeOffset)
            return;
        m_shakeOffset = offset;
        requestLayout();
    }

    Pill *m_pill = nullptr;
    ui::Label *m_prompt = nullptr;
    PasswordInput *m_input = nullptr;
    GoButton *m_go = nullptr;
    RaisedLabel *m_caption = nullptr;
    Clickable *m_cover = nullptr;
    ColorBehavior m_fill;
    ColorBehavior m_border;
    NumberBehavior m_reveal;
    ui::Animation m_shake;
    double m_shakeOffset = 0;
    double m_shakeFrom = 0;
    bool m_enabled = true;
    bool m_keyboardFocused = false;
};

// The Glass Card layout's plate behind the avatar, name and field: a dark veil
// with a light rim, like the discs over the music art.
class GlassCard final : public ui::View
{
protected:
    void paint(ui::Painter &painter) override
    {
        drawPanelRect(painter, localRect(), 30, kBlack.withAlpha(0.30), 1, white(0.24));
        const ui::RectF sheen {1, 1, localRect().width - 2, localRect().height * 0.5};
        painter.drawRoundedRect(sheen, {29, 0, ui::Corners::Circular}, white(0.05), 0, {});
    }
};

class ErrorLabel final : public ui::View
{
public:
    explicit ErrorLabel(ui::Window *window)
        : m_opacity(window, 180, ui::Animation::Easing::OutCubic, numberInterpolation(),
                    [this] { setOpacity(m_opacity.value()); })
    {
        m_label = addChild<RaisedLabel>(13, 400, ui::Color {255, 184, 184, 255},
                                        kBlack.withAlpha(0.35));
        m_label->setElidedCentred();
        m_opacity.setTarget(0);
    }

    void setMessage(const std::string &message, bool shown)
    {
        m_label->setText(message);
        m_shown = shown && !message.empty() ? message : std::string();
        m_opacity.setTarget(shown && !message.empty() ? 1 : 0);
        requestLayout();
    }

    const std::string &shown() const { return m_shown; }

    ui::SizeF sizeHint() const override { return {0, 20}; }

protected:
    void layout() override
    {
        const double height = m_label->sizeHint().height;
        m_label->setGeometry({0, centeredStart(geometry().height, height), geometry().width, height});
    }

private:
    NumberBehavior m_opacity;
    RaisedLabel *m_label;
    std::string m_shown;
};

// The neutral counterpart of ErrorLabel, under the password field: it says the
// reader unlocks too, and a click on it asks for the field. Its row is kept
// while there is a message, shown or not, and takes no room otherwise.
class HintLabel final : public Clickable
{
public:
    explicit HintLabel(ui::Window *window)
        : m_opacity(window, 180, ui::Animation::Easing::OutCubic, numberInterpolation(),
                    [this] { setOpacity(m_opacity.value()); })
    {
        m_label = addChild<RaisedLabel>(13, 400, white(0.76), kBlack.withAlpha(0.35));
        m_label->setElidedCentred();
        m_opacity.setTarget(0);
        setVisible(false);
    }

    void setMessage(const std::string &message, bool shown, bool animated)
    {
        m_label->setText(message);
        const bool kept = !message.empty();
        if (isVisible() != kept) {
            // A row without a message would still take a gap in the column.
            setVisible(kept);
            requestLayout();
        }
        if (animated)
            m_opacity.setTarget(shown ? 1 : 0);
        else
            m_opacity.setValue(shown ? 1 : 0);
    }

    ui::SizeF sizeHint() const override { return {0, 20}; }

protected:
    void layout() override
    {
        const double height = m_label->sizeHint().height;
        m_label->setGeometry({0, centeredStart(geometry().height, height), geometry().width, height});
    }

private:
    NumberBehavior m_opacity;
    RaisedLabel *m_label;
};

class UnlockPrompt final : public ui::View
{
public:
    UnlockPrompt()
    {
        m_label = addChild<RaisedLabel>(13, 400, kWhite, kBlack.withAlpha(0.3));
        m_label->setElidedCentred();
        retranslate();
    }

    std::function<void()> onAccepted;

    void retranslate()
    {
        m_label->setText(tr("Press Enter to unlock"));
        requestLayout();
    }

    void setAvailableWidth(double width)
    {
        if (width == m_availableWidth)
            return;
        m_availableWidth = width;
        requestLayout();
    }

    ui::SizeF sizeHint() const override { return {0, 32}; }

    bool acceptsFocus() const override { return true; }

protected:
    void layout() override
    {
        const ui::SizeF label = m_label->sizeHint();
        const double width = std::max(geometry().width, std::min(std::ceil(label.width), m_availableWidth));
        m_label->setGeometry({centeredStart(geometry().width, width), centeredStart(geometry().height, label.height),
                              width, label.height});
    }

    bool keyPress(const ui::KeyEvent &event) override
    {
        if ((event.key != XKB_KEY_Return && event.key != XKB_KEY_KP_Enter) || event.repeat)
            return false;
        if (onAccepted)
            onAccepted();
        return true;
    }

private:
    RaisedLabel *m_label;
    double m_availableWidth = 0;
};

namespace {
// nexiloop: the lock layout chosen in Settings > Lock Screen, written by nexiloop-settingsd to
// ~/.config/cutefish/shell.conf [Lock] Layout (classic, depth, editorial, glance, lyrics,
// playing-next). Read each time the clock ticks, so a
// change applies on the next lock (the lockLayout IPC goes through this file).
// A [Lock] key of ~/.config/nexiloop/shell.conf (what Settings writes), then of the older
// ~/.config/cutefish/shell.conf, or the fallback.
// The user the screen is for; the login screen sets it as the user is picked.
std::string &nexiloopLockUser()
{
    static std::string user;
    return user;
}

// `key` of the [Lock] section of the ini file at `path`, or nothing.
std::string lockKeyOf(const std::string &path, const std::string &key)
{
    FILE *f = fopen(path.c_str(), "r");
    if (!f)
        return {};
    char line[512];
    bool inLock = false;
    std::string value;
    while (fgets(line, sizeof line, f)) {
        std::string l(line);
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' '))
            l.pop_back();
        if (!l.empty() && l.front() == '[') {
            inLock = l == "[Lock]";
            continue;
        }
        if (!inLock)
            continue;
        // "Key=value" or "Key = value".
        const size_t eq = l.find('=');
        if (eq == std::string::npos)
            continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        while (!k.empty() && k.back() == ' ')
            k.pop_back();
        while (!v.empty() && v.front() == ' ')
            v.erase(v.begin());
        if (k == key)
            value = v;
    }
    fclose(f);
    return value;
}

// What nexiloop-settingsd publishes for the login screen, which runs as another user and cannot
// read a home: /var/lib/nexiloop/lock-style/<user>.conf. Anyone may write in that directory, so
// only a plain small file owned by the user it is named after counts.
std::string sharedLockOption(const std::string &key)
{
    const std::string &user = nexiloopLockUser();
    if (user.empty() || user.find('/') != std::string::npos || user.front() == '.')
        return {};
    const struct passwd *entry = getpwnam(user.c_str());
    if (!entry)
        return {};
    const std::string path = "/var/lib/nexiloop/lock-style/" + user + ".conf";
    struct stat info;
    if (lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_uid != entry->pw_uid
        || info.st_size > 4096)
        return {};
    return lockKeyOf(path, key);
}

std::string nexiloopLockOption(const std::string &key, const std::string &fallback)
{
    const std::string own = shell::nexiloop::Config::instance().value("Lock/" + key);
    if (!own.empty())
        return own;
    if (const char *home = getenv("HOME")) {
        const std::string older = lockKeyOf(std::string(home) + "/.config/cutefish/shell.conf", key);
        if (!older.empty())
            return older;
    }
    const std::string shared = sharedLockOption(key);
    return shared.empty() ? fallback : shared;
}

} // namespace

std::string lockScreenOption(const std::string &key, const std::string &fallback)
{
    return nexiloopLockOption(key, fallback);
}

namespace {
std::string fileText(const std::string &path, size_t limit = 1 << 16)
{
    std::ifstream in(path);
    std::string text(limit, '\0');
    in.read(text.data(), std::streamsize(limit));
    text.resize(size_t(std::max<std::streamsize>(0, in.gcount())));
    return text;
}

// The lock screen's widget line: what is known of battery, weather, the next reminder and,
// when the music layout is off, the track. Parts with nothing to say are left out.
std::string lockGlanceLine(const LockMedia &media, bool mediaShown)
{
    std::vector<std::string> parts;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator("/sys/class/power_supply", ec)) {
        const std::string dir = entry.path().string();
        if (fileText(dir + "/type", 32).rfind("Battery", 0) != 0 || fileText(dir + "/scope", 32).rfind("Device", 0) == 0)
            continue;
        const int level = std::clamp(atoi(fileText(dir + "/capacity", 16).c_str()), 0, 100);
        const bool charging = fileText(dir + "/status", 32).rfind("Charging", 0) == 0;
        parts.push_back(std::to_string(level) + "%" + (charging ? std::string(" ") + tr("charging") : std::string()));
        break;
    }
    if (const char *home = getenv("HOME")) {
        const char *cache = getenv("XDG_CACHE_HOME");
        const std::string weather = fileText(cache && *cache ? std::string(cache) + "/nexiloop/weather.json"
                                                             : std::string(home) + "/.cache/nexiloop/weather.json");
        if (const auto report = weather.empty() ? std::nullopt : shell::parseWeather(weather))
            parts.push_back(std::to_string(int(std::lround(report->temperature))) + "\u00b0 "
                            + shell::weatherSummary(report->code));
        const auto list = base::json::Value::parse(fileText(std::string(home) + "/.local/share/nexiloop/reminders.json"));
        if (list && list->isArray()) {
            for (const base::json::Value &item : list->toArray()) {
                if (!item.isObject() || !item["text"].isString() || item["done"].toBool())
                    continue;
                std::string text = item["text"].toString();
                if (text.size() > 40) {
                    size_t cut = 40;
                    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80)
                        --cut;
                    text = text.substr(0, cut) + "\u2026";
                }
                parts.push_back(text);
                break;
            }
        }
    }
    if (!mediaShown && media.present && !media.title.empty())
        parts.push_back("\u266a " + media.title + (media.artist.empty() ? "" : " \u2013 " + media.artist));
    std::string line;
    for (const std::string &part : parts)
        line += (line.empty() ? "" : "  \u00b7  ") + part;
    return line;
}

// The layout with no music playing: classic, depth, editorial or glance.
std::string nexiloopLockLayout()
{
    const std::string layout = nexiloopLockOption("Layout", "classic");
    if (layout == "depth" || layout == "editorial" || layout == "glance" || layout == "big" || layout == "banner"
        || layout == "corner" || layout == "card")
        return layout;
    return "classic";
}

// The layout while music plays (L01, L06, L07): full-art, lyrics or playing-next; off keeps the
// no-music layout. A Layout of lyrics or playing-next (the first music layouts) still picks them.
std::string nexiloopLockMediaLayout()
{
    const std::string layout = nexiloopLockOption("Layout", "classic");
    if (layout == "lyrics" || layout == "playing-next" || layout == "full-art")
        return layout;
    const std::string media = nexiloopLockOption("MediaLayout", "full-art");
    if (media == "off" || media == "lyrics" || media == "playing-next")
        return media;
    return "full-art"; // also "depth", the plan's name for Full Art
}

bool nexiloopLockFlag(const std::string &key, bool fallback)
{
    const std::string v = nexiloopLockOption(key, fallback ? "true" : "false");
    return v == "true" || v == "1" || v == "yes" || v == "on";
}

} // namespace


namespace {
std::function<LockMedia()> &lockMediaSource()
{
    static std::function<LockMedia()> source;
    return source;
}

bool isMediaFile(const std::filesystem::path &path)
{
    static const char *kinds[] = {".mp3", ".flac", ".ogg", ".opus", ".m4a", ".aac", ".wav",
                                  ".mp4", ".mkv", ".webm", ".mov", ".avi"};
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    for (const char *kind : kinds)
        if (ext == kind)
            return true;
    return false;
}
} // namespace

void setLockMediaSource(std::function<LockMedia()> source)
{
    lockMediaSource() = std::move(source);
}

std::function<void(const std::string &, double)> &lockMediaControl()
{
    static std::function<void(const std::string &, double)> control;
    return control;
}

void setLockMediaControl(std::function<void(const std::string &command, double value)> control)
{
    lockMediaControl() = std::move(control);
}

std::vector<LyricLine> parseLyrics(const std::string &text)
{
    std::vector<LyricLine> timed, plain;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        std::vector<int64_t> stamps;
        size_t at = 0;
        while (at < line.size() && line[at] == '[') {
            const size_t close = line.find(']', at);
            if (close == std::string::npos)
                break;
            const std::string tag = line.substr(at + 1, close - at - 1);
            int minutes = 0;
            double seconds = 0;
            char colon = 0;
            std::istringstream t(tag);
            if (t >> minutes >> colon >> seconds && colon == ':' && minutes >= 0)
                stamps.push_back(int64_t((minutes * 60 + seconds) * 1e6));
            at = close + 1;
        }
        const std::string words = line.substr(at);
        if (!stamps.empty()) {
            for (int64_t stamp : stamps)
                timed.push_back({stamp, words});
        } else if (at == 0 && !words.empty()) {
            plain.push_back({0, words});
        }
    }
    if (timed.empty())
        return plain;
    std::stable_sort(timed.begin(), timed.end(),
                     [](const LyricLine &a, const LyricLine &b) { return a.atUs < b.atUs; });
    return timed;
}

size_t currentLyric(const std::vector<LyricLine> &lines, int64_t positionUs)
{
    size_t current = 0;
    for (size_t i = 0; i < lines.size(); ++i)
        if (lines[i].atUs <= positionUs)
            current = i;
    return current;
}

std::string localPathOfUrl(const std::string &url)
{
    if (url.rfind("file://", 0) != 0)
        return url.empty() || url.front() != '/' ? std::string() : url;
    std::string out;
    for (size_t i = 7; i < url.size(); ++i) {
        if (url[i] == '%' && i + 2 < url.size() && std::isxdigit((unsigned char)url[i + 1]) &&
            std::isxdigit((unsigned char)url[i + 2])) {
            out.push_back(char(std::stoi(url.substr(i + 1, 2), nullptr, 16)));
            i += 2;
        } else {
            out.push_back(url[i]);
        }
    }
    return out;
}

std::vector<LyricLine> lyricsForTrack(const std::string &url)
{
    const std::string path = localPathOfUrl(url);
    if (path.empty())
        return {};
    for (const char *ext : {".lrc", ".txt"}) {
        std::filesystem::path candidate(path);
        candidate.replace_extension(ext);
        std::ifstream file(candidate);
        if (!file)
            continue;
        std::stringstream text;
        text << file.rdbuf();
        std::vector<LyricLine> lines = parseLyrics(text.str());
        if (!lines.empty())
            return lines;
    }
    return {};
}

std::vector<std::string> playingNextInFolder(const std::string &url, size_t count)
{
    const std::string path = localPathOfUrl(url);
    std::vector<std::string> out;
    if (path.empty())
        return out;
    std::error_code error;
    const std::filesystem::path track(path);
    std::vector<std::filesystem::path> files;
    for (const auto &entry : std::filesystem::directory_iterator(track.parent_path(), error))
        if (entry.is_regular_file(error) && isMediaFile(entry.path()))
            files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    auto it = std::find(files.begin(), files.end(), track);
    if (it == files.end())
        return out;
    for (++it; it != files.end() && out.size() < count; ++it)
        out.push_back(it->stem().string());
    return out;
}

AuthScreen::AuthScreen(ui::Window *window, AuthController *controller)
    : m_window(window)
    , m_controller(controller)
{
    setName("auth-screen");
    // nexiloop lock v2: the music scene paints under everything else.
    m_scene = addChild<LockMediaScene>();
    m_scene->onLayoutPicked = [this](const std::string &layout) {
        m_mediaOverride = layout;
        tick();
    };
    m_scene->onBackgroundPressed = [this] { focusPassword(); };
    m_date = addChild<RaisedLabel>(20, 600, kWhite, kBlack.withAlpha(0.3));
    m_date->setName("date");
    m_glance = addChild<RaisedLabel>(15, 600, kWhite, kBlack.withAlpha(0.3));
    m_glance->setName("glance");
    m_glance->setOpacity(0.9);
    m_time = addChild<RaisedLabel>(84, 600, kWhite, kBlack.withAlpha(0.3));
    m_time->setName("time");
    m_time->setLetterSpacing(kTimeLetterSpacing);
    // L03: the cover's subject over the clock.
    m_depth = addChild<LockDepthLayer>(m_scene);
    m_releaseTimer.setSingleShot(true);
    m_releaseTimer.onTimeout = [this] {
        if (!m_blocked && m_scene)
            m_scene->releasePictures();
    };
    m_mediaTimer.setSingleShot(false);
    m_mediaTimer.onTimeout = [this] { updateMedia(); };

    m_card = addChild<GlassCard>();
    m_card->setName("glass-card");
    m_card->setVisible(false);
    m_pod = addChild<ui::ColumnLayout>();
    m_pod->setSpacing(18);
    // The lists are added after the column, so they open over everything in it.
    ui::View *popups = this;

    const auto centred = [](bool fill) {
        ui::LayoutHints hints;
        hints.horizontalAlignment = ui::Alignment::Center;
        hints.fillWidth = fill;
        return hints;
    };
    m_user = m_pod->addChild<UserView>(window);
    m_user->setName("user");
    m_user->setLayoutHints(centred(false));
    m_userName = m_pod->addChild<UserNameField>();
    m_userName->setName("user-name-field");
    {
        ui::LayoutHints hints;
        hints.fillWidth = true;
        m_userName->setLayoutHints(hints);
    }
    m_password = m_pod->addChild<PasswordField>(window);
    m_password->setName("password-field");
    m_password->setLayoutHints(centred(true));
    m_password->setPlaceholder(tr("Enter Password"));
    m_password->setVisible(m_controller->passwordRequired());
    m_password->onRevealRequested = [this] { revealPassword(); };
    m_fingerprint = m_pod->addChild<HintLabel>(window);
    m_fingerprint->setName("fingerprint-hint");
    m_fingerprint->setLayoutHints(centred(true));
    m_fingerprint->onClicked = [this] { revealPassword(); };
    m_unlock = m_pod->addChild<UnlockPrompt>();
    m_unlock->setName("unlock-prompt");
    m_unlock->setLayoutHints(centred(true));
    m_unlock->setVisible(!m_controller->passwordRequired());
    m_error = m_pod->addChild<ErrorLabel>(window);
    m_error->setName("error");
    m_error->setLayoutHints(centred(true));
    m_sessions = m_pod->addChild<ChoiceMenu>("session-menu", popups);
    m_sessions->setLayoutHints(centred(false));

    m_picker = addChild<UserGrid>(window);
    m_picker->setName("user-grid");
    m_picker->setVisible(false);
    m_picker->setEnabled(false);
    m_picker->setOpacity(0);
    m_pickerFade = std::make_unique<ui::Animation>(window);
    m_pickerFade->setDuration(std::chrono::milliseconds(180));
    m_pickerFade->setEasing(ui::Animation::Easing::OutCubic);
    m_pickerFade->onUpdate = [this](double t) {
        m_pickerProgress = m_pickerFrom + ((m_pickerOpen ? 1 : 0) - m_pickerFrom) * t;
        updatePicker();
    };

    m_user->avatar()->onClicked = [this] { setPickerOpen(true); };
    m_picker->onActivated = [this](int index) {
        if (index != m_controller->userIndex()) {
            m_controller->setUserIndex(index);
            if (m_controller->failed())
                m_controller->reset();
            m_password->clear();
        }
        setPickerOpen(false);
    };
    m_picker->onCancelled = [this] { setPickerOpen(false); };
    m_sessions->onActivated = [this](int index) {
        m_controller->setSessionIndex(index);
        focusPassword();
    };
    m_password->onAccepted = [this](const std::string &password) {
        m_controller->authenticate(password);
    };
    m_unlock->onAccepted = [this] { m_controller->unlockWithoutPassword(); };
    m_password->onEdited = [this] {
        if (m_controller->failed())
            m_controller->reset();
    };
    NameInput *name = m_userName->input();
    name->onTextEdited = [this, name] {
        m_controller->setUserName(name->text());
    };
    name->onAccepted = [this] { focusPassword(); };
    m_window->onPointerPressed = [this](ui::PointF position, ui::MouseButton) {
        closeMenus(position);
    };

    const auto userChanged = [this] {
        nexiloopLockUser() = m_controller->userName();
        m_user->setUser(m_controller->displayName(), m_controller->userName(), m_controller->iconSource());
        m_picker->setCurrentIndex(m_controller->userIndex());
        NameInput *input = m_userName->input();
        const std::string text = m_controller->userName();
        if (input->text() != text)
            input->setText(text);
    };
    const auto usersChanged = [this] {
        m_picker->setUsers(m_controller->userNames(), m_controller->userLogins(), m_controller->userIcons());
        m_userName->setVisible(m_controller->typesUserName());
        updateSwappable();
    };
    const auto sessionsChanged = [this] {
        m_sessions->setNames(m_controller->sessionNames());
        m_sessions->setCurrentIndex(m_controller->sessionIndex());
        m_sessions->setMenuVisible(m_controller->canSelectSession());
    };
    const auto stateChanged = [this] {
        const bool enabled = !m_controller->busy() && !m_controller->succeeded();
        m_password->setFieldEnabled(enabled);
        m_userName->input()->setEnabled(enabled);
        m_sessions->setMenuEnabled(enabled);
        updateSwappable();
        updateMessage();
    };
    m_subscriptions.push_back(m_controller->userChanged.connect(userChanged));
    m_subscriptions.push_back(m_controller->usersChanged.connect(usersChanged));
    m_subscriptions.push_back(m_controller->sessionsChanged.connect(sessionsChanged));
    m_subscriptions.push_back(m_controller->sessionChanged.connect(sessionsChanged));
    m_subscriptions.push_back(m_controller->stateChanged.connect(stateChanged));
    m_subscriptions.push_back(m_controller->fingerprintChanged.connect([this] { updateFingerprint(); }));
    m_subscriptions.push_back(m_controller->passwordAsked.connect([this] {
        revealPassword();
        m_password->shake();
        focusPassword();
    }));
    m_subscriptions.push_back(m_controller->authenticationFailed.connect([this] {
        m_password->clear();
        m_password->shake();
        focusPassword();
    }));
    m_subscriptions.push_back(ui::Application::instance()->languageChanged.connect([this] { retranslate(); }));
    usersChanged();
    userChanged();
    sessionsChanged();
    stateChanged();
    updateFingerprint();

    m_clockTimer.setSingleShot(true);
    m_clockTimer.onTimeout = [this] { tick(); };
    tick();
}

std::string AuthScreen::message() const
{
    return m_error->shown();
}

void AuthScreen::setCapsLock(bool on)
{
    if (on == m_capsLock)
        return;
    m_capsLock = on;
    updateMessage();
}

void AuthScreen::updateMessage()
{
    const bool failed = m_controller->failed() && !m_controller->errorMessage().empty();
    if (failed)
        m_error->setMessage(m_controller->errorMessage(), true);
    else
        m_error->setMessage(tr("Caps Lock is on"), m_capsLock && m_controller->passwordRequired());
}

AuthScreen::~AuthScreen()
{
    m_window->onPointerPressed = nullptr;
}

void AuthScreen::retranslate()
{
    m_userName->retranslate();
    m_password->setPlaceholder(tr("Enter Password"));
    updateFingerprint();
    m_unlock->retranslate();
    tick();
}

void AuthScreen::updateFingerprint()
{
    const bool offered = m_controller->fingerprintOffered();
    const bool lockedOut = m_controller->fingerprintLockedOut();
    std::string message;
    if (offered)
        message = lockedOut ? tr("Password Required") : tr("Fingerprint or Password");
    const bool collapsed = offered && !lockedOut && !m_passwordRevealed;
    // The panel is prepared out of sight before the lock; it settles there at
    // once, or the first frame would play the change.
    const bool animated = m_blocked;
    m_password->setCaption(message);
    m_password->setCollapsed(collapsed, animated);
    m_fingerprint->setMessage(message, !collapsed, animated);
}

void AuthScreen::revealPassword()
{
    if (m_passwordRevealed)
        return;
    m_passwordRevealed = true;
    updateFingerprint();
}

void AuthScreen::setBlocked(bool blocked)
{
    if (blocked == m_blocked)
        return;
    m_blocked = blocked;
    m_mediaUrl.clear();
    // A layout picked with the pill lasts until the next lock.
    if (!blocked)
        m_mediaOverride.clear();
    if (blocked)
        m_releaseTimer.stop();
    else
        m_releaseTimer.start(std::chrono::seconds(8));
    m_scene->setActive(blocked);
    tick();
}

void AuthScreen::setKeyboardFocused(bool focused)
{
    m_password->setKeyboardFocused(focused);
}

void AuthScreen::focusPassword()
{
    if (m_pickerOpen)
        return;
    if (!m_controller->passwordRequired()) {
        m_unlock->setFocus();
        return;
    }
    m_password->input()->setFocus();
    m_password->update();
}

base::RectF AuthScreen::fieldBounds() const
{
    if (!m_pod->isVisible() || !m_password->isVisible())
        return {};
    const ui::RectF pill = m_password->pillRect();
    const ui::PointF origin = m_password->mapToWindow({pill.x, pill.y});
    return base::RectF(origin.x, origin.y, pill.width, pill.height);
}

double AuthScreen::fieldOpacity() const
{
    return (1 - m_pickerProgress) * m_password->revealOpacity();
}

bool AuthScreen::canSwitchUser() const
{
    return m_controller->canPickUser() && !m_controller->busy() && !m_controller->succeeded();
}

void AuthScreen::updateSwappable()
{
    m_user->avatar()->setSwappable(canSwitchUser());
    if (!canSwitchUser())
        setPickerOpen(false);
}

void AuthScreen::setPickerOpen(bool open)
{
    if (open == m_pickerOpen || (open && !canSwitchUser()))
        return;
    m_pickerOpen = open;
    m_pod->setEnabled(!open);
    m_picker->setEnabled(open);
    if (open) {
        m_sessions->setOpen(false);
        m_picker->reset();
    }
    updatePicker();
    if (open)
        m_picker->setFocus();
    else
        focusPassword();
    m_pickerFrom = m_pickerProgress;
    m_pickerFade->stop();
    m_pickerFade->start();
}

void AuthScreen::updatePicker()
{
    m_pod->setOpacity(1 - m_pickerProgress);
    m_pod->setVisible(!m_pickerOpen || m_pickerProgress < 1);
    m_picker->setOpacity(m_pickerProgress);
    m_picker->setVisible(m_pickerOpen || m_pickerProgress > 0);
}

void AuthScreen::setClockForTesting(std::time_t now)
{
    m_fixedClock = now;
    tick();
}

void AuthScreen::tick()
{
    timespec now {};
    clock_gettime(CLOCK_REALTIME, &now);
    const std::time_t seconds = m_fixedClock.value_or(now.tv_sec);
    const long milliseconds = m_fixedClock ? 0 : now.tv_nsec / 1000000;
    std::tm local {};
    localtime_r(&seconds, &local);
    const base::Locale &locale = base::Locale::system();
    const std::string date = locale.toString(
            base::CalendarDate {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday}, "ddd MMM d");
    // nexiloop: Settings > Lock Screen > Time: 24-hour unless 12 is chosen.
    const bool twelve = nexiloopLockOption("TimeFormat", "24") == "12";
    const std::string time =
            locale.toString(base::ClockTime {local.tm_hour, local.tm_min}, twelve ? "h:mm AP" : "hh:mm");
    // With a track loaded the music layout shows (unless MediaLayout is off); otherwise the
    // user's own layout over their wallpaper (L10).
    const LockMedia media = lockMediaSource() ? lockMediaSource()() : LockMedia {};
    const std::string mediaChoice = nexiloopLockMediaLayout();
    m_layout = media.present && mediaChoice != "off" ? (m_mediaOverride.empty() ? mediaChoice : m_mediaOverride)
                                                     : nexiloopLockLayout();
    m_time->setOpacity(1);
    m_date->setOpacity(1);
    if (m_layout == "full-art") {
        // One line under the notch: time 700, date 400 at 70% (ClockStyle=large: twice the size).
        const double clock = nexiloopLockOption("ClockStyle", "line") == "large" ? 88 : 44;
        m_date->setVisible(true);
        m_time->setFontSize(clock);
        m_time->setWeight(700);
        m_date->setFontSize(clock);
        m_date->setWeight(400);
        m_date->setOpacity(0.7);
        m_time->setText(time);
        m_date->setText(locale.toString(base::CalendarDate {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday},
                                        "ddd, d MMM"));
    } else if (m_layout == "lyrics" || m_layout == "playing-next") {
        // Small, top right, beside the column.
        m_date->setVisible(true);
        m_time->setFontSize(22);
        m_time->setWeight(700);
        m_date->setFontSize(22);
        m_date->setWeight(500);
        m_date->setOpacity(0.7);
        m_time->setText(time);
        m_date->setText(locale.toString(base::CalendarDate {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday},
                                        "ddd, d MMM"));
    } else if (m_layout == "depth") {
        // One line over the full art.
        m_date->setVisible(false);
        m_time->setFontSize(44);
        m_time->setWeight(600);
        m_time->setText(date + "  " + time);
    } else if (m_layout == "editorial") {
        m_date->setVisible(true);
        m_date->setFontSize(26);
        m_date->setWeight(600);
        m_time->setFontSize(132);
        m_time->setWeight(600);
        m_date->setText(date);
        m_time->setText(time);
    } else if (m_layout == "big") {
        // A very large, light clock in the upper middle with the date under it.
        m_date->setVisible(true);
        m_date->setFontSize(28);
        m_date->setWeight(500);
        m_date->setOpacity(0.85);
        m_time->setFontSize(196);
        m_time->setWeight(300);
        m_date->setText(locale.toString(base::CalendarDate {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday},
                                        "dddd, d MMMM"));
        m_time->setText(time);
    } else if (m_layout == "banner") {
        // Time and date on one heavy line.
        m_date->setVisible(true);
        m_time->setFontSize(72);
        m_time->setWeight(800);
        m_date->setFontSize(72);
        m_date->setWeight(300);
        m_date->setOpacity(0.75);
        m_time->setText(time);
        m_date->setText(locale.toString(base::CalendarDate {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday},
                                        "ddd d MMM"));
    } else if (m_layout == "corner") {
        // Bottom left, out of the wallpaper's way.
        m_date->setVisible(true);
        m_date->setFontSize(22);
        m_date->setWeight(500);
        m_date->setOpacity(0.8);
        m_time->setFontSize(104);
        m_time->setWeight(700);
        m_date->setText(locale.toString(base::CalendarDate {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday},
                                        "dddd, d MMMM"));
        m_time->setText(time);
    } else if (m_layout == "glance") {
        m_date->setVisible(true);
        m_date->setFontSize(15);
        m_date->setWeight(600);
        m_time->setFontSize(40);
        m_time->setWeight(600);
        m_date->setText(date);
        m_time->setText(time);
    } else {
        m_date->setVisible(true);
        m_date->setFontSize(20);
        m_date->setWeight(600);
        m_time->setFontSize(84);
        m_time->setWeight(600);
        m_date->setText(date);
        m_time->setText(time);
    }
    // nexiloop: the options of Settings > Lock Screen, over whichever layout shows.
    const std::string weight = nexiloopLockOption("ClockWeight", "auto");
    if (weight == "light")
        m_time->setWeight(300);
    else if (weight == "regular")
        m_time->setWeight(500);
    else if (weight == "bold")
        m_time->setWeight(800);
    const bool showDate = nexiloopLockFlag("ShowDate", true);
    // The date has a line of its own in these; the others put it beside the time.
    const bool ownLine = m_layout == "classic" || m_layout == "card" || m_layout == "editorial" || m_layout == "big"
            || m_layout == "corner" || m_layout == "glance";
    std::string greeting;
    if (ownLine && nexiloopLockFlag("ShowGreeting", false)) {
        greeting = local.tm_hour < 5    ? tr("Good night")
                   : local.tm_hour < 12 ? tr("Good morning")
                   : local.tm_hour < 18 ? tr("Good afternoon")
                                        : tr("Good evening");
        std::string name = m_controller->displayName();
        if (const size_t space = name.find(' '); space != std::string::npos)
            name.resize(space);
        if (!name.empty())
            greeting += ", " + name;
    }
    if (m_layout == "depth") {
        if (!showDate)
            m_time->setText(time);
    } else if (!greeting.empty()) {
        m_date->setText(showDate ? greeting + "  \u00b7  " + m_date->text() : greeting);
    } else if (!showDate) {
        m_date->setVisible(false);
    }
    const bool mediaShown = m_layout == "full-art" || m_layout == "lyrics" || m_layout == "playing-next";
    const std::string glance = ownLine && nexiloopLockFlag("ShowWidgets", true) ? lockGlanceLine(media, mediaShown)
                                                                                : std::string();
    m_glance->setText(glance);
    m_glance->setVisible(!glance.empty());
    // The media is read every second while locked: the scene follows the track, and the lock
    // switches between the music and the no-music layout as playback starts and ends.
    if (m_blocked) {
        if (!m_mediaTimer.isActive())
            m_mediaTimer.start(std::chrono::milliseconds(1000));
    } else {
        m_mediaTimer.stop();
    }
    updateMedia();
    requestLayout();
    // Just past the next minute, so the time never trails the real one.
    if (m_blocked)
        m_clockTimer.start(
                std::chrono::milliseconds(60000 - local.tm_sec * 1000 - milliseconds + 20));
    else
        m_clockTimer.stop();
    // The layout may have changed with the text and font: place the clock now rather than wait
    // for a layout pass that an unchanged panel size never triggers.
    placeClock();
}

void AuthScreen::closeMenus(ui::PointF position)
{
    m_sessions->pressedAt(position);
    if (m_pickerOpen) {
        const ui::PointF local = m_picker->mapFromWindow(position);
        if (!m_picker->localRect().contains(local))
            setPickerOpen(false);
    }
}

void AuthScreen::placeClock()
{
    const double width = geometry().width;
    const double height = geometry().height;
    const ui::SizeF date = m_date->sizeHint();
    const ui::SizeF time = m_time->sizeHint();
    // Label::setLetterSpacing adds trailing space after the last glyph; exclude it when centring.
    const double timeWidth = std::max(0.0, time.width - kTimeLetterSpacing);
    const double column = std::max(date.width, timeWidth);
    const double left = centeredStart(width, column);
    if (m_layout == "full-art") {
        const double gap = 16;
        const double line = timeWidth + gap + date.width;
        const double x = centeredStart(width, line);
        m_time->setGeometry({x, 56, time.width, time.height});
        m_date->setGeometry({x + timeWidth + gap, 56, date.width, date.height});
    } else if (m_layout == "lyrics" || m_layout == "playing-next") {
        const double right = width * 0.955;
        m_date->setGeometry({right - date.width, 40, date.width, date.height});
        m_time->setGeometry({right - date.width - 12 - timeWidth, 40, time.width, time.height});
    } else if (m_layout == "depth") {
        m_time->setGeometry({centeredStart(width, timeWidth), 72, time.width, time.height});
    } else if (m_layout == "editorial") {
        // Left-aligned, magazine style: date over a very large time.
        m_date->setGeometry({72, height * 0.22, date.width, date.height});
        m_time->setGeometry({64, height * 0.22 + date.height - 8, time.width, time.height});
    } else if (m_layout == "big") {
        const double top = std::max(48.0, height * 0.10);
        m_time->setGeometry({centeredStart(width, timeWidth), top, time.width, time.height});
        m_date->setGeometry({centeredStart(width, date.width), top + time.height - 18, date.width, date.height});
    } else if (m_layout == "banner") {
        const double gap = 24;
        const double x = centeredStart(width, timeWidth + gap + date.width);
        m_time->setGeometry({x, 64, time.width, time.height});
        m_date->setGeometry({x + timeWidth + gap, 64, date.width, date.height});
    } else if (m_layout == "corner") {
        const double bottom = height - 64;
        m_date->setGeometry({64, bottom - date.height, date.width, date.height});
        m_time->setGeometry({58, bottom - date.height - time.height + 10, time.width, time.height});
    } else if (m_layout == "glance") {
        // Small, top-right, out of the way of the art.
        m_date->setGeometry({width - 48 - date.width, 44, date.width, date.height});
        m_time->setGeometry({width - 48 - timeWidth, 44 + date.height - 2, time.width, time.height});
    } else {
        m_date->setGeometry({left + centeredStart(column, date.width), 56, date.width, date.height});
        m_time->setGeometry({left + centeredStart(column, timeWidth), 56 + date.height - 4, time.width,
                             time.height});
    }
    if (m_glance->isVisible()) {
        const ui::SizeF glance = m_glance->sizeHint();
        const ui::RectF clock = m_time->geometry();
        const ui::RectF day = m_date->geometry();
        if (m_layout == "editorial")
            m_glance->setGeometry({72, clock.y + clock.height - 6, glance.width, glance.height});
        else if (m_layout == "corner")
            m_glance->setGeometry({64, day.y + day.height + 6, glance.width, glance.height});
        else if (m_layout == "glance")
            m_glance->setGeometry({width - 48 - glance.width, clock.y + clock.height, glance.width, glance.height});
        else if (m_layout == "big")
            m_glance->setGeometry({centeredStart(width, glance.width), day.y + day.height + 10, glance.width, glance.height});
        else
            m_glance->setGeometry({centeredStart(width, glance.width), clock.y + clock.height + 2, glance.width,
                                   glance.height});
    }

}

void AuthScreen::updateMedia()
{
    LockMedia media = lockMediaSource() ? lockMediaSource()() : LockMedia {};
    // A track must be playing or paused with a title to take the lock over; a stopped player
    // leaves the user's layout (L10).
    const std::string mediaChoice = nexiloopLockMediaLayout();
    const std::string wanted = media.present && mediaChoice != "off"
            ? (m_mediaOverride.empty() ? mediaChoice : m_mediaOverride)
            : nexiloopLockLayout();
    if (wanted != m_layout) {
        // tick() sets the clock for the new layout and calls back here.
        tick();
        return;
    }
    // Lyrics beside a local track when the shell has none (it is down or offline).
    if (media.present && media.lyrics.empty() && !media.url.empty()) {
        if (media.url != m_mediaUrl) {
            m_mediaUrl = media.url;
            m_localLyrics.clear();
            for (const LyricLine &line : lyricsForTrack(media.url))
                m_localLyrics.push_back({line.atUs / 1000, line.text, {}});
        }
        media.lyrics = m_localLyrics;
        if (!media.lyrics.empty())
            media.lyricsSource = "file";
    }
    m_scene->setPrivacy(nexiloopLockFlag("ShowLyricsLocked", nexiloopLockFlag("ShowLyrics", true)),
                        nexiloopLockFlag("ShowQueueLocked", nexiloopLockFlag("ShowQueue", true)),
                        nexiloopLockFlag("ShowControlsLocked", nexiloopLockFlag("ShowControls", true)));
    m_scene->setDepthEnabled(nexiloopLockFlag("Depth", true));
    m_scene->setMotion(nexiloopLockFlag("MotionArt", false));
    m_scene->setLayout(mediaLayout() ? m_layout : "full-art");
    if (!mediaLayout())
        media.present = false; // only the Pomodoro shows over the user's layout
    m_scene->setMedia(std::move(media));
    m_scene->setActive(m_blocked);
    placeMedia();
}

void AuthScreen::placeMedia()
{
    m_scene->setGeometry(localRect());
    m_depth->setGeometry(localRect());
    m_depth->requestPaint();
    // The Pomodoro capsule sits under a centred clock.
    m_scene->setPomodoroY(m_time->geometry().y + m_time->geometry().height + 20);
}

void AuthScreen::layout()
{
    placeClock();
    placeMedia();
    const double width = geometry().width;
    const double height = geometry().height;
    const double podWidth = std::min(width - 48, 240.0);
    m_unlock->setAvailableWidth(width - 48);
    const double podHeight = m_pod->verticalExtent(podWidth).preferred;
    // With the music scene the pod sits under the controls cluster, in its column.
    double podLeft = centeredStart(width, podWidth);
    if (m_scene->showsArt() && mediaLayout()) {
        const ui::RectF column = m_scene->clusterColumn();
        podLeft = column.x + centeredStart(column.width, podWidth);
    }
    // Glass Card: the pod in the middle of the screen on a plate.
    const bool card = m_layout == "card" && !(m_scene->showsArt() && mediaLayout());
    const double podTop = card ? std::max(centeredStart(height, podHeight), m_time->geometry().y + m_time->geometry().height + 72)
                               : height - 64 - podHeight;
    m_card->setVisible(card);
    if (card)
        m_card->setGeometry({podLeft - 36, podTop - 32, podWidth + 72, podHeight + 56});
    m_pod->setGeometry({podLeft, podTop, podWidth, podHeight});
    m_scene->setPodTop(podTop);
    m_scene->setPodRevealed(true);

    const ui::SizeF grid = m_picker->sizeFor(width - 48);
    const double gridTop = std::min(height - 64 - podHeight - UserTile::kHalo, height - 64 - grid.height);
    m_picker->setGeometry({centeredStart(width, grid.width), gridTop, grid.width, grid.height});
}

void AuthScreen::childrenLaidOut()
{
    m_sessions->placeList();
}

} // namespace cutefish::auth
