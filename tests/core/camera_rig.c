/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/camera.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static bool nearf(float a, float b, float eps) {
    return fabsf(a - b) < eps;
}

int main(void) {
    af_camera cam = af_camera_default(); /* (0,0,3) looking -Z */
    af_vec3 right = af_camera_right(&cam);
    af_vec3 up = af_camera_up(&cam);
    CHECK(nearf(right.x, 1.0f, 1e-4f) && nearf(up.y, 1.0f, 1e-4f));

    /* Project origin to screen center and unproject back via screen_ray */
    af_vec3 screen = {0};
    CHECK(af_camera_project(&cam, 1280.0f, 720.0f, (af_vec3){0, 0, 0}, &screen));
    CHECK(nearf(screen.x, 640.0f, 1e-2f) && nearf(screen.y, 360.0f, 1e-2f) && screen.z > 0.0f && screen.z < 1.0f);

    /* Point above center projects to smaller Y (top-left screen coordinates) */
    af_vec3 top_screen = {0};
    CHECK(af_camera_project(&cam, 1280.0f, 720.0f, (af_vec3){0, 1, 0}, &top_screen));
    CHECK(top_screen.y < 360.0f);

    /* Unproject top_screen back to ray and confirm it hits (0,1,0) */
    af_ray ray = {0};
    CHECK(af_camera_screen_ray(&cam, 1280.0f, 720.0f, (af_vec2){top_screen.x, top_screen.y}, &ray));
    float t = 0.0f;
    af_plane z0 = af_plane_from_point_normal((af_vec3){0, 0, 0}, (af_vec3){0, 0, 1});
    CHECK(af_ray_intersect_plane(ray, z0, &t));
    af_vec3 hit = af_ray_point_at(ray, t);
    CHECK(nearf(hit.x, 0.0f, 1e-3f) && nearf(hit.y, 1.0f, 1e-3f) && nearf(hit.z, 0.0f, 1e-3f));

    /* Behind camera fails projection */
    CHECK(!af_camera_project(&cam, 1280.0f, 720.0f, (af_vec3){0, 0, 10}, &screen));

    /* Look-at */
    CHECK(af_camera_look_at(&cam, (af_vec3){3.0f, 0.0f, 3.0f}));
    af_vec3 fwd = af_camera_forward(&cam);
    CHECK(nearf(fwd.x, 1.0f, 1e-4f) && nearf(fwd.y, 0.0f, 1e-4f) && nearf(fwd.z, 0.0f, 1e-4f));

    /* Trauma camera shake */
    af_camera_shake shake = af_camera_shake_default(42u);
    af_camera unshaken = af_camera_apply_shake(&cam, &shake);
    CHECK(af_vec3_distance(unshaken.position, cam.position) == 0.0f);
    af_camera_shake_add_trauma(&shake, 0.8f);
    af_camera_shake_update(&shake, 0.05f);
    af_camera shaken = af_camera_apply_shake(&cam, &shake);
    CHECK(af_camera_is_valid(&shaken));
    CHECK(af_vec3_distance(shaken.position, cam.position) > 0.0f || fabsf(shaken.yaw - cam.yaw) > 0.0f);
    af_camera_shake_update(&shake, 2.0f);
    CHECK(shake.trauma == 0.0f);

    puts("Afterlight camera_rig: basis, projection, screen rays, look-at and trauma shake passed.");
    return 0;
}
