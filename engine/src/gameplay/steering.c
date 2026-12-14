/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/steering.h>
#include <float.h>
#include <math.h>

static af_vec3 truncate_vec3(af_vec3 v, float max_len) {
    if (!isfinite(max_len) || max_len <= 0.0f)
        return (af_vec3){0};
    float len = af_vec3_length(v);
    if (len > max_len && len > 1e-8f)
        return af_vec3_scale(v, max_len / len);
    return v;
}

af_steer_agent af_steer_agent_default(af_vec3 position) {
    return (af_steer_agent){
        .position = position,
        .velocity = {0},
        .max_speed = 6.0f,
        .max_force = 15.0f,
        .mass = 1.0f,
        .radius = 0.5f,
        .wander_angle = 0.0f,
    };
}

af_flock_params af_flock_params_default(void) {
    return (af_flock_params){
        .neighbor_radius = 6.0f,
        .separation_radius = 2.0f,
        .separation_weight = 1.8f,
        .alignment_weight = 1.0f,
        .cohesion_weight = 0.9f,
    };
}

af_vec3 af_steer_seek(const af_steer_agent *agent, af_vec3 target) {
    if (!agent)
        return (af_vec3){0};
    af_vec3 desired = af_vec3_scale(af_vec3_normalize(af_vec3_sub(target, agent->position)), agent->max_speed);
    return truncate_vec3(af_vec3_scale(af_vec3_sub(desired, agent->velocity), 4.0f), agent->max_force);
}

af_vec3 af_steer_flee(const af_steer_agent *agent, af_vec3 threat, float panic_radius) {
    if (!agent)
        return (af_vec3){0};
    af_vec3 away = af_vec3_sub(agent->position, threat);
    float dist = af_vec3_length(away);
    if (panic_radius > 0.0f && dist > panic_radius)
        return (af_vec3){0};
    af_vec3 dir = dist > 1e-6f ? af_vec3_scale(away, 1.0f / dist) : (af_vec3){1, 0, 0};
    af_vec3 desired = af_vec3_scale(dir, agent->max_speed);
    return truncate_vec3(af_vec3_scale(af_vec3_sub(desired, agent->velocity), 4.0f), agent->max_force);
}

af_vec3 af_steer_arrive(const af_steer_agent *agent, af_vec3 target, float slowing_radius) {
    if (!agent)
        return (af_vec3){0};
    af_vec3 to_target = af_vec3_sub(target, agent->position);
    float dist = af_vec3_length(to_target);
    if (dist < 1e-5f)
        return truncate_vec3(af_vec3_neg(agent->velocity), agent->max_force);
    float speed = agent->max_speed;
    if (slowing_radius > 1e-5f && dist < slowing_radius)
        speed *= (dist / slowing_radius);
    af_vec3 desired = af_vec3_scale(to_target, speed / dist);
    return truncate_vec3(af_vec3_scale(af_vec3_sub(desired, agent->velocity), 4.0f), agent->max_force);
}

af_vec3 af_steer_pursue(const af_steer_agent *agent, af_vec3 target_pos, af_vec3 target_vel, float max_prediction) {
    if (!agent)
        return (af_vec3){0};
    float dist = af_vec3_distance(agent->position, target_pos);
    float speed = fmaxf(af_vec3_length(agent->velocity), agent->max_speed * 0.5f);
    float pred = speed > 1e-5f ? fminf(dist / speed, fmaxf(0.0f, max_prediction)) : 0.0f;
    return af_steer_seek(agent, af_vec3_add(target_pos, af_vec3_scale(target_vel, pred)));
}

af_vec3 af_steer_evade(const af_steer_agent *agent, af_vec3 threat_pos, af_vec3 threat_vel, float max_prediction,
                       float panic_radius) {
    if (!agent)
        return (af_vec3){0};
    float dist = af_vec3_distance(agent->position, threat_pos);
    if (panic_radius > 0.0f && dist > panic_radius)
        return (af_vec3){0};
    float speed = fmaxf(af_vec3_length(agent->velocity), agent->max_speed * 0.5f);
    float pred = speed > 1e-5f ? fminf(dist / speed, fmaxf(0.0f, max_prediction)) : 0.0f;
    return af_steer_flee(agent, af_vec3_add(threat_pos, af_vec3_scale(threat_vel, pred)), 0.0f);
}

af_vec3 af_steer_wander_xz(af_steer_agent *agent, float circle_dist, float circle_radius, float jitter, af_rng *rng) {
    if (!agent || !rng)
        return (af_vec3){0};
    agent->wander_angle = af_wrap_angle(agent->wander_angle + af_rng_range_float(rng, -jitter, jitter));
    af_vec3 fwd = af_vec3_normalize((af_vec3){agent->velocity.x, 0.0f, agent->velocity.z});
    if (af_vec3_length_sq(fwd) == 0.0f)
        fwd = (af_vec3){0.0f, 0.0f, -1.0f};
    af_vec3 center = af_vec3_add(agent->position, af_vec3_scale(fwd, circle_dist));
    af_vec3 offset = {cosf(agent->wander_angle) * circle_radius, 0.0f, sinf(agent->wander_angle) * circle_radius};
    return af_steer_seek(agent, af_vec3_add(center, offset));
}

af_vec3 af_steer_follow_spline(const af_steer_agent *agent, const af_spline *spline, float lookahead_distance,
                               float path_radius) {
    if (!agent || !spline)
        return (af_vec3){0};
    af_vec3 predict = af_vec3_add(agent->position, af_vec3_scale(af_vec3_normalize(agent->velocity),
                                                                 fmaxf(lookahead_distance * 0.5f, 0.5f)));
    af_spline_sample closest = af_spline_closest_point(spline, predict, (af_vec3){0, 1, 0});
    float dist = af_vec3_distance(predict, closest.position);
    if (dist <= path_radius && af_vec3_length_sq(agent->velocity) > 0.01f) {
        af_spline_sample ahead =
            af_spline_sample_distance(spline, closest.distance + fmaxf(lookahead_distance, 0.5f), (af_vec3){0, 1, 0});
        return af_steer_seek(agent, ahead.position);
    }
    af_spline_sample target =
        af_spline_sample_distance(spline, closest.distance + fmaxf(lookahead_distance, 0.5f), (af_vec3){0, 1, 0});
    return af_steer_seek(agent, target.position);
}

af_vec3 af_steer_avoid_spheres(const af_steer_agent *agent, const af_sphere *obstacles, size_t count,
                               float lookahead_distance) {
    if (!agent || !obstacles || count == 0u || lookahead_distance <= 1e-4f)
        return (af_vec3){0};
    af_vec3 fwd = af_vec3_normalize(agent->velocity);
    if (af_vec3_length_sq(fwd) == 0.0f)
        return (af_vec3){0};
    float best_t = FLT_MAX;
    size_t best_idx = SIZE_MAX;
    for (size_t i = 0; i < count; ++i) {
        af_sphere expanded = {.center = obstacles[i].center, .radius = obstacles[i].radius + agent->radius};
        float t = 0.0f;
        if (af_ray_intersect_sphere((af_ray){.origin = agent->position, .direction = fwd}, expanded, &t) &&
            t <= lookahead_distance && t < best_t) {
            best_t = t;
            best_idx = i;
        }
    }
    if (best_idx == SIZE_MAX)
        return (af_vec3){0};
    af_vec3 ahead_pt = af_vec3_add(agent->position, af_vec3_scale(fwd, best_t));
    af_vec3 push = af_vec3_sub(ahead_pt, obstacles[best_idx].center);
    if (af_vec3_length_sq(push) < 1e-6f) {
        af_vec3 alt = fabsf(fwd.y) < 0.9f ? (af_vec3){0, 1, 0} : (af_vec3){1, 0, 0};
        push = af_vec3_cross(fwd, alt);
    }
    float urgency = 1.0f + (lookahead_distance - best_t) / lookahead_distance;
    return truncate_vec3(af_vec3_scale(af_vec3_normalize(push), agent->max_force * urgency), agent->max_force);
}

af_vec3 af_steer_flock(const af_steer_agent *agent, const af_steer_agent *neighbors, size_t count,
                       af_flock_params params) {
    if (!agent || !neighbors || count == 0u)
        return (af_vec3){0};
    af_vec3 sep = {0}, align = {0}, coh = {0};
    size_t sep_n = 0, neigh_n = 0;
    float nr2 = params.neighbor_radius * params.neighbor_radius;
    float sr2 = params.separation_radius * params.separation_radius;
    for (size_t i = 0; i < count; ++i) {
        if (&neighbors[i] == agent)
            continue;
        af_vec3 diff = af_vec3_sub(agent->position, neighbors[i].position);
        float d2 = af_vec3_length_sq(diff);
        if (d2 <= 1e-10f || d2 > nr2)
            continue;
        neigh_n++;
        align = af_vec3_add(align, neighbors[i].velocity);
        coh = af_vec3_add(coh, neighbors[i].position);
        if (d2 < sr2) {
            float d = sqrtf(d2);
            sep = af_vec3_add(sep, af_vec3_scale(diff, 1.0f / (d * d)));
            sep_n++;
        }
    }
    af_vec3 force = {0};
    if (sep_n > 0u) {
        af_vec3 desired = af_vec3_scale(af_vec3_normalize(sep), agent->max_speed);
        af_vec3 sf = truncate_vec3(af_vec3_scale(af_vec3_sub(desired, agent->velocity), 4.0f), agent->max_force);
        force = af_vec3_add(force, af_vec3_scale(sf, params.separation_weight));
    }
    if (neigh_n > 0u) {
        float inv = 1.0f / (float)neigh_n;
        af_vec3 avg_vel = af_vec3_scale(af_vec3_normalize(af_vec3_scale(align, inv)), agent->max_speed);
        af_vec3 af = truncate_vec3(af_vec3_scale(af_vec3_sub(avg_vel, agent->velocity), 4.0f), agent->max_force);
        force = af_vec3_add(force, af_vec3_scale(af, params.alignment_weight));
        af_vec3 center = af_vec3_scale(coh, inv);
        force = af_vec3_add(force, af_vec3_scale(af_steer_seek(agent, center), params.cohesion_weight));
    }
    return truncate_vec3(force, agent->max_force);
}

void af_steer_integrate(af_steer_agent *agent, af_vec3 steering_force, float dt, bool lock_y) {
    if (!agent || !isfinite(dt) || dt <= 0.0f)
        return;
    af_vec3 f = truncate_vec3(steering_force, agent->max_force);
    if (lock_y)
        f.y = 0.0f;
    float inv_mass = agent->mass > 1e-5f ? (1.0f / agent->mass) : 1.0f;
    agent->velocity = truncate_vec3(af_vec3_add(agent->velocity, af_vec3_scale(f, inv_mass * dt)), agent->max_speed);
    if (lock_y)
        agent->velocity.y = 0.0f;
    agent->position = af_vec3_add(agent->position, af_vec3_scale(agent->velocity, dt));
}
