/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/camera.h>
#include <afterlight/debug_draw.h>

#include <math.h>
#include <stdio.h>

static int fail(const char *msg) {
    fprintf(stderr, "debug_draw test failed: %s\n", msg);
    return 1;
}

int main(void) {
    af_debug_draw dd;
    af_debug_draw_init(&dd);

    af_color white = {1.0f, 1.0f, 1.0f, 1.0f};
    af_color red = {1.0f, 0.2f, 0.2f, 1.0f};

    /* Single-frame line vs persistent line TTL expiration. */
    if (!af_debug_draw_line(&dd, (af_vec3){0.0f, 0.0f, 0.0f}, (af_vec3){1.0f, 0.0f, 0.0f}, white, 0.05f, 0.0f)) {
        return fail("single-frame line failed");
    }
    if (!af_debug_draw_line(&dd, (af_vec3){0.0f, 1.0f, 0.0f}, (af_vec3){1.0f, 1.0f, 0.0f}, red, 0.05f, 1.0f)) {
        return fail("persistent line failed");
    }
    if (dd.count != 2U) {
        return fail("expected 2 segments");
    }

    af_debug_draw_step(&dd, 0.5f);
    if (dd.count != 1U) {
        return fail("single-frame segment should expire, persistent should remain");
    }
    af_debug_draw_step(&dd, 0.6f);
    if (dd.count != 0U) {
        return fail("persistent segment should expire after 1.1s");
    }

    /* Queue every shape helper and verify exact segment counts. */
    if (!af_debug_draw_aabb(&dd, (af_aabb){{-1.0f, -1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}}, white, 0.0f)) {
        return fail("aabb draw failed");
    }
    if (dd.count != 12U) {
        return fail("aabb should produce 12 segments");
    }

    uint32_t before = dd.count;
    af_vec4 rot = af_quat_from_axis_angle((af_vec3){0.0f, 1.0f, 0.0f}, 0.5f);
    if (!af_debug_draw_obb(&dd, (af_vec3){3.0f, 0.0f, 0.0f}, (af_vec3){1.0f, 0.5f, 0.5f}, rot, red, 0.0f)) {
        return fail("obb draw failed");
    }
    if (dd.count - before != 12U) {
        return fail("obb should produce 12 segments");
    }

    if (!af_debug_draw_axes(&dd, af_mat4_identity(), 2.0f, 0.0f)) {
        return fail("axes draw failed");
    }
    if (!af_debug_draw_sphere(&dd, (af_vec3){0.0f, 2.0f, 0.0f}, 1.0f, 12U, white, 0.0f)) {
        return fail("sphere draw failed");
    }
    if (!af_debug_draw_capsule(&dd, (af_vec3){0.0f, 0.0f, 0.0f}, (af_vec3){0.0f, 2.0f, 0.0f}, 0.5f, 12U, white, 0.0f)) {
        return fail("capsule draw failed");
    }
    if (!af_debug_draw_grid(&dd, (af_vec3){0.0f, 0.0f, 0.0f}, 1.0f, 3, white, 0.0f)) {
        return fail("grid draw failed");
    }

    /* Frustum draw from inverted camera view-projection matrix. */
    af_camera cam = af_camera_default();
    cam.position = (af_vec3){0.0f, 2.0f, 8.0f};
    af_camera_look_at(&cam, (af_vec3){0.0f, 0.0f, 0.0f});
    af_mat4 vp = af_mat4_mul(af_camera_projection(&cam, 16.0f / 9.0f), af_camera_view(&cam));
    af_mat4 inv_vp = af_mat4_identity();
    if (!af_mat4_inverse(vp, &inv_vp)) {
        return fail("view-proj inverse failed");
    }
    before = dd.count;
    if (!af_debug_draw_frustum(&dd, inv_vp, red, 0.0f) || dd.count - before != 12U) {
        return fail("frustum draw failed");
    }

    /* Build triangle ribbon mesh and verify non-empty finite geometry. */
    af_mesh_buffer mesh;
    if (!af_debug_draw_build_mesh(&dd, cam.position, &mesh)) {
        af_debug_draw_destroy(&dd);
        return fail("build mesh failed");
    }
    if (mesh.vertex_count != dd.count * 4U || mesh.index_count != dd.count * 6U) {
        af_mesh_buffer_free(&mesh);
        af_debug_draw_destroy(&dd);
        return fail("unexpected mesh vertex/index count");
    }
    af_aabb bounds = af_mesh_compute_aabb(af_mesh_buffer_view(&mesh));
    if (!af_aabb_is_valid(bounds)) {
        af_mesh_buffer_free(&mesh);
        af_debug_draw_destroy(&dd);
        return fail("debug mesh bounds invalid");
    }

    af_mesh_buffer_free(&mesh);
    af_debug_draw_destroy(&dd);
    return 0;
}
