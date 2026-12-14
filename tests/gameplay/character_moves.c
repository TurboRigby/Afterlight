/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/character.h>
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

static af_object_id add_box(af_scene *s, const char *name, af_vec3 pos, af_vec3 half) {
    af_object_id id = af_scene_add_object(s, name, "cube");
    af_transform t = af_transform_identity();
    t.position = pos;
    af_collider c = af_collider_default();
    c.type = AF_COLLIDER_BOX;
    c.enabled = true;
    c.half_extents = half;
    return af_scene_set_object_transform(s, id, t) && af_scene_set_object_collider(s, id, c) ? id : AF_OBJECT_NONE;
}

int main(void) {
    af_scene *s = af_scene_create();
    af_character_config cfg = af_character_config_default(); /* radius=0.35, half_height=0.55 => full height=1.8m */
    af_query_filter flt = af_query_filter_default();

    /* Low ceiling at y=1.3 blocks standing up from crouch (half_height=0.25 => feet at 0, center at 0.6) */
    CHECK(add_box(s, "LowCeiling", (af_vec3){0, 1.55f, 0}, (af_vec3){2, 0.25f, 2}));
    af_character ch = {.position = {0, 0.6f, 0}};
    CHECK(!af_character_can_stand(s, &ch, cfg.radius, 0.25f, cfg.half_height, flt));
    ch.position = (af_vec3){5, 0.6f, 0}; /* Clear sky */
    CHECK(af_character_can_stand(s, &ch, cfg.radius, 0.25f, cfg.half_height, flt));

    /* Climbable ledge: 1.2m tall box centered at (10, 0.6, 0), top at y=1.2 */
    af_object_id ledge = add_box(s, "Ledge", (af_vec3){10, 0.6f, 0}, (af_vec3){1, 0.6f, 2});
    CHECK(ledge != AF_OBJECT_NONE);
    ch.position = (af_vec3){8.2f, cfg.half_height + cfg.radius, 0}; /* Feet at y=0, 0.8m from ledge front at x=9 */
    af_ledge_hit lhit = {0};
    CHECK(af_character_detect_ledge(s, &ch, cfg, (af_vec3){1, 0, 0}, 1.0f, 1.6f, flt, &lhit));
    CHECK(lhit.object == ledge && fabsf(lhit.top_point.y - 1.2f) < 1e-3f);
    CHECK(lhit.stand_position.y > 2.0f);

    /* Dash toward ledge wall stops cleanly before penetrating x=9 */
    float frac = af_character_dash(s, &ch, cfg, (af_vec3){1, 0, 0}, 3.0f, flt);
    CHECK(frac > 0.05f && frac < 0.5f && ch.position.x < 9.0f - cfg.radius + 0.02f);

    af_scene_destroy(s);
    puts("Afterlight character_moves: crouch headroom, ledge mantle detection and collision-safe dash passed.");
    return 0;
}
