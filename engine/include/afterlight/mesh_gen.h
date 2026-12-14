/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_MESH_GEN_H
#define AFTERLIGHT_MESH_GEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/bounds.h>
#include <afterlight/mesh.h>

typedef struct af_mesh_buffer {
    af_vertex *vertices;
    uint32_t vertex_count;
    uint32_t *indices;
    uint32_t index_count;
} af_mesh_buffer;

af_mesh_data af_mesh_buffer_view(const af_mesh_buffer *buffer);
void af_mesh_buffer_free(af_mesh_buffer *buffer);

/* Procedural mesh primitive generators (right-handed, CCW outward winding). */
bool af_mesh_gen_box(af_vec3 half_extents, af_mesh_buffer *out);
bool af_mesh_gen_plane(float width, float depth, uint32_t segs_x, uint32_t segs_z, af_mesh_buffer *out);
bool af_mesh_gen_uv_sphere(float radius, uint32_t slices, uint32_t stacks, af_mesh_buffer *out);
bool af_mesh_gen_cylinder(float radius, float height, uint32_t slices, bool capped, af_mesh_buffer *out);
bool af_mesh_gen_cone(float radius, float height, uint32_t slices, bool capped, af_mesh_buffer *out);
bool af_mesh_gen_capsule(float radius, float half_height, uint32_t slices, uint32_t rings, af_mesh_buffer *out);
bool af_mesh_gen_torus(float major_radius, float minor_radius, uint32_t major_segs, uint32_t minor_segs,
                       af_mesh_buffer *out);

/* Mesh geometry helpers. */
af_aabb af_mesh_compute_aabb(af_mesh_data mesh);
bool af_mesh_recompute_normals(af_vertex *vertices, uint32_t vertex_count, const uint32_t *indices,
                               uint32_t index_count);
bool af_mesh_transform(af_vertex *vertices, uint32_t vertex_count, af_mat4 matrix);
bool af_mesh_merge(const af_mesh_data *meshes, size_t count, af_mesh_buffer *out);

#endif
