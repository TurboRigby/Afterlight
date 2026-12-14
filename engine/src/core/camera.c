/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/camera.h>
#include <afterlight/noise.h>
#include <math.h>

static bool finite_vector(af_vec3 value) {
    return isfinite(value.x) && isfinite(value.y) && isfinite(value.z);
}

af_camera af_camera_default(void) {
    return (af_camera){.position = {0, 0, 3},
                       .yaw = -AF_PI / 2,
                       .pitch = 0,
                       .vertical_fov = AF_PI / 3,
                       .near_clip = 0.1f,
                       .far_clip = 100};
}

bool af_camera_is_valid(const af_camera *camera) {
    return camera && finite_vector(camera->position) && isfinite(camera->yaw) && isfinite(camera->pitch) &&
           fabsf(camera->pitch) < AF_PI / 2 && isfinite(camera->vertical_fov) && camera->vertical_fov > 0 &&
           camera->vertical_fov < AF_PI && isfinite(camera->near_clip) && camera->near_clip > 0 &&
           isfinite(camera->far_clip) && camera->far_clip > camera->near_clip;
}

af_vec3 af_camera_forward(const af_camera *camera) {
    if (!af_camera_is_valid(camera))
        return (af_vec3){0};
    float horizontal = cosf(camera->pitch);
    return (af_vec3){cosf(camera->yaw) * horizontal, sinf(camera->pitch), sinf(camera->yaw) * horizontal};
}

af_mat4 af_camera_view(const af_camera *camera) {
    if (!af_camera_is_valid(camera))
        return af_mat4_identity();
    return af_mat4_look_at(camera->position, af_vec3_add(camera->position, af_camera_forward(camera)),
                           (af_vec3){0, 1, 0});
}

void af_camera_rotate(af_camera *camera, float yaw_delta, float pitch_delta) {
    if (!af_camera_is_valid(camera) || !isfinite(yaw_delta) || !isfinite(pitch_delta))
        return;
    /* Wrap before adding to avoid overflow for large finite deltas. */
    camera->yaw = remainderf(remainderf(camera->yaw, 2 * AF_PI) + remainderf(yaw_delta, 2 * AF_PI), 2 * AF_PI);
    const float limit = AF_PI * (89.0f / 180.0f);
    camera->pitch = fmaxf(-limit, fminf(limit, camera->pitch + pitch_delta));
}

void af_camera_move(af_camera *camera, af_vec3 local_motion) {
    if (!af_camera_is_valid(camera) || !finite_vector(local_motion))
        return;
    af_vec3 forward = af_camera_forward(camera);
    af_vec3 right = af_vec3_normalize(af_vec3_cross(forward, (af_vec3){0, 1, 0}));
    af_vec3 motion = af_vec3_add(af_vec3_scale(right, local_motion.x), af_vec3_scale(forward, local_motion.z));
    motion.y += local_motion.y;
    af_vec3 position = af_vec3_add(camera->position, motion);
    if (finite_vector(position))
        camera->position = position;
}

af_vec3 af_camera_right(const af_camera *camera) {
    if (!af_camera_is_valid(camera))
        return (af_vec3){0};
    return af_vec3_normalize(af_vec3_cross(af_camera_forward(camera), (af_vec3){0, 1, 0}));
}

af_vec3 af_camera_up(const af_camera *camera) {
    if (!af_camera_is_valid(camera))
        return (af_vec3){0};
    return af_vec3_normalize(af_vec3_cross(af_camera_right(camera), af_camera_forward(camera)));
}

af_mat4 af_camera_projection(const af_camera *camera, float aspect) {
    if (!af_camera_is_valid(camera) || !isfinite(aspect) || aspect <= 0.0f)
        return (af_mat4){0};
    return af_mat4_perspective(camera->vertical_fov, aspect, camera->near_clip, camera->far_clip);
}

af_mat4 af_camera_view_projection(const af_camera *camera, float aspect) {
    return af_mat4_mul(af_camera_projection(camera, aspect), af_camera_view(camera));
}

bool af_camera_look_at(af_camera *camera, af_vec3 target) {
    if (!af_camera_is_valid(camera) || !finite_vector(target))
        return false;
    af_vec3 dir = af_vec3_normalize(af_vec3_sub(target, camera->position));
    if (af_vec3_length_sq(dir) == 0.0f)
        return false;
    const float limit = AF_PI * (89.0f / 180.0f);
    camera->pitch = af_clamp(asinf(af_clamp(dir.y, -1.0f, 1.0f)), -limit, limit);
    camera->yaw = atan2f(dir.z, dir.x);
    return true;
}

bool af_camera_screen_ray(const af_camera *camera, float viewport_width, float viewport_height, af_vec2 screen_pos,
                          af_ray *out_ray) {
    if (!af_camera_is_valid(camera) || !out_ray || !isfinite(viewport_width) || !isfinite(viewport_height) ||
        viewport_width <= 0.0f || viewport_height <= 0.0f || !isfinite(screen_pos.x) || !isfinite(screen_pos.y))
        return false;
    float aspect = viewport_width / viewport_height;
    af_mat4 vp = af_camera_view_projection(camera, aspect);
    af_mat4 inv_vp = af_mat4_identity();
    if (!af_mat4_inverse(vp, &inv_vp))
        return false;
    /* Vulkan/Metal NDC: x in [-1, 1] left-to-right, y in [-1, 1] top-to-bottom (because projection flips Y). */
    float ndc_x = (screen_pos.x / viewport_width) * 2.0f - 1.0f;
    float ndc_y = (screen_pos.y / viewport_height) * 2.0f - 1.0f;
    af_vec3 near_pt = af_mat4_transform_point(inv_vp, (af_vec3){ndc_x, ndc_y, 0.0f});
    af_vec3 far_pt = af_mat4_transform_point(inv_vp, (af_vec3){ndc_x, ndc_y, 1.0f});
    af_vec3 dir = af_vec3_normalize(af_vec3_sub(far_pt, near_pt));
    if (af_vec3_length_sq(dir) == 0.0f)
        return false;
    out_ray->origin = camera->position;
    out_ray->direction = dir;
    return true;
}

bool af_camera_project(const af_camera *camera, float viewport_width, float viewport_height, af_vec3 world_pos,
                       af_vec3 *out_screen) {
    if (!af_camera_is_valid(camera) || !out_screen || !finite_vector(world_pos) || viewport_width <= 0.0f ||
        viewport_height <= 0.0f)
        return false;
    af_mat4 vp = af_camera_view_projection(camera, viewport_width / viewport_height);
    af_vec4 clip = af_mat4_transform(vp, (af_vec4){world_pos.x, world_pos.y, world_pos.z, 1.0f});
    if (!isfinite(clip.w) || clip.w <= 1e-6f)
        return false;
    float inv_w = 1.0f / clip.w;
    float ndc_x = clip.x * inv_w;
    float ndc_y = clip.y * inv_w;
    float ndc_z = clip.z * inv_w;
    if (ndc_z < 0.0f || ndc_z > 1.0f)
        return false;
    out_screen->x = (ndc_x * 0.5f + 0.5f) * viewport_width;
    out_screen->y = (ndc_y * 0.5f + 0.5f) * viewport_height;
    out_screen->z = ndc_z;
    return true;
}

af_camera_shake af_camera_shake_default(uint32_t seed) {
    return (af_camera_shake){
        .trauma = 0.0f,
        .decay_rate = 1.5f,
        .frequency = 18.0f,
        .max_offset = 0.25f,
        .max_angle = 0.05f,
        .elapsed = 0.0f,
        .seed = seed ? seed : 1337u,
    };
}

void af_camera_shake_add_trauma(af_camera_shake *shake, float amount) {
    if (!shake || !isfinite(amount) || amount <= 0.0f)
        return;
    shake->trauma = af_saturate(shake->trauma + amount);
}

void af_camera_shake_update(af_camera_shake *shake, float delta_seconds) {
    if (!shake || !isfinite(delta_seconds) || delta_seconds <= 0.0f)
        return;
    shake->elapsed += delta_seconds;
    shake->trauma = af_saturate(shake->trauma - shake->decay_rate * delta_seconds);
}

af_camera af_camera_apply_shake(const af_camera *base, const af_camera_shake *shake) {
    if (!base)
        return af_camera_default();
    af_camera out = *base;
    if (!af_camera_is_valid(base) || !shake || shake->trauma <= 0.0f)
        return out;
    float amp = shake->trauma * shake->trauma;
    float t = shake->elapsed * shake->frequency;
    float ox = af_noise_perlin2(t, 0.37f, shake->seed) * shake->max_offset * amp;
    float oy = af_noise_perlin2(t, 1.73f, shake->seed + 1u) * shake->max_offset * amp;
    float dyaw = af_noise_perlin2(t, 3.19f, shake->seed + 2u) * shake->max_angle * amp;
    float dpitch = af_noise_perlin2(t, 5.41f, shake->seed + 3u) * shake->max_angle * amp;
    af_vec3 right = af_camera_right(base);
    af_vec3 up = af_camera_up(base);
    out.position = af_vec3_add(out.position, af_vec3_add(af_vec3_scale(right, ox), af_vec3_scale(up, oy)));
    af_camera_rotate(&out, dyaw, dpitch);
    return out;
}
