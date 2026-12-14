/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/ballistics.h>
#include <math.h>

af_projectile af_projectile_default(af_vec3 origin, af_vec3 velocity) {
    return (af_projectile){
        .position = origin,
        .velocity = velocity,
        .gravity = 9.81f,
        .drag = 0.0f,
        .wind_scale = 0.0f,
        .restitution = 0.0f,
        .max_bounces = 0u,
        .bounces = 0u,
        .age = 0.0f,
        .max_lifetime = 10.0f,
        .active = true,
    };
}

bool af_ballistics_solve_arc(af_vec3 origin, af_vec3 target, float launch_speed, float gravity, bool high_arc,
                             af_vec3 *out_velocity, float *out_flight_time) {
    if (!out_velocity || !isfinite(launch_speed) || launch_speed <= 1e-4f || !isfinite(gravity) || gravity <= 1e-4f)
        return false;
    af_vec3 diff = af_vec3_sub(target, origin);
    float dx = hypotf(diff.x, diff.z);
    float dy = diff.y;
    if (dx < 1e-5f) {
        /* Straight vertical shot. */
        float v2 = launch_speed * launch_speed;
        if (dy > 0.0f && v2 < 2.0f * gravity * dy)
            return false;
        *out_velocity = (af_vec3){0.0f, dy >= 0.0f ? launch_speed : -launch_speed, 0.0f};
        if (out_flight_time) {
            float disc = fmaxf(0.0f, v2 - 2.0f * gravity * dy);
            *out_flight_time = (dy >= 0.0f ? (launch_speed + (high_arc ? sqrtf(disc) : -sqrtf(disc)))
                                           : (-launch_speed + sqrtf(launch_speed * launch_speed - 2.0f * gravity * dy))) /
                               gravity;
        }
        return true;
    }
    float v2 = launch_speed * launch_speed;
    float v4 = v2 * v2;
    float disc = v4 - gravity * (gravity * dx * dx + 2.0f * dy * v2);
    if (disc < 0.0f)
        return false;
    float root = sqrtf(disc);
    float tan_theta = (v2 + (high_arc ? root : -root)) / (gravity * dx);
    float cos_theta = 1.0f / sqrtf(1.0f + tan_theta * tan_theta);
    float sin_theta = tan_theta * cos_theta;
    af_vec3 horiz = {diff.x / dx, 0.0f, diff.z / dx};
    *out_velocity = (af_vec3){horiz.x * launch_speed * cos_theta, launch_speed * sin_theta,
                              horiz.z * launch_speed * cos_theta};
    if (out_flight_time)
        *out_flight_time = dx / (launch_speed * cos_theta);
    return true;
}

bool af_projectile_step(af_projectile *proj, const af_scene *scene, af_vec3 wind_velocity, af_query_filter filter,
                        float dt, af_collision_hit *out_hit) {
    if (!proj || !proj->active || !isfinite(dt) || dt <= 0.0f)
        return false;
    proj->age += dt;
    if (proj->max_lifetime > 0.0f && proj->age >= proj->max_lifetime) {
        proj->active = false;
        return false;
    }
    af_vec3 rel_vel = af_vec3_sub(proj->velocity, af_vec3_scale(wind_velocity, proj->wind_scale));
    af_vec3 accel = af_vec3_scale(rel_vel, -fmaxf(0.0f, proj->drag));
    accel.y -= proj->gravity;

    af_vec3 next_vel = af_vec3_add(proj->velocity, af_vec3_scale(accel, dt));
    af_vec3 avg_vel = af_vec3_scale(af_vec3_add(proj->velocity, next_vel), 0.5f);
    af_vec3 step_vec = af_vec3_scale(avg_vel, dt);
    float step_len = af_vec3_length(step_vec);

    if (scene && step_len > 1e-6f) {
        af_collision_hit hit = {0};
        if (af_scene_raycast(scene, proj->position, af_vec3_scale(step_vec, 1.0f / step_len), step_len, filter, &hit)) {
            if (out_hit)
                *out_hit = hit;
            if (proj->bounces < proj->max_bounces && proj->restitution > 0.0f) {
                proj->bounces++;
                proj->position = af_vec3_add(hit.point, af_vec3_scale(hit.normal, 0.002f));
                proj->velocity = af_vec3_scale(af_vec3_reflect(next_vel, hit.normal), af_saturate(proj->restitution));
            } else {
                proj->position = hit.point;
                proj->velocity = (af_vec3){0};
                proj->active = false;
            }
            return true;
        }
    }

    proj->position = af_vec3_add(proj->position, step_vec);
    proj->velocity = next_vel;
    return false;
}

size_t af_ballistics_predict_path(af_vec3 origin, af_vec3 velocity, float gravity, float drag, af_vec3 wind_velocity,
                                  const af_scene *scene, af_query_filter filter, float step_dt, size_t max_steps,
                                  af_vec3 *out_points, size_t capacity, bool *out_did_hit, af_collision_hit *out_hit) {
    if (out_did_hit)
        *out_did_hit = false;
    if (!isfinite(step_dt) || step_dt <= 1e-5f || max_steps == 0u)
        return 0u;
    af_projectile sim = af_projectile_default(origin, velocity);
    sim.gravity = gravity;
    sim.drag = drag;
    sim.wind_scale = 1.0f;
    sim.max_lifetime = step_dt * (float)(max_steps + 1u);

    size_t written = 0u;
    if (out_points && written < capacity)
        out_points[written] = sim.position;
    written++;

    for (size_t i = 0; i < max_steps && sim.active; ++i) {
        af_collision_hit hit = {0};
        bool hit_now = af_projectile_step(&sim, scene, wind_velocity, filter, step_dt, &hit);
        if (out_points && written < capacity)
            out_points[written] = sim.position;
        written++;
        if (hit_now) {
            if (out_did_hit)
                *out_did_hit = true;
            if (out_hit)
                *out_hit = hit;
            break;
        }
    }
    return written;
}
