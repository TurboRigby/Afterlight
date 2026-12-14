/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_TEXTURE_GEN_H
#define AFTERLIGHT_TEXTURE_GEN_H

#include <stdbool.h>
#include <stdint.h>
#include <afterlight/mesh.h>

typedef struct af_texture_buffer {
    unsigned char *rgba;
    uint32_t width;
    uint32_t height;
} af_texture_buffer;

void af_texture_buffer_free(af_texture_buffer *buf);

bool af_texgen_checker(uint32_t width, uint32_t height, uint32_t cells, af_color a, af_color b,
                       af_texture_buffer *out);
bool af_texgen_brick(uint32_t width, uint32_t height, uint32_t cols, uint32_t rows, float mortar_fraction,
                     af_color brick, af_color mortar, af_texture_buffer *out);
bool af_texgen_fbm(uint32_t width, uint32_t height, float frequency, int octaves, uint32_t seed, af_color low,
                   af_color high, af_texture_buffer *out);
bool af_texgen_worley(uint32_t width, uint32_t height, float scale, uint32_t seed, af_color center_color,
                      af_color edge_color, af_texture_buffer *out);
bool af_texgen_wood(uint32_t width, uint32_t height, float rings, float turbulence, uint32_t seed, af_color light_wood,
                    af_color dark_wood, af_texture_buffer *out);

/* Converts an RGBA grayscale/height image into a tangent-space RGB normal map via 3x3 Sobel filter. */
bool af_texgen_height_to_normal(const unsigned char *height_rgba, uint32_t width, uint32_t height, float strength,
                                bool tileable, af_texture_buffer *out_normal);

/* Packs single-channel roughness and metallic maps into glTF metallic-roughness RGBA (G=roughness, B=metallic). */
bool af_texgen_pack_metallic_roughness(const unsigned char *roughness_u8, const unsigned char *metallic_u8,
                                       uint32_t width, uint32_t height, af_texture_buffer *out_mr);

#endif
