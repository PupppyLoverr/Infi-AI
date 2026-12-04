// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/notification/notifications.h"

#include "base/logging.h"
#include "core/preferences.h"
#include "shell/common/file_thread.h"

namespace cutefish::shell {

namespace dbus = base::dbus;

static const base::LogCategory cfNotificationService("cutefish.shell.notifications.service");

Notifications::Files Notifications::Files::defaults()
{
    return {preferencesFile("shell"), NotificationHistory::defaultPath(), notification_images::defaultDirectory()};
}

Notifications::Notifications(dbus::Connection *bus, Applications &applications, TaskManager *tasks, Files files,
                             ApplicationLauncher *launcher)
    : m_bus(bus)
    , m_settings(applications, files.settings)
    , m_server(bus, m_settings, applications, tasks, files.images, launcher)
    , m_history(files.history, files.images)
    , m_banners(m_server, m_settings, m_history)
{
    m_subscriptions.push_back(m_settings.doNotDisturbChanged.connect([this] {
        if (m_object)
            m_object->emitSignal("doNotDisturbChanged");
    }));
    // A banner's Reply button (nexiloop).
    m_subscriptions.push_back(m_banners.replyRequested.connect(
            [this](const Notification &notification) { replyRequested(notification); }));
    m_subscriptions.push_back(m_settings.applicationsChanged.connect([this] {
        if (m_object)
            m_object->emitSignal("applicationsChanged");
    }));
}

Notifications::~Notifications()
{
    if (m_object && m_bus)
        m_bus->releaseName("org.cutefish.Notification");
    waitForFileThread();
}

bool Notifications::requestReply(uint32_t id)
{
    for (const std::vector<Notification> *list : {&m_banners.notifications(), &m_history.notifications()}) {
        for (const Notification &notification : *list) {
            if (notification.id != id)
                continue;
            if (!notification.hasAction("inline-reply"))
                return false;
            replyRequested(notification);
            return true;
        }
    }
    return false;
}

bool Notifications::registerServices()
{
    if (!m_server.registerService())
        return false;
    if (m_object)
        return true;

    auto object = std::make_unique<dbus::Object>(m_bus, "/Notification", "org.cutefish.Notification");
    object->addMethod("setDoNotDisturb", [this](bool enabled) { m_settings.setDoNotDisturb(enabled); },
                      dbus::ArgumentNames{{"enabled"}, {}});
    object->addMethod("applications", [this] {
        std::vector<dbus::VariantMap> list;
        for (const NotificationSettings::Application &application : m_settings.applications()) {
            list.push_back({{"key", dbus::Variant(application.key)},
                            {"name", dbus::Variant(application.name)},
                            {"icon", dbus::Variant(application.icon)},
                            {"mode", dbus::Variant(int32_t(application.mode))}});
        }
        return list;
    });
    object->addMethod("setApplicationMode",
                      [this](const std::string &key, int32_t mode) { m_settings.setApplicationMode(key, mode); },
                      dbus::ArgumentNames{{"key", "mode"}, {}});
    // nexiloop: the Focus filter (settingsd sets it from notifications.conf).
    object->addMethod("setFocusFilter",
                      [this](bool criticalDuringFocus, const std::vector<std::string> &allowed) {
                          m_settings.setFocusFilter(criticalDuringFocus, allowed);
                      },
                      dbus::ArgumentNames{{"criticalDuringFocus", "allowed"}, {}});
    object->addProperty("criticalDuringFocus", [this] { return m_settings.criticalDuringFocus(); });
    object->addProperty("focusAllowed", [this] { return m_settings.focusAllowed(); });
    // nexiloop: a Reply button in a banner or the Notification Centre asks for the notch's reply field.
    object->addMethod("requestReply", [this](uint32_t id) { return requestReply(id); },
                      dbus::ArgumentNames{{"id"}, {"accepted"}});
    object->addSignal("doNotDisturbChanged", "");
    object->addSignal("applicationsChanged", "");
    object->addProperty("doNotDisturb", [this] { return m_settings.doNotDisturb(); });
    if (!object->publish()) {
        CF_WARNING(cfNotificationService) << "Cannot export /Notification";
        return false;
    }
    if (!m_bus->requestName("org.cutefish.Notification", dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfNotificationService) << "Cannot own org.cutefish.Notification";
        return false;
    }
    m_object = std::move(object);
    return true;
}

} // namespace cutefish::shell
