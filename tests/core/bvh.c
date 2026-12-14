/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/bvh.h>
#include <afterlight/camera.h>
#include <afterlight/mesh_gen.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int fail(const char *msg) {
    fprintf(stderr, "bvh test failed: %s\n", msg);
    return 1;
}

int main(void) {
    /* 1. Build BVH over a 5x5x5 grid of 125 AABB items and verify raycast + AABB/sphere/frustum queries. */
    af_bvh_item items[125];
    uint32_t n = 0U;
    for (int z = 0; z < 5; ++z) {
        for (int y = 0; y < 5; ++y) {
            for (int x = 0; x < 5; ++x) {
                af_vec3 c = {(float)x * 4.0f, (float)y * 4.0f, (float)z * 4.0f};
                items[n].bounds = af_aabb_from_center_extents(c, (af_vec3){0.5f, 0.5f, 0.5f});
                items[n].id = 1000U + n;
                ++n;
            }
        }
    }

    af_bvh bvh;
    if (!af_bvh_build(&bvh, items, n, 2U)) {
        return fail("af_bvh_build failed");
    }

    af_bvh_stats_info stats;
    af_bvh_stats(&bvh, &stats);
    if (stats.node_count < 3U || stats.leaf_count < 2U || stats.max_depth < 3U) {
        return fail("bvh stats invalid");
    }

    /* Ray along +X at y=8, z=8 should hit item (x=0,y=2,z=2) first at x=-0.5 -> t=9.5 from x=-10. */
    af_ray ray = {{-10.0f, 8.0f, 8.0f}, {1.0f, 0.0f, 0.0f}};
    af_bvh_aabb_hit hit;
    if (!af_bvh_raycast_aabb(&bvh, ray, 100.0f, &hit)) {
        return fail("aabb raycast missed");
    }
    uint32_t expected_id = 1000U + (uint32_t)(2 * 25 + 2 * 5 + 0);
    if (hit.id != expected_id || fabsf(hit.t - 9.5f) > 1e-3f) {
        return fail("aabb raycast wrong closest item");
    }

    /* Missing ray should return false. */
    af_ray miss_ray = {{-10.0f, 2.0f, 2.0f}, {1.0f, 0.0f, 0.0f}};
    if (af_bvh_raycast_aabb(&bvh, miss_ray, 100.0f, &hit)) {
        return fail("miss ray unexpectedly hit");
    }

    /* AABB query covering (0..1, 0..1, 0..1) => 8 items. */
    uint32_t found[32];
    af_aabb qbox = {{-1.0f, -1.0f, -1.0f}, {5.0f, 5.0f, 5.0f}};
    uint32_t qcount = af_bvh_query_aabb(&bvh, qbox, found, 32U);
    if (qcount != 8U) {
        return fail("aabb query count mismatch");
    }

    /* Sphere query centered at (8, 8, 8) radius 1.0 => only 1 item. */
    af_sphere qsphere = {{8.0f, 8.0f, 8.0f}, 1.0f};
    uint32_t scount = af_bvh_query_sphere(&bvh, qsphere, found, 32U);
    if (scount != 1U || found[0] != 1000U + (uint32_t)(2 * 25 + 2 * 5 + 2)) {
        return fail("sphere query mismatch");
    }

    /* Frustum query looking away from the grid should return 0; looking at it should return > 0. */
    af_camera cam = af_camera_default();
    cam.position = (af_vec3){-5.0f, 8.0f, 8.0f};
    af_camera_look_at(&cam, (af_vec3){8.0f, 8.0f, 8.0f});
    af_mat4 vp = af_mat4_mul(af_camera_projection(&cam, 1.5f), af_camera_view(&cam));
    af_frustum fr = af_frustum_from_view_proj(vp);
    uint32_t fcount = af_bvh_query_frustum(&bvh, &fr, found, 32U);
    if (fcount == 0U) {
        return fail("frustum query looking at grid returned 0");
    }
    af_camera_look_at(&cam, (af_vec3){-20.0f, 8.0f, 8.0f});
    vp = af_mat4_mul(af_camera_projection(&cam, 1.5f), af_camera_view(&cam));
    fr = af_frustum_from_view_proj(vp);
    if (af_bvh_query_frustum(&bvh, &fr, found, 32U) != 0U) {
        return fail("frustum query looking away returned hits");
    }
    af_bvh_destroy(&bvh);

    /* 2. Build mesh BVH on a procedural UV sphere and compare against brute-force raycast. */
    af_mesh_buffer sphere_buf;
    if (!af_mesh_gen_uv_sphere(2.0f, 24U, 16U, &sphere_buf)) {
        return fail("sphere mesh gen failed");
    }
    af_mesh_data mesh = af_mesh_buffer_view(&sphere_buf);

    af_bvh mesh_bvh;
    if (!af_bvh_build_mesh(&mesh_bvh, mesh, 4U)) {
        af_mesh_buffer_free(&sphere_buf);
        return fail("mesh bvh build failed");
    }

    af_ray sray = {{0.0f, 0.3f, 6.0f}, {0.0f, 0.0f, -1.0f}};
    af_bvh_tri_hit thit;
    if (!af_bvh_raycast_mesh(&mesh_bvh, mesh, sray, 20.0f, &thit)) {
        af_bvh_destroy(&mesh_bvh);
        af_mesh_buffer_free(&sphere_buf);
        return fail("mesh bvh raycast missed sphere");
    }

    /* Brute force reference check. */
    float brute_t = 20.0f;
    uint32_t tri_count = mesh.index_count / 3U;
    for (uint32_t t = 0U; t < tri_count; ++t) {
        af_vec3 v0 = mesh.vertices[mesh.indices[t * 3U + 0U]].position;
        af_vec3 v1 = mesh.vertices[mesh.indices[t * 3U + 1U]].position;
        af_vec3 v2 = mesh.vertices[mesh.indices[t * 3U + 2U]].position;
        float dist = 0.0f, u = 0.0f, v = 0.0f;
        if (af_ray_intersect_triangle(sray, v0, v1, v2, &dist, &u, &v) && dist >= 0.0f && dist < brute_t) {
            brute_t = dist;
        }
    }
    if (fabsf(thit.t - brute_t) > 1e-4f || thit.normal.z <= 0.5f) {
        af_bvh_destroy(&mesh_bvh);
        af_mesh_buffer_free(&sphere_buf);
        return fail("mesh bvh raycast disagreed with brute force");
    }

    af_bvh_destroy(&mesh_bvh);
    af_mesh_buffer_free(&sphere_buf);
    return 0;
}
