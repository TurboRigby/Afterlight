/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/vehicle.h>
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
    af_physics *p = af_physics_create();

    /* Ground floor plane at y=0 */
    af_object_id floor = af_scene_add_object(s, "Road", "cube");
    af_transform ft = af_transform_identity();
    ft.position = (af_vec3){0, -0.5f, 0};
    af_collider fc = af_collider_default();
    fc.type = AF_COLLIDER_BOX;
    fc.enabled = true;
    fc.half_extents = (af_vec3){100, 0.5f, 100};
    af_rigid_body fb = af_rigid_body_default();
    fb.enabled = true;
    fb.type = AF_BODY_STATIC;
    CHECK(af_scene_set_object_transform(s, floor, ft) && af_scene_set_object_collider(s, floor, fc) &&
          af_scene_set_body(s, floor, fb));

    /* Dynamic car chassis */
    af_object_id car = af_scene_add_object(s, "Buggy", "cube");
    af_transform ct = af_transform_identity();
    ct.position = (af_vec3){0, 0.85f, 0};
    af_collider cc = af_collider_default();
    cc.type = AF_COLLIDER_BOX;
    cc.enabled = true;
    cc.half_extents = (af_vec3){0.9f, 0.35f, 2.0f};
    af_rigid_body cb = af_rigid_body_default();
    cb.enabled = true;
    cb.type = AF_BODY_DYNAMIC;
    cb.mass = 1000.0f;
    cb.gravity_scale = 1.0f;
    cb.linear_damping = 0.05f;
    cb.angular_damping = 0.5f;
    cb.allow_sleep = false;
    CHECK(af_scene_set_object_transform(s, car, ct) && af_scene_set_object_collider(s, car, cc) &&
          af_scene_set_body(s, car, cb));

    af_vehicle veh = af_vehicle_default_4wd(car, 0.85f, 1.4f, -0.15f);
    CHECK(af_physics_step(p, s, 1.0f / 60.0f));

    /* Settle on suspension for 0.5s */
    for (int i = 0; i < 30; ++i) {
        CHECK(af_vehicle_step(&veh, p, s, (af_vehicle_input){0}, 1.0f / 60.0f));
        CHECK(af_physics_step(p, s, 1.0f / 60.0f));
    }
    CHECK(veh.grounded_wheels == 4u);

    /* Accelerate forward (-Z) for 1 second */
    for (int i = 0; i < 60; ++i) {
        CHECK(af_vehicle_step(&veh, p, s, (af_vehicle_input){.throttle = 1.0f}, 1.0f / 60.0f));
        CHECK(af_physics_step(p, s, 1.0f / 60.0f));
    }
    CHECK(veh.forward_speed > 5.0f);
    CHECK(af_physics_get_state(p, car).position.z < -2.0f);

    /* Steer right while accelerating turns chassis toward +X */
    for (int i = 0; i < 45; ++i) {
        CHECK(af_vehicle_step(&veh, p, s, (af_vehicle_input){.throttle = 0.5f, .steer = 0.6f}, 1.0f / 60.0f));
        CHECK(af_physics_step(p, s, 1.0f / 60.0f));
    }
    CHECK(af_physics_get_state(p, car).position.x > 0.3f);

    af_physics_destroy(p);
    af_scene_destroy(s);
    puts("Afterlight vehicle: 4WD raycast suspension, acceleration and steering passed.");
    return 0;
}
