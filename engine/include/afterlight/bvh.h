/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_BVH_H
#define AFTERLIGHT_BVH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/bounds.h>
#include <afterlight/mesh.h>

typedef struct af_bvh_item {
    af_aabb bounds;
    uint32_t id;
} af_bvh_item;

typedef struct af_bvh_node {
    af_aabb bounds;
    uint32_t left_first; /* Left child index if count == 0; first item offset if count > 0. */
    uint32_t count;      /* 0 for internal node (right child is left_first + 1), > 0 for leaf. */
} af_bvh_node;

typedef struct af_bvh {
    af_bvh_node *nodes;
    uint32_t node_count;
    uint32_t node_capacity;
    uint32_t *item_ids;
    af_aabb *item_bounds;
    uint32_t item_count;
    uint32_t max_leaf_size;
} af_bvh;

typedef struct af_bvh_aabb_hit {
    uint32_t id;
    float t;
    af_vec3 point;
} af_bvh_aabb_hit;

typedef struct af_bvh_tri_hit {
    uint32_t triangle_index;
    float t;
    float u;
    float v;
    af_vec3 point;
    af_vec3 normal;
} af_bvh_tri_hit;

typedef struct af_bvh_stats_info {
    uint32_t node_count;
    uint32_t leaf_count;
    uint32_t max_depth;
    af_aabb root_bounds;
} af_bvh_stats_info;

bool af_bvh_build(af_bvh *bvh, const af_bvh_item *items, uint32_t count, uint32_t max_leaf_size);
bool af_bvh_build_mesh(af_bvh *bvh, af_mesh_data mesh, uint32_t max_leaf_size);
void af_bvh_destroy(af_bvh *bvh);

bool af_bvh_raycast_aabb(const af_bvh *bvh, af_ray ray, float max_dist, af_bvh_aabb_hit *out_hit);
bool af_bvh_raycast_mesh(const af_bvh *bvh, af_mesh_data mesh, af_ray ray, float max_dist, af_bvh_tri_hit *out_hit);

uint32_t af_bvh_query_aabb(const af_bvh *bvh, af_aabb query, uint32_t *out_ids, uint32_t max_out);
uint32_t af_bvh_query_sphere(const af_bvh *bvh, af_sphere query, uint32_t *out_ids, uint32_t max_out);
uint32_t af_bvh_query_frustum(const af_bvh *bvh, const af_frustum *frustum, uint32_t *out_ids, uint32_t max_out);

void af_bvh_stats(const af_bvh *bvh, af_bvh_stats_info *out);

#endif
