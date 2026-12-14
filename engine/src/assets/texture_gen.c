/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/texture_gen.h>
#include <afterlight/noise.h>
#include <math.h>
#include <stdlib.h>

static unsigned char to_u8(float v) {
    return (unsigned char)roundf(af_saturate(v) * 255.0f);
}

static void write_rgba(unsigned char *dst, af_color c) {
    dst[0] = to_u8(c.r);
    dst[1] = to_u8(c.g);
    dst[2] = to_u8(c.b);
    dst[3] = to_u8(c.a);
}

static af_color lerp_color(af_color a, af_color b, float t) {
    float s = af_saturate(t);
    return (af_color){af_lerp(a.r, b.r, s), af_lerp(a.g, b.g, s), af_lerp(a.b, b.b, s), af_lerp(a.a, b.a, s)};
}

static bool alloc_tex(uint32_t w, uint32_t h, af_texture_buffer *out) {
    if (!out || w == 0u || h == 0u || w > 4096u || h > 4096u)
        return false;
    unsigned char *px = calloc((size_t)w * (size_t)h * 4u, 1u);
    if (!px)
        return false;
    *out = (af_texture_buffer){.rgba = px, .width = w, .height = h};
    return true;
}

void af_texture_buffer_free(af_texture_buffer *buf) {
    if (!buf)
        return;
    free(buf->rgba);
    *buf = (af_texture_buffer){0};
}

bool af_texgen_checker(uint32_t w, uint32_t h, uint32_t cells, af_color a, af_color b, af_texture_buffer *out) {
    if (cells == 0u || !alloc_tex(w, h, out))
        return false;
    for (uint32_t y = 0; y < h; ++y) {
        uint32_t cy = (uint32_t)floorf((float)y / (float)h * (float)cells);
        for (uint32_t x = 0; x < w; ++x) {
            uint32_t cx = (uint32_t)floorf((float)x / (float)w * (float)cells);
            write_rgba(out->rgba + ((size_t)y * w + x) * 4u, ((cx + cy) & 1u) ? b : a);
        }
    }
    return true;
}

bool af_texgen_brick(uint32_t w, uint32_t h, uint32_t cols, uint32_t rows, float mortar_fraction, af_color brick,
                     af_color mortar, af_texture_buffer *out) {
    if (cols == 0u || rows == 0u || !isfinite(mortar_fraction) || !alloc_tex(w, h, out))
        return false;
    float mf = af_clamp(mortar_fraction, 0.0f, 0.45f);
    for (uint32_t y = 0; y < h; ++y) {
        float v = (float)y / (float)h * (float)rows;
        uint32_t row = (uint32_t)floorf(v);
        float fy = v - (float)row;
        for (uint32_t x = 0; x < w; ++x) {
            float u = (float)x / (float)w * (float)cols + ((row & 1u) ? 0.5f : 0.0f);
            float fx = u - floorf(u);
            bool is_mortar = (fx < mf || fy < mf);
            write_rgba(out->rgba + ((size_t)y * w + x) * 4u, is_mortar ? mortar : brick);
        }
    }
    return true;
}

bool af_texgen_fbm(uint32_t w, uint32_t h, float frequency, int octaves, uint32_t seed, af_color low, af_color high,
                   af_texture_buffer *out) {
    if (!isfinite(frequency) || frequency <= 0.0f || !alloc_tex(w, h, out))
        return false;
    for (uint32_t y = 0; y < h; ++y) {
        float fy = (float)y / (float)h * frequency;
        for (uint32_t x = 0; x < w; ++x) {
            float fx = (float)x / (float)w * frequency;
            float n = af_noise_fbm2(fx, fy, seed, octaves, 2.0f, 0.5f) * 0.5f + 0.5f;
            write_rgba(out->rgba + ((size_t)y * w + x) * 4u, lerp_color(low, high, n));
        }
    }
    return true;
}

bool af_texgen_worley(uint32_t w, uint32_t h, float scale, uint32_t seed, af_color center_color, af_color edge_color,
                      af_texture_buffer *out) {
    if (!isfinite(scale) || scale <= 0.0f || !alloc_tex(w, h, out))
        return false;
    for (uint32_t y = 0; y < h; ++y) {
        float fy = (float)y / (float)h * scale;
        for (uint32_t x = 0; x < w; ++x) {
            float fx = (float)x / (float)w * scale;
            float f2 = 0.0f;
            float f1 = af_noise_worley2(fx, fy, seed, &f2);
            float t = af_saturate(f1);
            write_rgba(out->rgba + ((size_t)y * w + x) * 4u, lerp_color(center_color, edge_color, t));
        }
    }
    return true;
}

bool af_texgen_wood(uint32_t w, uint32_t h, float rings, float turbulence, uint32_t seed, af_color light_wood,
                    af_color dark_wood, af_texture_buffer *out) {
    if (!isfinite(rings) || rings <= 0.0f || !isfinite(turbulence) || !alloc_tex(w, h, out))
        return false;
    for (uint32_t y = 0; y < h; ++y) {
        float ny = (float)y / (float)h - 0.5f;
        for (uint32_t x = 0; x < w; ++x) {
            float nx = (float)x / (float)w - 0.5f;
            float dist = hypotf(nx, ny);
            float turb = af_noise_fbm2(nx * 6.0f, ny * 6.0f, seed, 4, 2.0f, 0.5f) * turbulence;
            float ring = 0.5f + 0.5f * sinf((dist + turb) * rings * AF_TAU);
            write_rgba(out->rgba + ((size_t)y * w + x) * 4u, lerp_color(dark_wood, light_wood, ring));
        }
    }
    return true;
}

static float sample_luma(const unsigned char *rgba, uint32_t w, uint32_t h, int x, int y, bool tileable) {
    if (tileable) {
        x = ((x % (int)w) + (int)w) % (int)w;
        y = ((y % (int)h) + (int)h) % (int)h;
    } else {
        if (x < 0)
            x = 0;
        if (x >= (int)w)
            x = (int)w - 1;
        if (y < 0)
            y = 0;
        if (y >= (int)h)
            y = (int)h - 1;
    }
    const unsigned char *p = rgba + ((size_t)y * w + (size_t)x) * 4u;
    return (0.299f * (float)p[0] + 0.587f * (float)p[1] + 0.114f * (float)p[2]) / 255.0f;
}

bool af_texgen_height_to_normal(const unsigned char *height_rgba, uint32_t w, uint32_t h, float strength, bool tileable,
                                af_texture_buffer *out_normal) {
    if (!height_rgba || !isfinite(strength) || !alloc_tex(w, h, out_normal))
        return false;
    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            int ix = (int)x, iy = (int)y;
            float tl = sample_luma(height_rgba, w, h, ix - 1, iy - 1, tileable);
            float t = sample_luma(height_rgba, w, h, ix, iy - 1, tileable);
            float tr = sample_luma(height_rgba, w, h, ix + 1, iy - 1, tileable);
            float l = sample_luma(height_rgba, w, h, ix - 1, iy, tileable);
            float r = sample_luma(height_rgba, w, h, ix + 1, iy, tileable);
            float bl = sample_luma(height_rgba, w, h, ix - 1, iy + 1, tileable);
            float b = sample_luma(height_rgba, w, h, ix, iy + 1, tileable);
            float br = sample_luma(height_rgba, w, h, ix + 1, iy + 1, tileable);
            float dx = (tr + 2.0f * r + br) - (tl + 2.0f * l + bl);
            float dy = (bl + 2.0f * b + br) - (tl + 2.0f * t + tr);
            af_vec3 n = af_vec3_normalize((af_vec3){-dx * strength, -dy * strength, 1.0f});
            unsigned char *dst = out_normal->rgba + ((size_t)y * w + x) * 4u;
            dst[0] = to_u8(n.x * 0.5f + 0.5f);
            dst[1] = to_u8(n.y * 0.5f + 0.5f);
            dst[2] = to_u8(n.z * 0.5f + 0.5f);
            dst[3] = 255u;
        }
    }
    return true;
}

bool af_texgen_pack_metallic_roughness(const unsigned char *roughness_u8, const unsigned char *metallic_u8, uint32_t w,
                                       uint32_t h, af_texture_buffer *out_mr) {
    if (!alloc_tex(w, h, out_mr))
        return false;
    size_t count = (size_t)w * (size_t)h;
    for (size_t i = 0; i < count; ++i) {
        out_mr->rgba[i * 4u + 0u] = 255u;
        out_mr->rgba[i * 4u + 1u] = roughness_u8 ? roughness_u8[i] : 255u;
        out_mr->rgba[i * 4u + 2u] = metallic_u8 ? metallic_u8[i] : 0u;
        out_mr->rgba[i * 4u + 3u] = 255u;
    }
    return true;
}
