// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/controlcenter/tiles.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "base/i18n.h"
#include "base/url.h"
#include "shell/controlcenter/panel_style.h"
#include "ui/animation.h"
#include "ui/icon.h"
#include "ui/geometry.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/theme.h"

using cutefish::i18n::format;
using cutefish::i18n::tr;

namespace cutefish::shell {

static constexpr std::chrono::milliseconds kChevronFade {150};

static constexpr ui::Color kWhite = ui::Color::rgb(0xFFFFFF);

void SvgIcon::setFile(std::string file)
{
    if (file == m_file)
        return;
    m_file = std::move(file);
    requestPaint();
}

void SvgIcon::setTint(std::optional<ui::Color> tint)
{
    m_tint = tint;
    requestPaint();
}

void SvgIcon::paint(ui::Painter &painter)
{
    if (m_file.empty())
        return;
    const ui::Rect device = painter.snappedRect(localRect());
    const double scale = painter.scale();
    const ui::PointF offset = painter.offset();
    painter.drawSvg(m_file,
                    {device.x / scale - offset.x, device.y / scale - offset.y, device.width / scale,
                     device.height / scale},
                    m_tint);
}

DetailChevron::DetailChevron()
    : ui::Icon("chevron-right-small", kSize)
{
    setOpacity(0);
}

DetailChevron::~DetailChevron() = default;

void DetailChevron::setShown(bool shown)
{
    const double target = shown ? 1 : 0;
    if (!window()) {
        setOpacity(target);
        return;
    }
    if (!m_fade) {
        m_fade = std::make_unique<ui::Animation>(window());
        m_fade->setDuration(kChevronFade);
        m_fade->setEasing(ui::Animation::Easing::OutQuad);
        m_fade->onUpdate = [this](double t) { setOpacity(m_from + (m_to - m_from) * t); };
    }
    m_fade->stop();
    m_from = opacity();
    m_to = target;
    m_fade->start();
}

CardItem::CardItem(bool round)
    : m_round(round)
{
    m_svg = addChild<SvgIcon>();
    m_glyph = addChild<ui::Icon>(std::string(), kIconSize);
    m_glyph->setVisible(false);
    m_chevron = addChild<DetailChevron>();
    m_chevron->setVisible(false);
    m_title = addChild<ui::Label>();
    m_title->setWeight(600);
    m_title->setColor(kWhite);
    m_title->setFadesWhenDisabled(false);
    m_title->setElide(ui::Label::Elide::Right);
    m_status = addChild<ui::Label>();
    m_status->setFadesWhenDisabled(false);
    m_status->setElide(ui::Label::Elide::Right);
    setTracksHover(true);
}

CardItem::~CardItem() = default;

void CardItem::setArtwork(std::string name)
{
    m_artwork = std::move(name);
    m_glyph->setVisible(false);
    m_svg->setVisible(true);
    updateIcon();
}

void CardItem::setGlyph(std::string name)
{
    m_artwork.clear();
    m_glyph->setIconName(std::move(name));
    m_glyph->setVisible(true);
    m_svg->setVisible(false);
    updateIcon();
}

void CardItem::setChecked(bool checked)
{
    if (checked == m_checked)
        return;
    m_checked = checked;
    updateIcon();
    requestPaint();
}

void CardItem::setTitle(std::string title)
{
    if (title != m_title->text()) {
        setToolTip(title);
        m_title->setText(std::move(title));
        requestLayout();
    }
}

void CardItem::setStatus(std::string status)
{
    if (status != m_status->text()) {
        m_status->setText(std::move(status));
        requestLayout();
    }
}

void CardItem::setHasDetail(bool detail)
{
    if (detail == m_hasDetail)
        return;
    m_hasDetail = detail;
    m_chevron->setVisible(detail);
    requestLayout();
}

ui::RectF CardItem::plateRect() const
{
    const double padding = ui::Theme::current().largeSpacing;
    return {m_round ? (geometry().width - kPlateSize) / 2 : padding,
            (geometry().height - kPlateSize) / 2, kPlateSize, kPlateSize};
}

bool CardItem::onPlate(const ui::PointF &point) const
{
    const ui::RectF plate = plateRect();
    const double dx = point.x - (plate.x + plate.width / 2);
    const double dy = point.y - (plate.y + plate.height / 2);
    return dx * dx + dy * dy <= plate.width * plate.width / 4;
}

void CardItem::hoverChanged()
{
    if (m_hasDetail)
        m_chevron->setShown(isEnabled() && (isHovered() || hasVisibleFocus()));
    requestPaint();
}

void CardItem::updateIcon()
{
    const auto ink = kWhite.withAlpha(isEnabled() ? (m_checked ? 1 : 0.92) : 0.46);
    if (!m_artwork.empty()) {
        m_svg->setFile(panel::artwork(m_artwork, true));
        m_svg->setTint(ink);
    }
    m_glyph->setColor(ink);
}

void CardItem::layout()
{
    const ui::Theme &theme = ui::Theme::current();
    updateIcon();
    const double padding = theme.largeSpacing;
    const double height = geometry().height;
    const ui::RectF slot = plateRect();
    const ui::RectF icon {slot.x + (kPlateSize - kIconSize) / 2, slot.y + (kPlateSize - kIconSize) / 2, kIconSize,
                          kIconSize};
    m_svg->setGeometry(icon);
    m_glyph->setGeometry(icon);

    m_status->setFontSize(theme.smallFontSize());
    m_title->setVisible(!m_round);
    m_status->setColor(kWhite.withAlpha(isEnabled() ? 0.76 : 0.65));
    m_status->setVisible(!m_round && !m_status->text().empty());
    double right = geometry().width - padding;
    if (m_hasDetail) {
        const double size = DetailChevron::kSize;
        m_chevron->setColor(kWhite.withAlpha(0.75));
        m_chevron->setGeometry({right - size, (height - size) / 2, size, size});
        right -= size + theme.smallSpacing;
    }
    const double x = slot.x + kPlateSize + theme.smallSpacing * 1.5;
    const double width = std::max(0.0, right - x);
    const double titleHeight = m_title->sizeHint().height;
    const double statusHeight = m_status->isVisible() ? m_status->sizeHint().height : 0;
    const double top = (height - titleHeight - statusHeight) / 2;
    m_title->setGeometry({x, top, width, titleHeight});
    m_status->setGeometry({x, top + titleHeight, width, statusHeight});
}

void CardItem::paint(ui::Painter &painter)
{
    if (!m_grouped)
        panel::paintGlassTile(painter, localRect(), std::min(18.0, geometry().height / 2));
    if (isEnabled() && isHovered())
        painter.fillRoundedRect(localRect().adjusted(3, 2, -3, -2), 12,
                                kWhite.withAlpha(m_pressed ? 0.12 : 0.055), ui::Corners::Continuous);
    const bool pressed = (m_pressed && m_platePressed) || m_keyPressed;
    ui::Color plate;
    if (m_checked)
        plate = ui::Color::rgb(pressed ? 0x0754B9 : 0x1266DB).withAlpha(isEnabled() ? 1 : 0.6);
    else
        plate = kWhite.withAlpha(pressed ? 0.21 : 0.08);
    const ui::RectF rect = panel::parityPlate(plateRect(), kIconSize, painter.scale());
    painter.fillRoundedRect(rect, rect.width / 2, plate);
    if (isEnabled() && hasVisibleFocus())
        panel::paintControlFocus(painter, localRect());
}

void CardItem::focusIn(ui::FocusReason)
{
    hoverChanged();
    requestPaint();
}

void CardItem::focusOut()
{
    m_keyPressed = false;
    hoverChanged();
}

void CardItem::enabledChanged()
{
    // A device can disappear between press and release. Clear both pending
    // gestures even if a programmatic focus target (or a pointer) outlives it.
    if (!isEnabled()) {
        m_pressed = false;
        m_platePressed = false;
        m_keyPressed = false;
    }
    hoverChanged();
}

bool CardItem::keyPress(const ui::KeyEvent &event)
{
    if (!isEnabled() || event.modifiers != ui::NoModifier)
        return false;
    if (event.key == ui::key::Space) {
        m_keyPressed = true;
        requestPaint();
        return true;
    }
    if (event.key == ui::key::Return || event.key == ui::key::KeypadEnter) {
        // On split cards, Space toggles and Enter opens the existing details.
        auto action = m_hasDetail ? onDetail : onClicked;
        if (!event.repeat && action)
            action();
        return true;
    }
    return false;
}

bool CardItem::keyRelease(const ui::KeyEvent &event)
{
    if (event.key != ui::key::Space || !m_keyPressed)
        return false;
    m_keyPressed = false;
    requestPaint();
    auto action = onClicked;
    if (isEnabled() && action)
        action();
    return true;
}

void CardItem::pointerPress(const ui::PointerEvent &event)
{
    if (event.button != ui::MouseButton::Left || !isEnabled())
        return;
    m_pressed = true;
    m_platePressed = !m_hasDetail || onPlate(event.position);
    requestPaint();
}

void CardItem::pointerRelease(const ui::PointerEvent &event)
{
    if (event.button != ui::MouseButton::Left || !m_pressed)
        return;
    m_pressed = false;
    requestPaint();
    const ui::RectF rect = localRect();
    const bool inside = event.position.x >= 0 && event.position.y >= 0 && event.position.x < rect.width
            && event.position.y < rect.height;
    if (!inside || !isEnabled())
        return;
    if (m_platePressed) {
        if ((!m_hasDetail || onPlate(event.position)) && onClicked)
            onClicked();
    } else if (!onPlate(event.position) && onDetail) {
        onDetail();
    }
}

IconButton::IconButton(bool glass)
    : m_surface(ui::Theme::current().background)
    , m_glass(glass)
{
    m_icon = addChild<SvgIcon>();
    setTracksHover(true);
}

void IconButton::setFile(std::string file)
{
    m_icon->setFile(std::move(file));
    if (m_glass)
        m_icon->setTint(kWhite.withAlpha(isEnabled() ? 1 : 0.44));
}

void IconButton::setGlyph(std::string name)
{
    if (!m_glyph) {
        m_glyph = addChild<ui::Icon>(std::string(), 22);
        m_icon->setVisible(false);
    }
    m_glyph->setIconName(std::move(name));
    m_glyph->setColor(kWhite);
}

void IconButton::setText(std::string text)
{
    if (!m_label) {
        m_label = addChild<ui::Label>();
        m_label->setColor(kWhite);
        m_label->setWeight(600);
        m_label->setTextAlignment(ui::Label::TextAlignment::Center);
        m_label->setVerticallyCentered(true);
        m_icon->setVisible(false);
    }
    m_label->setText(std::move(text));
}

void IconButton::setHighlighted(bool highlighted)
{
    if (m_highlighted == highlighted)
        return;
    m_highlighted = highlighted;
    requestPaint();
}

double IconButton::textWidth() const
{
    return m_label ? m_label->sizeHint().width : 0;
}

void IconButton::setSurfaceColor(ui::Color color)
{
    if (m_surface == color)
        return;
    m_surface = color;
    requestPaint();
}

void IconButton::layout()
{
    const double size = m_glass ? 22 : geometry().height * 0.75;
    const ui::RectF icon {(geometry().width - size) / 2, (geometry().height - size) / 2, size, size};
    m_icon->setGeometry(icon);
    if (m_glyph)
        m_glyph->setGeometry(icon);
    if (m_label)
        m_label->setGeometry(localRect());
}

void IconButton::paint(ui::Painter &painter)
{
    const ui::RectF rect = localRect();
    if (m_glass) {
        if (!m_grouped)
            panel::paintGlassTile(painter, rect, rect.height / 2, true);
        if (m_highlighted)
            painter.fillRoundedRect(rect, rect.height / 2, kWhite.withAlpha(0.15));
    }
    if (isEnabled() && (isHovered() || m_keyPressed)) {
        const bool dark = m_glass || panel::isDark(m_surface);
        const bool pressed = (m_pressed && m_inside) || m_keyPressed;
        const ui::Color color = m_glass ? kWhite.withAlpha(pressed ? 0.19 : 0.10)
                                       : panel::on(m_surface, pressed ? (dark ? 0.3 : 0.2) : (dark ? 0.2 : 0.1));
        painter.fillRoundedRect(rect, rect.height / 2, color);
    }
    if (hasVisibleFocus())
        panel::paintControlFocus(painter, rect);
}

void IconButton::hoverChanged()
{
    requestPaint();
}

void IconButton::focusIn(ui::FocusReason)
{
    requestPaint();
}

void IconButton::focusOut()
{
    m_keyPressed = false;
    requestPaint();
}

bool IconButton::keyPress(const ui::KeyEvent &event)
{
    if (!isEnabled() || event.modifiers != ui::NoModifier)
        return false;
    if (event.key == ui::key::Space) {
        m_keyPressed = true;
        requestPaint();
        return true;
    }
    if (event.key == ui::key::Return || event.key == ui::key::KeypadEnter) {
        auto action = onClicked;
        if (!event.repeat && action)
            action();
        return true;
    }
    return false;
}

bool IconButton::keyRelease(const ui::KeyEvent &event)
{
    if (event.key != ui::key::Space || !m_keyPressed)
        return false;
    m_keyPressed = false;
    requestPaint();
    auto action = onClicked;
    if (isEnabled() && action)
        action();
    return true;
}

void IconButton::enabledChanged()
{
    if (!isEnabled())
        m_pressed = m_keyPressed = false;
    if (m_glass)
        m_icon->setTint(kWhite.withAlpha(isEnabled() ? 1 : 0.44));
    requestPaint();
}

void IconButton::pointerPress(const ui::PointerEvent &event)
{
    if (event.button != ui::MouseButton::Left || !isEnabled())
        return;
    m_pressed = true;
    m_inside = true;
    requestPaint();
}

void IconButton::pointerMove(const ui::PointerEvent &event)
{
    if (!m_pressed)
        return;
    const ui::RectF rect = localRect();
    const bool inside = event.position.x >= 0 && event.position.y >= 0 && event.position.x < rect.width
            && event.position.y < rect.height;
    if (inside != m_inside) {
        m_inside = inside;
        requestPaint();
    }
}

void IconButton::pointerRelease(const ui::PointerEvent &event)
{
    if (event.button != ui::MouseButton::Left || !m_pressed)
        return;
    pointerMove(event);
    m_pressed = false;
    requestPaint();
    if (m_inside && isEnabled() && onClicked)
        onClicked();
}

static constexpr double kButtonSize = 28;

MediaTile::MediaTile()
{
    m_art = addChild<ui::ImageView>();
    m_art->setFillMode(ui::ImageView::FillMode::PreserveAspectFit);
    m_art->setCornerRadius(11, ui::Corners::Continuous);
    m_art->setVisible(false);
    m_art->onStatusChanged = [this](ui::ImageView::Status status) {
        m_artReady = status == ui::ImageView::Status::Ready;
        m_art->setVisible(m_artReady);
        requestPaint();
    };
    m_title = addChild<ui::Label>();
    m_title->setElide(ui::Label::Elide::Right);
    m_title->setWeight(600);
    m_title->setColor(kWhite);
    m_artist = addChild<ui::Label>();
    m_artist->setElide(ui::Label::Elide::Right);
    m_artist->setColor(kWhite);
    m_artist->setOpacity(0.6);
    m_previous = addChild<IconButton>();
    m_play = addChild<IconButton>();
    m_next = addChild<IconButton>();
    m_previous->setToolTip(tr("Previous"));
    m_next->setToolTip(tr("Next"));
    m_previous->onClicked = [this] {
        if (onPrevious)
            onPrevious();
    };
    m_play->onClicked = [this] {
        if (m_state.playing ? bool(onPause) : bool(onPlay))
            (m_state.playing ? onPause : onPlay)();
    };
    m_next->onClicked = [this] {
        if (onNext)
            onNext();
    };
    setState({});
}

void MediaTile::setState(const MediaState &state)
{
    m_state = state;
    const bool control = state.hasPlayer && state.canControl;
    m_previous->setEnabled(control && state.canGoPrevious);
    m_play->setEnabled(control && (state.playing ? state.canPause : state.canPlay));
    m_play->setToolTip(state.playing ? tr("Pause") : tr("Play"));
    m_next->setEnabled(control && state.canGoNext);
    for (IconButton *button : {m_previous, m_play, m_next})
        button->setOpacity(button->isEnabled() ? 1 : 0.35);
    std::string title = tr("Not Playing");
    if (state.hasPlayer)
        title = !state.title.empty() ? state.title : state.identity;
    m_title->setText(std::move(title));
    m_artist->setText(state.hasPlayer ? state.artist : std::string());
    updateArtwork();
    requestLayout();
}

void MediaTile::updateArtwork()
{
    m_previous->setFile(panel::artwork("media-skip-backward-symbolic", true));
    m_play->setFile(panel::artwork(m_state.playing ? "media-playback-pause-symbolic"
                                                   : "media-playback-start-symbolic",
                                   true));
    m_next->setFile(panel::artwork("media-skip-forward-symbolic", true));
    for (IconButton *button : {m_previous, m_play, m_next})
        button->setSurfaceColor(ui::Color::rgb(0x202639));

    std::string path;
    if (m_state.hasPlayer && base::url::isLocalFile(m_state.artUrl))
        path = base::url::toLocalFile(m_state.artUrl).value_or(std::string());
    else if (m_state.hasPlayer && m_state.artUrl.starts_with("/"))
        path = m_state.artUrl;
    if (path != m_art->source()) {
        m_artReady = false;
        m_art->setVisible(false);
        requestPaint();
        m_art->setSource(path);
    }
}

void MediaTile::layout()
{
    const ui::Theme &theme = ui::Theme::current();
    updateArtwork();
    constexpr double padding = 15;
    constexpr double content = 44;
    const ui::RectF art {padding, padding, content, content};
    m_art->setGeometry(art);
    m_art->setSourceSize({content, content});

    const double width = geometry().width - padding * 2;
    const double step = width / 3;
    const double buttonsX = padding + (step - kButtonSize) / 2;
    const double buttonY = geometry().height - padding - kButtonSize;
    m_previous->setGeometry({buttonsX, buttonY, kButtonSize, kButtonSize});
    m_play->setGeometry({buttonsX + step, buttonY, kButtonSize, kButtonSize});
    m_next->setGeometry({buttonsX + 2 * step, buttonY, kButtonSize, kButtonSize});

    m_artist->setFontSize(theme.smallFontSize());
    m_artist->setVisible(!m_artist->text().empty());
    const double titleHeight = m_title->sizeHint().height;
    const double artistHeight = m_artist->isVisible() ? m_artist->sizeHint().height : 0;
    const double top = art.bottom() + (buttonY - art.bottom() - titleHeight - artistHeight) / 2;
    m_title->setGeometry({padding, top, width, titleHeight});
    m_artist->setGeometry({padding, top + titleHeight, width, artistHeight});
}

void MediaTile::paint(ui::Painter &painter)
{
    panel::paintGlassTile(painter, localRect(), kRadius);
    if (m_artReady)
        return;
    painter.fillRoundedRect(m_art->geometry(), 11, kWhite.withAlpha(0.14), ui::Corners::Continuous);
}

std::string deviceUsageText(const DeviceUser &user)
{
    // Whole sentences rather than joined parts, so each translates as one.
    const std::string pattern = [&user] {
        if (user.camera && user.microphone && user.systemAudio)
            // TRANSLATORS: {name} is an application's name, as in the other "is using" sentences.
            return tr("{name} is using the camera and microphone and recording system audio");
        if (user.camera && user.microphone)
            return tr("{name} is using the camera and microphone");
        if (user.camera && user.systemAudio)
            return tr("{name} is using the camera and recording system audio");
        if (user.microphone && user.systemAudio)
            return tr("{name} is using the microphone and recording system audio");
        if (user.camera)
            return tr("{name} is using the camera");
        if (user.microphone)
            return tr("{name} is using the microphone");
        return tr("{name} is recording system audio");
    }();
    return format(pattern, {{"name", user.name}});
}

DeviceUsersTile::DeviceUsersTile() = default;

void DeviceUsersTile::setUsers(const std::vector<DeviceUser> &users)
{
    if (users == m_users)
        return;
    m_users = users;
    for (Row &row : m_rows) {
        takeChild(row.icon);
        takeChild(row.sentence);
    }
    m_rows.clear();
    for (const DeviceUser &user : m_users) {
        Row row;
        row.icon = addChild<ui::ThemeIcon>(user.icon.empty() ? "application-x-executable" : user.icon,
                                           kIconSize);
        row.sentence = addChild<ui::Label>(deviceUsageText(user));
        row.sentence->setColor(kWhite);
        row.sentence->setWrap(true);
        row.sentence->setMaximumLineCount(2);
        row.dot = user.camera ? ui::accent::green : user.microphone ? ui::accent::orange : ui::accent::purple;
        m_rows.push_back(row);
    }
    requestLayout();
}

void DeviceUsersTile::retranslate()
{
    for (size_t i = 0; i < m_rows.size(); ++i)
        m_rows[i].sentence->setText(deviceUsageText(m_users[i]));
    requestLayout();
}

double DeviceUsersTile::inset() const
{
    return ui::Theme::current().largeSpacing + (kSlotSize - kIconSize) / 2;
}

double DeviceUsersTile::sentenceWidth(double width) const
{
    const ui::Theme &theme = ui::Theme::current();
    const double spacing = theme.smallSpacing * 1.5;
    const double sentenceX = theme.largeSpacing + kSlotSize + spacing;
    return std::max(0.0, width - inset() - 6 - spacing - sentenceX);
}

double DeviceUsersTile::rowHeight(const Row &row, double width) const
{
    return std::max(kIconSize, row.sentence->heightForWidth(sentenceWidth(width)));
}

double DeviceUsersTile::heightForWidth(double width) const
{
    if (m_rows.empty())
        return 0;
    const double spacing = ui::Theme::current().smallSpacing * 1.5;
    double height = 2 * inset() + (m_rows.size() - 1) * spacing;
    for (const Row &row : m_rows)
        height += rowHeight(row, width);
    return height;
}

void DeviceUsersTile::layout()
{
    const ui::Theme &theme = ui::Theme::current();
    const double spacing = theme.smallSpacing * 1.5;
    const double left = theme.largeSpacing;
    const double width = sentenceWidth(geometry().width);
    double y = inset();
    for (const Row &row : m_rows) {
        const double height = rowHeight(row, geometry().width);
        row.icon->setGeometry({left + (kSlotSize - kIconSize) / 2, y + (height - kIconSize) / 2,
                               kIconSize, kIconSize});
        const double sentenceHeight = row.sentence->heightForWidth(width);
        row.sentence->setGeometry({left + kSlotSize + spacing, y + (height - sentenceHeight) / 2,
                                   width, sentenceHeight});
        y += height + spacing;
    }
}

void DeviceUsersTile::paint(ui::Painter &painter)
{
    panel::paintGlassTile(painter, localRect(), panel::kTileRadius);
    const double spacing = ui::Theme::current().smallSpacing * 1.5;
    double y = inset();
    for (const Row &row : m_rows) {
        const double height = rowHeight(row, geometry().width);
        painter.fillRoundedRect({geometry().width - inset() - 6, y + (height - 6) / 2, 6, 6}, 3, row.dot);
        y += height + spacing;
    }
}

} // namespace cutefish::shell
