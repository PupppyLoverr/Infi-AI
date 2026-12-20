// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/controlcenter/control_center_view.h"
#include "shell/stagemanager/stage_manager.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "base/i18n.h"
#include "shell/controlcenter/control_center_services.h"
#include "shell/controlcenter/level_slider.h"
#include "shell/controlcenter/panel_style.h"
#include "shell/controlcenter/status_panel.h"
#include "shell/controlcenter/tiles.h"
#include "ui/animation.h"
#include "ui/icon.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/window.h"

using cutefish::i18n::tr;

namespace cutefish::shell {

static const char *screenshotGlyph()
{
    static const bool registered = [] {
        ui::Icon::registerGlyph("control-center-screenshot",
                                R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
<path fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" d="M12 2.5v9m-4-4 4 4 4-4M3 17.5h18v4H3z"/>
</svg>)svg");
        return true;
    }();
    (void)registered;
    return "control-center-screenshot";
}

ControlCenterView::ControlCenterView(ControlCenterServices &services)
    : m_services(services)
{
    m_users = addChild<DeviceUsersTile>();

    m_wireless = addChild<CardItem>();
    m_wireless->setGlyph("network-wireless-connected-100");
    m_wireless->setTitle(tr("Wi-Fi"));
    m_wireless->onClicked = [this] { m_services.enableWireless(!m_wireless->isChecked()); };
    m_wireless->setHasDetail(true);
    m_wireless->onDetail = [this] {
        if (onWirelessDetail)
            onWirelessDetail();
    };

    m_bluetooth = addChild<CardItem>();
    m_bluetooth->setArtwork("bluetooth-symbolic");
    m_bluetooth->setTitle(tr("Bluetooth"));
    m_bluetooth->onClicked = [this] { m_services.setBluetoothEnabled(!m_services.bluetoothEnabled()); };
    m_bluetooth->setHasDetail(true);
    m_bluetooth->onDetail = [this] {
        if (onBluetoothDetail)
            onBluetoothDetail();
    };

    m_doNotDisturb = addChild<CardItem>();
    m_doNotDisturb->setArtwork("do-not-disturb");
    m_doNotDisturb->setTitle(tr("Focus"));
    m_doNotDisturb->onClicked = [this] { m_services.setDoNotDisturb(!m_services.doNotDisturb()); };

    m_media = addChild<MediaTile>();
    m_media->onPrevious = [this] { m_services.mediaPrevious(); };
    m_media->onPlay = [this] { m_services.mediaPlay(); };
    m_media->onPause = [this] { m_services.mediaPause(); };
    m_media->onNext = [this] { m_services.mediaNext(); };

    // TRANSLATORS: the title of the screen brightness slider.
    m_brightness = addChild<TileSlider>(tr("Display"));
    m_brightness->slider()->setRange(1, 100, 1);
    m_brightness->setEndpoints("brightness", "brightness");
    m_brightness->slider()->onMoved = [this](double value) {
        m_services.setBrightness(int(std::lround(value)));
    };

    m_sound = addChild<TileSlider>(tr("Sound"));
    m_sound->setEndpoints("audio-volume-low-symbolic", "audio-volume-high-symbolic");
    m_sound->setHasDetail(true);
    m_sound->onDetail = [this] {
        if (onSoundDetail)
            onSoundDetail();
    };
    m_sound->slider()->setRange(0, 1, 0.01);
    m_sound->slider()->onMoved = [this](double value) {
        if (!m_services.hasSink())
            return;
        m_services.setVolume(value);
        m_services.setMuted(value == 0);
    };

    m_camera = addChild<CardItem>();
    m_camera->setArtwork("camera");
    m_camera->setTitle(tr("Camera"));
    m_camera->onClicked = [this] { m_services.setCameraEnabled(!m_camera->isChecked()); };

    m_microphone = addChild<CardItem>();
    m_microphone->setArtwork("microphone");
    m_microphone->setTitle(tr("Microphone"));
    m_microphone->onClicked = [this] { m_services.setMicrophoneEnabled(!m_microphone->isChecked()); };

    m_screenshot = addChild<IconButton>(true);
    m_screenshot->setName("screenshot");
    m_screenshot->setGlyph(screenshotGlyph());
    m_screenshot->onClicked = [this] {
        if (onScreenshot)
            onScreenshot();
    };
    m_lock = addChild<IconButton>(true);
    m_lock->setName("lock");
    m_lock->setGlyph("lock");
    m_lock->onClicked = [this] {
        if (onLock)
            onLock();
    };
    m_mute = addChild<IconButton>(true);
    m_mute->setName("mute");
    m_mute->onClicked = [this] {
        if (m_services.hasSink())
            m_services.setMuted(!m_services.muted());
    };
    m_darkMode = addChild<CardItem>();
    m_darkMode->setArtwork("dark-mode");
    m_darkMode->setTitle(tr("Dark Mode"));
    m_darkMode->onClicked = [this] { m_services.setDarkMode(!ui::Theme::current().darkMode); };
    // nexiloop: the Appearance detail (material, notch, agents).
    m_darkMode->setHasDetail(true);
    m_darkMode->onDetail = [this] {
        if (onAppearanceDetail)
            onAppearanceDetail();
    };

    // nexiloop: Stage Manager.
    m_stageManager = addChild<CardItem>();
    m_stageManager->setArtwork("stage-manager");
    m_stageManager->setTitle(tr("Stage Manager"));
    m_stageManager->onClicked = [this] {
        if (StageManager *stage = StageManager::instance()) {
            stage->setEnabled(!stage->isEnabled());
            refresh();
        }
    };

    m_edit = addChild<IconButton>(true);
    m_edit->onClicked = [this] {
        m_editing = !m_editing;
        retranslate();
        if (onHeightChanged)
            onHeightChanged();
    };
    m_settings = addChild<IconButton>(true);
    m_settings->onClicked = [this] {
        if (onEditSettings)
            onEditSettings();
    };
    m_wireless->setName("control-center:wifi");
    m_bluetooth->setName("control-center:bluetooth");
    m_doNotDisturb->setName("control-center:focus");
    m_brightness->slider()->setName("control-center:brightness");
    m_sound->slider()->setName("control-center:volume");
    m_edit->setName("control-center:edit");
    m_settings->setName("control-center:settings");
    for (CardItem *card : {m_wireless, m_bluetooth, m_camera, m_microphone})
        card->setGrouped(true);
    for (IconButton *button : {m_screenshot, m_lock, m_mute})
        button->setGrouped(true);
    retranslate();
}

ControlCenterView::~ControlCenterView() = default;

void ControlCenterView::retranslate()
{
    m_wireless->setTitle(tr("Wi-Fi"));
    m_bluetooth->setTitle(tr("Bluetooth"));
    m_darkMode->setTitle(tr("Dark Mode"));
    m_doNotDisturb->setTitle(tr("Focus"));
    m_camera->setTitle(tr("Camera"));
    m_microphone->setTitle(tr("Microphone"));
    m_stageManager->setTitle(tr("Stage Manager"));
    // TRANSLATORS: the title of the screen brightness slider.
    m_brightness->setTitle(tr("Display"));
    m_sound->setTitle(tr("Sound"));
    m_users->retranslate();
    m_screenshot->setToolTip(tr("Screenshot"));
    m_lock->setToolTip(tr("Lock Screen"));
    m_mute->setToolTip(tr("Mute"));
    m_edit->setText(m_editing ? tr("Done") : tr("Edit Controls"));
    m_settings->setText(tr("Control Panel Settings"));
    refresh();
}

void ControlCenterView::refresh()
{
    const double before = layoutHeight();

    m_users->setUsers(m_services.deviceUsers());
    m_users->setVisible(!m_users->users().empty());

    const bool wirelessAvailable = m_services.wirelessHardwareEnabled();
    m_wireless->setEnabled(wirelessAvailable);
    m_wireless->setChecked(wirelessAvailable && m_services.wirelessEnabled());
    const std::string network = m_services.wirelessName();
    m_wireless->setStatus(!wirelessAvailable ? tr("Unavailable")
                           : !m_wireless->isChecked() ? tr("Off") : !network.empty() ? network : tr("On"));

    const bool bluetoothAvailable = m_services.bluetoothAvailable();
    m_bluetooth->setEnabled(bluetoothAvailable);
    m_bluetooth->setChecked(bluetoothAvailable && m_services.bluetoothEnabled());
    m_bluetooth->setStatus(!bluetoothAvailable ? tr("Unavailable") : m_bluetooth->isChecked() ? tr("On") : tr("Off"));

    m_darkMode->setChecked(ui::Theme::current().darkMode);
    m_darkMode->setStatus(m_darkMode->isChecked() ? tr("On") : tr("Off"));
    m_doNotDisturb->setChecked(m_services.doNotDisturb());
    m_doNotDisturb->setStatus(m_doNotDisturb->isChecked() ? tr("On") : tr("Off"));
    m_camera->setChecked(m_services.cameraEnabled());
    m_camera->setStatus(m_camera->isChecked() ? tr("On") : tr("Off"));
    m_microphone->setChecked(m_services.microphoneEnabled());
    m_microphone->setStatus(m_microphone->isChecked() ? tr("On") : tr("Off"));
    m_stageManager->setChecked(StageManager::instance() && StageManager::instance()->isEnabled());
    m_stageManager->setStatus(m_stageManager->isChecked() ? tr("On") : tr("Off"));

    m_media->setState(m_services.media());

    m_brightness->setEnabled(m_services.brightnessEnabled());
    m_brightness->setOpacity(m_services.brightnessEnabled() ? 1 : 0.55);
    m_brightness->slider()->setValue(m_services.brightness());

    const bool sink = m_services.hasSink();
    m_sound->setEnabled(sink);
    m_sound->setOpacity(sink ? 1 : 0.55);
    m_sound->slider()->setValue(sink ? m_services.volume() : 0);
    const bool muted = m_services.muted();
    m_mute->setEnabled(sink);
    m_mute->setHighlighted(muted);
    m_mute->setToolTip(muted ? tr("Unmute") : tr("Mute"));
    m_mute->setFile(panel::artwork(muted || !sink ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic", true));

    for (ui::View *view : std::initializer_list<ui::View *> {
             m_wireless, m_bluetooth, m_microphone, m_media, m_screenshot, m_lock, m_mute,
             m_camera, m_doNotDisturb, m_brightness, m_sound})
        view->setVisible(!m_editing);
    m_darkMode->setVisible(m_editing);
    m_stageManager->setVisible(m_editing && StageManager::instance());
    m_settings->setVisible(m_editing);

    requestLayout();
    if (layoutHeight() != before && onHeightChanged)
        onHeightChanged();
}

std::vector<ControlCenterView::Tile> ControlCenterView::tiles() const
{
    const double width = kWidth - 2 * kGap;
    const double column = (width - kGap) / 2;
    const double right = kGap + column + kGap;
    constexpr double moduleRadius = 18;
    constexpr double rowHeight = 48;
    constexpr double actionHeight = 42;
    std::vector<Tile> out;
    double y = kGap;
    if (m_users->isVisible()) {
        const double height = m_users->heightForWidth(width);
        out.push_back({m_users, {kGap, y, width, height}, panel::kTileRadius});
        y += height + kGap;
    }
    const auto footer = [&](IconButton *view) {
        const double w = std::min(width, std::ceil(view->textWidth()) + 18);
        out.push_back({view, {(kWidth - w) / 2, y, w, 26}, 13, true});
        y += 26 + kGap;
    };
    if (m_editing) {
        out.push_back({m_darkMode, {kGap, y, column, rowHeight}, moduleRadius});
        if (StageManager::instance())
            out.push_back({m_stageManager, {right, y, column, rowHeight}, moduleRadius});
        y += rowHeight + kGap;
        footer(m_settings);
    } else {
        // Connectivity shares one blur/surface; the controls remain separate
        // views with their original toggle-versus-detail hit areas.
        const double connectivityHeight = 2 * rowHeight;
        const double focusTop = y + connectivityHeight + kGap;
        out.push_back({nullptr, {kGap, y, column, connectivityHeight}, moduleRadius, false, true, rowHeight});
        out.push_back({m_wireless, {kGap, y, column, rowHeight}, 0, false, false});
        out.push_back({m_bluetooth, {kGap, y + rowHeight, column, rowHeight}, 0, false, false});
        out.push_back({m_doNotDisturb, {kGap, focusTop, column, rowHeight}, moduleRadius});
        const double mediaHeight = focusTop + rowHeight - y;
        out.push_back({m_media, {right, y, column, mediaHeight}, MediaTile::kRadius});
        y += mediaHeight + kGap;

        for (TileSlider *slider : {m_brightness, m_sound}) {
            const double height = slider->heightForWidth(width);
            out.push_back({slider, {kGap, y, width, height}, TileSlider::kRadius});
            y += height + kGap;
        }

        // Privacy toggles retain visible status labels; actions remain real
        // independently enabled buttons. Active usage warnings stay above all.
        const double privacyWidth = width / 2;
        const double actionWidth = width / 3;
        out.push_back({nullptr, {kGap, y, width, rowHeight + actionHeight}, moduleRadius, false, true, rowHeight});
        out.push_back({m_camera, {kGap, y, privacyWidth, rowHeight}, 0, false, false});
        out.push_back({m_microphone, {kGap + privacyWidth, y, privacyWidth, rowHeight}, 0, false, false});
        y += rowHeight;
        for (IconButton *button : {m_screenshot, m_lock, m_mute}) {
            const double x = kGap + actionWidth * (button == m_screenshot ? 0 : button == m_lock ? 1 : 2);
            out.push_back({button, {x + 6, y + 3, actionWidth - 12, actionHeight - 6}, 0, false, false});
        }
        y += actionHeight + kGap;
    }
    footer(m_edit);
    return out;
}

double ControlCenterView::layoutHeight() const
{
    return tiles().back().rect.bottom();
}

std::vector<render::BackdropItem> ControlCenterView::backdropItems() const
{
    std::vector<render::BackdropItem> items;
    for (const Tile &tile : tiles()) {
        if (!tile.surface)
            continue;
        const auto &r = tile.rect;
        items.push_back({base::RectF(r.x, r.y, r.width, r.height), tile.radius, 1, tile.circular, {}});
    }
    return items;
}

double ControlCenterView::windowHeight(double scale) const
{
    double size = std::ceil(layoutHeight() + kGap);
    for (int i = 0; i < 120 && std::abs(size * scale - std::round(size * scale)) > 0.001; ++i)
        ++size;
    return size;
}

void ControlCenterView::layout()
{
    if (m_darkModeShown != ui::Theme::current().darkMode) {
        m_darkModeShown = ui::Theme::current().darkMode;
        m_darkMode->setChecked(m_darkModeShown);
        m_darkMode->setStatus(m_darkModeShown ? tr("On") : tr("Off"));
        m_media->setState(m_services.media());
    }

    for (const Tile &tile : tiles()) {
        if (tile.view)
            tile.view->setGeometry(tile.rect);
    }
}

void ControlCenterView::paint(ui::Painter &painter)
{
    const auto bounds = localRect();
    // One quiet backdrop behind the modules, even between blur regions.
    painter.fillRoundedRect(bounds, panel::kPanelRadius, ui::Color::rgb(0x171920).withAlpha(panel::dark() ? 0.54 : 0.30),
                            ui::Corners::Continuous);
    painter.strokeRoundedRect(bounds.adjusted(0.5, 0.5, -0.5, -0.5), panel::kPanelRadius - 0.5,
                              ui::Color::rgb(0xFFFFFF).withAlpha(0.15), 1, ui::Corners::Continuous);
    for (const Tile &tile : tiles()) {
        if (tile.view || !tile.surface)
            continue;
        const auto &r = tile.rect;
        panel::paintGlassTile(painter, r, tile.radius);
        if (tile.dividerY > 0) {
            const double pixel = 1 / painter.scale();
            const double y = std::round((r.y + tile.dividerY) * painter.scale()) * pixel;
            painter.fillRect({r.x + 12, y, r.width - 24, pixel}, ui::Color::rgb(0xFFFFFF).withAlpha(0.14));
        }
    }
}

static double windowScale(const ui::View *view)
{
    const ui::Window *window = view->window();
    return window && window->scale() > 0 ? window->scale() : 1;
}

ControlCenterPager::ControlCenterPager(std::unique_ptr<ControlCenterView> main)
{
    m_main = main.get();
    addChild(std::move(main));
    m_main->onHeightChanged = [this] { sizeChanged(); };
}

ControlCenterPager::~ControlCenterPager() = default;

bool ControlCenterPager::isSliding() const
{
    return m_tween && m_tween->isRunning();
}

void ControlCenterPager::showDetail(std::unique_ptr<StatusPanelView> page)
{
    if (m_detail)
        takeChild(m_detail);
    m_detail = page.get();
    addChild(std::move(page));
    m_detail->onShownBottomChanged = [this] {
        requestLayout();
        sizeChanged();
    };
    m_detail->setGeometry({0, 0, status_panel::kWidth, m_detail->contentHeight()});
    m_detail->setShown(false);
    m_detail->setShown(true);
    slideTo(1);
}

void ControlCenterPager::showMain()
{
    if (m_detail)
        slideTo(0);
}

void ControlCenterPager::slideTo(double target)
{
    m_target = target;
    if (!window() || m_progress == target) {
        if (m_tween)
            m_tween->stop();
        setProgress(target);
        settle();
        return;
    }
    if (!m_tween) {
        m_tween = std::make_unique<ui::Animation>(window());
        m_tween->setDuration(status_panel::kHeightDuration);
        m_tween->setEasing(ui::Animation::Easing::Linear);
        m_tween->onUpdate = [this](double t) { setProgress(m_from + (m_target - m_from) * panel::glide(t)); };
        m_tween->onFinished = [this] { settle(); };
    }
    m_tween->stop();
    m_from = m_progress;
    m_main->setVisible(true);
    m_main->setLayered(true);
    m_detail->setLayered(true);
    setClipsChildren(true);
    setChildClipRadius(panel::kPanelRadius);
    m_tween->start();
}

void ControlCenterPager::setProgress(double progress)
{
    if (progress == m_progress)
        return;
    m_progress = progress;
    requestLayout();
    sizeChanged();
}

void ControlCenterPager::settle()
{
    if (m_target == 0 && m_detail) {
        takeChild(m_detail);
        m_detail = nullptr;
    }
    m_main->setVisible(m_target == 0);
    m_main->setLayered(false);
    if (m_detail)
        m_detail->setLayered(false);
    setClipsChildren(false);
    requestLayout();
    sizeChanged();
}

void ControlCenterPager::sizeChanged()
{
    if (onSizeChanged)
        onSizeChanged();
}

double ControlCenterPager::windowWidth() const
{
    const double main = ControlCenterView::kWidth;
    if (!m_detail)
        return main;
    return std::round(main + (status_panel::kWidth - main) * m_progress);
}

double ControlCenterPager::windowHeight(double scale) const
{
    const double main = m_main->windowHeight(scale);
    if (!m_detail)
        return main;
    const double detail = std::max(1.0, std::round(m_detail->shownBottom()));
    if (m_progress <= 0)
        return main;
    if (m_progress >= 1)
        return detail;
    return std::round(main + (detail - main) * m_progress);
}

std::vector<render::BackdropItem> ControlCenterPager::backdropItems(double scale, double height) const
{
    auto items = m_main->backdropItems();
    if (!m_detail || m_progress == 0)
        return items;
    const base::RectF clip(0, 0, windowWidth(), height);
    const double offset = std::round(-kSlide * m_progress * scale) / scale;
    for (auto &item : items) {
        item.rect = item.rect.translated(offset, 0);
        item.opacity = float(1 - m_progress);
        item.clip = clip;
    }
    const double detailOffset = std::round(kSlide * (1 - m_progress) * scale) / scale;
    items.push_back({base::RectF(detailOffset, 0, status_panel::kWidth, std::ceil(m_detail->shownBottom())),
                     panel::kPanelRadius, float(m_progress), false, clip});
    return items;
}

void ControlCenterPager::layout()
{
    const double scale = windowScale(this);
    const auto snapped = [scale](double x) { return std::round(x * scale) / scale; };
    m_main->setGeometry({0, 0, ControlCenterView::kWidth, m_main->windowHeight(scale)});
    m_main->setOpacity(1 - m_progress);
    m_main->setTransform({{snapped(-kSlide * m_progress), 0}, 1});
    if (m_detail) {
        m_detail->setGeometry({0, 0, status_panel::kWidth, std::max(1.0, std::ceil(m_detail->shownBottom()))});
        m_detail->setOpacity(m_progress);
        m_detail->setTransform({{snapped(kSlide * (1 - m_progress)), 0}, 1});
    }
}

std::string volumeIconName(bool hasSink, double volume)
{
    const double level = hasSink ? volume * 100.0 : -1;
    if (level <= 0)
        return "audio-volume-muted-symbolic";
    if (level <= 25)
        return "audio-volume-low-symbolic";
    if (level <= 75)
        return "audio-volume-medium-symbolic";
    return "audio-volume-high-symbolic";
}

} // namespace cutefish::shell
