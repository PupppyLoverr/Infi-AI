#version 100

//_DEFINES_

#if defined(EXTERNAL)
#extension GL_OES_EGL_image_external : require
#endif

precision highp float;
#if defined(EXTERNAL)
uniform samplerExternalOES tex;
#else
uniform sampler2D tex;
#endif

uniform float alpha;
varying vec2 v_coords;

#if defined(DEBUG_FLAGS)
uniform float tint;
#endif

uniform float niri_scale;

// Liquid-glass lensing (Solyra). lens: fallback shape box in clip-geo
// coordinates normalised to [0, 1]; refraction: (strength px, corner radius px).
uniform vec4 lens;
uniform vec2 refraction;

// solyra_glass_v1 v3 shapes: up to 16 independent rounded rectangles, each with
// box (x, y, w, h) normalised to clip-geo [0, 1] and meta (radius_px, lens_px,
// preset_id, reserved).
uniform vec4 shape0;  uniform vec4 meta0;
uniform vec4 shape1;  uniform vec4 meta1;
uniform vec4 shape2;  uniform vec4 meta2;
uniform vec4 shape3;  uniform vec4 meta3;
uniform vec4 shape4;  uniform vec4 meta4;
uniform vec4 shape5;  uniform vec4 meta5;
uniform vec4 shape6;  uniform vec4 meta6;
uniform vec4 shape7;  uniform vec4 meta7;
uniform vec4 shape8;  uniform vec4 meta8;
uniform vec4 shape9;  uniform vec4 meta9;
uniform vec4 shape10; uniform vec4 meta10;
uniform vec4 shape11; uniform vec4 meta11;
uniform vec4 shape12; uniform vec4 meta12;
uniform vec4 shape13; uniform vec4 meta13;
uniform vec4 shape14; uniform vec4 meta14;
uniform vec4 shape15; uniform vec4 meta15;
uniform float shape_count;
// Accessibility: refraction / frost / contrast scales (1.0 = native).
uniform vec4 mat_intensity;

uniform vec2 geo_size;
uniform vec4 corner_radius;
uniform mat3 input_to_geo;

float niri_rounding_alpha(vec2 coords, vec2 size, vec4 corner_radius);
float niri_is_linear();
float niri_hash12(vec2 p);
vec4 postprocess(vec4 color);

// Exact signed distance (px) from p to one normalised rounded box AND its exact
// analytical outward unit normal (eliminates 4x redundant finite-difference SDF
// evaluations per shape per fragment for smooth Intel iGPU performance).
float box_sdf(vec4 box, float radius, vec2 p, out vec2 n) {
    vec2 half_size = box.zw * geo_size * 0.5;
    vec2 local = p - (box.xy * geo_size + half_size);
    float r = min(radius, min(half_size.x, half_size.y));
    vec2 b = max(half_size - vec2(r), vec2(0.0));
    vec2 q = abs(local) - b;
    vec2 s = vec2(local.x >= 0.0 ? 1.0 : -1.0, local.y >= 0.0 ? 1.0 : -1.0);
    if (q.x > 0.0 && q.y > 0.0) {
        float len_q = length(q);
        n = len_q > 1e-5 ? (s * (q / len_q)) : normalize(s);
        return len_q - r;
    }
    if (q.x > q.y) {
        n = vec2(s.x, 0.0);
        return q.x - r;
    }
    n = vec2(0.0, s.y);
    return q.y - r;
}

// Keep the nearer shape. Strict `<` keeps the earlier shape on ties, so
// overlaps resolve deterministically to the shape added first.
void nearer(vec4 box, vec4 meta, vec2 p,
            inout float best, inout vec2 best_n, inout float best_k, inout float best_p) {
    vec2 n;
    float d = box_sdf(box, meta.x, p, n);
    if (d < best) {
        best = d;
        best_n = n;
        best_k = meta.y;
        best_p = meta.z;
    }
}

// Material parameters per preset (solyra_glass_v1 v3):
//   0 clear, 1 regular, 2 solid, 3 dark, 4 dock, 5 island, 6 popover, 7 window,
//   8 normal (crisp opaque/subtle surface, zero lensing),
//   9 acrylic (controlled frosted tint + grain, zero lensing).
void material_for(float preset, out vec3 mat_tint, out float tint_str,
                  out float rim, out float spec, out float shade, out float frost, out float grain) {
    mat_tint = vec3(1.0);
    tint_str = 0.05;
    rim = 0.30;
    spec = 0.48;
    shade = 0.10;
    frost = 0.0;
    grain = 0.0;
    if (preset > 0.5 && preset < 1.5) {        // regular
        tint_str = 0.12; rim = 0.25; spec = 0.30; shade = 0.14; frost = 0.18;
    } else if (preset > 1.5 && preset < 2.5) { // solid
        mat_tint = vec3(0.92); tint_str = 0.55; rim = 0.08; spec = 0.04; shade = 0.05;
    } else if (preset > 2.5 && preset < 3.5) { // dark glass
        mat_tint = vec3(0.04); tint_str = 0.34; rim = 0.32; spec = 0.42; shade = 0.10;
    } else if (preset > 3.5 && preset < 4.5) { // dock: adaptive Liquid Glass
        tint_str = 0.10; rim = 0.36; spec = 0.52; shade = 0.12;
    } else if (preset > 4.5 && preset < 5.5) { // island / notch
        mat_tint = vec3(0.02); tint_str = 0.46; rim = 0.34; spec = 0.44; shade = 0.08;
    } else if (preset > 5.5 && preset < 6.5) { // popover
        tint_str = 0.18; rim = 0.24; spec = 0.28; shade = 0.12; frost = 0.24;
    } else if (preset > 6.5 && preset < 7.5) { // window
        tint_str = 0.06; rim = 0.18; spec = 0.20; shade = 0.08; frost = 0.08;
    } else if (preset > 7.5 && preset < 8.5) { // v3 Normal mode: clean crisp surface
        mat_tint = vec3(0.11, 0.12, 0.15); tint_str = 0.94; rim = 0.06; spec = 0.0; shade = 0.04; frost = 0.0;
    } else if (preset > 8.5) {                 // v3 Acrylic mode: frosted veil + grain
        mat_tint = vec3(0.12, 0.13, 0.17); tint_str = 0.62; rim = 0.14; spec = 0.08; shade = 0.06; frost = 0.38; grain = 0.028;
    }
}

void main() {
    vec3 coords_geo = input_to_geo * vec3(v_coords, 1.0);
    vec2 p = coords_geo.xy * geo_size;
    float glass_cov = 1.0;
    float d = 1.0;
    vec2 n = vec2(0.0);
    float k = 0.0;
    float prst = -1.0;
    if (shape_count > 0.5) {
        float best = 1e9;
        nearer(shape0, meta0, p, best, n, k, prst);
        if (shape_count > 1.5)  nearer(shape1,  meta1,  p, best, n, k, prst);
        if (shape_count > 2.5)  nearer(shape2,  meta2,  p, best, n, k, prst);
        if (shape_count > 3.5)  nearer(shape3,  meta3,  p, best, n, k, prst);
        if (shape_count > 4.5)  nearer(shape4,  meta4,  p, best, n, k, prst);
        if (shape_count > 5.5)  nearer(shape5,  meta5,  p, best, n, k, prst);
        if (shape_count > 6.5)  nearer(shape6,  meta6,  p, best, n, k, prst);
        if (shape_count > 7.5)  nearer(shape7,  meta7,  p, best, n, k, prst);
        if (shape_count > 8.5)  nearer(shape8,  meta8,  p, best, n, k, prst);
        if (shape_count > 9.5)  nearer(shape9,  meta9,  p, best, n, k, prst);
        if (shape_count > 10.5) nearer(shape10, meta10, p, best, n, k, prst);
        if (shape_count > 11.5) nearer(shape11, meta11, p, best, n, k, prst);
        if (shape_count > 12.5) nearer(shape12, meta12, p, best, n, k, prst);
        if (shape_count > 13.5) nearer(shape13, meta13, p, best, n, k, prst);
        if (shape_count > 14.5) nearer(shape14, meta14, p, best, n, k, prst);
        if (shape_count > 15.5) nearer(shape15, meta15, p, best, n, k, prst);
        d = best;
        // One logical pixel of antialiasing on the analytic shape's edge.
        glass_cov = clamp(0.5 - d, 0.0, 1.0);
    } else if (refraction.x > 0.0 && lens.z > 0.0 && lens.w > 0.0) {
        d = box_sdf(lens, refraction.y, p, n);
        k = refraction.x;
    }

    vec4 color;
    float band = max(k * 1.7, 7.0);
    float edge_t = (k <= 0.0 || d > 0.0) ? 0.0 : clamp(1.0 + d / band, 0.0, 1.0);
    float f = pow(edge_t, 2.3);
    if (f > 0.0) {
        vec2 per_tex = vec2(input_to_geo[0][0], input_to_geo[1][1]) * geo_size;
        vec2 off = -n * f * k / max(per_tex, vec2(1.0));
        vec4 cg = texture2D(tex, v_coords + off);
        float cr = texture2D(tex, v_coords + off * 1.14).r;
        float cb = texture2D(tex, v_coords + off * 0.86).b;
        color = vec4(cr, cg.g, cb, cg.a);
    } else {
        color = texture2D(tex, v_coords);
    }

    // Material pass (solyra_glass_v1 shapes only): works cleanly in linear light
    // when blur is active (linear_encode > 0.5) so sRGB tint constants never
    // brighten into milky grey after postprocess gamma encoding.
    if (shape_count > 0.5 && prst >= 0.0 && d < 0.0) {
        vec3 mat_tint;
        float tint_str, rim, spec, shade, frost, grain;
        material_for(prst, mat_tint, tint_str, rim, spec, shade, frost, grain);
        float frost_s = max(mat_intensity.y, 0.0);
        float contrast_s = max(mat_intensity.z, 0.5);
        bool lin = niri_is_linear() > 0.5;
        tint_str = clamp(tint_str * mix(1.0, contrast_s, 0.5), 0.0, 0.98);
        frost = clamp(frost * frost_s, 0.0, 0.85);
        rim *= mix(1.0, contrast_s, 0.35);

        // Estimate perceptual backdrop luminance with 5 taps (no CPU readback).
        vec2 per_tex2 = vec2(input_to_geo[0][0], input_to_geo[1][1]) * geo_size;
        vec2 tap = vec2(24.0) / max(per_tex2, vec2(1.0));
        vec3 acc = (texture2D(tex, v_coords).rgb
            + texture2D(tex, v_coords + vec2(tap.x, 0.0)).rgb
            + texture2D(tex, v_coords - vec2(tap.x, 0.0)).rgb
            + texture2D(tex, v_coords + vec2(0.0, tap.y)).rgb
            + texture2D(tex, v_coords - vec2(0.0, tap.y)).rgb) * 0.2;
        vec3 acc_srgb = lin ? pow(max(acc, vec3(0.0)), vec3(1.0 / 2.2)) : acc;
        float luma = dot(acc_srgb, vec3(0.2126, 0.7152, 0.0722));

        // Adaptive tint: darken gently over bright backdrops, lift softly over dark ones.
        float adapt = (luma - 0.5) * 2.0;
        vec3 tint_srgb = mat_tint;
        if (mat_tint.r > 0.99 && mat_tint.g > 0.99 && mat_tint.b > 0.99) {
            tint_srgb = mix(vec3(1.0), vec3(0.06), clamp(adapt, 0.0, 1.0) * 0.55);
        }
        vec3 tint_val = lin ? pow(max(tint_srgb, vec3(0.0)), vec3(2.2)) : tint_srgb;
        float luma_gain = (prst > 7.5 && prst < 8.5) ? 1.0 : clamp(luma + 0.58, 0.44, 1.24);
        color.rgb = mix(color.rgb, tint_val * luma_gain, tint_str);

        if (frost > 0.0) {
            float g = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
            color.rgb = mix(color.rgb, vec3(g) * 1.04 + (lin ? 0.012 : 0.04), frost);
        }
        if (grain > 0.0) {
            color.rgb += (niri_hash12(gl_FragCoord.xy) - 0.5) * grain;
        }

        // Inner luminous refraction bevel + directional Cupertino specular highlights
        // (skipped for Normal mode where spec == 0.0).
        if (spec > 0.001) {
            float corner_w = clamp(abs(n.x * n.y) * 2.4, 0.0, 1.0);
            float inner_bevel = smoothstep(-9.0, -1.5, d) * (1.0 - smoothstep(-1.4, 0.0, d));
            float key_dir = max(dot(n, normalize(vec2(-0.70, -0.71))), 0.0);
            float bounce_dir = max(dot(n, normalize(vec2(0.70, 0.71))), 0.0);
            float bevel_gain = lin ? 0.65 : 1.0;
            color.rgb += rim * bevel_gain * inner_bevel * (0.14 + 0.28 * pow(key_dir, 1.6) + 0.18 * pow(bounce_dir, 2.0)) * (0.65 + 0.55 * corner_w);

            float hairline = smoothstep(-1.8, 0.0, d);
            float top_left_spec = pow(key_dir, 2.4) * (0.55 + 0.65 * corner_w);
            float bot_right_spec = pow(bounce_dir, 2.8) * (0.35 + 0.55 * corner_w);
            float top_edge_sheen = clamp(-n.y, 0.0, 1.0) * 0.24;
            color.rgb += spec * bevel_gain * hairline * (top_left_spec * 0.62 + bot_right_spec * 0.34 + top_edge_sheen);
        } else {
            // Normal / crisp mode: clean subtle 1 px structural rim.
            float hairline = smoothstep(-1.2, 0.0, d);
            color.rgb += rim * hairline * (lin ? 0.35 : 0.6);
        }

        // Subtle inner depth shade along the bottom edge.
        color.rgb -= shade * smoothstep(-6.0, 0.0, d) * clamp(n.y, 0.0, 1.0) * 0.16;
        color.rgb = clamp(color.rgb, 0.0, 1.0);
    }

#if defined(NO_ALPHA)
    color = vec4(color.rgb, 1.0);
#endif

    color = postprocess(color);

    if (coords_geo.x < 0.0 || 1.0 < coords_geo.x || coords_geo.y < 0.0 || 1.0 < coords_geo.y) {
        color = vec4(0.0);
    } else {
        color = color * niri_rounding_alpha(coords_geo.xy * geo_size, geo_size, corner_radius);
    }

    color = color * glass_cov;
    color = color * alpha;

#if defined(DEBUG_FLAGS)
    if (tint == 1.0)
        color = vec4(0.0, 0.2, 0.0, 0.2) + color * 0.8;
#endif

    gl_FragColor = color;
}
