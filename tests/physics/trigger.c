/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/trigger.h>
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
    af_object_id zone = af_scene_add_object(s, "Checkpoint", "cube");
    af_collider c = af_collider_default();
    c.type = AF_COLLIDER_BOX;
    c.enabled = true;
    c.trigger = true;
    c.half_extents = (af_vec3){2, 2, 2};
    CHECK(af_scene_set_object_collider(s, zone, c));

    af_object_id solid = af_scene_add_object(s, "SolidBlock", "cube");
    c.trigger = false;
    CHECK(af_scene_set_object_collider(s, solid, c));

    af_trigger_tracker tr;
    af_trigger_tracker_reset(&tr);
    af_trigger_event ev[8] = {0};

    /* Outside zone -> 0 events */
    CHECK(af_trigger_tracker_update_capsule(&tr, s, 100u, (af_vec3){10, 0, 0}, 0.5f, 0.5f, UINT32_MAX, 0.1f, ev, 8) ==
          0u);
    CHECK(!af_trigger_tracker_is_inside(&tr, 100u, zone));

    /* Step inside -> ENTER event (solid block ignored because trigger=false) */
    CHECK(af_trigger_tracker_update_capsule(&tr, s, 100u, (af_vec3){0, 0, 0}, 0.5f, 0.5f, UINT32_MAX, 0.1f, ev, 8) ==
          1u);
    CHECK(ev[0].type == AF_TRIGGER_ENTER && ev[0].trigger == zone && ev[0].actor == 100u);
    CHECK(af_trigger_tracker_is_inside(&tr, 100u, zone));

    /* Stay inside -> STAY with accumulated dwell time */
    CHECK(af_trigger_tracker_update_capsule(&tr, s, 100u, (af_vec3){0.5f, 0, 0}, 0.5f, 0.5f, UINT32_MAX, 0.25f, ev,
                                            8) == 1u);
    CHECK(ev[0].type == AF_TRIGGER_STAY && fabsf(ev[0].dwell_seconds - 0.25f) < 1e-4f);
    CHECK(fabsf(af_trigger_tracker_dwell(&tr, 100u, zone) - 0.25f) < 1e-4f);

    /* Leave zone -> EXIT with final dwell time */
    CHECK(af_trigger_tracker_update_capsule(&tr, s, 100u, (af_vec3){10, 0, 0}, 0.5f, 0.5f, UINT32_MAX, 0.1f, ev, 8) ==
          1u);
    CHECK(ev[0].type == AF_TRIGGER_EXIT && ev[0].trigger == zone && fabsf(ev[0].dwell_seconds - 0.25f) < 1e-4f);
    CHECK(!af_trigger_tracker_is_inside(&tr, 100u, zone));

    af_scene_destroy(s);
    puts("Afterlight trigger: stateful ENTER/STAY/EXIT and dwell-time tracking passed.");
    return 0;
}
