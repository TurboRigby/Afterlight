/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/mesh_gen.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static af_vertex make_vert(af_vec3 pos, af_vec3 nrm, af_vec2 uv) {
    af_vertex v = {0};
    v.position = pos;
    v.color = (af_color){1.0f, 1.0f, 1.0f, 1.0f};
    v.normal = af_vec3_normalize(nrm);
    v.uv = uv;
    return v;
}

static bool alloc_buffer(af_mesh_buffer *out, uint32_t vcount, uint32_t icount) {
    if (!out || vcount == 0 || icount == 0)
        return false;
    af_mesh_buffer buf = {0};
    buf.vertices = calloc(vcount, sizeof(af_vertex));
    buf.indices = calloc(icount, sizeof(uint32_t));
    if (!buf.vertices || !buf.indices) {
        free(buf.vertices);
        free(buf.indices);
        return false;
    }
    buf.vertex_count = vcount;
    buf.index_count = icount;
    *out = buf;
    return true;
}

af_mesh_data af_mesh_buffer_view(const af_mesh_buffer *buffer) {
    if (!buffer)
        return (af_mesh_data){0};
    return (af_mesh_data){
        .vertices = buffer->vertices,
        .vertex_count = buffer->vertex_count,
        .indices = buffer->indices,
        .index_count = buffer->index_count,
    };
}

void af_mesh_buffer_free(af_mesh_buffer *buffer) {
    if (!buffer)
        return;
    free(buffer->vertices);
    free(buffer->indices);
    *buffer = (af_mesh_buffer){0};
}

bool af_mesh_gen_box(af_vec3 h, af_mesh_buffer *out) {
    if (!out || !isfinite(h.x) || !isfinite(h.y) || !isfinite(h.z) || h.x <= 0.0f || h.y <= 0.0f || h.z <= 0.0f)
        return false;
    if (!alloc_buffer(out, 24u, 36u))
        return false;
    static const af_vec3 normals[6] = {
        {0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0},
    };
    static const af_vec3 tangents[6] = {
        {1, 0, 0}, {-1, 0, 0}, {0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0},
    };
    static const af_vec3 bitangents[6] = {
        {0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1},
    };
    static const float sx[4] = {-1.0f, 1.0f, 1.0f, -1.0f};
    static const float sy[4] = {-1.0f, -1.0f, 1.0f, 1.0f};
    static const af_vec2 uvs[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (uint32_t f = 0; f < 6; ++f) {
        uint32_t vb = f * 4u;
        uint32_t ib = f * 6u;
        for (uint32_t c = 0; c < 4; ++c) {
            af_vec3 p = af_vec3_add(normals[f], af_vec3_add(af_vec3_scale(tangents[f], sx[c]),
                                                            af_vec3_scale(bitangents[f], sy[c])));
            out->vertices[vb + c] = make_vert(af_vec3_mul(p, h), normals[f], uvs[c]);
        }
        out->indices[ib + 0] = vb + 0;
        out->indices[ib + 1] = vb + 1;
        out->indices[ib + 2] = vb + 2;
        out->indices[ib + 3] = vb + 0;
        out->indices[ib + 4] = vb + 2;
        out->indices[ib + 5] = vb + 3;
    }
    return true;
}

bool af_mesh_gen_plane(float width, float depth, uint32_t segs_x, uint32_t segs_z, af_mesh_buffer *out) {
    if (!out || !isfinite(width) || !isfinite(depth) || width <= 0.0f || depth <= 0.0f || segs_x < 1u || segs_z < 1u ||
        segs_x > 256u || segs_z > 256u)
        return false;
    uint32_t cols = segs_x + 1u;
    uint32_t rows = segs_z + 1u;
    if (!alloc_buffer(out, cols * rows, segs_x * segs_z * 6u))
        return false;
    for (uint32_t z = 0; z < rows; ++z) {
        float vz = (float)z / (float)segs_z;
        for (uint32_t x = 0; x < cols; ++x) {
            float vx = (float)x / (float)segs_x;
            af_vec3 pos = {(vx - 0.5f) * width, 0.0f, (vz - 0.5f) * depth};
            out->vertices[z * cols + x] = make_vert(pos, (af_vec3){0, 1, 0}, (af_vec2){vx, vz});
        }
    }
    uint32_t idx = 0;
    for (uint32_t z = 0; z < segs_z; ++z) {
        for (uint32_t x = 0; x < segs_x; ++x) {
            uint32_t a = z * cols + x;
            uint32_t b = a + 1u;
            uint32_t c = (z + 1u) * cols + x;
            uint32_t d = c + 1u;
            out->indices[idx++] = a;
            out->indices[idx++] = c;
            out->indices[idx++] = b;
            out->indices[idx++] = b;
            out->indices[idx++] = c;
            out->indices[idx++] = d;
        }
    }
    return true;
}

bool af_mesh_gen_uv_sphere(float radius, uint32_t slices, uint32_t stacks, af_mesh_buffer *out) {
    if (!out || !isfinite(radius) || radius <= 0.0f || slices < 3u || stacks < 2u || slices > 256u || stacks > 256u)
        return false;
    uint32_t cols = slices + 1u;
    uint32_t rows = stacks + 1u;
    if (!alloc_buffer(out, cols * rows, slices * stacks * 6u))
        return false;
    for (uint32_t y = 0; y < rows; ++y) {
        float v = (float)y / (float)stacks;
        float phi = v * AF_PI;
        float sin_p = sinf(phi), cos_p = cosf(phi);
        for (uint32_t x = 0; x < cols; ++x) {
            float u = (float)x / (float)slices;
            float theta = u * AF_TAU;
            af_vec3 n = {sin_p * cosf(theta), cos_p, sin_p * sinf(theta)};
            out->vertices[y * cols + x] = make_vert(af_vec3_scale(n, radius), n, (af_vec2){u, v});
        }
    }
    uint32_t idx = 0;
    for (uint32_t y = 0; y < stacks; ++y) {
        for (uint32_t x = 0; x < slices; ++x) {
            uint32_t a = y * cols + x;
            uint32_t b = a + 1u;
            uint32_t c = (y + 1u) * cols + x;
            uint32_t d = c + 1u;
            out->indices[idx++] = a;
            out->indices[idx++] = b;
            out->indices[idx++] = c;
            out->indices[idx++] = b;
            out->indices[idx++] = d;
            out->indices[idx++] = c;
        }
    }
    return true;
}

bool af_mesh_gen_cylinder(float radius, float height, uint32_t slices, bool capped, af_mesh_buffer *out) {
    if (!out || !isfinite(radius) || !isfinite(height) || radius <= 0.0f || height <= 0.0f || slices < 3u ||
        slices > 256u)
        return false;
    uint32_t side_verts = (slices + 1u) * 2u;
    uint32_t cap_verts = capped ? (slices + 2u) * 2u : 0u;
    uint32_t side_idx = slices * 6u;
    uint32_t cap_idx = capped ? slices * 6u : 0u;
    if (!alloc_buffer(out, side_verts + cap_verts, side_idx + cap_idx))
        return false;
    float hy = height * 0.5f;
    for (uint32_t i = 0; i <= slices; ++i) {
        float u = (float)i / (float)slices;
        float a = u * AF_TAU;
        float ca = cosf(a), sa = sinf(a);
        af_vec3 n = {ca, 0.0f, sa};
        out->vertices[i * 2u + 0u] = make_vert((af_vec3){radius * ca, -hy, radius * sa}, n, (af_vec2){u, 0.0f});
        out->vertices[i * 2u + 1u] = make_vert((af_vec3){radius * ca, hy, radius * sa}, n, (af_vec2){u, 1.0f});
    }
    uint32_t idx = 0;
    for (uint32_t i = 0; i < slices; ++i) {
        uint32_t b0 = i * 2u, t0 = b0 + 1u, b1 = b0 + 2u, t1 = b0 + 3u;
        out->indices[idx++] = b0;
        out->indices[idx++] = t0;
        out->indices[idx++] = b1;
        out->indices[idx++] = b1;
        out->indices[idx++] = t0;
        out->indices[idx++] = t1;
    }
    if (capped) {
        uint32_t top_center = side_verts;
        out->vertices[top_center] = make_vert((af_vec3){0, hy, 0}, (af_vec3){0, 1, 0}, (af_vec2){0.5f, 0.5f});
        for (uint32_t i = 0; i <= slices; ++i) {
            float a = (float)i / (float)slices * AF_TAU;
            float ca = cosf(a), sa = sinf(a);
            out->vertices[top_center + 1u + i] = make_vert(
                (af_vec3){radius * ca, hy, radius * sa}, (af_vec3){0, 1, 0}, (af_vec2){0.5f + 0.5f * ca, 0.5f + 0.5f * sa});
        }
        for (uint32_t i = 0; i < slices; ++i) {
            out->indices[idx++] = top_center;
            out->indices[idx++] = top_center + 1u + i + 1u;
            out->indices[idx++] = top_center + 1u + i;
        }
        uint32_t bot_center = top_center + slices + 2u;
        out->vertices[bot_center] = make_vert((af_vec3){0, -hy, 0}, (af_vec3){0, -1, 0}, (af_vec2){0.5f, 0.5f});
        for (uint32_t i = 0; i <= slices; ++i) {
            float a = (float)i / (float)slices * AF_TAU;
            float ca = cosf(a), sa = sinf(a);
            out->vertices[bot_center + 1u + i] = make_vert(
                (af_vec3){radius * ca, -hy, radius * sa}, (af_vec3){0, -1, 0}, (af_vec2){0.5f + 0.5f * ca, 0.5f - 0.5f * sa});
        }
        for (uint32_t i = 0; i < slices; ++i) {
            out->indices[idx++] = bot_center;
            out->indices[idx++] = bot_center + 1u + i;
            out->indices[idx++] = bot_center + 1u + i + 1u;
        }
    }
    return true;
}

bool af_mesh_gen_cone(float radius, float height, uint32_t slices, bool capped, af_mesh_buffer *out) {
    if (!out || !isfinite(radius) || !isfinite(height) || radius <= 0.0f || height <= 0.0f || slices < 3u ||
        slices > 256u)
        return false;
    uint32_t side_verts = (slices + 1u) * 2u;
    uint32_t cap_verts = capped ? (slices + 2u) : 0u;
    uint32_t side_idx = slices * 3u;
    uint32_t cap_idx = capped ? slices * 3u : 0u;
    if (!alloc_buffer(out, side_verts + cap_verts, side_idx + cap_idx))
        return false;
    float hy = height * 0.5f;
    float slope = radius / height;
    for (uint32_t i = 0; i <= slices; ++i) {
        float u = (float)i / (float)slices;
        float a = u * AF_TAU;
        float ca = cosf(a), sa = sinf(a);
        af_vec3 n = af_vec3_normalize((af_vec3){ca, slope, sa});
        out->vertices[i * 2u + 0u] = make_vert((af_vec3){radius * ca, -hy, radius * sa}, n, (af_vec2){u, 0.0f});
        out->vertices[i * 2u + 1u] = make_vert((af_vec3){0.0f, hy, 0.0f}, n, (af_vec2){u, 1.0f});
    }
    uint32_t idx = 0;
    for (uint32_t i = 0; i < slices; ++i) {
        out->indices[idx++] = i * 2u;
        out->indices[idx++] = i * 2u + 1u;
        out->indices[idx++] = (i + 1u) * 2u;
    }
    if (capped) {
        uint32_t c = side_verts;
        out->vertices[c] = make_vert((af_vec3){0, -hy, 0}, (af_vec3){0, -1, 0}, (af_vec2){0.5f, 0.5f});
        for (uint32_t i = 0; i <= slices; ++i) {
            float a = (float)i / (float)slices * AF_TAU;
            float ca = cosf(a), sa = sinf(a);
            out->vertices[c + 1u + i] = make_vert((af_vec3){radius * ca, -hy, radius * sa}, (af_vec3){0, -1, 0},
                                                  (af_vec2){0.5f + 0.5f * ca, 0.5f - 0.5f * sa});
        }
        for (uint32_t i = 0; i < slices; ++i) {
            out->indices[idx++] = c;
            out->indices[idx++] = c + 1u + i;
            out->indices[idx++] = c + 1u + i + 1u;
        }
    }
    return true;
}

bool af_mesh_gen_capsule(float radius, float half_height, uint32_t slices, uint32_t rings, af_mesh_buffer *out) {
    if (!out || !isfinite(radius) || !isfinite(half_height) || radius <= 0.0f || half_height < 0.0f || slices < 3u ||
        rings < 1u || slices > 256u || rings > 128u)
        return false;
    uint32_t total_rows = rings * 2u + 2u; /* Top hemisphere (rings+1) + bottom hemisphere (rings+1) */
    uint32_t cols = slices + 1u;
    uint32_t row_quads = total_rows - 1u;
    if (!alloc_buffer(out, total_rows * cols, row_quads * slices * 6u))
        return false;
    uint32_t row = 0;
    for (uint32_t r = 0; r <= rings; ++r) {
        float phi = (float)r / (float)rings * (AF_PI * 0.5f);
        float sin_p = sinf(phi), cos_p = cosf(phi);
        float v = (float)row / (float)(total_rows - 1u);
        for (uint32_t s = 0; s <= slices; ++s) {
            float u = (float)s / (float)slices;
            float theta = u * AF_TAU;
            af_vec3 n = {sin_p * cosf(theta), cos_p, sin_p * sinf(theta)};
            af_vec3 p = {n.x * radius, n.y * radius + half_height, n.z * radius};
            out->vertices[row * cols + s] = make_vert(p, n, (af_vec2){u, v});
        }
        row++;
    }
    for (uint32_t r = 0; r <= rings; ++r) {
        float phi = (AF_PI * 0.5f) + (float)r / (float)rings * (AF_PI * 0.5f);
        float sin_p = sinf(phi), cos_p = cosf(phi);
        float v = (float)row / (float)(total_rows - 1u);
        for (uint32_t s = 0; s <= slices; ++s) {
            float u = (float)s / (float)slices;
            float theta = u * AF_TAU;
            af_vec3 n = {sin_p * cosf(theta), cos_p, sin_p * sinf(theta)};
            af_vec3 p = {n.x * radius, n.y * radius - half_height, n.z * radius};
            out->vertices[row * cols + s] = make_vert(p, n, (af_vec2){u, v});
        }
        row++;
    }
    uint32_t idx = 0;
    for (uint32_t r = 0; r < row_quads; ++r) {
        for (uint32_t s = 0; s < slices; ++s) {
            uint32_t a = r * cols + s;
            uint32_t b = a + 1u;
            uint32_t c = (r + 1u) * cols + s;
            uint32_t d = c + 1u;
            out->indices[idx++] = a;
            out->indices[idx++] = b;
            out->indices[idx++] = c;
            out->indices[idx++] = b;
            out->indices[idx++] = d;
            out->indices[idx++] = c;
        }
    }
    return true;
}

bool af_mesh_gen_torus(float major_radius, float minor_radius, uint32_t major_segs, uint32_t minor_segs,
                       af_mesh_buffer *out) {
    if (!out || !isfinite(major_radius) || !isfinite(minor_radius) || major_radius <= 0.0f || minor_radius <= 0.0f ||
        major_segs < 3u || minor_segs < 3u || major_segs > 256u || minor_segs > 256u)
        return false;
    uint32_t rows = major_segs + 1u;
    uint32_t cols = minor_segs + 1u;
    if (!alloc_buffer(out, rows * cols, major_segs * minor_segs * 6u))
        return false;
    for (uint32_t i = 0; i <= major_segs; ++i) {
        float u = (float)i / (float)major_segs;
        float theta = u * AF_TAU;
        float ct = cosf(theta), st = sinf(theta);
        for (uint32_t j = 0; j <= minor_segs; ++j) {
            float v = (float)j / (float)minor_segs;
            float phi = v * AF_TAU;
            float cp = cosf(phi), sp = sinf(phi);
            af_vec3 n = {cp * ct, sp, cp * st};
            float r = major_radius + minor_radius * cp;
            af_vec3 p = {r * ct, minor_radius * sp, r * st};
            out->vertices[i * cols + j] = make_vert(p, n, (af_vec2){u, v});
        }
    }
    uint32_t idx = 0;
    for (uint32_t i = 0; i < major_segs; ++i) {
        for (uint32_t j = 0; j < minor_segs; ++j) {
            uint32_t a = i * cols + j;
            uint32_t b = a + 1u;
            uint32_t c = (i + 1u) * cols + j;
            uint32_t d = c + 1u;
            out->indices[idx++] = a;
            out->indices[idx++] = c;
            out->indices[idx++] = b;
            out->indices[idx++] = b;
            out->indices[idx++] = c;
            out->indices[idx++] = d;
        }
    }
    return true;
}

af_aabb af_mesh_compute_aabb(af_mesh_data mesh) {
    af_aabb box = af_aabb_empty();
    if (!mesh.vertices)
        return box;
    for (uint32_t i = 0; i < mesh.vertex_count; ++i)
        box = af_aabb_expand_point(box, mesh.vertices[i].position);
    return box;
}

bool af_mesh_recompute_normals(af_vertex *vertices, uint32_t vertex_count, const uint32_t *indices,
                               uint32_t index_count) {
    if (!vertices || !indices || vertex_count == 0 || index_count < 3u || (index_count % 3u) != 0)
        return false;
    for (uint32_t i = 0; i < vertex_count; ++i)
        vertices[i].normal = (af_vec3){0};
    for (uint32_t i = 0; i < index_count; i += 3u) {
        uint32_t i0 = indices[i], i1 = indices[i + 1u], i2 = indices[i + 2u];
        if (i0 >= vertex_count || i1 >= vertex_count || i2 >= vertex_count)
            return false;
        af_vec3 e1 = af_vec3_sub(vertices[i1].position, vertices[i0].position);
        af_vec3 e2 = af_vec3_sub(vertices[i2].position, vertices[i0].position);
        af_vec3 fn = af_vec3_cross(e1, e2);
        vertices[i0].normal = af_vec3_add(vertices[i0].normal, fn);
        vertices[i1].normal = af_vec3_add(vertices[i1].normal, fn);
        vertices[i2].normal = af_vec3_add(vertices[i2].normal, fn);
    }
    for (uint32_t i = 0; i < vertex_count; ++i)
        vertices[i].normal = af_vec3_normalize(vertices[i].normal);
    return true;
}

bool af_mesh_transform(af_vertex *vertices, uint32_t vertex_count, af_mat4 matrix) {
    if (!vertices || vertex_count == 0)
        return false;
    af_mat4 inv = af_mat4_identity();
    af_mat4 normal_mat = matrix;
    if (af_mat4_inverse(matrix, &inv))
        normal_mat = af_mat4_transpose(inv);
    for (uint32_t i = 0; i < vertex_count; ++i) {
        vertices[i].position = af_mat4_transform_point(matrix, vertices[i].position);
        if (af_vec3_length_sq(vertices[i].normal) > 0.0f)
            vertices[i].normal = af_vec3_normalize(af_mat4_transform_direction(normal_mat, vertices[i].normal));
    }
    return true;
}

bool af_mesh_merge(const af_mesh_data *meshes, size_t count, af_mesh_buffer *out) {
    if (!meshes || count == 0 || !out)
        return false;
    uint64_t total_v = 0, total_i = 0;
    for (size_t m = 0; m < count; ++m) {
        if (!meshes[m].vertices || !meshes[m].indices || meshes[m].vertex_count == 0 || meshes[m].index_count == 0)
            return false;
        total_v += meshes[m].vertex_count;
        total_i += meshes[m].index_count;
    }
    if (total_v > UINT32_MAX || total_i > UINT32_MAX)
        return false;
    if (!alloc_buffer(out, (uint32_t)total_v, (uint32_t)total_i))
        return false;
    uint32_t vo = 0, io = 0;
    for (size_t m = 0; m < count; ++m) {
        memcpy(out->vertices + vo, meshes[m].vertices, meshes[m].vertex_count * sizeof(af_vertex));
        for (uint32_t k = 0; k < meshes[m].index_count; ++k)
            out->indices[io + k] = meshes[m].indices[k] + vo;
        vo += meshes[m].vertex_count;
        io += meshes[m].index_count;
    }
    return true;
}
