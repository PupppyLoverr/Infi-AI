// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#pragma once

#include <memory>
#include <optional>

#include "render/color_transform.h"
#include "render/dmabuf.h"
#include "render/gpu_timer.h"
#include "render/renderer.h"

namespace cutefish::render {

// What a display output needs of the renderer that draws its frames: the GL
// renderer on a GPU, the CPU renderer without one.
class OutputRenderer : public Renderer
{
public:
    // Must be called before an output destroys its target.
    virtual void releaseTarget(RenderTarget *) { }

    // The next frame repaints the whole target.
    virtual void invalidateFrame() = 0;

    // For a CRTC without a CTM: the drawn frame times the gains, alpha kept.
    virtual void tintFrame(const ColorTransform &transform) = 0;

    // Otherwise the drawn frame takes a release fence.
    virtual bool marksDrawn() const { return false; }

    // Without the submission a fence forces.
    virtual GpuTimer::Mark markDrawn() { return {}; }

    // Empty until it has.
    virtual std::optional<GpuTimer::Time> drawnAt(const GpuTimer::Mark &) { return std::nullopt; }

    // Client DMA-BUFs, or null when this renderer cannot read them; the
    // linux-dmabuf global is offered only with one.
    virtual DmaBufDevice *dmaBufDevice() { return nullptr; }

    // A buffer another DRM master left on a CRTC, read once to carry its
    // picture across a modeset; null when it cannot be read.
    virtual std::shared_ptr<Texture> importFrame(const DmaBufAttributes &attributes) = 0;
};

} // namespace cutefish::render
