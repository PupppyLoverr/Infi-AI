#pragma once

#include <atomic>

namespace nexiloop {

// nexiloopOS: set once a client maps a desktop-sized buffer (the desktop, a maximized window).
// Until then each DRM frame carries the nL boot mark on black, so the screen is not empty
// between Plymouth quitting and the desktop's first frame.
inline std::atomic<bool> g_desktopShown {false};

inline void noteClientBuffer(int width, int height)
{
    if (width >= 1000 && height >= 600)
        g_desktopShown.store(true, std::memory_order_relaxed);
}

inline bool desktopShown()
{
    return g_desktopShown.load(std::memory_order_relaxed);
}

} // namespace nexiloop
