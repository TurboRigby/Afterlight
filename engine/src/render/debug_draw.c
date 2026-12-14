/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/debug_draw.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define AF_DD_PI 3.14159265358979323846f

static void ortho_basis(af_vec3 axis, af_vec3 *out_u, af_vec3 *out_v) {
    af_vec3 n = af_vec3_normalize(axis);
    if (af_vec3_length_sq(n) < 1e-8f) {
        n = (af_vec3){0.0f, 1.0f, 0.0f};
    }
    af_vec3 ref = (fabsf(n.y) < 0.9f) ? (af_vec3){0.0f, 1.0f, 0.0f} : (af_vec3){1.0f, 0.0f, 0.0f};
    af_vec3 u = af_vec3_normalize(af_vec3_cross(ref, n));
    af_vec3 v = af_vec3_cross(n, u);
    *out_u = u;
    *out_v = v;
}

static bool reserve_segments(af_debug_draw *dd, uint32_t additional) {
    if (!dd) {
        return false;
    }
    uint32_t needed = dd->count + additional;
    if (needed <= dd->capacity) {
        return true;
    }
    uint32_t new_cap = (dd->capacity == 0U) ? 64U : dd->capacity;
    while (new_cap < needed) {
        new_cap *= 2U;
    }
    af_debug_segment *grown = (af_debug_segment *)realloc(dd->segments, sizeof(af_debug_segment) * new_cap);
    if (!grown) {
        return false;
    }
    dd->segments = grown;
    dd->capacity = new_cap;
    return true;
}

void af_debug_draw_init(af_debug_draw *dd) {
    if (!dd) {
        return;
    }
    memset(dd, 0, sizeof(*dd));
    dd->default_thickness = 0.02f;
}

void af_debug_draw_destroy(af_debug_draw *dd) {
    if (!dd) {
        return;
    }
    free(dd->segments);
    memset(dd, 0, sizeof(*dd));
}

void af_debug_draw_clear(af_debug_draw *dd) {
    if (!dd) {
        return;
    }
    dd->count = 0U;
}

void af_debug_draw_step(af_debug_draw *dd, float dt) {
    if (!dd || dd->count == 0U) {
        return;
    }
    float step = (dt > 0.0f) ? dt : 0.0f;
    uint32_t write_idx = 0U;
    for (uint32_t i = 0U; i < dd->count; ++i) {
        if (dd->segments[i].ttl <= 0.0f) {
            continue;
        }
        dd->segments[i].ttl -= step;
        if (dd->segments[i].ttl > 0.0f) {
            if (write_idx != i) {
                dd->segments[write_idx] = dd->segments[i];
            }
            ++write_idx;
        }
    }
    dd->count = write_idx;
}

bool af_debug_draw_line(af_debug_draw *dd, af_vec3 a, af_vec3 b, af_color color, float thickness, float duration) {
    if (!reserve_segments(dd, 1U)) {
        return false;
    }
    float w = (thickness > 0.0f) ? thickness : ((dd->default_thickness > 0.0f) ? dd->default_thickness : 0.02f);
    dd->segments[dd->count].a = a;
    dd->segments[dd->count].b = b;
    dd->segments[dd->count].color = color;
    dd->segments[dd->count].thickness = w;
    dd->segments[dd->count].ttl = (duration > 0.0f) ? duration : 0.0f;
    dd->count++;
    return true;
}

bool af_debug_draw_ray(af_debug_draw *dd, af_ray ray, float length, af_color color, float duration) {
    af_vec3 end = af_ray_point_at(ray, length);
    return af_debug_draw_line(dd, ray.origin, end, color, 0.0f, duration);
}

bool af_debug_draw_arrow(af_debug_draw *dd, af_vec3 start, af_vec3 end, float head_size, af_color color,
                         float duration) {
    af_vec3 delta = af_vec3_sub(end, start);
    float len = af_vec3_length(delta);
    if (len < 1e-6f) {
        return false;
    }
    af_vec3 dir = af_vec3_scale(delta, 1.0f / len);
    float hs = (head_size > 0.0f) ? head_size : (len * 0.2f);
    af_vec3 u, v;
    ortho_basis(dir, &u, &v);
    af_vec3 base = af_vec3_sub(end, af_vec3_scale(dir, hs));
    float r = hs * 0.45f;

    bool ok = af_debug_draw_line(dd, start, end, color, 0.0f, duration);
    ok = ok && af_debug_draw_line(dd, end, af_vec3_add(base, af_vec3_scale(u, r)), color, 0.0f, duration);
    ok = ok && af_debug_draw_line(dd, end, af_vec3_sub(base, af_vec3_scale(u, r)), color, 0.0f, duration);
    ok = ok && af_debug_draw_line(dd, end, af_vec3_add(base, af_vec3_scale(v, r)), color, 0.0f, duration);
    ok = ok && af_debug_draw_line(dd, end, af_vec3_sub(base, af_vec3_scale(v, r)), color, 0.0f, duration);
    return ok;
}

bool af_debug_draw_axes(af_debug_draw *dd, af_mat4 transform, float scale, float duration) {
    float s = (scale > 0.0f) ? scale : 1.0f;
    af_vec3 o = af_mat4_transform_point(transform, (af_vec3){0.0f, 0.0f, 0.0f});
    af_vec3 x = af_mat4_transform_point(transform, (af_vec3){s, 0.0f, 0.0f});
    af_vec3 y = af_mat4_transform_point(transform, (af_vec3){0.0f, s, 0.0f});
    af_vec3 z = af_mat4_transform_point(transform, (af_vec3){0.0f, 0.0f, s});
    bool ok = af_debug_draw_arrow(dd, o, x, s * 0.18f, (af_color){1.0f, 0.15f, 0.15f, 1.0f}, duration);
    ok = ok && af_debug_draw_arrow(dd, o, y, s * 0.18f, (af_color){0.15f, 1.0f, 0.15f, 1.0f}, duration);
    ok = ok && af_debug_draw_arrow(dd, o, z, s * 0.18f, (af_color){0.15f, 0.35f, 1.0f, 1.0f}, duration);
    return ok;
}

static bool draw_box_corners(af_debug_draw *dd, const af_vec3 c[8], af_color color, float duration) {
    static const int edges[12][2] = {
        {0, 1}, {1, 3}, {3, 2}, {2, 0},
        {4, 5}, {5, 7}, {7, 6}, {6, 4},
        {0, 4}, {1, 5}, {2, 6}, {3, 7},
    };
    if (!reserve_segments(dd, 12U)) {
        return false;
    }
    for (int i = 0; i < 12; ++i) {
        if (!af_debug_draw_line(dd, c[edges[i][0]], c[edges[i][1]], color, 0.0f, duration)) {
            return false;
        }
    }
    return true;
}

bool af_debug_draw_aabb(af_debug_draw *dd, af_aabb box, af_color color, float duration) {
    if (!af_aabb_is_valid(box)) {
        return false;
    }
    af_vec3 c[8] = {
        {box.min.x, box.min.y, box.min.z}, {box.max.x, box.min.y, box.min.z},
        {box.min.x, box.max.y, box.min.z}, {box.max.x, box.max.y, box.min.z},
        {box.min.x, box.min.y, box.max.z}, {box.max.x, box.min.y, box.max.z},
        {box.min.x, box.max.y, box.max.z}, {box.max.x, box.max.y, box.max.z},
    };
    return draw_box_corners(dd, c, color, duration);
}

bool af_debug_draw_obb(af_debug_draw *dd, af_vec3 center, af_vec3 half_extents, af_vec4 orientation, af_color color,
                       float duration) {
    af_vec4 q = af_quat_normalize(orientation);
    af_vec3 c[8];
    for (int i = 0; i < 8; ++i) {
        af_vec3 local = {
            (i & 1) ? half_extents.x : -half_extents.x,
            (i & 2) ? half_extents.y : -half_extents.y,
            (i & 4) ? half_extents.z : -half_extents.z,
        };
        c[i] = af_vec3_add(center, af_quat_rotate_vec3(q, local));
    }
    return draw_box_corners(dd, c, color, duration);
}

bool af_debug_draw_circle(af_debug_draw *dd, af_vec3 center, af_vec3 normal, float radius, uint32_t segments,
                          af_color color, float duration) {
    if (radius <= 0.0f) {
        return false;
    }
    uint32_t segs = (segments < 6U) ? 16U : segments;
    if (!reserve_segments(dd, segs)) {
        return false;
    }
    af_vec3 u, v;
    ortho_basis(normal, &u, &v);
    af_vec3 prev = af_vec3_add(center, af_vec3_scale(u, radius));
    for (uint32_t i = 1U; i <= segs; ++i) {
        float ang = (2.0f * AF_DD_PI * (float)i) / (float)segs;
        af_vec3 cur = af_vec3_add(
            center,
            af_vec3_add(af_vec3_scale(u, cosf(ang) * radius), af_vec3_scale(v, sinf(ang) * radius)));
        if (!af_debug_draw_line(dd, prev, cur, color, 0.0f, duration)) {
            return false;
        }
        prev = cur;
    }
    return true;
}

bool af_debug_draw_sphere(af_debug_draw *dd, af_vec3 center, float radius, uint32_t segments, af_color color,
                          float duration) {
    bool ok = af_debug_draw_circle(dd, center, (af_vec3){1.0f, 0.0f, 0.0f}, radius, segments, color, duration);
    ok = ok && af_debug_draw_circle(dd, center, (af_vec3){0.0f, 1.0f, 0.0f}, radius, segments, color, duration);
    ok = ok && af_debug_draw_circle(dd, center, (af_vec3){0.0f, 0.0f, 1.0f}, radius, segments, color, duration);
    return ok;
}

bool af_debug_draw_capsule(af_debug_draw *dd, af_vec3 a, af_vec3 b, float radius, uint32_t segments, af_color color,
                           float duration) {
    if (radius <= 0.0f) {
        return false;
    }
    af_vec3 axis = af_vec3_sub(b, a);
    float len = af_vec3_length(axis);
    if (len < 1e-5f) {
        return af_debug_draw_sphere(dd, a, radius, segments, color, duration);
    }
    af_vec3 dir = af_vec3_scale(axis, 1.0f / len);
    af_vec3 u, v;
    ortho_basis(dir, &u, &v);

    bool ok = af_debug_draw_circle(dd, a, dir, radius, segments, color, duration);
    ok = ok && af_debug_draw_circle(dd, b, dir, radius, segments, color, duration);

    /* Four longitudinal rails connecting the end rings. */
    af_vec3 dirs[4] = {u, af_vec3_scale(u, -1.0f), v, af_vec3_scale(v, -1.0f)};
    for (int i = 0; i < 4; ++i) {
        af_vec3 off = af_vec3_scale(dirs[i], radius);
        ok = ok && af_debug_draw_line(dd, af_vec3_add(a, off), af_vec3_add(b, off), color, 0.0f, duration);
    }

    /* Two hemisphere arcs at each end. */
    uint32_t half_segs = (segments < 6U) ? 8U : (segments / 2U);
    if (half_segs < 4U) {
        half_segs = 4U;
    }
    af_vec3 planes[2] = {u, v};
    for (int p = 0; p < 2; ++p) {
        af_vec3 prev_b = af_vec3_add(b, af_vec3_scale(planes[p], radius));
        af_vec3 prev_a = af_vec3_add(a, af_vec3_scale(planes[p], radius));
        for (uint32_t i = 1U; i <= half_segs; ++i) {
            float ang = (AF_DD_PI * (float)i) / (float)half_segs;
            float c = cosf(ang) * radius;
            float s = sinf(ang) * radius;
            af_vec3 cur_b = af_vec3_add(b, af_vec3_add(af_vec3_scale(planes[p], c), af_vec3_scale(dir, s)));
            af_vec3 cur_a = af_vec3_add(a, af_vec3_add(af_vec3_scale(planes[p], c), af_vec3_scale(dir, -s)));
            ok = ok && af_debug_draw_line(dd, prev_b, cur_b, color, 0.0f, duration);
            ok = ok && af_debug_draw_line(dd, prev_a, cur_a, color, 0.0f, duration);
            prev_b = cur_b;
            prev_a = cur_a;
        }
    }
    return ok;
}

bool af_debug_draw_grid(af_debug_draw *dd, af_vec3 origin, float cell_size, int half_cells, af_color color,
                        float duration) {
    if (cell_size <= 0.0f || half_cells <= 0) {
        return false;
    }
    float ext = cell_size * (float)half_cells;
    uint32_t lines = (uint32_t)((half_cells * 2 + 1) * 2);
    if (!reserve_segments(dd, lines)) {
        return false;
    }
    for (int i = -half_cells; i <= half_cells; ++i) {
        float off = (float)i * cell_size;
        af_vec3 a0 = {origin.x + off, origin.y, origin.z - ext};
        af_vec3 b0 = {origin.x + off, origin.y, origin.z + ext};
        af_vec3 a1 = {origin.x - ext, origin.y, origin.z + off};
        af_vec3 b1 = {origin.x + ext, origin.y, origin.z + off};
        if (!af_debug_draw_line(dd, a0, b0, color, 0.0f, duration) ||
            !af_debug_draw_line(dd, a1, b1, color, 0.0f, duration)) {
            return false;
        }
    }
    return true;
}

bool af_debug_draw_frustum(af_debug_draw *dd, af_mat4 inv_view_proj, af_color color, float duration) {
    /* Clip-space corners in Vulkan/Metal [0, 1] depth convention. */
    af_vec3 corners[8];
    for (int i = 0; i < 8; ++i) {
        af_vec4 clip = {
            (i & 1) ? 1.0f : -1.0f,
            (i & 2) ? 1.0f : -1.0f,
            (i & 4) ? 1.0f : 0.0f,
            1.0f,
        };
        af_vec4 world = af_mat4_transform(inv_view_proj, clip);
        if (fabsf(world.w) < 1e-7f) {
            return false;
        }
        float inv_w = 1.0f / world.w;
        corners[i] = (af_vec3){world.x * inv_w, world.y * inv_w, world.z * inv_w};
    }
    return draw_box_corners(dd, corners, color, duration);
}

bool af_debug_draw_build_mesh(const af_debug_draw *dd, af_vec3 camera_pos, af_mesh_buffer *out) {
    if (!dd || !out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (dd->count == 0U) {
        return true;
    }

    uint32_t vcount = dd->count * 4U;
    uint32_t icount = dd->count * 6U;
    af_vertex *verts = (af_vertex *)calloc(vcount, sizeof(af_vertex));
    uint32_t *idxs = (uint32_t *)malloc(sizeof(uint32_t) * icount);
    if (!verts || !idxs) {
        free(verts);
        free(idxs);
        return false;
    }

    uint32_t v = 0U;
    uint32_t idx = 0U;
    for (uint32_t i = 0U; i < dd->count; ++i) {
        const af_debug_segment *seg = &dd->segments[i];
        af_vec3 dir = af_vec3_sub(seg->b, seg->a);
        if (af_vec3_length_sq(dir) < 1e-10f) {
            continue;
        }
        af_vec3 mid = af_vec3_scale(af_vec3_add(seg->a, seg->b), 0.5f);
        af_vec3 to_cam = af_vec3_sub(camera_pos, mid);
        af_vec3 side = af_vec3_cross(dir, to_cam);
        if (af_vec3_length_sq(side) < 1e-10f) {
            af_vec3 u, unused_v;
            ortho_basis(dir, &u, &unused_v);
            side = u;
        } else {
            side = af_vec3_normalize(side);
        }
        af_vec3 nrm = af_vec3_normalize(to_cam);
        if (af_vec3_length_sq(nrm) < 1e-8f) {
            nrm = (af_vec3){0.0f, 1.0f, 0.0f};
        }
        af_vec3 half = af_vec3_scale(side, seg->thickness * 0.5f);

        uint32_t base = v;
        af_vec3 pos[4] = {
            af_vec3_sub(seg->a, half),
            af_vec3_add(seg->a, half),
            af_vec3_add(seg->b, half),
            af_vec3_sub(seg->b, half),
        };
        af_vec2 uvs[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
        for (int k = 0; k < 4; ++k) {
            verts[v].position = pos[k];
            verts[v].color = seg->color;
            verts[v].normal = nrm;
            verts[v].uv = uvs[k];
            ++v;
        }
        idxs[idx++] = base + 0U;
        idxs[idx++] = base + 1U;
        idxs[idx++] = base + 2U;
        idxs[idx++] = base + 0U;
        idxs[idx++] = base + 2U;
        idxs[idx++] = base + 3U;
    }

    out->vertices = verts;
    out->vertex_count = v;
    out->indices = idxs;
    out->index_count = idx;
    return true;
}
