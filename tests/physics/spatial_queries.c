/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/collision.h>
#include <afterlight/scene.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    af_scene *s = af_scene_create();
    af_object_id a = af_scene_add_object(s, "NearBox", "cube");
    af_object_id b = af_scene_add_object(s, "MidSphere", "sphere");
    af_object_id c = af_scene_add_object(s, "FarBox", "cube");

    af_transform t = af_transform_identity();
    af_collider box = af_collider_default();
    box.type = AF_COLLIDER_BOX;
    box.enabled = true;
    box.half_extents = (af_vec3){1, 1, 1};
    t.position = (af_vec3){0, 0, -5};
    CHECK(af_scene_set_object_transform(s, a, t) && af_scene_set_object_collider(s, a, box));

    af_collider sph = af_collider_default();
    sph.type = AF_COLLIDER_SPHERE;
    sph.enabled = true;
    sph.radius = 1.0f;
    t.position = (af_vec3){0, 0, -10};
    CHECK(af_scene_set_object_transform(s, b, t) && af_scene_set_object_collider(s, b, sph));

    t.position = (af_vec3){0, 0, -15};
    CHECK(af_scene_set_object_transform(s, c, t) && af_scene_set_object_collider(s, c, box));

    /* Multi-hit raycast returns all 3 sorted by ascending distance */
    af_collision_hit hits[8] = {0};
    af_query_filter flt = af_query_filter_default();
    size_t count = af_scene_raycast_all(s, (af_vec3){0, 0, 0}, (af_vec3){0, 0, -1}, 50.0f, flt, hits, 8);
    CHECK(count == 3);
    CHECK(hits[0].object == a && hits[1].object == b && hits[2].object == c);
    CHECK(hits[0].distance < hits[1].distance && hits[1].distance < hits[2].distance);

    /* Capacity smaller than hit count keeps the closest hits */
    af_collision_hit top2[2] = {0};
    CHECK(af_scene_raycast_all(s, (af_vec3){0, 0, 0}, (af_vec3){0, 0, -1}, 50.0f, flt, top2, 2) == 3);
    CHECK(top2[0].object == a && top2[1].object == b);

    /* Sphere sweep stops at NearBox */
    af_collision_hit sweep = {0};
    CHECK(af_scene_sweep_sphere(s, (af_vec3){0, 0, 0}, 0.5f, (af_vec3){0, 0, -10}, 0.01f, flt, &sweep));
    CHECK(sweep.object == a && fabsf(sweep.distance - 3.5f) < 0.05f);

    /* AABB overlap captures NearBox and MidSphere but not FarBox */
    size_t ov = af_scene_overlap_aabb(s, (af_vec3){0, 0, -7.5f}, (af_vec3){2, 2, 3}, flt, hits, 8);
    CHECK(ov == 2);

    /* Closest point to (0, 3, -10) is top of MidSphere at (0, 1, -10) */
    af_collision_hit near = {0};
    CHECK(af_scene_closest_point(s, (af_vec3){0, 3, -10}, flt, &near));
    CHECK(near.object == b && fabsf(near.distance - 2.0f) < 1e-3f);

    af_scene_destroy(s);
    puts("Afterlight spatial_queries: raycast_all, sweep_sphere, overlap_aabb and closest_point passed.");
    return 0;
}
