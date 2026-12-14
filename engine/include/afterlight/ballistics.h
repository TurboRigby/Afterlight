/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_BALLISTICS_H
#define AFTERLIGHT_BALLISTICS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/collision.h>
#include <afterlight/scene.h>

typedef struct af_projectile {
    af_vec3 position;
    af_vec3 velocity;
    float gravity;       /* Downward acceleration magnitude (m/s^2, positive = -Y). */
    float drag;          /* Linear drag coefficient (1/s). */
    float wind_scale;    /* Sensitivity to ambient wind velocity. */
    float restitution;   /* Bounce elasticity in [0, 1]. */
    uint32_t max_bounces;
    uint32_t bounces;
    float age;
    float max_lifetime;
    bool active;
} af_projectile;

af_projectile af_projectile_default(af_vec3 origin, af_vec3 velocity);

/* Closed-form parabolic launch velocity solver (gravity > 0 downward).
   Returns false if target is out of range for the given launch_speed. */
bool af_ballistics_solve_arc(af_vec3 origin, af_vec3 target, float launch_speed, float gravity, bool high_arc,
                             af_vec3 *out_velocity, float *out_flight_time);

/* Advances projectile by dt with gravity, drag, wind and scene raycast collision/bounce.
   Returns true if a collision occurred during this step (details written to out_hit if non-NULL). */
bool af_projectile_step(af_projectile *proj, const af_scene *scene, af_vec3 wind_velocity, af_query_filter filter,
                        float dt, af_collision_hit *out_hit);

/* Predicts trajectory waypoints until max_steps or first scene hit (optional scene=NULL for free flight).
   Returns number of points written to out_points. */
size_t af_ballistics_predict_path(af_vec3 origin, af_vec3 velocity, float gravity, float drag, af_vec3 wind_velocity,
                                  const af_scene *scene, af_query_filter filter, float step_dt, size_t max_steps,
                                  af_vec3 *out_points, size_t capacity, bool *out_did_hit, af_collision_hit *out_hit);

#endif
