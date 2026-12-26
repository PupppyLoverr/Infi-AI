// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <cstdlib>
#include "accelerators/accelerator_delegate.h"

#include "base/dbus.h"

#include <sys/wait.h>
#include <unistd.h>

namespace cutefish::accelerators {

namespace {

template<typename... Args>
void call(const char *service, const char *path, const char *method, const Args &...arguments)
{
    if (base::dbus::Connection *bus = base::dbus::Connection::session())
        base::dbus::Proxy(bus, service, path, service).send(method, arguments...);
}

template<typename... Args>
void callScreenshot(const char *method, const Args &...arguments)
{
    call("org.cutefish.Screenshot", "/Screenshot", method, arguments...);
}

void callOsd(const char *method)
{
    call("org.cutefish.Osd", "/Osd", method);
}

} // namespace

void DBusAcceleratorDelegate::toggleAppList()
{
    if (launchpadToggle) {
        launchpadToggle();
        return;
    }
    call("org.cutefish.Launchpad", "/Launchpad", "toggle");
}

void DBusAcceleratorDelegate::takeScreenshot(bool toClipboard)
{
    callScreenshot("takeScreenshot", toClipboard);
}

void DBusAcceleratorDelegate::takePartialScreenshot(bool toClipboard)
{
    callScreenshot("takePartialScreenshot", toClipboard);
}

void DBusAcceleratorDelegate::startCaptureMode()
{
    callScreenshot("startCaptureMode");
}

void DBusAcceleratorDelegate::stopScreenRecording()
{
    callScreenshot("stopRecording");
}

void DBusAcceleratorDelegate::toggleClipboardHistory()
{
    call("org.cutefish.ClipboardHistory", "/ClipboardHistory", "toggle");
}

void DBusAcceleratorDelegate::toggleSpotlight()
{
    if (spotlightToggle) {
        spotlightToggle();
        return;
    }
    call("org.nexiloop.Spotlight", "/Spotlight", "toggle");
}

void DBusAcceleratorDelegate::openTerminal()
{
    // Detached: the child forks the terminal and exits, so nothing is left for the compositor to reap.
    const pid_t child = fork();
    if (child == 0) {
        if (fork() == 0) {
            setsid();
            execlp("nexiloop-open-terminal", "nexiloop-open-terminal", static_cast<char *>(nullptr));
            _exit(127);
        }
        _exit(0);
    }
    if (child > 0)
        waitpid(child, nullptr, 0);
}

void DBusAcceleratorDelegate::openAiLauncher()
{
    const pid_t child = fork();
    if (child == 0) {
        if (fork() == 0) {
            setsid();
            // vouy, when Settings > Privacy > vouy grants it the shortcut.
            if (system("nexiloop-vouy status 2>/dev/null | grep -qx shortcut=true") == 0)
                execlp("nexiloop-vouy", "nexiloop-vouy", "ask", static_cast<char *>(nullptr));
            execlp("nexiloop-ai", "nexiloop-ai", "--visual", static_cast<char *>(nullptr));
            _exit(127);
        }
        _exit(0);
    }
    if (child > 0)
        waitpid(child, nullptr, 0);
}

void DBusAcceleratorDelegate::mediaPlayPause()
{
    call("org.cutefish.MenuBar", "/MenuBar", "mediaPlayPause");
}

void DBusAcceleratorDelegate::mediaPause()
{
    call("org.cutefish.MenuBar", "/MenuBar", "mediaPause");
}

void DBusAcceleratorDelegate::mediaPrevious()
{
    call("org.cutefish.MenuBar", "/MenuBar", "mediaPrevious");
}

void DBusAcceleratorDelegate::mediaNext()
{
    call("org.cutefish.MenuBar", "/MenuBar", "mediaNext");
}

void DBusAcceleratorDelegate::mediaStop()
{
    call("org.cutefish.MenuBar", "/MenuBar", "mediaStop");
}

void DBusAcceleratorDelegate::volumeDown()
{
    callOsd("volumeDown");
}

void DBusAcceleratorDelegate::volumeUp()
{
    callOsd("volumeUp");
}

void DBusAcceleratorDelegate::toggleMute()
{
    callOsd("toggleMute");
}

void DBusAcceleratorDelegate::toggleMicrophoneMute()
{
    callOsd("toggleMicrophoneMute");
}

void DBusAcceleratorDelegate::brightnessDown()
{
    callOsd("brightnessDown");
}

void DBusAcceleratorDelegate::brightnessUp()
{
    callOsd("brightnessUp");
}

void DBusAcceleratorDelegate::keyboardBrightnessDown()
{
    callOsd("keyboardBrightnessDown");
}

void DBusAcceleratorDelegate::keyboardBrightnessUp()
{
    callOsd("keyboardBrightnessUp");
}

} // namespace cutefish::accelerators
