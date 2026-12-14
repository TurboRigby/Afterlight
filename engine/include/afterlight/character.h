/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_CHARACTER_H
#define AFTERLIGHT_CHARACTER_H
#include <afterlight/collision.h>
typedef struct af_character_config {
    float radius, half_height, speed, jump_speed, gravity, slope_limit, skin, ground_snap;
} af_character_config;
typedef struct af_character {
    af_vec3 position, velocity;
    bool grounded;
    uint64_t ground;
    af_vec3 ground_local, ground_world;
} af_character;
typedef struct af_character_input {
    af_vec3 move;
    bool jump;
} af_character_input;
af_character_config af_character_config_default(void);
bool af_character_config_valid(af_character_config config);
/* Kinematic upright capsule; input move is a world-space XZ direction of length <= 1.
   Use fixed ticks. Static/kinematic scene colliders, no rigid-body impulses. */
bool af_character_step(const struct af_scene *scene, af_character *character, af_character_config config,
                       af_character_input input, float delta, af_query_filter filter);
/* World-space horizontal animation displacement goes through the same sweep,
   sliding, slopes and moving-platform logic. Gravity/jump still own Y. */
bool af_character_step_root_motion(const struct af_scene *scene, af_character *character, af_character_config config,
                                   af_vec3 displacement, bool jump, float delta, af_query_filter filter);

typedef struct af_ledge_hit {
    uint64_t object;
    af_vec3 wall_point, wall_normal;
    af_vec3 top_point, top_normal;
    af_vec3 stand_position; /* Valid standing capsule center on top of the ledge. */
} af_ledge_hit;

/* Returns true if standing up from crouch_half_height to stand_half_height is unobstructed. */
bool af_character_can_stand(const struct af_scene *scene, const af_character *character, float radius,
                            float crouch_half_height, float stand_half_height, af_query_filter filter);
/* Detects a mantleable ledge ahead of the character with verified standing headroom on top. */
bool af_character_detect_ledge(const struct af_scene *scene, const af_character *character, af_character_config config,
                               af_vec3 forward, float max_reach, float max_climb_height, af_query_filter filter,
                               af_ledge_hit *out);
/* Sweeps a collision-safe horizontal dash; returns fraction [0, 1] of requested distance traveled. */
float af_character_dash(const struct af_scene *scene, af_character *character, af_character_config config,
                        af_vec3 direction, float distance, af_query_filter filter);
#endif
