/* SPDX-License-Identifier: MPL-2.0 */
#include <afterlight/third_person.h>
#include <afterlight/scene.h>
#include <float.h>
#include <math.h>
#include <string.h>
static bool finite3(af_vec3 v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}
af_third_person_config af_third_person_config_default(void) {
    return (af_third_person_config){.controller = af_character_config_default(),
                                    .walk_speed = 2,
                                    .run_speed = 5,
                                    .turn_speed = 12,
                                    .camera_distance = 4.5f,
                                    .camera_min_distance = .15f,
                                    .camera_height = .65f,
                                    .camera_radius = .18f,
                                    .camera_recovery = 6,
                                    .mouse_sensitivity = .0025f};
}
bool af_third_person_config_valid(af_third_person_config c) {
    float v[] = {c.walk_speed,    c.run_speed,     c.turn_speed,      c.camera_distance,  c.camera_min_distance,
                 c.camera_height, c.camera_radius, c.camera_recovery, c.mouse_sensitivity};
    for (unsigned i = 0; i < 9; ++i)
        if (!isfinite(v[i]) || v[i] < 0)
            return false;
    return af_character_config_valid(c.controller) && c.walk_speed > 0 && c.run_speed >= c.walk_speed &&
           c.run_speed <= 100 && c.turn_speed <= 100 && c.camera_distance >= .2f && c.camera_distance <= 30 &&
           c.camera_min_distance <= c.camera_distance && c.camera_height <= 10 && c.camera_radius >= .01f &&
           c.camera_radius <= 1 && c.camera_recovery <= 100 && c.mouse_sensitivity <= .1f;
}
af_third_person af_third_person_default(af_vec3 position) {
    af_camera camera = af_camera_default();
    camera.pitch = -.2f;
    return (af_third_person){.body = {.position = position}, .orbit = camera, .camera_distance = 4.5f};
}
void af_third_person_look(af_third_person *p, af_third_person_config c, af_vec2 pixels) {
    if (p && af_third_person_config_valid(c) && isfinite(pixels.x) && isfinite(pixels.y))
        af_camera_rotate(&p->orbit, pixels.x * c.mouse_sensitivity, -pixels.y * c.mouse_sensitivity);
}
static bool step(const struct af_scene *scene, af_third_person *p, af_third_person_config c,
                 af_third_person_input input, float delta, af_query_filter filter, const af_vec3 *root) {
    if (!p || !af_third_person_config_valid(c) || !af_camera_is_valid(&p->orbit) || !isfinite(p->facing) ||
        !isfinite(input.move.x) || !isfinite(input.move.y) || !isfinite(delta) || delta <= 0 || delta > .1f)
        return false;
    af_third_person next = *p;
    af_vec3 forward = {cosf(p->orbit.yaw), 0, sinf(p->orbit.yaw)}, right = {-forward.z, 0, forward.x};
    af_vec3 direction = af_vec3_add(af_vec3_scale(forward, input.move.y), af_vec3_scale(right, input.move.x));
    float length = af_vec3_length(direction);
    if (!isfinite(length))
        return false;
    if (length > 1)
        direction = af_vec3_scale(direction, 1 / length);
    af_character_config controller = c.controller;
    controller.speed = input.run ? c.run_speed : c.walk_speed;
    if (length > .001f) {
        float target = atan2f(-direction.x, -direction.z);
        next.facing = remainderf(
            next.facing + remainderf(target - next.facing, 2 * AF_PI) * (1 - expf(-c.turn_speed * delta)), 2 * AF_PI);
    }
    if (root && p->body.grounded && !input.jump) {
        float sine = sinf(next.facing), cosine = cosf(next.facing);
        af_vec3 world = {root->x * cosine + root->z * sine, 0, -root->x * sine + root->z * cosine};
        if (!af_character_step_root_motion(scene, &next.body, controller, world, input.jump, delta, filter))
            return false;
    } else if (!af_character_step(scene, &next.body, controller,
                                  (af_character_input){.move = direction, .jump = input.jump}, delta, filter))
        return false;
    *p = next;
    return true;
}
bool af_third_person_step(const struct af_scene *scene, af_third_person *p, af_third_person_config c,
                          af_third_person_input input, float dt, af_query_filter filter) {
    return step(scene, p, c, input, dt, filter, NULL);
}
bool af_third_person_step_root_motion(const struct af_scene *scene, af_third_person *p, af_third_person_config c,
                                      af_third_person_input input, af_vec3 local_delta, float dt,
                                      af_query_filter filter) {
    if (!finite3(local_delta))
        return false;
    return step(scene, p, c, input, dt, filter, &local_delta);
}
bool af_third_person_camera(const struct af_scene *scene, af_third_person *p, af_third_person_config c, float delta,
                            af_query_filter filter, af_camera *out) {
    if (!scene || !p || !out || !af_third_person_config_valid(c) || !af_camera_is_valid(&p->orbit) ||
        !finite3(p->body.position) || !isfinite(p->camera_distance) || !isfinite(delta) || delta < 0 || delta > .1f)
        return false;
    af_vec3 target = p->body.position;
    target.y += c.camera_height;
    af_vec3 forward = af_camera_forward(&p->orbit), boom = af_vec3_scale(forward, -c.camera_distance);
    filter.include_triggers = false;
    af_collision_hit hit;
    float allowed = c.camera_distance;
    if (af_scene_sweep_capsule(scene, target, c.camera_radius, 0, boom, .01f, filter, &hit))
        allowed = fmaxf(0, c.camera_distance * hit.fraction - .01f);
    /* Obstructions retract immediately; easing only extends an already-clear
       boom. A very near obstruction may retract below the preferred minimum. */
    float distance = fminf(c.camera_distance, fmaxf(0, p->camera_distance));
    if (allowed < distance)
        distance = allowed;
    else
        distance = fminf(allowed, distance + (c.camera_distance - distance) * (1 - expf(-c.camera_recovery * delta)));
    if (allowed >= c.camera_min_distance)
        distance = fmaxf(c.camera_min_distance, distance);
    af_camera camera = p->orbit;
    camera.position = af_vec3_sub(target, af_vec3_scale(forward, distance));
    if (!af_camera_is_valid(&camera))
        return false;
    p->camera_distance = distance;
    *out = camera;
    return true;
}

bool af_third_person_camera_shoulder(const af_scene *scene, af_third_person *p, af_third_person_config c,
                                     float shoulder_offset, float fov_offset_rad, float delta, af_query_filter filter,
                                     af_camera *out) {
    if (!scene || !p || !out || !af_third_person_config_valid(c) || !af_camera_is_valid(&p->orbit) ||
        !finite3(p->body.position) || !isfinite(shoulder_offset) || !isfinite(fov_offset_rad) || !isfinite(delta) ||
        delta < 0.0f || delta > 0.1f)
        return false;
    af_vec3 pivot = p->body.position;
    pivot.y += c.camera_height;
    af_vec3 right = af_camera_right(&p->orbit);
    filter.include_triggers = false;

    /* Sweep lateral shoulder offset first so the pivot stays out of adjacent walls. */
    af_vec3 lateral = af_vec3_scale(right, shoulder_offset);
    if (af_vec3_length(lateral) > 1e-4f) {
        af_collision_hit side_hit = {0};
        if (af_scene_sweep_capsule(scene, pivot, c.camera_radius, 0.0f, lateral, 0.01f, filter, &side_hit))
            lateral = af_vec3_scale(lateral, fmaxf(0.0f, side_hit.fraction - 0.02f));
    }
    af_vec3 target = af_vec3_add(pivot, lateral);
    af_vec3 forward = af_camera_forward(&p->orbit);
    af_vec3 boom = af_vec3_scale(forward, -c.camera_distance);
    float allowed = c.camera_distance;
    af_collision_hit hit = {0};
    if (af_scene_sweep_capsule(scene, target, c.camera_radius, 0.0f, boom, 0.01f, filter, &hit))
        allowed = fmaxf(0.0f, c.camera_distance * hit.fraction - 0.01f);

    float distance = fminf(c.camera_distance, fmaxf(0.0f, p->camera_distance));
    if (allowed < distance)
        distance = allowed;
    else
        distance =
            fminf(allowed, distance + (c.camera_distance - distance) * (1.0f - expf(-c.camera_recovery * delta)));
    if (allowed >= c.camera_min_distance)
        distance = fmaxf(c.camera_min_distance, distance);

    af_camera camera = p->orbit;
    camera.position = af_vec3_sub(target, af_vec3_scale(forward, distance));
    camera.vertical_fov = af_clamp(camera.vertical_fov + fov_offset_rad, af_deg_to_rad(20.0f), af_deg_to_rad(130.0f));
    if (!af_camera_is_valid(&camera))
        return false;
    p->camera_distance = distance;
    *out = camera;
    return true;
}

bool af_third_person_lock_on(af_third_person *p, af_vec3 target_world, float camera_height, float track_speed,
                             float delta) {
    if (!p || !af_camera_is_valid(&p->orbit) || !finite3(target_world) || !isfinite(camera_height) ||
        !isfinite(track_speed) || track_speed <= 0.0f || !isfinite(delta) || delta < 0.0f)
        return false;
    af_vec3 eye = p->body.position;
    eye.y += camera_height;
    af_vec3 dir = af_vec3_normalize(af_vec3_sub(target_world, eye));
    if (af_vec3_length_sq(dir) == 0.0f)
        return false;
    float desired_yaw = atan2f(dir.z, dir.x);
    float desired_pitch = af_clamp(asinf(af_clamp(dir.y, -1.0f, 1.0f)), -AF_PI * 0.35f, AF_PI * 0.35f);
    float alpha = 1.0f - expf(-track_speed * delta);
    float dyaw = af_wrap_angle(desired_yaw - p->orbit.yaw) * alpha;
    float dpitch = (desired_pitch - p->orbit.pitch) * alpha;
    af_camera_rotate(&p->orbit, dyaw, dpitch);
    return true;
}

uint64_t af_third_person_pick_lock_target(const af_scene *scene, const af_third_person *p, const char *tag,
                                          float max_distance, float max_half_angle_rad) {
    if (!scene || !p || !tag || !tag[0] || !af_camera_is_valid(&p->orbit) || !isfinite(max_distance) ||
        max_distance <= 0.0f || !isfinite(max_half_angle_rad) || max_half_angle_rad <= 0.0f)
        return AF_OBJECT_NONE;
    af_vec3 fwd = af_camera_forward(&p->orbit);
    float min_cos = cosf(max_half_angle_rad);
    float best_score = FLT_MAX;
    uint64_t best_id = AF_OBJECT_NONE;
    size_t count = af_scene_object_count(scene);
    for (size_t i = 0; i < count; ++i) {
        const af_scene_object *o = af_scene_object_at(scene, i);
        if (!o->visible || strcmp(o->tag, tag) != 0)
            continue;
        af_vec3 pos = {0};
        if (!af_scene_world_position(scene, o->id, &pos))
            continue;
        af_vec3 to = af_vec3_sub(pos, p->body.position);
        float dist = af_vec3_length(to);
        if (dist < 1e-4f || dist > max_distance)
            continue;
        float cos_a = af_vec3_dot(fwd, af_vec3_scale(to, 1.0f / dist));
        if (cos_a < min_cos)
            continue;
        /* Favor centered and nearby targets. */
        float score = dist * (2.0f - cos_a);
        if (score < best_score) {
            best_score = score;
            best_id = o->id;
        }
    }
    return best_id;
}
