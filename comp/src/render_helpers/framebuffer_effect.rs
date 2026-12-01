use std::cell::RefCell;
use std::sync::Once;

use glam::{Mat3, Vec2};
use niri_config::CornerRadius;
use smithay::backend::allocator::Fourcc;
use smithay::backend::renderer::element::{Element, Id, RenderElement};
use smithay::backend::renderer::gles::{
    ffi, Capability, GlesError, GlesFrame, GlesRenderer, GlesTexture, Uniform,
};
use smithay::backend::renderer::utils::CommitCounter;
use smithay::backend::renderer::{Frame as _, FrameContext, Offscreen, Texture as _};
use smithay::gpu_span_location;
use smithay::utils::user_data::UserDataMap;
use smithay::utils::{Buffer, Logical, Physical, Point, Rectangle, Scale, Size, Transform};

use crate::backend::tty::{TtyFrame, TtyRenderer, TtyRendererError};
use crate::render_helpers::background_effect::RenderParams;
use crate::render_helpers::blur::{Blur, BlurOptions};
use crate::render_helpers::renderer::AsGlesFrame as _;
use crate::render_helpers::shaders::{mat3_uniform, Shaders};
use crate::utils::region::TransformedRegion;

#[derive(Debug)]
pub struct FramebufferEffect {
    id: Id,
    commit: CommitCounter,
}

#[derive(Debug)]
pub struct FramebufferEffectElement {
    id: Id,
    commit: CommitCounter,
    geometry: Rectangle<f64, Logical>,
    clip_geo: Rectangle<f64, Logical>,
    corner_radius: CornerRadius,
    subregion: Option<TransformedRegion>,
    scale: f32,
    blur_options: Option<BlurOptions>,
    noise: f32,
    saturation: f32,
    lens: [f32; 4],
    refraction: [f32; 2],
    glass: super::background_effect::GlassUniforms,
}

#[derive(Debug)]
struct Inner {
    framebuffer: Option<GlesTexture>,
    blur: Option<Blur>,
    intermediate: Option<GlesTexture>,
    /// Reusable storage for subregion-filtered damage rects.
    subregion_damage: Vec<Rectangle<i32, Physical>>,
    /// Buffer-pixel region inside `intermediate` that maps to the visible dst.
    /// Extra margin around this crop holds backdrop for Kawase taps and rim lensing.
    texture_crop: Rectangle<i32, Buffer>,
}

impl FramebufferEffect {
    pub fn new() -> Self {
        Self {
            id: Id::new(),
            commit: CommitCounter::default(),
        }
    }

    pub fn damage(&mut self) {
        self.commit.increment();
    }

    pub fn render(
        &self,
        ns: Option<usize>,
        params: RenderParams,
        blur_options: Option<BlurOptions>,
        noise: f32,
        saturation: f32,
    ) -> FramebufferEffectElement {
        let (clip_geo, corner_radius) = params
            .clip
            .unwrap_or((params.geometry, CornerRadius::default()));

        let lens = params.lens();
        let refraction = params.refraction;
        let glass = params.glass_uniforms();
        let mut id = self.id.clone();
        if let Some(ns) = ns {
            id = id.namespaced(ns);
        }

        FramebufferEffectElement {
            id,
            commit: self.commit,
            geometry: params.geometry,
            clip_geo,
            corner_radius,
            subregion: params.subregion,
            scale: params.scale as f32,
            blur_options,
            noise,
            saturation,
            lens,
            refraction,
            glass,
        }
    }
}

/// Compute the padded backdrop capture rectangle clamped to `output_rect`, and
/// the exact offset of `clamped_dst.loc` inside that padded rectangle.
///
/// Fixing the previous sign inversion guarantees that:
/// - interior surfaces away from screen edges have `inset == (pad, pad)`
/// - edge-anchored surfaces (Top Bar at y=0, Dock at bottom, Control Center at
///   right) have `inset == 0` on the clamped edge so the backdrop never shifts.
pub(crate) fn compute_padded_capture(
    clamped_dst: Rectangle<i32, Physical>,
    output_rect: Rectangle<i32, Physical>,
    pad: i32,
) -> (Rectangle<i32, Physical>, Point<i32, Physical>) {
    let pad = pad.max(0);
    let pad_pt = Point::new(pad, pad);
    let padded_phys = Rectangle::new(
        clamped_dst.loc - pad_pt,
        clamped_dst.size + pad_pt.to_size().upscale(2),
    )
    .intersection(output_rect)
    .unwrap_or(clamped_dst);
    let inset_phys = clamped_dst.loc - padded_phys.loc;
    (padded_phys, inset_phys)
}

impl FramebufferEffectElement {
    /// Extra logical pixels to capture around the element so dual-Kawase blur and
    /// rim lensing never clamp at the texture edge.
    fn capture_margin_logical(&self) -> f64 {
        let blur = self
            .blur_options
            .map(|o| o.offset * f64::from(o.passes.max(1)) * 2.5)
            .unwrap_or(0.);
        let lens = if self.glass.count > 0.5 {
            f64::from(self.glass.max_lens_px())
        } else {
            f64::from(self.refraction[0])
        };
        let band = if lens > 0. {
            f64::max(f64::from(self.refraction[1]) * 0.02, lens * 1.5).max(6.)
        } else {
            0.
        };
        blur + lens + band
    }

    fn compute_uniforms(
        &self,
        crop: Rectangle<f64, Logical>,
        transform: Transform,
        tex: Option<(Rectangle<f64, Buffer>, Size<f64, Buffer>)>,
    ) -> Vec<Uniform<'static>> {
        let offset = crop.loc - (self.clip_geo.loc - self.geometry.loc);
        let offset = Vec2::new(offset.x as f32, offset.y as f32);
        let crop_size = Vec2::new(crop.size.w as f32, crop.size.h as f32);
        let clip_size = Vec2::new(self.clip_geo.size.w as f32, self.clip_geo.size.h as f32);

        // Our v_coords are [0, 1] inside crop. We want them to be [0, 1] inside clip_geo.
        let input_to_clip_geo =
            Mat3::from_scale(crop_size / clip_size) * Mat3::from_translation(offset / crop_size);

        // Revert the effect of the texture transform.
        let transform_mat = Mat3::from_translation(Vec2::new(0.5, 0.5))
            * transform.matrix()
            * Mat3::from_translation(Vec2::new(-0.5, -0.5));
        // The capture texture is padded (blur and lens margin), so v_coords
        // span only the `tex_src` part of it: first bring them back to [0, 1]
        // inside that crop, otherwise every shape, the corner clip and the
        // geometry clip are scaled about the origin.
        let tex_to_crop = tex.map_or(Mat3::IDENTITY, |(c, t)| {
            let t = Vec2::new(t.w.max(1.) as f32, t.h.max(1.) as f32);
            let loc = Vec2::new(c.loc.x as f32, c.loc.y as f32);
            let size = Vec2::new(c.size.w.max(1.) as f32, c.size.h.max(1.) as f32);
            Mat3::from_scale(t / size) * Mat3::from_translation(-loc / t)
        });
        let input_to_clip_geo = input_to_clip_geo * transform_mat * tex_to_crop;
        let clip_geo_size = (self.clip_geo.size.w as f32, self.clip_geo.size.h as f32);

        let mut out = Vec::with_capacity(10 + 2 * super::background_effect::MAX_GLASS_SHAPES + 2);
        out.extend([
            Uniform::new("niri_scale", self.scale),
            Uniform::new("geo_size", clip_geo_size),
            Uniform::new("corner_radius", <[f32; 4]>::from(self.corner_radius)),
            mat3_uniform("input_to_geo", input_to_clip_geo),
            Uniform::new("noise", self.noise),
            Uniform::new(
                "linear_encode",
                if self.blur_options.is_some() { 1f32 } else { 0. },
            ),
            Uniform::new("saturation", self.saturation),
            Uniform::new("bg_color", [0f32, 0., 0., 0.]),
            Uniform::new("lens", self.lens),
            Uniform::new("refraction", self.refraction),
        ]);
        self.glass.push_uniforms(&mut out);
        out
    }
}

impl Element for FramebufferEffectElement {
    fn id(&self) -> &Id {
        &self.id
    }

    fn current_commit(&self) -> CommitCounter {
        self.commit
    }

    fn src(&self) -> Rectangle<f64, Buffer> {
        // We don't use src for drawing but we can use it to figure out how we were cropped.
        let size = self.geometry.size.to_buffer(1., Transform::Normal);
        Rectangle::from_size(size)
    }

    fn geometry(&self, scale: Scale<f64>) -> Rectangle<i32, Physical> {
        self.geometry.to_physical_precise_round(scale)
    }

    fn is_framebuffer_effect(&self) -> bool {
        true
    }
}

impl RenderElement<GlesRenderer> for FramebufferEffectElement {
    fn capture_framebuffer(
        &self,
        frame: &mut GlesFrame<'_, '_>,
        src: Rectangle<f64, Buffer>,
        dst: Rectangle<i32, Physical>,
        cache: &UserDataMap,
    ) -> Result<(), GlesError> {
        let _span = tracy_client::span!("FramebufferEffectElement::capture_framebuffer");
        let location = gpu_span_location!("FramebufferEffectElement::capture_framebuffer");
        frame.with_gpu_span(location, |frame| {
            let output_rect = Rectangle::from_size(frame.output_size());
            let transform = frame.transformation();

            let supports_blit = frame.capabilities().contains(&Capability::Blit);
            let mut guard = frame.renderer();

            let inner = cache
                .get_or_insert::<RefCell<Inner>, _>(|| RefCell::new(Inner::new(guard.as_mut())));
            let mut inner = inner.borrow_mut();
            let inner = &mut *inner;

            inner.intermediate = None;

            if !supports_blit {
                static WARN: Once = Once::new();
                WARN.call_once(|| {
                    warn!("non-xray background effects disabled: renderer does not support framebuffer blitting");
                });
                return Ok(());
            }

            // We want clamp-to-edge behavior for out-of-bounds pixels. However, glBlitFramebuffer
            // seems to skip out-of-bounds pixels, even though my reading of the docs suggests
            // otherwise (we use GL_LINEAR filter). So, clamp dst to the framebuffer bounds
            // ourselves.
            let clamped_dst = match dst.intersection(output_rect) {
                Some(clamped) => clamped,
                None => return Ok(()),
            };
            // Pad the capture so Kawase blur and rim lensing can read outside the
            // visible dst without clamping at the texture edge.
            let pad = (self.capture_margin_logical() * f64::from(self.scale)).ceil() as i32;
            let (padded_phys, inset_phys) = compute_padded_capture(clamped_dst, output_rect, pad);
            let capture_scale = padded_phys.size.to_f64() / dst.size.to_f64();

            let blit_src = transform.transform_rect_in(padded_phys, &output_rect.size);

            // Compute size from our geometry and scale.
            //
            // The "correct" size is always dst.size since that's the pixel region we're actually
            // blitting. However, using dst.size causes two undesirable things when zooming out for
            // the overview:
            // 1. dst.size shrinks every frame, causing a texture realloaction for every fb effect
            //    element every frame.
            // 2. The underlying blur visually expands. This is technically correct, since the
            //    underlying contents shrink, but it's not what you visually expect: you expect the
            //    blur to also shrink as the windows zoom out, to give the zooming out effect.
            //
            // Using size computed from geometry and scale solves both of those problems (even
            // though there's a bit of a cost in that zoomed-out elements still blur the entire
            // unzoomed texture size, and even though the blur ends up slightly wrong as there's two
            // layers of texture resampling, up and back down).
            //
            // Here we use src.size rather than geometry directly because src takes into account
            // cropping.
            let size = src
                .size
                .to_logical(1., Transform::Normal)
                .upscale(capture_scale)
                .to_physical_precise_round(self.scale);
            let size = transform.transform_size(size);

            let size = size.to_logical(1).to_buffer(1, Transform::Normal);

            let buf_per_phys = (
                size.w as f64 / padded_phys.size.w.max(1) as f64,
                size.h as f64 / padded_phys.size.h.max(1) as f64,
            );
            let crop_loc = Point::new(
                (inset_phys.x as f64 * buf_per_phys.0).round() as i32,
                (inset_phys.y as f64 * buf_per_phys.1).round() as i32,
            );
            let crop_size = Size::new(
                (clamped_dst.size.w as f64 * buf_per_phys.0).round().max(1.) as i32,
                (clamped_dst.size.h as f64 * buf_per_phys.1).round().max(1.) as i32,
            );
            inner.texture_crop = Rectangle::new(crop_loc, crop_size);

            // Recreate framebuffer if needed.
            if inner
                .framebuffer
                .as_ref()
                .is_some_and(|fb| fb.size() != size)
            {
                inner.framebuffer = None;
            }
            let framebuffer = if let Some(fb) = &inner.framebuffer {
                fb
            } else {
                trace!("creating framebuffer texture sized {} × {}", size.w, size.h);
                let renderer = guard.as_mut();
                let texture = renderer.create_buffer(Fourcc::Abgr8888, size)?;
                inner.framebuffer.insert(texture)
            };

            // Prepare blur textures.
            let mut blur = Option::zip(inner.blur.as_mut(), self.blur_options);
            if let Some((b, options)) = &mut blur {
                let renderer = guard.as_mut();
                if let Err(err) = b.prepare_textures(
                    |fourcc, size| renderer.create_buffer(fourcc, size),
                    framebuffer,
                    *options,
                ) {
                    warn!("error preparing blur textures: {err:?}");
                    blur = None;
                }
            }

            // We can't use renderer.with_context() as that will reset the GlesFrame binding that we
            // want to blit from.
            drop(guard);

            // Blit the framebuffer contents.
            frame.with_context(|gl| unsafe {
                while gl.GetError() != ffi::NO_ERROR {}

                let mut current_fbo = 0i32;
                gl.GetIntegerv(ffi::DRAW_FRAMEBUFFER_BINDING, &mut current_fbo as *mut _);

                // BlitFramebuffer is affected by the scissor test, we don't want that.
                gl.Disable(ffi::SCISSOR_TEST);

                let mut fbo = 0;
                gl.GenFramebuffers(1, &mut fbo as *mut _);
                gl.BindFramebuffer(ffi::DRAW_FRAMEBUFFER, fbo);

                gl.FramebufferTexture2D(
                    ffi::DRAW_FRAMEBUFFER,
                    ffi::COLOR_ATTACHMENT0,
                    ffi::TEXTURE_2D,
                    framebuffer.tex_id(),
                    0,
                );

                gl.BlitFramebuffer(
                    blit_src.loc.x,
                    blit_src.loc.y,
                    blit_src.loc.x + blit_src.size.w,
                    blit_src.loc.y + blit_src.size.h,
                    0,
                    0,
                    size.w,
                    size.h,
                    ffi::COLOR_BUFFER_BIT,
                    ffi::LINEAR,
                );

                // Restore state set by GlesFrame that we just modified.
                gl.BindFramebuffer(ffi::DRAW_FRAMEBUFFER, current_fbo as u32);
                gl.Enable(ffi::SCISSOR_TEST);

                gl.DeleteFramebuffers(1, &mut fbo as *mut _);

                if gl.GetError() != ffi::NO_ERROR {
                    Err(GlesError::BlitError)
                } else {
                    Ok(())
                }
            })??;

            // If blur is off, use the unblurred texture.
            if self.blur_options.is_none() {
                inner.intermediate = Some(framebuffer.clone());
                return Ok(());
            }

            if let Some((blur, options)) = blur {
                let mut guard = frame.renderer();
                let renderer = guard.as_mut();
                match blur.render(renderer, framebuffer, options) {
                    Ok(blurred) => inner.intermediate = Some(blurred),
                    Err(err) => {
                        warn!("error rendering blur: {err:?}");
                    }
                }
            }

            Ok(())
        })
    }

    fn draw(
        &self,
        frame: &mut GlesFrame<'_, '_>,
        src: Rectangle<f64, Buffer>,
        dst: Rectangle<i32, Physical>,
        damage: &[Rectangle<i32, Physical>],
        _opaque_regions: &[Rectangle<i32, Physical>],
        cache: Option<&UserDataMap>,
    ) -> Result<(), GlesError> {
        let Some(cache) = cache else {
            return Ok(());
        };
        let Some(inner) = cache.get::<RefCell<Inner>>() else {
            return Ok(());
        };
        let mut inner = inner.borrow_mut();
        let inner = &mut *inner;

        let Some(texture) = &inner.intermediate else {
            return Ok(());
        };

        // Clamp the same way as in capture_framebuffer().
        let output_rect = Rectangle::from_size(frame.output_size());
        let clamped_dst = match dst.intersection(output_rect) {
            Some(clamped) => clamped,
            None => return Ok(()),
        };
        let clamp_offset = clamped_dst.loc - dst.loc;

        // Filter damage by subregion, reusing the stored Vec to avoid allocation.
        let filtered = &mut inner.subregion_damage;
        filtered.clear();

        if let Some(subregion) = &self.subregion {
            // Convert to subregion coordinates.
            let mut crop = src.to_logical(1., Transform::Normal, &src.size);
            crop.loc += self.geometry.loc;
            subregion.filter_damage(crop, dst, damage, filtered);
        } else {
            filtered.extend(damage.iter());
        };

        // Adjust for clamped dst.
        if clamped_dst != dst {
            let r = Rectangle::new(clamp_offset, clamped_dst.size);
            filtered.retain_mut(|d| {
                if let Some(mut crop) = d.intersection(r) {
                    crop.loc -= clamp_offset;
                    *d = crop;
                    true
                } else {
                    false
                }
            });
        }

        if filtered.is_empty() {
            return Ok(());
        }
        let damage = &filtered[..];

        // Adjust src proportionally to the dst clamping.
        let src_loc = src.loc.to_logical(1., Transform::Normal, &src.size);
        let dst_to_src = src.size / dst.size.to_f64();
        let crop = Rectangle::new(
            src_loc + clamp_offset.to_f64().upscale(dst_to_src).to_logical(1.),
            clamped_dst.size.to_f64().upscale(dst_to_src).to_logical(1.),
        );

        let tex_src = {
            let c = inner.texture_crop;
            if c.size.w > 0 && c.size.h > 0 {
                c.to_f64()
            } else {
                Rectangle::from_size(texture.size().to_f64())
            }
        };

        let program = Shaders::get_from_frame(frame).postprocess_and_clip.clone();
        let tex_norm = Some((tex_src, texture.size().to_f64()));
        let uniforms = program
            .is_some()
            .then(|| self.compute_uniforms(crop, frame.transformation(), tex_norm));
        let uniforms = uniforms.as_ref().map_or(&[][..], |x| &x[..]);

        frame.render_texture_from_to(
            texture,
            tex_src,
            clamped_dst,
            damage,
            &[],
            // The intermediate texture has the same transform as the frame.
            frame.transformation().invert(),
            1.,
            program.as_ref(),
            uniforms,
        )
    }
}

impl<'render> RenderElement<TtyRenderer<'render>> for FramebufferEffectElement {
    fn capture_framebuffer(
        &self,
        frame: &mut TtyFrame<'_, '_, '_>,
        src: Rectangle<f64, Buffer>,
        dst: Rectangle<i32, Physical>,
        cache: &UserDataMap,
    ) -> Result<(), TtyRendererError<'render>> {
        let gles_frame = frame.as_gles_frame();
        RenderElement::<GlesRenderer>::capture_framebuffer(&self, gles_frame, src, dst, cache)?;
        Ok(())
    }

    fn draw(
        &self,
        frame: &mut TtyFrame<'_, '_, '_>,
        src: Rectangle<f64, Buffer>,
        dst: Rectangle<i32, Physical>,
        damage: &[Rectangle<i32, Physical>],
        opaque_regions: &[Rectangle<i32, Physical>],
        cache: Option<&UserDataMap>,
    ) -> Result<(), TtyRendererError<'render>> {
        let gles_frame = frame.as_gles_frame();
        RenderElement::<GlesRenderer>::draw(
            &self,
            gles_frame,
            src,
            dst,
            damage,
            opaque_regions,
            cache,
        )?;
        Ok(())
    }
}

impl Inner {
    fn new(renderer: &mut GlesRenderer) -> Self {
        Inner {
            framebuffer: None,
            blur: Blur::new(renderer),
            intermediate: None,
            subregion_damage: Vec::new(),
            texture_crop: Rectangle::from_size(Size::from((0, 0))),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn padded_capture_inset_is_exact_for_interior_and_edge_surfaces() {
        let output = Rectangle::from_size(Size::from((1920, 1080)));
        // Interior Control Center / floating card away from screen edges:
        let interior = Rectangle::new(Point::from((400, 300)), Size::from((300, 400)));
        let (padded, inset) = compute_padded_capture(interior, output, 24);
        assert_eq!(padded.loc, Point::from((376, 276)));
        assert_eq!(padded.size, Size::from((348, 448)));
        assert_eq!(inset, Point::from((24, 24)));

        // Top Bar anchored flush at (0, 0): top & left edges clamp to 0, so inset must be (0, 0).
        let top_bar = Rectangle::new(Point::from((0, 0)), Size::from((1920, 32)));
        let (padded, inset) = compute_padded_capture(top_bar, output, 24);
        assert_eq!(padded.loc, Point::from((0, 0)));
        assert_eq!(padded.size, Size::from((1920, 56)));
        assert_eq!(inset, Point::from((0, 0)));

        // Right-edge Control Center near right border (x=1610, w=300 => right edge at 1910):
        let right_panel = Rectangle::new(Point::from((1610, 44)), Size::from((300, 500)));
        let (padded, inset) = compute_padded_capture(right_panel, output, 24);
        assert_eq!(padded.loc, Point::from((1586, 20)));
        assert_eq!(padded.size, Size::from((334, 548)));
        assert_eq!(inset, Point::from((24, 24)));
    }
}
