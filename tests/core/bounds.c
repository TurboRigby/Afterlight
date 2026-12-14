/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/bounds.h>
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

static bool nearf(float a, float b) {
    return fabsf(a - b) < 1e-4f;
}

int main(void) {
    af_aabb empty = af_aabb_empty();
    CHECK(!af_aabb_is_valid(empty));
    af_vec3 pts[] = {{-1, -2, -3}, {3, 4, 5}, {0, 1, 2}};
    af_aabb box = af_aabb_from_points(pts, 3);
    CHECK(af_aabb_is_valid(box));
    af_vec3 c = af_aabb_center(box), e = af_aabb_extents(box);
    CHECK(nearf(c.x, 1.0f) && nearf(c.y, 1.0f) && nearf(c.z, 1.0f));
    CHECK(nearf(e.x, 2.0f) && nearf(e.y, 3.0f) && nearf(e.z, 4.0f));
    CHECK(nearf(af_aabb_surface_area(box), 2.0f * (4 * 6 + 6 * 8 + 8 * 4)));
    CHECK(af_aabb_contains_point(box, (af_vec3){0, 0, 0}));
    CHECK(!af_aabb_contains_point(box, (af_vec3){4, 0, 0}));

    af_aabb moved = af_aabb_transform(af_aabb_from_center_extents((af_vec3){0, 0, 0}, (af_vec3){1, 1, 1}),
                                      af_mat4_translation((af_vec3){5, 0, 0}));
    CHECK(nearf(af_aabb_center(moved).x, 5.0f));
    CHECK(af_aabb_intersects_aabb(box, af_aabb_from_center_extents((af_vec3){3, 4, 5}, (af_vec3){1, 1, 1})));
    CHECK(!af_aabb_intersects_aabb(box, moved));

    af_sphere s1 = {.center = {0, 0, 0}, .radius = 2.0f};
    af_sphere s2 = {.center = {3, 0, 0}, .radius = 1.5f};
    af_sphere s3 = {.center = {5, 0, 0}, .radius = 0.5f};
    CHECK(af_sphere_contains_point(s1, (af_vec3){1, 1, 1}));
    CHECK(af_sphere_intersects_sphere(s1, s2));
    CHECK(!af_sphere_intersects_sphere(s1, s3));
    CHECK(af_sphere_intersects_aabb(s1, box));

    af_ray ray = {.origin = {0, 0, 5}, .direction = {0, 0, -1}};
    float tmin = 0, tmax = 0, t = 0, u = 0, v = 0;
    CHECK(af_ray_intersect_aabb(ray, af_aabb_from_center_extents((af_vec3){0, 0, 0}, (af_vec3){1, 1, 1}), &tmin,
                                &tmax));
    CHECK(nearf(tmin, 4.0f) && nearf(tmax, 6.0f));
    CHECK(af_ray_intersect_sphere(ray, s1, &t) && nearf(t, 3.0f));
    af_plane pl = af_plane_from_point_normal((af_vec3){0, 0, 0}, (af_vec3){0, 0, 1});
    CHECK(af_ray_intersect_plane(ray, pl, &t) && nearf(t, 5.0f));
    CHECK(af_ray_intersect_triangle(ray, (af_vec3){-1, -1, 0}, (af_vec3){1, -1, 0}, (af_vec3){0, 1, 0}, &t, &u, &v));
    CHECK(nearf(t, 5.0f) && u >= 0.0f && v >= 0.0f && u + v <= 1.0f);
    CHECK(!af_ray_intersect_triangle((af_ray){.origin = {5, 5, 5}, .direction = {0, 0, -1}}, (af_vec3){-1, -1, 0},
                                     (af_vec3){1, -1, 0}, (af_vec3){0, 1, 0}, &t, &u, &v));

    /* Frustum extraction & culling */
    af_camera cam = af_camera_default(); /* at (0,0,3) looking -Z */
    af_mat4 view = af_camera_view(&cam);
    af_mat4 proj = af_mat4_perspective(AF_PI / 3.0f, 16.0f / 9.0f, 0.1f, 50.0f);
    af_frustum frustum = af_frustum_from_view_proj(af_mat4_mul(proj, view));
    CHECK(af_frustum_contains_point(&frustum, (af_vec3){0, 0, 0}));
    CHECK(!af_frustum_contains_point(&frustum, (af_vec3){0, 0, 10}));   /* Behind camera */
    CHECK(!af_frustum_contains_point(&frustum, (af_vec3){0, 0, -100})); /* Beyond far plane */
    CHECK(af_frustum_intersects_sphere(&frustum, (af_sphere){.center = {0, 0, -5}, .radius = 1.0f}));
    CHECK(!af_frustum_intersects_sphere(&frustum, (af_sphere){.center = {50, 0, -5}, .radius = 1.0f}));
    CHECK(af_frustum_intersects_aabb(&frustum, af_aabb_from_center_extents((af_vec3){0, 0, -10}, (af_vec3){1, 1, 1})));
    CHECK(
        !af_frustum_intersects_aabb(&frustum, af_aabb_from_center_extents((af_vec3){0, 0, 20}, (af_vec3){1, 1, 1})));

    puts("Afterlight bounds: AABB, sphere, plane, ray, triangle and frustum tests passed.");
    return 0;
}
