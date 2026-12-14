/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/vehicle.h>
#include <afterlight/landscape.h>
#include <math.h>
#include <string.h>

af_vehicle af_vehicle_default_4wd(af_object_id chassis, float half_width, float half_length, float mount_y) {
    af_vehicle v = {0};
    v.chassis = chassis;
    v.wheel_count = 4u;
    v.max_steer_angle = af_deg_to_rad(30.0f);
    v.engine_force = 12000.0f;
    v.brake_force = 6000.0f;
    v.max_speed = 35.0f;
    const af_vec3 mounts[4] = {
        {-half_width, mount_y, -half_length}, /* Front-left (-Z forward) */
        {half_width, mount_y, -half_length},  /* Front-right */
        {-half_width, mount_y, half_length},  /* Rear-left */
        {half_width, mount_y, half_length},   /* Rear-right */
    };
    for (size_t i = 0; i < 4u; ++i) {
        v.wheels[i] = (af_vehicle_wheel){
            .local_mount = mounts[i],
            .rest_length = 0.55f,
            .radius = 0.35f,
            .stiffness = 28000.0f,
            .damping = 3600.0f,
            .grip = 6.0f,
            .steerable = i < 2u,
            .driven = true,
        };
    }
    return v;
}

bool af_vehicle_step(af_vehicle *v, af_physics *physics, af_scene *scene, af_vehicle_input input, float dt) {
    if (!v || !physics || !scene || v->chassis == AF_OBJECT_NONE || v->wheel_count == 0u ||
        v->wheel_count > AF_VEHICLE_MAX_WHEELS || !isfinite(dt) || dt <= 0.0f)
        return false;
    af_physics_state st = af_physics_get_state(physics, v->chassis);
    if (!st.available)
        return false;

    af_vec3 chassis_right = af_quat_rotate_vec3(st.orientation, (af_vec3){1, 0, 0});
    af_vec3 chassis_up = af_quat_rotate_vec3(st.orientation, (af_vec3){0, 1, 0});
    af_vec3 chassis_fwd = af_quat_rotate_vec3(st.orientation, (af_vec3){0, 0, -1});
    af_vec3 chassis_down = af_vec3_neg(chassis_up);

    v->forward_speed = af_vec3_dot(st.velocity, chassis_fwd);
    v->grounded_wheels = 0u;

    size_t driven_count = 0u;
    for (size_t i = 0; i < v->wheel_count; ++i)
        if (v->wheels[i].driven)
            driven_count++;
    float throttle = af_clamp(isfinite(input.throttle) ? input.throttle : 0.0f, -1.0f, 1.0f);
    float brake = af_saturate(isfinite(input.brake) ? input.brake : 0.0f);
    float steer = af_clamp(isfinite(input.steer) ? input.steer : 0.0f, -1.0f, 1.0f);

    af_query_filter flt = af_query_filter_default();
    flt.ignore = v->chassis;
    flt.include_triggers = false;
    const af_landscape *ls = af_scene_get_landscape(scene);

    for (size_t i = 0; i < v->wheel_count; ++i) {
        af_vehicle_wheel *w = &v->wheels[i];
        w->steer_angle = w->steerable ? (steer * v->max_steer_angle) : 0.0f;

        af_vec3 world_mount = af_vec3_add(st.position, af_quat_rotate_vec3(st.orientation, w->local_mount));
        float ray_len = w->rest_length + w->radius;

        bool hit_found = false;
        float hit_dist = ray_len;
        af_vec3 hit_pt = {0}, hit_nrm = chassis_up;

        af_collision_hit hit = {0};
        if (af_scene_raycast(scene, world_mount, chassis_down, ray_len, flt, &hit)) {
            hit_found = true;
            hit_dist = hit.distance;
            hit_pt = hit.point;
            hit_nrm = hit.normal;
        }
        if (ls && ls->enabled) {
            af_vec3 lh_pt = {0}, lh_nrm = {0, 1, 0};
            if (af_landscape_raycast(ls, world_mount, chassis_down, &lh_pt, &lh_nrm)) {
                float ld = af_vec3_distance(world_mount, lh_pt);
                if (ld <= ray_len && ld < hit_dist) {
                    hit_found = true;
                    hit_dist = ld;
                    hit_pt = lh_pt;
                    hit_nrm = lh_nrm;
                }
            }
        }

        if (!hit_found) {
            w->grounded = false;
            w->compression = 0.0f;
            continue;
        }

        w->grounded = true;
        w->contact_point = hit_pt;
        w->contact_normal = hit_nrm;
        v->grounded_wheels++;

        float comp = af_clamp(ray_len - hit_dist, 0.0f, w->rest_length);
        w->compression = comp;

        /* Wheel-local steered basis. */
        float cs = cosf(w->steer_angle), ss = sinf(w->steer_angle);
        af_vec3 wheel_fwd =
            af_vec3_normalize(af_vec3_add(af_vec3_scale(chassis_fwd, cs), af_vec3_scale(chassis_right, ss)));
        af_vec3 wheel_right =
            af_vec3_normalize(af_vec3_add(af_vec3_scale(chassis_right, cs), af_vec3_scale(chassis_fwd, -ss)));

        /* Point velocity at contact patch: v + w x r. */
        af_vec3 r = af_vec3_sub(hit_pt, st.position);
        af_vec3 patch_vel = af_vec3_add(st.velocity, af_vec3_cross(st.angular_velocity, r));
        float comp_vel = -af_vec3_dot(patch_vel, hit_nrm);

        /* Suspension spring-damper force (never pulls chassis into the ground). */
        float susp_mag = fmaxf(0.0f, w->stiffness * comp + w->damping * comp_vel);
        af_vec3 susp_force = af_vec3_scale(hit_nrm, susp_mag);

        float v_long = af_vec3_dot(patch_vel, wheel_fwd);
        float v_lat = af_vec3_dot(patch_vel, wheel_right);

        if (w->radius > 1e-4f)
            w->spin_angle = af_wrap_angle(w->spin_angle + (v_long / w->radius) * dt);

        /* Lateral friction opposes sideways slip, reduced slightly on handbrake. */
        float lat_grip = (input.handbrake && !w->steerable) ? (w->grip * 0.25f) : w->grip;
        float max_tire_force = susp_mag * 1.4f;
        float lat_mag = af_clamp(-v_lat * lat_grip * (st.mass / (float)v->wheel_count), -max_tire_force, max_tire_force);
        af_vec3 lat_force = af_vec3_scale(wheel_right, lat_mag);

        /* Longitudinal drive & brake force. */
        float long_mag = 0.0f;
        if (w->driven && driven_count > 0u && fabsf(throttle) > 1e-3f) {
            if ((throttle > 0.0f && v->forward_speed < v->max_speed) ||
                (throttle < 0.0f && v->forward_speed > -v->max_speed * 0.5f)) {
                long_mag += (v->engine_force / (float)driven_count) * throttle;
            }
        }
        float effective_brake = input.handbrake && !w->steerable ? 1.0f : brake;
        if (effective_brake > 1e-3f && fabsf(v_long) > 0.05f)
            long_mag += (v_long > 0.0f ? -1.0f : 1.0f) * v->brake_force * effective_brake;
        long_mag = af_clamp(long_mag, -max_tire_force, max_tire_force);
        af_vec3 long_force = af_vec3_scale(wheel_fwd, long_mag);

        af_vec3 total_force = af_vec3_add(susp_force, af_vec3_add(lat_force, long_force));
        af_physics_apply_force(physics, scene, v->chassis, total_force, hit_pt);
    }
    return true;
}
