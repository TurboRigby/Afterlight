/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_COLOR_H
#define AFTERLIGHT_COLOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/mesh.h>

typedef struct af_color_hsv {
    float h; /* Hue in [0, 360). */
    float s; /* Saturation in [0, 1]. */
    float v; /* Value in [0, 1]. */
    float a;
} af_color_hsv;

typedef struct af_color_hsl {
    float h; /* Hue in [0, 360). */
    float s; /* Saturation in [0, 1]. */
    float l; /* Lightness in [0, 1]. */
    float a;
} af_color_hsl;

typedef struct af_color_oklab {
    float L;
    float a;
    float b;
    float alpha;
} af_color_oklab;

typedef struct af_color_lut3d {
    uint32_t size;
    af_vec3 *entries; /* size * size * size entries indexed by (b * size + g) * size + r. */
} af_color_lut3d;

/* Construction, packing & hex parsing (sRGB values). */
af_color af_color_rgba(float r, float g, float b, float a);
af_color af_color_from_u32_rgba(uint32_t rgba);
uint32_t af_color_to_u32_rgba(af_color c);
bool af_color_from_hex(const char *hex, af_color *out_srgb);

/* Exact IEC 61966-2-1 sRGB <-> linear RGB conversion. */
float af_srgb_to_linear_channel(float s);
float af_linear_to_srgb_channel(float l);
af_color af_color_srgb_to_linear(af_color srgb);
af_color af_color_linear_to_srgb(af_color linear);

/* Color space conversions. */
af_color_hsv af_color_to_hsv(af_color rgb);
af_color af_color_from_hsv(af_color_hsv hsv);
af_color_hsl af_color_to_hsl(af_color rgb);
af_color af_color_from_hsl(af_color_hsl hsl);
af_color_oklab af_color_linear_to_oklab(af_color linear);
af_color af_color_oklab_to_linear(af_color_oklab lab);
af_color af_color_lerp_oklab(af_color linear_a, af_color linear_b, float t);

/* Physical light temperature, luminance, WCAG contrast & exposure. */
af_color af_color_from_kelvin(float kelvin);
float af_color_luminance(af_color linear);
float af_color_contrast_ratio(af_color linear_a, af_color linear_b);
af_color af_color_adjust_exposure(af_color linear, float ev_stops);

/* HDR -> display-referred [0, 1] linear tonemappers. */
af_vec3 af_tonemap_reinhard(af_vec3 hdr);
af_vec3 af_tonemap_aces(af_vec3 hdr);
af_vec3 af_tonemap_agx(af_vec3 hdr);

/* 3D color LUT allocation & trilinear sampling. */
bool af_color_lut3d_init_identity(af_color_lut3d *lut, uint32_t size);
void af_color_lut3d_destroy(af_color_lut3d *lut);
af_vec3 af_color_lut3d_sample(const af_color_lut3d *lut, af_vec3 rgb);

#endif
