/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_STEERING_H
#define AFTERLIGHT_STEERING_H

#include <stdbool.h>
#include <stddef.h>
#include <afterlight/bounds.h>
#include <afterlight/math.h>
#include <afterlight/noise.h>
#include <afterlight/spline.h>

typedef struct af_steer_agent {
    af_vec3 position;
    af_vec3 velocity;
    float max_speed;
    float max_force;
    float mass;
    float radius;
    float wander_angle;
} af_steer_agent;

typedef struct af_flock_params {
    float neighbor_radius;
    float separation_radius;
    float separation_weight;
    float alignment_weight;
    float cohesion_weight;
} af_flock_params;

af_steer_agent af_steer_agent_default(af_vec3 position);
af_flock_params af_flock_params_default(void);

af_vec3 af_steer_seek(const af_steer_agent *agent, af_vec3 target);
af_vec3 af_steer_flee(const af_steer_agent *agent, af_vec3 threat, float panic_radius);
af_vec3 af_steer_arrive(const af_steer_agent *agent, af_vec3 target, float slowing_radius);
af_vec3 af_steer_pursue(const af_steer_agent *agent, af_vec3 target_pos, af_vec3 target_vel, float max_prediction);
af_vec3 af_steer_evade(const af_steer_agent *agent, af_vec3 threat_pos, af_vec3 threat_vel, float max_prediction,
                       float panic_radius);
af_vec3 af_steer_wander_xz(af_steer_agent *agent, float circle_dist, float circle_radius, float jitter, af_rng *rng);
af_vec3 af_steer_follow_spline(const af_steer_agent *agent, const af_spline *spline, float lookahead_distance,
                               float path_radius);
af_vec3 af_steer_avoid_spheres(const af_steer_agent *agent, const af_sphere *obstacles, size_t count,
                               float lookahead_distance);
af_vec3 af_steer_flock(const af_steer_agent *agent, const af_steer_agent *neighbors, size_t count,
                       af_flock_params params);

void af_steer_integrate(af_steer_agent *agent, af_vec3 steering_force, float dt, bool lock_y);

#endif
