/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/color.h>

#include <math.h>
#include <stdio.h>

static int fail(const char *msg) {
    fprintf(stderr, "color test failed: %s\n", msg);
    return 1;
}

static bool near(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

int main(void) {
    /* Hex & u32 packing. */
    af_color c;
    if (!af_color_from_hex("#ff8040", &c)) {
        return fail("hex parse #ff8040 failed");
    }
    if (!near(c.r, 1.0f, 1e-3f) || !near(c.g, 128.0f / 255.0f, 1e-3f) || !near(c.b, 64.0f / 255.0f, 1e-3f) ||
        !near(c.a, 1.0f, 1e-3f)) {
        return fail("hex #ff8040 values wrong");
    }
    if (af_color_to_u32_rgba(c) != 0xFF8040FFU) {
        return fail("u32 pack mismatch");
    }
    af_color short_hex;
    if (!af_color_from_hex("0f8", &short_hex) || af_color_to_u32_rgba(short_hex) != 0x00FF88FFU) {
        return fail("3-digit hex parse failed");
    }
    if (af_color_from_hex("#zzzzzz", &short_hex)) {
        return fail("invalid hex should fail");
    }

    /* sRGB <-> linear round-trip. */
    af_color lin = af_color_srgb_to_linear(c);
    af_color back = af_color_linear_to_srgb(lin);
    if (!near(back.r, c.r, 1e-4f) || !near(back.g, c.g, 1e-4f) || !near(back.b, c.b, 1e-4f)) {
        return fail("sRGB round-trip failed");
    }
    if (!near(af_srgb_to_linear_channel(0.5f), 0.21404f, 1e-3f)) {
        return fail("sRGB 0.5 -> linear value wrong");
    }

    /* HSV & HSL round-trip. */
    af_color_hsv hsv = af_color_to_hsv(c);
    af_color from_hsv = af_color_from_hsv(hsv);
    if (!near(from_hsv.r, c.r, 1e-4f) || !near(from_hsv.g, c.g, 1e-4f) || !near(from_hsv.b, c.b, 1e-4f)) {
        return fail("HSV round-trip failed");
    }
    af_color_hsl hsl = af_color_to_hsl(c);
    af_color from_hsl = af_color_from_hsl(hsl);
    if (!near(from_hsl.r, c.r, 1e-4f) || !near(from_hsl.g, c.g, 1e-4f) || !near(from_hsl.b, c.b, 1e-4f)) {
        return fail("HSL round-trip failed");
    }

    /* Oklab round-trip & perceptual midpoint. */
    af_color_oklab lab = af_color_linear_to_oklab(lin);
    af_color from_lab = af_color_oklab_to_linear(lab);
    if (!near(from_lab.r, lin.r, 1e-4f) || !near(from_lab.g, lin.g, 1e-4f) || !near(from_lab.b, lin.b, 1e-4f)) {
        return fail("Oklab round-trip failed");
    }
    af_color mid = af_color_lerp_oklab(af_color_rgba(1.0f, 0.0f, 0.0f, 1.0f), af_color_rgba(0.0f, 0.0f, 1.0f, 1.0f), 0.5f);
    if (af_color_luminance(mid) <= 0.05f) {
        return fail("Oklab lerp midpoint too dark");
    }

    /* Kelvin temperature: candle (2000K) warmer than daylight (6500K), blue sky (12000K) cooler. */
    af_color warm = af_color_from_kelvin(2000.0f);
    af_color day = af_color_from_kelvin(6500.0f);
    af_color cool = af_color_from_kelvin(12000.0f);
    if (!(warm.r > warm.b && day.r > 0.8f && day.b > 0.8f && cool.b > cool.r)) {
        return fail("Kelvin color temperature ordering wrong");
    }

    /* WCAG contrast ratio: black vs white = 21:1. */
    float cr = af_color_contrast_ratio(af_color_rgba(0.0f, 0.0f, 0.0f, 1.0f), af_color_rgba(1.0f, 1.0f, 1.0f, 1.0f));
    if (!near(cr, 21.0f, 1e-3f)) {
        return fail("WCAG white/black contrast should be 21:1");
    }

    /* Exposure +1 EV doubles linear radiance. */
    af_color exp1 = af_color_adjust_exposure(af_color_rgba(0.25f, 0.5f, 0.75f, 1.0f), 1.0f);
    if (!near(exp1.r, 0.5f, 1e-5f) || !near(exp1.g, 1.0f, 1e-5f) || !near(exp1.b, 1.5f, 1e-5f)) {
        return fail("exposure adjustment failed");
    }

    /* Tonemappers map HDR monotonically into [0, 1]. */
    af_vec3 lo = {0.2f, 0.2f, 0.2f};
    af_vec3 hi = {10.0f, 10.0f, 10.0f};
    af_vec3 r_lo = af_tonemap_reinhard(lo), r_hi = af_tonemap_reinhard(hi);
    af_vec3 a_lo = af_tonemap_aces(lo), a_hi = af_tonemap_aces(hi);
    af_vec3 g_lo = af_tonemap_agx(lo), g_hi = af_tonemap_agx(hi);
    if (!(r_hi.x > r_lo.x && r_hi.x < 1.0f && a_hi.x > a_lo.x && a_hi.x <= 1.0f && g_hi.x > g_lo.x && g_hi.x <= 1.0f)) {
        return fail("tonemapper monotonicity/range failed");
    }

    /* 3D LUT identity sampling. */
    af_color_lut3d lut;
    if (!af_color_lut3d_init_identity(&lut, 17U)) {
        return fail("lut3d init failed");
    }
    af_vec3 probe = {0.37f, 0.62f, 0.19f};
    af_vec3 sampled = af_color_lut3d_sample(&lut, probe);
    if (!near(sampled.x, probe.x, 1e-4f) || !near(sampled.y, probe.y, 1e-4f) || !near(sampled.z, probe.z, 1e-4f)) {
        af_color_lut3d_destroy(&lut);
        return fail("identity lut3d sample mismatch");
    }
    af_color_lut3d_destroy(&lut);
    return 0;
}
