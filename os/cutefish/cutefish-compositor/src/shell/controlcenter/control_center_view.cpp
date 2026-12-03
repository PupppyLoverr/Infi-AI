// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/controlcenter/control_center_view.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "base/i18n.h"
#include "shell/controlcenter/control_center_services.h"
#include "shell/controlcenter/level_slider.h"
#include "shell/controlcenter/panel_style.h"
#include "shell/nexiloop/look.h"
#include "shell/controlcenter/status_panel.h"
#include "shell/controlcenter/tiles.h"
#include "ui/animation.h"
#include "ui/path.h"
#include "ui/theme.h"
#include "ui/window.h"

using cutefish::i18n::tr;

namespace cutefish::shell {

ControlCenterView::ControlCenterView(ControlCenterServices &services)
    : m_services(services)
{
    m_users = addChild<DeviceUsersTile>();

    m_wireless = addChild<CardItem>();
    m_wireless->setStyle(CardItem::Style::Capsule);
    m_wireless->setGlyph("network-wireless-connected-100");
    m_wireless->setTitle(tr("Wi-Fi"));
    m_wireless->onClicked = [this] {
        if (m_services.wirelessHardwareEnabled())
            m_services.enableWireless(!m_wireless->isChecked());
    };
    m_wireless->setHasDetail(true);
    m_wireless->onDetail = [this] {
        if (onWirelessDetail)
            onWirelessDetail();
    };

    m_bluetooth = addChild<CardItem>();
    m_bluetooth->setStyle(CardItem::Style::Capsule);
    m_bluetooth->setArtwork("bluetooth-symbolic");
    m_bluetooth->setTitle(tr("Bluetooth"));
    m_bluetooth->onClicked = [this] {
        if (m_services.bluetoothAvailable())
            m_services.setBluetoothEnabled(!m_services.bluetoothEnabled());
    };
    m_bluetooth->setHasDetail(true);
    m_bluetooth->onDetail = [this] {
        if (onBluetoothDetail)
            onBluetoothDetail();
    };

    m_darkMode = addChild<CardItem>();
    m_darkMode->setStyle(CardItem::Style::Circle);
    m_darkMode->setArtwork("dark-mode");
    m_darkMode->setTitle(tr("Dark Mode"));
    m_darkMode->onClicked = [this] { m_services.setDarkMode(!ui::Theme::current().darkMode); };

    m_doNotDisturb = addChild<CardItem>();
    m_doNotDisturb->setStyle(CardItem::Style::Capsule);
    m_doNotDisturb->setArtwork("do-not-disturb");
    m_doNotDisturb->setTitle(tr("Focus"));
    m_doNotDisturb->onClicked = [this] { m_services.setDoNotDisturb(!m_services.doNotDisturb()); };

    m_camera = addChild<CardItem>();
    m_camera->setStyle(CardItem::Style::Circle);
    m_camera->setAccentTint(ui::Color{74, 134, 34, 168});
    m_camera->setArtwork("camera");
    m_camera->setTitle(tr("Camera"));
    m_camera->onClicked = [this] { m_services.setCameraEnabled(!m_camera->isChecked()); };

    m_microphone = addChild<CardItem>();
    m_microphone->setStyle(CardItem::Style::Capsule);
    m_microphone->setArtwork("microphone");
    m_microphone->setTitle(tr("Microphone"));
    m_microphone->onClicked = [this] { m_services.setMicrophoneEnabled(!m_microphone->isChecked()); };

    m_mute = addChild<CardItem>();
    m_mute->setStyle(CardItem::Style::Circle);
    m_mute->setAccentTint(ui::Color{74, 134, 34, 168});
    m_mute->setArtwork("audio-volume-muted-symbolic");
    m_mute->setTitle(tr("Mute"));
    m_mute->onClicked = [this] {
        if (m_services.hasSink())
            m_services.setMuted(!m_services.muted());
    };

    m_material = addChild<CardItem>();
    m_material->setStyle(CardItem::Style::Circle);
    m_material->setArtwork("material");
    m_material->setTitle(tr("Material"));
    m_material->onClicked = [this] {
        nexiloop::setMaterial(nexiloop::nextMaterial(nexiloop::materialFor(nexiloop::Surface::ControlCenter)));
        refresh();
        if (onMaterialChanged)
            onMaterialChanged();
    };

    m_media = addChild<MediaTile>();
    m_media->onPrevious = [this] { m_services.mediaPrevious(); };
    m_media->onPlay = [this] { m_services.mediaPlay(); };
    m_media->onPause = [this] { m_services.mediaPause(); };
    m_media->onNext = [this] { m_services.mediaNext(); };

    // TRANSLATORS: the title of the screen brightness slider.
    m_brightness = addChild<TileSlider>(tr("Display"));
    m_brightness->slider()->setRange(1, 100, 1);
    m_brightness->slider()->setIcon(panel::artwork("brightness", false));
    m_brightness->slider()->onMoved = [this](double value) {
        if (m_services.brightnessEnabled())
            m_services.setBrightness(int(std::lround(value)));
    };

    m_sound = addChild<TileSlider>(tr("Sound"));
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

    m_editControls = addChild<ControlPillButton>(tr("Edit Controls"));
    m_editControls->onClicked = [this] {
        m_services.openSettings({"--pane", "control-center"});
    };

    refresh();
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
    m_mute->setTitle(tr("Mute"));
    m_material->setTitle(tr("Material"));
    // TRANSLATORS: the title of the screen brightness slider.
    m_brightness->setTitle(tr("Display"));
    m_sound->setTitle(tr("Sound"));
    m_editControls->setText(tr("Edit Controls"));
    m_users->retranslate();
    refresh();
}

void ControlCenterView::refresh()
{
    const double before = layoutHeight();

    m_users->setUsers(m_services.deviceUsers());
    m_users->setVisible(!m_users->users().empty());

    const bool wifiHw = m_services.wirelessHardwareEnabled();
    m_wireless->setVisible(true);
    m_wireless->setChecked(wifiHw && m_services.wirelessEnabled());
    const std::string network = m_services.wirelessName();
    m_wireless->setStatus(!wifiHw ? tr("Unavailable")
                                  : !m_wireless->isChecked() ? tr("Off")
                                                             : !network.empty() ? network : tr("On"));

    const bool btAvail = m_services.bluetoothAvailable();
    m_bluetooth->setVisible(true);
    m_bluetooth->setChecked(btAvail && m_services.bluetoothEnabled());
    m_bluetooth->setStatus(!btAvail ? tr("Unavailable") : m_bluetooth->isChecked() ? tr("On") : tr("Off"));

    m_darkMode->setChecked(ui::Theme::current().darkMode);
    m_darkMode->setStatus(m_darkMode->isChecked() ? tr("On") : tr("Off"));

    m_doNotDisturb->setChecked(m_services.doNotDisturb());
    m_doNotDisturb->setStatus(m_doNotDisturb->isChecked() ? tr("On") : std::string());

    m_camera->setChecked(m_services.cameraEnabled());
    m_camera->setStatus(m_camera->isChecked() ? tr("On") : tr("Off"));

    m_microphone->setChecked(m_services.microphoneEnabled());
    m_microphone->setStatus(m_microphone->isChecked() ? tr("On") : tr("Off"));

    const bool sink = m_services.hasSink();
    const bool muted = sink ? m_services.muted() : true;
    m_mute->setChecked(muted);
    m_mute->setStatus(muted ? tr("Muted") : tr("On"));

    switch (nexiloop::materialFor(nexiloop::Surface::ControlCenter)) {
    case nexiloop::Material::Glass:
        m_material->setStatus(tr("Glass"));
        break;
    case nexiloop::Material::Acrylic:
        m_material->setStatus(tr("Acrylic"));
        break;
    case nexiloop::Material::Normal:
        m_material->setStatus(tr("Normal"));
        break;
    }
    m_material->setChecked(nexiloop::materialFor(nexiloop::Surface::ControlCenter) != nexiloop::Material::Normal);

    m_media->setState(m_services.media());

    m_brightness->setVisible(true);
    m_brightness->slider()->setValue(m_services.brightnessEnabled() ? m_services.brightness() : 75);

    m_sound->setVisible(true);
    m_sound->slider()->setValue(sink ? m_services.volume() : 0.45);
    m_sound->slider()->setIcon(panel::artwork(volumeIconName(sink, sink ? m_services.volume() : 0.45), false));

    requestLayout();
    if (layoutHeight() != before && onHeightChanged)
        onHeightChanged();
}

double ControlCenterView::layoutHeight() const
{
    const double width = kWidth - 2 * kGap;
    double height = 0;
    if (m_users->isVisible())
        height += m_users->heightForWidth(width) + kGap;
    // Rows 1-2: Wi-Fi + Bluetooth capsules / Media card (2*54 + 10 = 118).
    height += MediaTile::kHeight + kGap;
    // Row 3: Microphone capsule / Material + DarkMode circles.
    height += CardItem::kHeight + kGap;
    // Row 4: Mute + Camera circles / Focus capsule.
    height += CardItem::kHeight + kGap;
    // Row 5 & Row 6: Display & Sound glass sliders.
    height += m_brightness->heightForWidth(width) + kGap;
    height += m_sound->heightForWidth(width) + kGap;
    // Row 7: Centered Edit Controls pill.
    height += ControlPillButton::kHeight;
    return height;
}

double ControlCenterView::windowHeight(double scale) const
{
    double size = std::ceil(layoutHeight() + kGap * 2);
    for (int i = 0; i < 120 && std::abs(size * scale - std::round(size * scale)) > 0.001; ++i)
        ++size;
    return size;
}

ui::Path ControlCenterView::tileBlurShape() const
{
    ui::Path shape;
    auto addView = [&shape](const ui::View *view, double radius) {
        if (!view || !view->isVisible())
            return;
        const ui::RectF g = view->geometry();
        const double r = std::min(radius, std::min(g.width, g.height) / 2);
        shape.addRoundedRect(g, r, r);
    };
    addView(m_users, panel::kTileRadius);
    addView(m_wireless, m_wireless->cornerRadius());
    addView(m_bluetooth, m_bluetooth->cornerRadius());
    addView(m_media, panel::kTileRadius);
    addView(m_microphone, m_microphone->cornerRadius());
    addView(m_material, m_material->cornerRadius());
    addView(m_darkMode, m_darkMode->cornerRadius());
    addView(m_mute, m_mute->cornerRadius());
    addView(m_camera, m_camera->cornerRadius());
    addView(m_doNotDisturb, m_doNotDisturb->cornerRadius());
    addView(m_brightness, panel::kTileRadius);
    addView(m_sound, panel::kTileRadius);
    addView(m_editControls, ControlPillButton::kHeight / 2);
    return shape;
}

void ControlCenterView::layout()
{
    if (m_darkModeShown != ui::Theme::current().darkMode) {
        m_darkModeShown = ui::Theme::current().darkMode;
        m_darkMode->setChecked(m_darkModeShown);
        m_darkMode->setStatus(m_darkModeShown ? tr("On") : tr("Off"));
        m_media->setState(m_services.media());
    }

    const double width = kWidth - 2 * kGap;
    const double colW = (width - kGap) / 2;
    const double leftX = kGap;
    const double rightX = kGap + colW + kGap;
    double y = kGap;

    if (m_users->isVisible()) {
        const double height = m_users->heightForWidth(width);
        m_users->setGeometry({leftX, y, width, height});
        y += height + kGap;
    }

    // Rows 1-2: Left Wi-Fi & Bluetooth capsules; Right Media square card.
    m_wireless->setGeometry({leftX, y, colW, CardItem::kHeight});
    m_bluetooth->setGeometry({leftX, y + CardItem::kHeight + kGap, colW, CardItem::kHeight});
    m_media->setGeometry({rightX, y, colW, MediaTile::kHeight});
    y += MediaTile::kHeight + kGap;

    // Pairs of 54x54 circles centered horizontally inside each 165px column.
    const double circleSize = CardItem::kHeight;
    const double circleGap = 16;
    const double pairMargin = (colW - (2 * circleSize + circleGap)) / 2;

    // Row 3: Microphone capsule left; Material + DarkMode circles right.
    m_microphone->setGeometry({leftX, y, colW, CardItem::kHeight});
    m_material->setGeometry({rightX + pairMargin, y, circleSize, circleSize});
    m_darkMode->setGeometry({rightX + pairMargin + circleSize + circleGap, y, circleSize, circleSize});
    y += CardItem::kHeight + kGap;

    // Row 4: Mute + Camera circles left; Focus capsule right.
    m_mute->setGeometry({leftX + pairMargin, y, circleSize, circleSize});
    m_camera->setGeometry({leftX + pairMargin + circleSize + circleGap, y, circleSize, circleSize});
    m_doNotDisturb->setGeometry({rightX, y, colW, CardItem::kHeight});
    y += CardItem::kHeight + kGap;

    // Rows 5-6: Display & Sound glass sliders.
    for (TileSlider *slider : {m_brightness, m_sound}) {
        const double height = slider->heightForWidth(width);
        slider->setGeometry({leftX, y, width, height});
        y += height + kGap;
    }

    // Row 7: Centered Edit Controls pill.
    const double pillWidth = m_editControls->sizeHint().width;
    m_editControls->setGeometry({(kWidth - pillWidth) / 2, y, pillWidth, ControlPillButton::kHeight});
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
