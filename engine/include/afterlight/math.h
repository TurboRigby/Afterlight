/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_MATH_H
#define AFTERLIGHT_MATH_H
#include <stdbool.h>

#define AF_PI 3.14159265358979323846f
#define AF_TAU 6.28318530717958647692f

typedef struct af_vec2 {
    float x, y;
} af_vec2;
typedef struct af_vec3 {
    float x, y, z;
} af_vec3;
typedef struct af_vec4 {
    float x, y, z, w;
} af_vec4;
/* Column-major storage, column vectors; A * B applies B first. Right-handed,
   Y-up world. Angles are radians. Perspective looks down -Z, maps depth to
   [0, 1], and flips clip Y for Vulkan's positive-height viewport. */
typedef struct af_mat4 {
    float elements[16];
} af_mat4;
/* Euler rotation in radians; matrix composition is T * Rz * Ry * Rx * S. */
typedef struct af_transform {
    af_vec3 position;
    af_vec3 rotation;
    af_vec3 scale;
} af_transform;

/* Scalar utilities. */
float af_clamp(float value, float min_val, float max_val);
float af_saturate(float value);
float af_lerp(float a, float b, float t);
float af_inverse_lerp(float a, float b, float value);
float af_smoothstep(float edge0, float edge1, float x);
float af_deg_to_rad(float degrees);
float af_rad_to_deg(float radians);
float af_wrap_angle(float radians);

/* 2D vector operations. */
af_vec2 af_vec2_add(af_vec2 a, af_vec2 b);
af_vec2 af_vec2_sub(af_vec2 a, af_vec2 b);
af_vec2 af_vec2_scale(af_vec2 v, float scale);
float af_vec2_dot(af_vec2 a, af_vec2 b);
float af_vec2_length_sq(af_vec2 v);
float af_vec2_length(af_vec2 v);
float af_vec2_distance(af_vec2 a, af_vec2 b);
af_vec2 af_vec2_normalize(af_vec2 v);
af_vec2 af_vec2_lerp(af_vec2 a, af_vec2 b, float t);
af_vec2 af_vec2_perp(af_vec2 v);

/* 3D vector operations. */
af_vec3 af_vec3_add(af_vec3 a, af_vec3 b);
af_vec3 af_vec3_sub(af_vec3 a, af_vec3 b);
af_vec3 af_vec3_scale(af_vec3 v, float scale);
af_vec3 af_vec3_mul(af_vec3 a, af_vec3 b);
af_vec3 af_vec3_neg(af_vec3 v);
float af_vec3_dot(af_vec3 a, af_vec3 b);
af_vec3 af_vec3_cross(af_vec3 a, af_vec3 b);
float af_vec3_length_sq(af_vec3 v);
float af_vec3_length(af_vec3 v);
float af_vec3_distance(af_vec3 a, af_vec3 b);
float af_vec3_distance_sq(af_vec3 a, af_vec3 b);
/* Returns zero for a zero-length or nonfinite vector. */
af_vec3 af_vec3_normalize(af_vec3 v);
af_vec3 af_vec3_lerp(af_vec3 a, af_vec3 b, float t);
af_vec3 af_vec3_min(af_vec3 a, af_vec3 b);
af_vec3 af_vec3_max(af_vec3 a, af_vec3 b);
af_vec3 af_vec3_clamp(af_vec3 v, af_vec3 min_v, af_vec3 max_v);
af_vec3 af_vec3_reflect(af_vec3 incident, af_vec3 normal);
af_vec3 af_vec3_project(af_vec3 v, af_vec3 onto);

/* 4D vector operations. */
af_vec4 af_vec4_add(af_vec4 a, af_vec4 b);
af_vec4 af_vec4_sub(af_vec4 a, af_vec4 b);
af_vec4 af_vec4_scale(af_vec4 v, float scale);
float af_vec4_dot(af_vec4 a, af_vec4 b);
float af_vec4_length(af_vec4 v);
af_vec4 af_vec4_normalize(af_vec4 v);
af_vec4 af_vec4_lerp(af_vec4 a, af_vec4 b, float t);

/* Matrix operations. */
af_mat4 af_mat4_identity(void);
af_mat4 af_mat4_mul(af_mat4 a, af_mat4 b);
af_mat4 af_mat4_transpose(af_mat4 matrix);
/* Singular/nonfinite matrices fail without changing output. */
bool af_mat4_inverse(af_mat4 matrix, af_mat4 *output);
af_vec4 af_mat4_transform(af_mat4 matrix, af_vec4 vector);
af_vec3 af_mat4_transform_point(af_mat4 matrix, af_vec3 point);
af_vec3 af_mat4_transform_direction(af_mat4 matrix, af_vec3 direction);
af_mat4 af_mat4_translation(af_vec3 translation);
af_mat4 af_mat4_scale(af_vec3 scale);
af_mat4 af_mat4_rotation_x(float radians);
af_mat4 af_mat4_rotation_y(float radians);
af_mat4 af_mat4_rotation_z(float radians);
af_transform af_transform_identity(void);
af_mat4 af_transform_matrix(af_transform transform);
/* Invalid frusta (including nonfinite arguments) produce a zero matrix. */
af_mat4 af_mat4_perspective(float vertical_fov, float aspect, float near_clip, float far_clip);
af_mat4 af_mat4_orthographic(float left, float right, float bottom, float top, float near_clip, float far_clip);
/* Degenerate direction/up vectors produce identity. */
af_mat4 af_mat4_look_at(af_vec3 eye, af_vec3 target, af_vec3 up);

/* Quaternion operations using xyzw layout (identity = {0, 0, 0, 1}). */
af_vec4 af_quat_identity(void);
af_vec4 af_quat_normalize(af_vec4 q);
af_vec4 af_quat_conjugate(af_vec4 q);
af_vec4 af_quat_inverse(af_vec4 q);
af_vec4 af_quat_mul(af_vec4 a, af_vec4 b);
af_vec3 af_quat_rotate_vec3(af_vec4 q, af_vec3 v);
af_vec4 af_quat_from_axis_angle(af_vec3 axis, float radians);
void af_quat_to_axis_angle(af_vec4 q, af_vec3 *axis, float *radians);
af_vec4 af_quat_from_euler(af_vec3 radians);
af_vec3 af_quat_to_euler(af_vec4 q);
af_mat4 af_quat_to_mat4(af_vec4 q);
af_vec4 af_quat_from_mat4(af_mat4 matrix);
/* Right-handed look rotation aligning local -Z with forward and +Y with up. */
af_vec4 af_quat_look_rotation(af_vec3 forward, af_vec3 up);
/* Shortest-arc rotation mapping unit direction 'from' onto 'to'. */
af_vec4 af_quat_from_to(af_vec3 from, af_vec3 to);
af_vec4 af_quat_nlerp(af_vec4 a, af_vec4 b, float t);
af_vec4 af_quat_slerp(af_vec4 a, af_vec4 b, float t);
float af_quat_angle_between(af_vec4 a, af_vec4 b);

#endif
