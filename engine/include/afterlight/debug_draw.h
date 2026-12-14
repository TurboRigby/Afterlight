/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_DEBUG_DRAW_H
#define AFTERLIGHT_DEBUG_DRAW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/bounds.h>
#include <afterlight/mesh_gen.h>

typedef struct af_debug_segment {
    af_vec3 a;
    af_vec3 b;
    af_color color;
    float thickness;
    float ttl; /* Remaining lifetime in seconds; <= 0 means single-frame. */
} af_debug_segment;

typedef struct af_debug_draw {
    af_debug_segment *segments;
    uint32_t count;
    uint32_t capacity;
    float default_thickness;
} af_debug_draw;

void af_debug_draw_init(af_debug_draw *dd);
void af_debug_draw_destroy(af_debug_draw *dd);
void af_debug_draw_clear(af_debug_draw *dd);
/* Advances segment lifetimes by dt and removes expired segments (including single-frame ttl <= 0). */
void af_debug_draw_step(af_debug_draw *dd, float dt);

bool af_debug_draw_line(af_debug_draw *dd, af_vec3 a, af_vec3 b, af_color color, float thickness, float duration);
bool af_debug_draw_ray(af_debug_draw *dd, af_ray ray, float length, af_color color, float duration);
bool af_debug_draw_arrow(af_debug_draw *dd, af_vec3 start, af_vec3 end, float head_size, af_color color,
                         float duration);
bool af_debug_draw_axes(af_debug_draw *dd, af_mat4 transform, float scale, float duration);
bool af_debug_draw_aabb(af_debug_draw *dd, af_aabb box, af_color color, float duration);
bool af_debug_draw_obb(af_debug_draw *dd, af_vec3 center, af_vec3 half_extents, af_vec4 orientation, af_color color,
                       float duration);
bool af_debug_draw_circle(af_debug_draw *dd, af_vec3 center, af_vec3 normal, float radius, uint32_t segments,
                          af_color color, float duration);
bool af_debug_draw_sphere(af_debug_draw *dd, af_vec3 center, float radius, uint32_t segments, af_color color,
                          float duration);
bool af_debug_draw_capsule(af_debug_draw *dd, af_vec3 a, af_vec3 b, float radius, uint32_t segments, af_color color,
                           float duration);
bool af_debug_draw_grid(af_debug_draw *dd, af_vec3 origin, float cell_size, int half_cells, af_color color,
                        float duration);
bool af_debug_draw_frustum(af_debug_draw *dd, af_mat4 inv_view_proj, af_color color, float duration);

/* Builds camera-facing ribbon triangle geometry for all queued debug segments. */
bool af_debug_draw_build_mesh(const af_debug_draw *dd, af_vec3 camera_pos, af_mesh_buffer *out);

#endif
