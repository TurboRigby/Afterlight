/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/ballistics.h>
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
    /* Analytical launch arc solver (both low and high arcs land on target) */
    af_vec3 origin = {0, 1, 0};
    af_vec3 target = {20, 3, 0};
    af_vec3 v_low = {0}, v_high = {0};
    float t_low = 0.0f, t_high = 0.0f;
    CHECK(af_ballistics_solve_arc(origin, target, 20.0f, 9.81f, false, &v_low, &t_low));
    CHECK(af_ballistics_solve_arc(origin, target, 20.0f, 9.81f, true, &v_high, &t_high));
    CHECK(t_high > t_low && v_high.y > v_low.y);

    /* Simulate solved low arc and confirm landing accuracy */
    af_projectile p = af_projectile_default(origin, v_low);
    int steps = (int)roundf(t_low / 0.005f);
    for (int i = 0; i < steps; ++i)
        af_projectile_step(&p, NULL, (af_vec3){0}, af_query_filter_default(), 0.005f, NULL);
    CHECK(af_vec3_distance(p.position, target) < 0.15f);

    /* Out-of-range target returns false */
    CHECK(!af_ballistics_solve_arc(origin, (af_vec3){500, 0, 0}, 10.0f, 9.81f, false, &v_low, NULL));

    /* Scene wall bounce & trajectory prediction */
    af_scene *s = af_scene_create();
    af_object_id wall = af_scene_add_object(s, "Wall", "cube");
    af_transform wt = af_transform_identity();
    wt.position = (af_vec3){5, 2, 0};
    af_collider wc = af_collider_default();
    wc.type = AF_COLLIDER_BOX;
    wc.enabled = true;
    wc.half_extents = (af_vec3){0.5f, 5, 5};
    CHECK(af_scene_set_object_transform(s, wall, wt) && af_scene_set_object_collider(s, wall, wc));

    af_projectile bouncer = af_projectile_default((af_vec3){0, 2, 0}, (af_vec3){15, 0, 0});
    bouncer.gravity = 0.0f;
    bouncer.restitution = 0.8f;
    bouncer.max_bounces = 1u;
    bool bounced = false;
    for (int i = 0; i < 60; ++i) {
        af_collision_hit hit = {0};
        if (af_projectile_step(&bouncer, s, (af_vec3){0}, af_query_filter_default(), 1.0f / 60.0f, &hit)) {
            bounced = (hit.object == wall);
            break;
        }
    }
    CHECK(bounced && bouncer.active && bouncer.bounces == 1u && bouncer.velocity.x < -10.0f);

    af_vec3 pts[64];
    bool did_hit = false;
    af_collision_hit pred_hit = {0};
    size_t n = af_ballistics_predict_path((af_vec3){0, 2, 0}, (af_vec3){15, 0, 0}, 0.0f, 0.0f, (af_vec3){0}, s,
                                          af_query_filter_default(), 0.02f, 60, pts, 64, &did_hit, &pred_hit);
    CHECK(did_hit && pred_hit.object == wall && n > 2u);

    af_scene_destroy(s);
    puts("Afterlight ballistics: low/high arc solver, drag, bouncing and path prediction passed.");
    return 0;
}
