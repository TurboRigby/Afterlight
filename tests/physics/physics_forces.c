/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/physics.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static af_object_id add_box(af_scene *s, const char *name, af_vec3 pos, af_vec3 half, bool dynamic) {
    af_object_id id = af_scene_add_object(s, name, "cube");
    af_transform t = af_transform_identity();
    t.position = pos;
    af_collider c = af_collider_default();
    c.type = AF_COLLIDER_BOX;
    c.enabled = true;
    c.half_extents = half;
    af_rigid_body b = af_rigid_body_default();
    b.enabled = true;
    b.type = dynamic ? AF_BODY_DYNAMIC : AF_BODY_STATIC;
    b.mass = 1.0f;
    b.gravity_scale = 0.0f;
    b.linear_damping = 0.0f;
    b.allow_sleep = false;
    return af_scene_set_object_transform(s, id, t) && af_scene_set_object_collider(s, id, c) &&
                   af_scene_set_body(s, id, b)
               ? id
               : AF_OBJECT_NONE;
}

int main(void) {
    af_scene *s = af_scene_create();
    af_physics *p = af_physics_create();
    af_object_id exposed = add_box(s, "Exposed", (af_vec3){3, 0, 0}, (af_vec3){0.5f, 0.5f, 0.5f}, true);
    af_object_id wall = add_box(s, "ShieldWall", (af_vec3){-2, 0, 0}, (af_vec3){0.25f, 3, 3}, false);
    af_object_id shielded = add_box(s, "Shielded", (af_vec3){-4, 0, 0}, (af_vec3){0.5f, 0.5f, 0.5f}, true);
    CHECK(exposed && wall && shielded);
    CHECK(af_physics_step(p, s, 1.0f / 60.0f));

    /* Occluded explosion launches exposed crate outward + upward, while wall shields the other crate */
    CHECK(af_physics_apply_explosion(p, s, (af_vec3){0, 0, 0}, 10.0f, 12.0f, 4.0f, true) == 1u);
    CHECK(af_physics_step(p, s, 1.0f / 60.0f));
    af_physics_state se = af_physics_get_state(p, exposed);
    af_physics_state ss = af_physics_get_state(p, shielded);
    CHECK(se.velocity.x > 3.0f && se.velocity.y > 1.0f);
    CHECK(af_vec3_length(ss.velocity) < 1e-3f);

    /* Gravity well pulls shielded crate toward origin */
    for (int i = 0; i < 30; ++i) {
        CHECK(af_physics_apply_gravity_well(p, s, (af_vec3){0, 0, 0}, 10.0f, 15.0f) >= 1u);
        CHECK(af_physics_step(p, s, 1.0f / 60.0f));
    }
    CHECK(af_physics_get_state(p, shielded).velocity.x > 1.0f);

    /* Vortex spins a fresh body tangentially around +Y axis */
    af_object_id spinner = add_box(s, "Spinner", (af_vec3){20, 0, 2}, (af_vec3){0.5f, 0.5f, 0.5f}, true);
    CHECK(af_physics_step(p, s, 1.0f / 60.0f));
    for (int i = 0; i < 15; ++i) {
        CHECK(af_physics_apply_vortex(p, s, (af_vec3){20, 0, 0}, (af_vec3){0, 1, 0}, 8.0f, 20.0f, 5.0f, 4.0f) >= 1u);
        CHECK(af_physics_step(p, s, 1.0f / 60.0f));
    }
    af_physics_state sv = af_physics_get_state(p, spinner);
    CHECK(sv.velocity.x > 0.5f && sv.velocity.y > 0.2f);

    af_physics_destroy(p);
    af_scene_destroy(s);
    puts("Afterlight physics_forces: occluded explosions, gravity wells and vortex fields passed.");
    return 0;
}
