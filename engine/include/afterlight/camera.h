/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_CAMERA_H
#define AFTERLIGHT_CAMERA_H

#include <stdbool.h>
#include <stdint.h>
#include <afterlight/math.h>
#include <afterlight/bounds.h>

typedef struct af_camera {
    af_vec3 position;
    float yaw;
    float pitch;
    float vertical_fov;
    float near_clip;
    float far_clip;
} af_camera;

typedef struct af_camera_shake {
    float trauma;           /* Clamped [0, 1]; shake amplitude scales with trauma^2. */
    float decay_rate;       /* Trauma decay per second. */
    float frequency;        /* Noise sampling frequency in Hz. */
    float max_offset;       /* Maximum translational offset in meters. */
    float max_angle;        /* Maximum yaw/pitch angular shake in radians. */
    float elapsed;
    uint32_t seed;
} af_camera_shake;

/* Radians; default is (0,0,3), looking down -Z with a 60-degree vertical FOV. */
af_camera af_camera_default(void);
bool af_camera_is_valid(const af_camera *camera);
af_vec3 af_camera_forward(const af_camera *camera);
af_vec3 af_camera_right(const af_camera *camera);
af_vec3 af_camera_up(const af_camera *camera);
af_mat4 af_camera_view(const af_camera *camera);
af_mat4 af_camera_projection(const af_camera *camera, float aspect);
af_mat4 af_camera_view_projection(const af_camera *camera, float aspect);
/* Rotation clamps pitch short of the poles and wraps yaw. Local movement is
   (right, world up, forward); forward includes pitch for a flying camera. */
void af_camera_rotate(af_camera *camera, float yaw_delta, float pitch_delta);
void af_camera_move(af_camera *camera, af_vec3 local_motion);
bool af_camera_look_at(af_camera *camera, af_vec3 target);
/* Screen coordinates use top-left origin in logical viewport pixels. */
bool af_camera_screen_ray(const af_camera *camera, float viewport_width, float viewport_height, af_vec2 screen_pos,
                          af_ray *out_ray);
/* Projects world_pos to screen pixels (x, y) and [0, 1] depth (z). Returns false if behind near plane. */
bool af_camera_project(const af_camera *camera, float viewport_width, float viewport_height, af_vec3 world_pos,
                       af_vec3 *out_screen);

/* Trauma-based Perlin camera shake. */
af_camera_shake af_camera_shake_default(uint32_t seed);
void af_camera_shake_add_trauma(af_camera_shake *shake, float amount);
void af_camera_shake_update(af_camera_shake *shake, float delta_seconds);
af_camera af_camera_apply_shake(const af_camera *base, const af_camera_shake *shake);

#endif
