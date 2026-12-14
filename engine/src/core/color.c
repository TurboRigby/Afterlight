/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/color.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float clamp01(float v) {
    if (v < 0.0f) {
        return 0.0f;
    }
    if (v > 1.0f) {
        return 1.0f;
    }
    return v;
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return 10 + (c - 'a');
    }
    if (c >= 'A' && c <= 'F') {
        return 10 + (c - 'A');
    }
    return -1;
}

af_color af_color_rgba(float r, float g, float b, float a) {
    return (af_color){r, g, b, a};
}

af_color af_color_from_u32_rgba(uint32_t rgba) {
    float inv = 1.0f / 255.0f;
    return (af_color){
        (float)((rgba >> 24U) & 0xFFU) * inv,
        (float)((rgba >> 16U) & 0xFFU) * inv,
        (float)((rgba >> 8U) & 0xFFU) * inv,
        (float)(rgba & 0xFFU) * inv,
    };
}

uint32_t af_color_to_u32_rgba(af_color c) {
    uint32_t r = (uint32_t)lroundf(clamp01(c.r) * 255.0f);
    uint32_t g = (uint32_t)lroundf(clamp01(c.g) * 255.0f);
    uint32_t b = (uint32_t)lroundf(clamp01(c.b) * 255.0f);
    uint32_t a = (uint32_t)lroundf(clamp01(c.a) * 255.0f);
    return (r << 24U) | (g << 16U) | (b << 8U) | a;
}

bool af_color_from_hex(const char *hex, af_color *out_srgb) {
    if (!hex || !out_srgb) {
        return false;
    }
    if (*hex == '#') {
        ++hex;
    }
    size_t len = strlen(hex);
    uint8_t rgba[4] = {0, 0, 0, 255};
    if (len == 3U || len == 4U) {
        for (size_t i = 0U; i < len; ++i) {
            int n = hex_nibble(hex[i]);
            if (n < 0) {
                return false;
            }
            rgba[i] = (uint8_t)((n << 4) | n);
        }
    } else if (len == 6U || len == 8U) {
        size_t comps = len / 2U;
        for (size_t i = 0U; i < comps; ++i) {
            int hi = hex_nibble(hex[i * 2U]);
            int lo = hex_nibble(hex[i * 2U + 1U]);
            if (hi < 0 || lo < 0) {
                return false;
            }
            rgba[i] = (uint8_t)((hi << 4) | lo);
        }
    } else {
        return false;
    }

    float inv = 1.0f / 255.0f;
    out_srgb->r = (float)rgba[0] * inv;
    out_srgb->g = (float)rgba[1] * inv;
    out_srgb->b = (float)rgba[2] * inv;
    out_srgb->a = (float)rgba[3] * inv;
    return true;
}

float af_srgb_to_linear_channel(float s) {
    if (s <= 0.04045f) {
        return s / 12.92f;
    }
    return powf((s + 0.055f) / 1.055f, 2.4f);
}

float af_linear_to_srgb_channel(float l) {
    if (l <= 0.0f) {
        return 0.0f;
    }
    if (l <= 0.0031308f) {
        return l * 12.92f;
    }
    return 1.055f * powf(l, 1.0f / 2.4f) - 0.055f;
}

af_color af_color_srgb_to_linear(af_color srgb) {
    return (af_color){
        af_srgb_to_linear_channel(srgb.r),
        af_srgb_to_linear_channel(srgb.g),
        af_srgb_to_linear_channel(srgb.b),
        srgb.a,
    };
}

af_color af_color_linear_to_srgb(af_color linear) {
    return (af_color){
        af_linear_to_srgb_channel(linear.r),
        af_linear_to_srgb_channel(linear.g),
        af_linear_to_srgb_channel(linear.b),
        linear.a,
    };
}

af_color_hsv af_color_to_hsv(af_color rgb) {
    float max_c = fmaxf(rgb.r, fmaxf(rgb.g, rgb.b));
    float min_c = fminf(rgb.r, fminf(rgb.g, rgb.b));
    float delta = max_c - min_c;

    float h = 0.0f;
    if (delta > 1e-6f) {
        if (max_c == rgb.r) {
            h = 60.0f * fmodf((rgb.g - rgb.b) / delta, 6.0f);
        } else if (max_c == rgb.g) {
            h = 60.0f * (((rgb.b - rgb.r) / delta) + 2.0f);
        } else {
            h = 60.0f * (((rgb.r - rgb.g) / delta) + 4.0f);
        }
        if (h < 0.0f) {
            h += 360.0f;
        }
    }
    float s = (max_c > 1e-6f) ? (delta / max_c) : 0.0f;
    return (af_color_hsv){h, s, max_c, rgb.a};
}

af_color af_color_from_hsv(af_color_hsv hsv) {
    float h = fmodf(hsv.h, 360.0f);
    if (h < 0.0f) {
        h += 360.0f;
    }
    float c = hsv.v * hsv.s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = hsv.v - c;

    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (h < 60.0f) {
        r = c; g = x;
    } else if (h < 120.0f) {
        r = x; g = c;
    } else if (h < 180.0f) {
        g = c; b = x;
    } else if (h < 240.0f) {
        g = x; b = c;
    } else if (h < 300.0f) {
        r = x; b = c;
    } else {
        r = c; b = x;
    }
    return (af_color){r + m, g + m, b + m, hsv.a};
}

af_color_hsl af_color_to_hsl(af_color rgb) {
    float max_c = fmaxf(rgb.r, fmaxf(rgb.g, rgb.b));
    float min_c = fminf(rgb.r, fminf(rgb.g, rgb.b));
    float delta = max_c - min_c;
    float l = 0.5f * (max_c + min_c);

    float h = 0.0f;
    float s = 0.0f;
    if (delta > 1e-6f) {
        s = delta / (1.0f - fabsf(2.0f * l - 1.0f));
        if (max_c == rgb.r) {
            h = 60.0f * fmodf((rgb.g - rgb.b) / delta, 6.0f);
        } else if (max_c == rgb.g) {
            h = 60.0f * (((rgb.b - rgb.r) / delta) + 2.0f);
        } else {
            h = 60.0f * (((rgb.r - rgb.g) / delta) + 4.0f);
        }
        if (h < 0.0f) {
            h += 360.0f;
        }
    }
    return (af_color_hsl){h, s, l, rgb.a};
}

af_color af_color_from_hsl(af_color_hsl hsl) {
    float h = fmodf(hsl.h, 360.0f);
    if (h < 0.0f) {
        h += 360.0f;
    }
    float c = (1.0f - fabsf(2.0f * hsl.l - 1.0f)) * hsl.s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = hsl.l - 0.5f * c;

    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (h < 60.0f) {
        r = c; g = x;
    } else if (h < 120.0f) {
        r = x; g = c;
    } else if (h < 180.0f) {
        g = c; b = x;
    } else if (h < 240.0f) {
        g = x; b = c;
    } else if (h < 300.0f) {
        r = x; b = c;
    } else {
        r = c; b = x;
    }
    return (af_color){r + m, g + m, b + m, hsl.a};
}

/* Björn Ottosson's Oklab forward & inverse transforms (linear sRGB <-> Oklab). */
af_color_oklab af_color_linear_to_oklab(af_color c) {
    float l = 0.4122214708f * c.r + 0.5363325363f * c.g + 0.0514459929f * c.b;
    float m = 0.2119034982f * c.r + 0.6806995451f * c.g + 0.1073969566f * c.b;
    float s = 0.0883024619f * c.r + 0.2817188376f * c.g + 0.6299787005f * c.b;

    float l_ = cbrtf(l);
    float m_ = cbrtf(m);
    float s_ = cbrtf(s);

    return (af_color_oklab){
        0.2104542553f * l_ + 0.7936177850f * m_ - 0.0040720468f * s_,
        1.9779984951f * l_ - 2.4285922050f * m_ + 0.4505937099f * s_,
        0.0259040371f * l_ + 0.7827717662f * m_ - 0.8086757660f * s_,
        c.a,
    };
}

af_color af_color_oklab_to_linear(af_color_oklab lab) {
    float l_ = lab.L + 0.3963377774f * lab.a + 0.2158037573f * lab.b;
    float m_ = lab.L - 0.1055613458f * lab.a - 0.0638541728f * lab.b;
    float s_ = lab.L - 0.0894841775f * lab.a - 1.2914855480f * lab.b;

    float l = l_ * l_ * l_;
    float m = m_ * m_ * m_;
    float s = s_ * s_ * s_;

    return (af_color){
        +4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
        -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
        -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s,
        lab.alpha,
    };
}

af_color af_color_lerp_oklab(af_color linear_a, af_color linear_b, float t) {
    af_color_oklab la = af_color_linear_to_oklab(linear_a);
    af_color_oklab lb = af_color_linear_to_oklab(linear_b);
    af_color_oklab mix = {
        la.L + (lb.L - la.L) * t,
        la.a + (lb.a - la.a) * t,
        la.b + (lb.b - la.b) * t,
        la.alpha + (lb.alpha - la.alpha) * t,
    };
    return af_color_oklab_to_linear(mix);
}

af_color af_color_from_kelvin(float kelvin) {
    float k = kelvin;
    if (k < 1000.0f) {
        k = 1000.0f;
    } else if (k > 40000.0f) {
        k = 40000.0f;
    }
    float temp = k * 0.01f;
    float r, g, b;

    if (temp <= 66.0f) {
        r = 1.0f;
        g = (99.4708025861f * logf(temp) - 161.1195681661f) / 255.0f;
        if (temp <= 19.0f) {
            b = 0.0f;
        } else {
            b = (138.5177312231f * logf(temp - 10.0f) - 305.0447927307f) / 255.0f;
        }
    } else {
        r = (329.698727446f * powf(temp - 60.0f, -0.1332047592f)) / 255.0f;
        g = (288.1221695283f * powf(temp - 60.0f, -0.0755148492f)) / 255.0f;
        b = 1.0f;
    }

    af_color srgb = {clamp01(r), clamp01(g), clamp01(b), 1.0f};
    return af_color_srgb_to_linear(srgb);
}

float af_color_luminance(af_color linear) {
    return 0.2126f * linear.r + 0.7152f * linear.g + 0.0722f * linear.b;
}

float af_color_contrast_ratio(af_color linear_a, af_color linear_b) {
    float la = fmaxf(0.0f, af_color_luminance(linear_a));
    float lb = fmaxf(0.0f, af_color_luminance(linear_b));
    float hi = fmaxf(la, lb);
    float lo = fminf(la, lb);
    return (hi + 0.05f) / (lo + 0.05f);
}

af_color af_color_adjust_exposure(af_color linear, float ev_stops) {
    float gain = powf(2.0f, ev_stops);
    return (af_color){linear.r * gain, linear.g * gain, linear.b * gain, linear.a};
}

af_vec3 af_tonemap_reinhard(af_vec3 hdr) {
    float r = fmaxf(0.0f, hdr.x);
    float g = fmaxf(0.0f, hdr.y);
    float b = fmaxf(0.0f, hdr.z);
    return (af_vec3){r / (1.0f + r), g / (1.0f + g), b / (1.0f + b)};
}

static float aces_channel(float x) {
    float a = 2.51f;
    float b = 0.03f;
    float c = 2.43f;
    float d = 0.59f;
    float e = 0.14f;
    float v = fmaxf(0.0f, x);
    return clamp01((v * (a * v + b)) / (v * (c * v + d) + e));
}

af_vec3 af_tonemap_aces(af_vec3 hdr) {
    return (af_vec3){aces_channel(hdr.x), aces_channel(hdr.y), aces_channel(hdr.z)};
}

static float agx_contrast_approx(float x) {
    float x2 = x * x;
    float x4 = x2 * x2;
    return +15.5f * x4 * x2 - 40.14f * x4 * x + 31.96f * x4 - 6.868f * x2 * x + 0.4298f * x2 + 0.1191f * x - 0.00232f;
}

af_vec3 af_tonemap_agx(af_vec3 hdr) {
    af_vec3 v = {fmaxf(1e-6f, hdr.x), fmaxf(1e-6f, hdr.y), fmaxf(1e-6f, hdr.z)};
    /* AgX inset matrix (row-major). */
    float r = 0.842479062253094f * v.x + 0.0784335999999992f * v.y + 0.0792237451477643f * v.z;
    float g = 0.0423282422610123f * v.x + 0.878468636469772f * v.y + 0.0791661274605434f * v.z;
    float b = 0.0423756549057051f * v.x + 0.0784336f * v.y + 0.879142973793104f * v.z;

    const float min_ev = -12.47393f;
    const float max_ev = 4.026069f;
    float inv_span = 1.0f / (max_ev - min_ev);

    r = clamp01((log2f(fmaxf(1e-6f, r)) - min_ev) * inv_span);
    g = clamp01((log2f(fmaxf(1e-6f, g)) - min_ev) * inv_span);
    b = clamp01((log2f(fmaxf(1e-6f, b)) - min_ev) * inv_span);

    r = agx_contrast_approx(r);
    g = agx_contrast_approx(g);
    b = agx_contrast_approx(b);

    /* AgX outset matrix. */
    float out_r = +1.19687900512017f * r - 0.0980208811401368f * g - 0.0990297440797205f * b;
    float out_g = -0.0528968517574562f * r + 1.15190312990417f * g - 0.0989611768448433f * b;
    float out_b = -0.0529716355144438f * r - 0.0980434501171241f * g + 1.15107367264116f * b;

    /* Convert AgX sRGB-like curve output back to linear. */
    return (af_vec3){
        powf(clamp01(out_r), 2.2f),
        powf(clamp01(out_g), 2.2f),
        powf(clamp01(out_b), 2.2f),
    };
}

bool af_color_lut3d_init_identity(af_color_lut3d *lut, uint32_t size) {
    if (!lut || size < 2U || size > 65U) {
        return false;
    }
    memset(lut, 0, sizeof(*lut));
    size_t total = (size_t)size * (size_t)size * (size_t)size;
    lut->entries = (af_vec3 *)malloc(sizeof(af_vec3) * total);
    if (!lut->entries) {
        return false;
    }
    lut->size = size;
    float inv = 1.0f / (float)(size - 1U);
    for (uint32_t b = 0U; b < size; ++b) {
        for (uint32_t g = 0U; g < size; ++g) {
            for (uint32_t r = 0U; r < size; ++r) {
                size_t idx = ((size_t)b * size + g) * size + r;
                lut->entries[idx] = (af_vec3){(float)r * inv, (float)g * inv, (float)b * inv};
            }
        }
    }
    return true;
}

void af_color_lut3d_destroy(af_color_lut3d *lut) {
    if (!lut) {
        return;
    }
    free(lut->entries);
    memset(lut, 0, sizeof(*lut));
}

static af_vec3 lut_at(const af_color_lut3d *lut, uint32_t r, uint32_t g, uint32_t b) {
    size_t s = lut->size;
    return lut->entries[((size_t)b * s + g) * s + r];
}

af_vec3 af_color_lut3d_sample(const af_color_lut3d *lut, af_vec3 rgb) {
    if (!lut || !lut->entries || lut->size < 2U) {
        return rgb;
    }
    float max_i = (float)(lut->size - 1U);
    float rx = clamp01(rgb.x) * max_i;
    float gx = clamp01(rgb.y) * max_i;
    float bx = clamp01(rgb.z) * max_i;

    uint32_t r0 = (uint32_t)floorf(rx);
    uint32_t g0 = (uint32_t)floorf(gx);
    uint32_t b0 = (uint32_t)floorf(bx);
    uint32_t r1 = (r0 + 1U < lut->size) ? (r0 + 1U) : r0;
    uint32_t g1 = (g0 + 1U < lut->size) ? (g0 + 1U) : g0;
    uint32_t b1 = (b0 + 1U < lut->size) ? (b0 + 1U) : b0;

    float fr = rx - (float)r0;
    float fg = gx - (float)g0;
    float fb = bx - (float)b0;

    af_vec3 c000 = lut_at(lut, r0, g0, b0);
    af_vec3 c100 = lut_at(lut, r1, g0, b0);
    af_vec3 c010 = lut_at(lut, r0, g1, b0);
    af_vec3 c110 = lut_at(lut, r1, g1, b0);
    af_vec3 c001 = lut_at(lut, r0, g0, b1);
    af_vec3 c101 = lut_at(lut, r1, g0, b1);
    af_vec3 c011 = lut_at(lut, r0, g1, b1);
    af_vec3 c111 = lut_at(lut, r1, g1, b1);

    af_vec3 c00 = af_vec3_lerp(c000, c100, fr);
    af_vec3 c10 = af_vec3_lerp(c010, c110, fr);
    af_vec3 c01 = af_vec3_lerp(c001, c101, fr);
    af_vec3 c11 = af_vec3_lerp(c011, c111, fr);

    af_vec3 c0 = af_vec3_lerp(c00, c10, fg);
    af_vec3 c1 = af_vec3_lerp(c01, c11, fg);
    return af_vec3_lerp(c0, c1, fb);
}
