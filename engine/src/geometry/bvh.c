/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/bvh.h>

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define AF_BVH_BINS 12U
#define AF_BVH_STACK_MAX 128U

typedef struct bvh_build_entry {
    af_aabb bounds;
    af_vec3 centroid;
    uint32_t id;
} bvh_build_entry;

typedef struct bvh_bin {
    af_aabb bounds;
    uint32_t count;
} bvh_bin;

static float vec3_axis(af_vec3 v, int axis) {
    if (axis == 0) {
        return v.x;
    }
    if (axis == 1) {
        return v.y;
    }
    return v.z;
}

static af_aabb range_bounds(const bvh_build_entry *entries, uint32_t start, uint32_t count) {
    af_aabb b = af_aabb_empty();
    for (uint32_t i = 0U; i < count; ++i) {
        b = af_aabb_merge(b, entries[start + i].bounds);
    }
    return b;
}

static af_aabb range_centroid_bounds(const bvh_build_entry *entries, uint32_t start, uint32_t count) {
    af_aabb b = af_aabb_empty();
    for (uint32_t i = 0U; i < count; ++i) {
        b = af_aabb_expand_point(b, entries[start + i].centroid);
    }
    return b;
}

static uint32_t partition_axis(bvh_build_entry *entries, uint32_t start, uint32_t count, int axis, float split_pos) {
    uint32_t i = start;
    uint32_t j = start + count;
    while (i < j) {
        if (vec3_axis(entries[i].centroid, axis) < split_pos) {
            ++i;
        } else {
            --j;
            bvh_build_entry tmp = entries[i];
            entries[i] = entries[j];
            entries[j] = tmp;
        }
    }
    return i - start;
}

static void subdivide_node(af_bvh *bvh, bvh_build_entry *entries, uint32_t node_idx, uint32_t depth) {
    af_bvh_node *node = &bvh->nodes[node_idx];
    uint32_t start = node->left_first;
    uint32_t count = node->count;

    if (count <= bvh->max_leaf_size || depth >= AF_BVH_STACK_MAX - 4U || bvh->node_count + 2U > bvh->node_capacity) {
        return;
    }

    af_aabb cbounds = range_centroid_bounds(entries, start, count);
    float parent_area = af_aabb_surface_area(node->bounds);
    float best_cost = parent_area * (float)count;
    int best_axis = -1;
    float best_split = 0.0f;

    if (parent_area > 1e-12f) {
        for (int axis = 0; axis < 3; ++axis) {
            float cmin = vec3_axis(cbounds.min, axis);
            float cmax = vec3_axis(cbounds.max, axis);
            float extent = cmax - cmin;
            if (extent <= 1e-6f) {
                continue;
            }

            bvh_bin bins[AF_BVH_BINS];
            for (uint32_t b = 0U; b < AF_BVH_BINS; ++b) {
                bins[b].bounds = af_aabb_empty();
                bins[b].count = 0U;
            }

            float scale = (float)AF_BVH_BINS / extent;
            for (uint32_t i = 0U; i < count; ++i) {
                float pos = vec3_axis(entries[start + i].centroid, axis);
                float fbin = (pos - cmin) * scale;
                uint32_t bi = (fbin < 0.0f) ? 0U : (uint32_t)fbin;
                if (bi >= AF_BVH_BINS) {
                    bi = AF_BVH_BINS - 1U;
                }
                bins[bi].count++;
                bins[bi].bounds = af_aabb_merge(bins[bi].bounds, entries[start + i].bounds);
            }

            float left_area[AF_BVH_BINS - 1U];
            uint32_t left_count[AF_BVH_BINS - 1U];
            af_aabb acc = af_aabb_empty();
            uint32_t acc_cnt = 0U;
            for (uint32_t b = 0U; b < AF_BVH_BINS - 1U; ++b) {
                if (bins[b].count > 0U) {
                    acc = af_aabb_merge(acc, bins[b].bounds);
                    acc_cnt += bins[b].count;
                }
                left_area[b] = (acc_cnt > 0U) ? af_aabb_surface_area(acc) : 0.0f;
                left_count[b] = acc_cnt;
            }

            acc = af_aabb_empty();
            acc_cnt = 0U;
            for (uint32_t b = AF_BVH_BINS - 1U; b >= 1U; --b) {
                if (bins[b].count > 0U) {
                    acc = af_aabb_merge(acc, bins[b].bounds);
                    acc_cnt += bins[b].count;
                }
                uint32_t split_idx = b - 1U;
                uint32_t lc = left_count[split_idx];
                uint32_t rc = acc_cnt;
                if (lc == 0U || rc == 0U) {
                    continue;
                }
                float right_area = af_aabb_surface_area(acc);
                /* SAH cost: traversal (0.125 * parent_area) + leaf intersection. */
                float cost = 0.125f * parent_area + left_area[split_idx] * (float)lc + right_area * (float)rc;
                if (cost < best_cost) {
                    best_cost = cost;
                    best_axis = axis;
                    best_split = cmin + extent * ((float)b / (float)AF_BVH_BINS);
                }
            }
        }
    }

    uint32_t left_count = 0U;
    if (best_axis >= 0) {
        left_count = partition_axis(entries, start, count, best_axis, best_split);
    }

    /* Fallback to midpoint/half split if SAH didn't improve or produced an empty side. */
    if (left_count == 0U || left_count == count) {
        af_vec3 ext = af_vec3_sub(cbounds.max, cbounds.min);
        int axis = 0;
        if (ext.y > ext.x && ext.y >= ext.z) {
            axis = 1;
        } else if (ext.z > ext.x && ext.z > ext.y) {
            axis = 2;
        }
        float mid = 0.5f * (vec3_axis(cbounds.min, axis) + vec3_axis(cbounds.max, axis));
        left_count = partition_axis(entries, start, count, axis, mid);
        if (left_count == 0U || left_count == count) {
            left_count = count / 2U;
        }
    }

    uint32_t left_idx = bvh->node_count;
    uint32_t right_idx = left_idx + 1U;
    bvh->node_count += 2U;

    bvh->nodes[left_idx].bounds = range_bounds(entries, start, left_count);
    bvh->nodes[left_idx].left_first = start;
    bvh->nodes[left_idx].count = left_count;

    bvh->nodes[right_idx].bounds = range_bounds(entries, start + left_count, count - left_count);
    bvh->nodes[right_idx].left_first = start + left_count;
    bvh->nodes[right_idx].count = count - left_count;

    bvh->nodes[node_idx].left_first = left_idx;
    bvh->nodes[node_idx].count = 0U;

    subdivide_node(bvh, entries, left_idx, depth + 1U);
    subdivide_node(bvh, entries, right_idx, depth + 1U);
}

bool af_bvh_build(af_bvh *bvh, const af_bvh_item *items, uint32_t count, uint32_t max_leaf_size) {
    if (!bvh) {
        return false;
    }
    memset(bvh, 0, sizeof(*bvh));
    bvh->max_leaf_size = (max_leaf_size == 0U) ? 4U : max_leaf_size;
    if (count == 0U) {
        return true;
    }
    if (!items) {
        return false;
    }

    uint32_t max_nodes = (count * 2U) + 1U;
    bvh->nodes = (af_bvh_node *)calloc(max_nodes, sizeof(af_bvh_node));
    bvh->item_ids = (uint32_t *)malloc(sizeof(uint32_t) * count);
    bvh->item_bounds = (af_aabb *)malloc(sizeof(af_aabb) * count);
    bvh_build_entry *entries = (bvh_build_entry *)malloc(sizeof(bvh_build_entry) * count);
    if (!bvh->nodes || !bvh->item_ids || !bvh->item_bounds || !entries) {
        free(entries);
        af_bvh_destroy(bvh);
        return false;
    }

    bvh->node_capacity = max_nodes;
    bvh->item_count = count;

    for (uint32_t i = 0U; i < count; ++i) {
        entries[i].bounds = items[i].bounds;
        entries[i].centroid = af_aabb_center(items[i].bounds);
        entries[i].id = items[i].id;
    }

    bvh->nodes[0].bounds = range_bounds(entries, 0U, count);
    bvh->nodes[0].left_first = 0U;
    bvh->nodes[0].count = count;
    bvh->node_count = 1U;

    subdivide_node(bvh, entries, 0U, 0U);

    for (uint32_t i = 0U; i < count; ++i) {
        bvh->item_ids[i] = entries[i].id;
        bvh->item_bounds[i] = entries[i].bounds;
    }

    free(entries);
    return true;
}

bool af_bvh_build_mesh(af_bvh *bvh, af_mesh_data mesh, uint32_t max_leaf_size) {
    if (!bvh || !mesh.vertices || !mesh.indices || mesh.index_count < 3U) {
        if (bvh) {
            memset(bvh, 0, sizeof(*bvh));
        }
        return false;
    }
    uint32_t tri_count = mesh.index_count / 3U;
    af_bvh_item *items = (af_bvh_item *)malloc(sizeof(af_bvh_item) * tri_count);
    if (!items) {
        return false;
    }
    for (uint32_t t = 0U; t < tri_count; ++t) {
        uint32_t i0 = mesh.indices[t * 3U + 0U];
        uint32_t i1 = mesh.indices[t * 3U + 1U];
        uint32_t i2 = mesh.indices[t * 3U + 2U];
        af_aabb box = af_aabb_empty();
        if (i0 < mesh.vertex_count && i1 < mesh.vertex_count && i2 < mesh.vertex_count) {
            box = af_aabb_expand_point(box, mesh.vertices[i0].position);
            box = af_aabb_expand_point(box, mesh.vertices[i1].position);
            box = af_aabb_expand_point(box, mesh.vertices[i2].position);
        }
        items[t].bounds = box;
        items[t].id = t;
    }
    bool ok = af_bvh_build(bvh, items, tri_count, max_leaf_size);
    free(items);
    return ok;
}

void af_bvh_destroy(af_bvh *bvh) {
    if (!bvh) {
        return;
    }
    free(bvh->nodes);
    free(bvh->item_ids);
    free(bvh->item_bounds);
    memset(bvh, 0, sizeof(*bvh));
}

bool af_bvh_raycast_aabb(const af_bvh *bvh, af_ray ray, float max_dist, af_bvh_aabb_hit *out_hit) {
    if (!bvh || bvh->node_count == 0U || max_dist <= 0.0f) {
        return false;
    }

    float root_tmin = 0.0f;
    float root_tmax = 0.0f;
    if (!af_ray_intersect_aabb(ray, bvh->nodes[0].bounds, &root_tmin, &root_tmax) || root_tmin > max_dist) {
        return false;
    }

    uint32_t stack[AF_BVH_STACK_MAX];
    uint32_t sp = 0U;
    stack[sp++] = 0U;

    bool hit = false;
    float best_t = max_dist;
    uint32_t best_id = 0U;

    while (sp > 0U) {
        uint32_t idx = stack[--sp];
        const af_bvh_node *node = &bvh->nodes[idx];

        if (node->count > 0U) {
            for (uint32_t i = 0U; i < node->count; ++i) {
                uint32_t slot = node->left_first + i;
                float tmin = 0.0f;
                float tmax = 0.0f;
                if (af_ray_intersect_aabb(ray, bvh->item_bounds[slot], &tmin, &tmax)) {
                    float t_hit = (tmin >= 0.0f) ? tmin : 0.0f;
                    if (t_hit <= best_t) {
                        best_t = t_hit;
                        best_id = bvh->item_ids[slot];
                        hit = true;
                    }
                }
            }
        } else {
            uint32_t left = node->left_first;
            uint32_t right = left + 1U;
            float lt0 = 0.0f, lt1 = 0.0f, rt0 = 0.0f, rt1 = 0.0f;
            bool lhit = af_ray_intersect_aabb(ray, bvh->nodes[left].bounds, &lt0, &lt1) && lt0 <= best_t;
            bool rhit = af_ray_intersect_aabb(ray, bvh->nodes[right].bounds, &rt0, &rt1) && rt0 <= best_t;

            if (lhit && rhit) {
                uint32_t first = (lt0 <= rt0) ? left : right;
                uint32_t second = (lt0 <= rt0) ? right : left;
                if (sp + 2U <= AF_BVH_STACK_MAX) {
                    stack[sp++] = second;
                    stack[sp++] = first;
                }
            } else if (lhit && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = left;
            } else if (rhit && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = right;
            }
        }
    }

    if (hit && out_hit) {
        out_hit->id = best_id;
        out_hit->t = best_t;
        out_hit->point = af_ray_point_at(ray, best_t);
    }
    return hit;
}

bool af_bvh_raycast_mesh(const af_bvh *bvh, af_mesh_data mesh, af_ray ray, float max_dist, af_bvh_tri_hit *out_hit) {
    if (!bvh || bvh->node_count == 0U || !mesh.vertices || !mesh.indices || max_dist <= 0.0f) {
        return false;
    }

    float root_tmin = 0.0f;
    float root_tmax = 0.0f;
    if (!af_ray_intersect_aabb(ray, bvh->nodes[0].bounds, &root_tmin, &root_tmax) || root_tmin > max_dist) {
        return false;
    }

    uint32_t stack[AF_BVH_STACK_MAX];
    uint32_t sp = 0U;
    stack[sp++] = 0U;

    bool hit = false;
    float best_t = max_dist;
    af_bvh_tri_hit best;
    memset(&best, 0, sizeof(best));

    while (sp > 0U) {
        uint32_t idx = stack[--sp];
        const af_bvh_node *node = &bvh->nodes[idx];

        if (node->count > 0U) {
            for (uint32_t i = 0U; i < node->count; ++i) {
                uint32_t tri = bvh->item_ids[node->left_first + i];
                if (tri * 3U + 2U >= mesh.index_count) {
                    continue;
                }
                uint32_t i0 = mesh.indices[tri * 3U + 0U];
                uint32_t i1 = mesh.indices[tri * 3U + 1U];
                uint32_t i2 = mesh.indices[tri * 3U + 2U];
                if (i0 >= mesh.vertex_count || i1 >= mesh.vertex_count || i2 >= mesh.vertex_count) {
                    continue;
                }
                af_vec3 v0 = mesh.vertices[i0].position;
                af_vec3 v1 = mesh.vertices[i1].position;
                af_vec3 v2 = mesh.vertices[i2].position;
                float t = 0.0f, u = 0.0f, v = 0.0f;
                if (af_ray_intersect_triangle(ray, v0, v1, v2, &t, &u, &v) && t >= 0.0f && t <= best_t) {
                    best_t = t;
                    best.triangle_index = tri;
                    best.t = t;
                    best.u = u;
                    best.v = v;
                    best.point = af_ray_point_at(ray, t);
                    af_vec3 e1 = af_vec3_sub(v1, v0);
                    af_vec3 e2 = af_vec3_sub(v2, v0);
                    best.normal = af_vec3_normalize(af_vec3_cross(e1, e2));
                    hit = true;
                }
            }
        } else {
            uint32_t left = node->left_first;
            uint32_t right = left + 1U;
            float lt0 = 0.0f, lt1 = 0.0f, rt0 = 0.0f, rt1 = 0.0f;
            bool lhit = af_ray_intersect_aabb(ray, bvh->nodes[left].bounds, &lt0, &lt1) && lt0 <= best_t;
            bool rhit = af_ray_intersect_aabb(ray, bvh->nodes[right].bounds, &rt0, &rt1) && rt0 <= best_t;

            if (lhit && rhit) {
                uint32_t first = (lt0 <= rt0) ? left : right;
                uint32_t second = (lt0 <= rt0) ? right : left;
                if (sp + 2U <= AF_BVH_STACK_MAX) {
                    stack[sp++] = second;
                    stack[sp++] = first;
                }
            } else if (lhit && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = left;
            } else if (rhit && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = right;
            }
        }
    }

    if (hit && out_hit) {
        *out_hit = best;
    }
    return hit;
}

uint32_t af_bvh_query_aabb(const af_bvh *bvh, af_aabb query, uint32_t *out_ids, uint32_t max_out) {
    if (!bvh || bvh->node_count == 0U || !af_aabb_intersects_aabb(bvh->nodes[0].bounds, query)) {
        return 0U;
    }
    uint32_t stack[AF_BVH_STACK_MAX];
    uint32_t sp = 0U;
    stack[sp++] = 0U;
    uint32_t total = 0U;

    while (sp > 0U) {
        const af_bvh_node *node = &bvh->nodes[stack[--sp]];
        if (node->count > 0U) {
            for (uint32_t i = 0U; i < node->count; ++i) {
                uint32_t slot = node->left_first + i;
                if (af_aabb_intersects_aabb(bvh->item_bounds[slot], query)) {
                    if (out_ids && total < max_out) {
                        out_ids[total] = bvh->item_ids[slot];
                    }
                    ++total;
                }
            }
        } else {
            uint32_t left = node->left_first;
            uint32_t right = left + 1U;
            if (af_aabb_intersects_aabb(bvh->nodes[left].bounds, query) && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = left;
            }
            if (af_aabb_intersects_aabb(bvh->nodes[right].bounds, query) && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = right;
            }
        }
    }
    return total;
}

uint32_t af_bvh_query_sphere(const af_bvh *bvh, af_sphere query, uint32_t *out_ids, uint32_t max_out) {
    if (!bvh || bvh->node_count == 0U || !af_sphere_intersects_aabb(query, bvh->nodes[0].bounds)) {
        return 0U;
    }
    uint32_t stack[AF_BVH_STACK_MAX];
    uint32_t sp = 0U;
    stack[sp++] = 0U;
    uint32_t total = 0U;

    while (sp > 0U) {
        const af_bvh_node *node = &bvh->nodes[stack[--sp]];
        if (node->count > 0U) {
            for (uint32_t i = 0U; i < node->count; ++i) {
                uint32_t slot = node->left_first + i;
                if (af_sphere_intersects_aabb(query, bvh->item_bounds[slot])) {
                    if (out_ids && total < max_out) {
                        out_ids[total] = bvh->item_ids[slot];
                    }
                    ++total;
                }
            }
        } else {
            uint32_t left = node->left_first;
            uint32_t right = left + 1U;
            if (af_sphere_intersects_aabb(query, bvh->nodes[left].bounds) && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = left;
            }
            if (af_sphere_intersects_aabb(query, bvh->nodes[right].bounds) && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = right;
            }
        }
    }
    return total;
}

uint32_t af_bvh_query_frustum(const af_bvh *bvh, const af_frustum *frustum, uint32_t *out_ids, uint32_t max_out) {
    if (!bvh || !frustum || bvh->node_count == 0U || !af_frustum_intersects_aabb(frustum, bvh->nodes[0].bounds)) {
        return 0U;
    }
    uint32_t stack[AF_BVH_STACK_MAX];
    uint32_t sp = 0U;
    stack[sp++] = 0U;
    uint32_t total = 0U;

    while (sp > 0U) {
        const af_bvh_node *node = &bvh->nodes[stack[--sp]];
        if (node->count > 0U) {
            for (uint32_t i = 0U; i < node->count; ++i) {
                uint32_t slot = node->left_first + i;
                if (af_frustum_intersects_aabb(frustum, bvh->item_bounds[slot])) {
                    if (out_ids && total < max_out) {
                        out_ids[total] = bvh->item_ids[slot];
                    }
                    ++total;
                }
            }
        } else {
            uint32_t left = node->left_first;
            uint32_t right = left + 1U;
            if (af_frustum_intersects_aabb(frustum, bvh->nodes[left].bounds) && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = left;
            }
            if (af_frustum_intersects_aabb(frustum, bvh->nodes[right].bounds) && sp < AF_BVH_STACK_MAX) {
                stack[sp++] = right;
            }
        }
    }
    return total;
}

static void collect_stats(const af_bvh *bvh, uint32_t idx, uint32_t depth, af_bvh_stats_info *out) {
    const af_bvh_node *node = &bvh->nodes[idx];
    if (depth > out->max_depth) {
        out->max_depth = depth;
    }
    if (node->count > 0U) {
        out->leaf_count++;
        return;
    }
    collect_stats(bvh, node->left_first, depth + 1U, out);
    collect_stats(bvh, node->left_first + 1U, depth + 1U, out);
}

void af_bvh_stats(const af_bvh *bvh, af_bvh_stats_info *out) {
    if (!out) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->root_bounds = af_aabb_empty();
    if (!bvh || bvh->node_count == 0U) {
        return;
    }
    out->node_count = bvh->node_count;
    out->root_bounds = bvh->nodes[0].bounds;
    collect_stats(bvh, 0U, 1U, out);
}
