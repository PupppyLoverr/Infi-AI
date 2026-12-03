// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_SCREENSHOT_SCREEN_GRABBER_H_
#define CUTEFISH_SHELL_SCREENSHOT_SCREEN_GRABBER_H_

#include <cstdint>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ui/bitmap.h"

namespace cutefish::wayland {
class ForeignToplevelList;
class ImageCaptureManager;
} // namespace cutefish::wayland

namespace cutefish::compositor {
class CaptureSource;
}

namespace cutefish::wm {
class Window;
}

namespace cutefish::shell {

class ScreenGrabber
{
public:
    // In the order asked for; a null bitmap where it failed.
    using Done = std::function<void(std::vector<ui::Bitmap> images)>;

    virtual ~ScreenGrabber() = default;

    virtual void grabOutputs(const std::vector<std::string> &outputs, bool cursor, Done done) = 0;
    // Outline and shadow included, with the transparent margins the shadow needs.
    virtual void grabWindow(wm::Window *window, bool cursor, Done done) = 0;
    // The same with a longer wait, for callers that are not in a hurry (Stage Manager thumbnails):
    // a window frame is drawn offscreen and read back after its output frame is presented, which
    // under software rendering can take longer than the default wait.
    virtual void grabWindowWithin(wm::Window *window, bool cursor, std::chrono::milliseconds wait, Done done)
    {
        (void)wait;
        grabWindow(window, cursor, std::move(done));
    }
    virtual void grabSource(std::shared_ptr<compositor::CaptureSource> source, bool cursor, Done done)
    {
        (void)source;
        (void)cursor;
        done({});
    }
};

// A frame that fails is asked for again twice, 50 ms apart; whatever has not come
// after three seconds is given up.
std::unique_ptr<ScreenGrabber> createScreenGrabber(wayland::ImageCaptureManager *capture,
                                                   wayland::ForeignToplevelList *windows);

// From its buffer orientation and its wl_output transform.
ui::Bitmap uprightImage(const ui::Bitmap &image, uint32_t transform);

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_SCREENSHOT_SCREEN_GRABBER_H_
