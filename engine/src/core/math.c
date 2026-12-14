/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/math.h>
#include <math.h>
#include <float.h>

float af_clamp(float value, float min_val, float max_val) {
    if (value < min_val)
        return min_val;
    if (value > max_val)
        return max_val;
    return value;
}

float af_saturate(float value) {
    return af_clamp(value, 0.0f, 1.0f);
}

float af_lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

float af_inverse_lerp(float a, float b, float value) {
    float denom = b - a;
    if (!isfinite(denom) || fabsf(denom) <= 1e-12f)
        return 0.0f;
    return (value - a) / denom;
}

float af_smoothstep(float edge0, float edge1, float x) {
    float t = af_saturate(af_inverse_lerp(edge0, edge1, x));
    return t * t * (3.0f - 2.0f * t);
}

float af_deg_to_rad(float degrees) {
    return degrees * (AF_PI / 180.0f);
}

float af_rad_to_deg(float radians) {
    return radians * (180.0f / AF_PI);
}

float af_wrap_angle(float radians) {
    if (!isfinite(radians))
        return 0.0f;
    float wrapped = fmodf(radians + AF_PI, AF_TAU);
    if (wrapped < 0.0f)
        wrapped += AF_TAU;
    return wrapped - AF_PI;
}

af_vec2 af_vec2_add(af_vec2 a, af_vec2 b) {
    return (af_vec2){a.x + b.x, a.y + b.y};
}
af_vec2 af_vec2_sub(af_vec2 a, af_vec2 b) {
    return (af_vec2){a.x - b.x, a.y - b.y};
}
af_vec2 af_vec2_scale(af_vec2 v, float s) {
    return (af_vec2){v.x * s, v.y * s};
}
float af_vec2_dot(af_vec2 a, af_vec2 b) {
    return a.x * b.x + a.y * b.y;
}
float af_vec2_length_sq(af_vec2 v) {
    return v.x * v.x + v.y * v.y;
}
float af_vec2_length(af_vec2 v) {
    return hypotf(v.x, v.y);
}
float af_vec2_distance(af_vec2 a, af_vec2 b) {
    return af_vec2_length(af_vec2_sub(a, b));
}
af_vec2 af_vec2_normalize(af_vec2 v) {
    float length = af_vec2_length(v);
    return length > 0.0f && isfinite(length) ? (af_vec2){v.x / length, v.y / length} : (af_vec2){0};
}
af_vec2 af_vec2_lerp(af_vec2 a, af_vec2 b, float t) {
    return (af_vec2){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}
af_vec2 af_vec2_perp(af_vec2 v) {
    return (af_vec2){-v.y, v.x};
}

af_vec3 af_vec3_add(af_vec3 a, af_vec3 b) {
    return (af_vec3){a.x + b.x, a.y + b.y, a.z + b.z};
}
af_vec3 af_vec3_sub(af_vec3 a, af_vec3 b) {
    return (af_vec3){a.x - b.x, a.y - b.y, a.z - b.z};
}
af_vec3 af_vec3_scale(af_vec3 v, float s) {
    return (af_vec3){v.x * s, v.y * s, v.z * s};
}
af_vec3 af_vec3_mul(af_vec3 a, af_vec3 b) {
    return (af_vec3){a.x * b.x, a.y * b.y, a.z * b.z};
}
af_vec3 af_vec3_neg(af_vec3 v) {
    return (af_vec3){-v.x, -v.y, -v.z};
}
float af_vec3_dot(af_vec3 a, af_vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
af_vec3 af_vec3_cross(af_vec3 a, af_vec3 b) {
    return (af_vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
float af_vec3_length_sq(af_vec3 v) {
    return v.x * v.x + v.y * v.y + v.z * v.z;
}
float af_vec3_length(af_vec3 v) {
    return hypotf(hypotf(v.x, v.y), v.z);
}
float af_vec3_distance(af_vec3 a, af_vec3 b) {
    return af_vec3_length(af_vec3_sub(a, b));
}
float af_vec3_distance_sq(af_vec3 a, af_vec3 b) {
    return af_vec3_length_sq(af_vec3_sub(a, b));
}
af_vec3 af_vec3_normalize(af_vec3 v) {
    float length = af_vec3_length(v);
    return length > 0 && isfinite(length) ? (af_vec3){v.x / length, v.y / length, v.z / length} : (af_vec3){0};
}
af_vec3 af_vec3_lerp(af_vec3 a, af_vec3 b, float t) {
    return (af_vec3){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}
af_vec3 af_vec3_min(af_vec3 a, af_vec3 b) {
    return (af_vec3){a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y, a.z < b.z ? a.z : b.z};
}
af_vec3 af_vec3_max(af_vec3 a, af_vec3 b) {
    return (af_vec3){a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y, a.z > b.z ? a.z : b.z};
}
af_vec3 af_vec3_clamp(af_vec3 v, af_vec3 min_v, af_vec3 max_v) {
    return af_vec3_min(af_vec3_max(v, min_v), max_v);
}
af_vec3 af_vec3_reflect(af_vec3 incident, af_vec3 normal) {
    float d = 2.0f * af_vec3_dot(incident, normal);
    return af_vec3_sub(incident, af_vec3_scale(normal, d));
}
af_vec3 af_vec3_project(af_vec3 v, af_vec3 onto) {
    float denom = af_vec3_length_sq(onto);
    if (!isfinite(denom) || denom <= 1e-12f)
        return (af_vec3){0};
    return af_vec3_scale(onto, af_vec3_dot(v, onto) / denom);
}

af_vec4 af_vec4_add(af_vec4 a, af_vec4 b) {
    return (af_vec4){a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w};
}
af_vec4 af_vec4_sub(af_vec4 a, af_vec4 b) {
    return (af_vec4){a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w};
}
af_vec4 af_vec4_scale(af_vec4 v, float s) {
    return (af_vec4){v.x * s, v.y * s, v.z * s, v.w * s};
}
float af_vec4_dot(af_vec4 a, af_vec4 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}
float af_vec4_length(af_vec4 v) {
    return hypotf(hypotf(v.x, v.y), hypotf(v.z, v.w));
}
af_vec4 af_vec4_normalize(af_vec4 v) {
    float length = af_vec4_length(v);
    return length > 0.0f && isfinite(length) ? (af_vec4){v.x / length, v.y / length, v.z / length, v.w / length}
                                             : (af_vec4){0};
}
af_vec4 af_vec4_lerp(af_vec4 a, af_vec4 b, float t) {
    return (af_vec4){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
}

af_mat4 af_mat4_identity(void) {
    return (af_mat4){.elements = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
}

af_mat4 af_mat4_mul(af_mat4 a, af_mat4 b) {
    af_mat4 result = {0};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k)
                result.elements[column * 4 + row] += a.elements[k * 4 + row] * b.elements[column * 4 + k];
    return result;
}

af_mat4 af_mat4_transpose(af_mat4 matrix) {
    af_mat4 result = {0};
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
            result.elements[row * 4 + col] = matrix.elements[col * 4 + row];
    return result;
}

af_vec4 af_mat4_transform(af_mat4 matrix, af_vec4 vector) {
    const float *m = matrix.elements;
    return (af_vec4){m[0] * vector.x + m[4] * vector.y + m[8] * vector.z + m[12] * vector.w,
                     m[1] * vector.x + m[5] * vector.y + m[9] * vector.z + m[13] * vector.w,
                     m[2] * vector.x + m[6] * vector.y + m[10] * vector.z + m[14] * vector.w,
                     m[3] * vector.x + m[7] * vector.y + m[11] * vector.z + m[15] * vector.w};
}

af_vec3 af_mat4_transform_point(af_mat4 matrix, af_vec3 point) {
    af_vec4 r = af_mat4_transform(matrix, (af_vec4){point.x, point.y, point.z, 1.0f});
    if (fabsf(r.w) > 1e-12f && isfinite(r.w))
        return (af_vec3){r.x / r.w, r.y / r.w, r.z / r.w};
    return (af_vec3){r.x, r.y, r.z};
}

af_vec3 af_mat4_transform_direction(af_mat4 matrix, af_vec3 direction) {
    af_vec4 r = af_mat4_transform(matrix, (af_vec4){direction.x, direction.y, direction.z, 0.0f});
    return (af_vec3){r.x, r.y, r.z};
}

af_mat4 af_mat4_translation(af_vec3 translation) {
    af_mat4 result = af_mat4_identity();
    result.elements[12] = translation.x;
    result.elements[13] = translation.y;
    result.elements[14] = translation.z;
    return result;
}

af_mat4 af_mat4_scale(af_vec3 scale) {
    af_mat4 result = af_mat4_identity();
    result.elements[0] = scale.x;
    result.elements[5] = scale.y;
    result.elements[10] = scale.z;
    return result;
}

af_mat4 af_mat4_rotation_x(float radians) {
    af_mat4 result = af_mat4_identity();
    result.elements[5] = result.elements[10] = cosf(radians);
    result.elements[6] = sinf(radians);
    result.elements[9] = -sinf(radians);
    return result;
}

af_mat4 af_mat4_rotation_y(float radians) {
    af_mat4 result = af_mat4_identity();
    result.elements[0] = result.elements[10] = cosf(radians);
    result.elements[8] = sinf(radians);
    result.elements[2] = -sinf(radians);
    return result;
}

af_mat4 af_mat4_rotation_z(float radians) {
    af_mat4 result = af_mat4_identity();
    result.elements[0] = result.elements[5] = cosf(radians);
    result.elements[1] = sinf(radians);
    result.elements[4] = -sinf(radians);
    return result;
}

af_transform af_transform_identity(void) {
    return (af_transform){.scale = {1, 1, 1}};
}

af_mat4 af_transform_matrix(af_transform transform) {
    af_mat4 rotation =
        af_mat4_mul(af_mat4_rotation_z(transform.rotation.z),
                    af_mat4_mul(af_mat4_rotation_y(transform.rotation.y), af_mat4_rotation_x(transform.rotation.x)));
    return af_mat4_mul(af_mat4_translation(transform.position), af_mat4_mul(rotation, af_mat4_scale(transform.scale)));
}

af_mat4 af_mat4_perspective(float fov, float aspect, float near_clip, float far_clip) {
    af_mat4 result = {0};
    if (!isfinite(fov) || !isfinite(aspect) || !isfinite(near_clip) || !isfinite(far_clip) || fov <= 0 ||
        fov >= AF_PI || aspect <= 0 || near_clip <= 0 || far_clip <= near_clip)
        return result;
    float focal = 1.0f / tanf(fov * 0.5f);
    result.elements[0] = focal / aspect;
    result.elements[5] = -focal;
    result.elements[10] = far_clip / (near_clip - far_clip);
    result.elements[11] = -1;
    result.elements[14] = near_clip * result.elements[10];
    return result;
}

af_mat4 af_mat4_orthographic(float left, float right, float bottom, float top, float near_clip, float far_clip) {
    af_mat4 result = {0};
    if (!isfinite(left) || !isfinite(right) || !isfinite(bottom) || !isfinite(top) || !isfinite(near_clip) ||
        !isfinite(far_clip) || right <= left || top <= bottom || far_clip <= near_clip)
        return result;
    float rl = right - left;
    float tb = top - bottom;
    float fn = far_clip - near_clip;
    result.elements[0] = 2.0f / rl;
    result.elements[5] = -2.0f / tb;
    result.elements[10] = -1.0f / fn;
    result.elements[12] = -(right + left) / rl;
    result.elements[13] = (top + bottom) / tb;
    result.elements[14] = -near_clip / fn;
    result.elements[15] = 1.0f;
    return result;
}

af_mat4 af_mat4_look_at(af_vec3 eye, af_vec3 target, af_vec3 up) {
    af_vec3 forward = af_vec3_normalize(af_vec3_sub(target, eye));
    af_vec3 right = af_vec3_normalize(af_vec3_cross(forward, up));
    if (af_vec3_length(forward) == 0 || af_vec3_length(right) == 0)
        return af_mat4_identity();
    af_vec3 vertical = af_vec3_cross(right, forward);
    return (af_mat4){.elements = {right.x, vertical.x, -forward.x, 0, right.y, vertical.y, -forward.y, 0, right.z,
                                  vertical.z, -forward.z, 0, -af_vec3_dot(right, eye), -af_vec3_dot(vertical, eye),
                                  af_vec3_dot(forward, eye), 1}};
}

bool af_mat4_inverse(af_mat4 matrix, af_mat4 *output) {
    if (!output)
        return false;
    double work[4][8] = {{0}};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float value = matrix.elements[column * 4 + row];
            if (!isfinite(value))
                return false;
            work[row][column] = value;
        }
        work[row][row + 4] = 1;
    }
    for (int column = 0; column < 4; ++column) {
        int pivot = column;
        for (int row = column + 1; row < 4; ++row)
            if (fabs(work[row][column]) > fabs(work[pivot][column]))
                pivot = row;
        if (work[pivot][column] == 0)
            return false;
        if (pivot != column)
            for (int j = 0; j < 8; ++j) {
                double swap = work[pivot][j];
                work[pivot][j] = work[column][j];
                work[column][j] = swap;
            }
        double divisor = work[column][column];
        for (int j = 0; j < 8; ++j)
            work[column][j] /= divisor;
        for (int row = 0; row < 4; ++row)
            if (row != column) {
                double factor = work[row][column];
                for (int j = 0; j < 8; ++j)
                    work[row][j] -= factor * work[column][j];
            }
    }
    af_mat4 result;
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column) {
            double value = work[row][column + 4];
            if (!isfinite(value) || fabs(value) > FLT_MAX)
                return false;
            result.elements[column * 4 + row] = (float)value;
        }
    *output = result;
    return true;
}

af_vec4 af_quat_identity(void) {
    return (af_vec4){0.0f, 0.0f, 0.0f, 1.0f};
}

af_vec4 af_quat_normalize(af_vec4 q) {
    float len = af_vec4_length(q);
    if (!isfinite(len) || len <= 1e-12f)
        return af_quat_identity();
    return (af_vec4){q.x / len, q.y / len, q.z / len, q.w / len};
}

af_vec4 af_quat_conjugate(af_vec4 q) {
    return (af_vec4){-q.x, -q.y, -q.z, q.w};
}

af_vec4 af_quat_inverse(af_vec4 q) {
    float norm_sq = af_vec4_dot(q, q);
    if (!isfinite(norm_sq) || norm_sq <= 1e-12f)
        return af_quat_identity();
    float inv = 1.0f / norm_sq;
    return (af_vec4){-q.x * inv, -q.y * inv, -q.z * inv, q.w * inv};
}

af_vec4 af_quat_mul(af_vec4 a, af_vec4 b) {
    return (af_vec4){a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                     a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

af_vec3 af_quat_rotate_vec3(af_vec4 q, af_vec3 v) {
    q = af_quat_normalize(q);
    af_vec3 u = {q.x, q.y, q.z};
    af_vec3 t = af_vec3_scale(af_vec3_cross(u, v), 2.0f);
    return af_vec3_add(v, af_vec3_add(af_vec3_scale(t, q.w), af_vec3_cross(u, t)));
}

af_vec4 af_quat_from_axis_angle(af_vec3 axis, float radians) {
    if (!isfinite(radians))
        return af_quat_identity();
    af_vec3 n = af_vec3_normalize(axis);
    if (af_vec3_length_sq(n) == 0.0f)
        return af_quat_identity();
    float half = radians * 0.5f;
    float s = sinf(half);
    return af_quat_normalize((af_vec4){n.x * s, n.y * s, n.z * s, cosf(half)});
}

void af_quat_to_axis_angle(af_vec4 q, af_vec3 *axis, float *radians) {
    q = af_quat_normalize(q);
    if (q.w < 0.0f)
        q = (af_vec4){-q.x, -q.y, -q.z, -q.w};
    float sin_half = sqrtf(fmaxf(0.0f, 1.0f - q.w * q.w));
    if (radians)
        *radians = 2.0f * acosf(af_clamp(q.w, -1.0f, 1.0f));
    if (axis) {
        if (sin_half > 1e-6f)
            *axis = (af_vec3){q.x / sin_half, q.y / sin_half, q.z / sin_half};
        else
            *axis = (af_vec3){1.0f, 0.0f, 0.0f};
    }
}

af_vec4 af_quat_from_euler(af_vec3 radians) {
    float sx = sinf(radians.x * 0.5f), cx = cosf(radians.x * 0.5f);
    float sy = sinf(radians.y * 0.5f), cy = cosf(radians.y * 0.5f);
    float sz = sinf(radians.z * 0.5f), cz = cosf(radians.z * 0.5f);
    return af_quat_normalize((af_vec4){sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz,
                                       cx * cy * sz - sx * sy * cz, cx * cy * cz + sx * sy * sz});
}

af_vec3 af_quat_to_euler(af_vec4 q) {
    af_mat4 m = af_quat_to_mat4(q);
    /* Rotation matrix for Rz * Ry * Rx:
       m[2] = -sin(ry)
       m[0] = cos(rz)*cos(ry), m[1] = sin(rz)*cos(ry)
       m[6] = cos(ry)*sin(rx), m[10] = cos(ry)*cos(rx) */
    float sin_y = af_clamp(-m.elements[2], -1.0f, 1.0f);
    float ry = asinf(sin_y);
    float rx, rz;
    if (fabsf(cosf(ry)) > 1e-5f) {
        rx = atan2f(m.elements[6], m.elements[10]);
        rz = atan2f(m.elements[1], m.elements[0]);
    } else {
        rx = atan2f(-m.elements[9], m.elements[5]);
        rz = 0.0f;
    }
    return (af_vec3){rx, ry, rz};
}

af_mat4 af_quat_to_mat4(af_vec4 q) {
    q = af_quat_normalize(q);
    float x = q.x, y = q.y, z = q.z, w = q.w;
    af_mat4 r = af_mat4_identity();
    float *m = r.elements;
    m[0] = 1.0f - 2.0f * (y * y + z * z);
    m[1] = 2.0f * (x * y + z * w);
    m[2] = 2.0f * (x * z - y * w);
    m[4] = 2.0f * (x * y - z * w);
    m[5] = 1.0f - 2.0f * (x * x + z * z);
    m[6] = 2.0f * (y * z + x * w);
    m[8] = 2.0f * (x * z + y * w);
    m[9] = 2.0f * (y * z - x * w);
    m[10] = 1.0f - 2.0f * (x * x + y * y);
    return r;
}

af_vec4 af_quat_from_mat4(af_mat4 matrix) {
    af_vec3 c0 = af_vec3_normalize((af_vec3){matrix.elements[0], matrix.elements[1], matrix.elements[2]});
    af_vec3 c1 = af_vec3_normalize((af_vec3){matrix.elements[4], matrix.elements[5], matrix.elements[6]});
    af_vec3 c2 = af_vec3_normalize((af_vec3){matrix.elements[8], matrix.elements[9], matrix.elements[10]});
    if (af_vec3_length_sq(c0) == 0.0f || af_vec3_length_sq(c1) == 0.0f || af_vec3_length_sq(c2) == 0.0f)
        return af_quat_identity();
    float m00 = c0.x, m10 = c0.y, m20 = c0.z;
    float m01 = c1.x, m11 = c1.y, m21 = c1.z;
    float m02 = c2.x, m12 = c2.y, m22 = c2.z;
    float trace = m00 + m11 + m22;
    af_vec4 q;
    if (trace > 0.0f) {
        float s = sqrtf(trace + 1.0f) * 2.0f;
        q = (af_vec4){(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, 0.25f * s};
    } else if (m00 > m11 && m00 > m22) {
        float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f;
        q = (af_vec4){0.25f * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s};
    } else if (m11 > m22) {
        float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f;
        q = (af_vec4){(m01 + m10) / s, 0.25f * s, (m12 + m21) / s, (m02 - m20) / s};
    } else {
        float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f;
        q = (af_vec4){(m02 + m20) / s, (m12 + m21) / s, 0.25f * s, (m10 - m01) / s};
    }
    return af_quat_normalize(q);
}

af_vec4 af_quat_look_rotation(af_vec3 forward, af_vec3 up) {
    af_vec3 f = af_vec3_normalize(forward);
    if (af_vec3_length_sq(f) == 0.0f)
        return af_quat_identity();
    af_vec3 r = af_vec3_normalize(af_vec3_cross(f, up));
    if (af_vec3_length_sq(r) == 0.0f) {
        af_vec3 alt = fabsf(f.y) < 0.9f ? (af_vec3){0.0f, 1.0f, 0.0f} : (af_vec3){1.0f, 0.0f, 0.0f};
        r = af_vec3_normalize(af_vec3_cross(f, alt));
    }
    af_vec3 u = af_vec3_cross(r, f);
    af_mat4 m = af_mat4_identity();
    m.elements[0] = r.x;
    m.elements[1] = r.y;
    m.elements[2] = r.z;
    m.elements[4] = u.x;
    m.elements[5] = u.y;
    m.elements[6] = u.z;
    m.elements[8] = -f.x;
    m.elements[9] = -f.y;
    m.elements[10] = -f.z;
    return af_quat_from_mat4(m);
}

af_vec4 af_quat_from_to(af_vec3 from, af_vec3 to) {
    af_vec3 a = af_vec3_normalize(from);
    af_vec3 b = af_vec3_normalize(to);
    if (af_vec3_length_sq(a) == 0.0f || af_vec3_length_sq(b) == 0.0f)
        return af_quat_identity();
    float dot = af_clamp(af_vec3_dot(a, b), -1.0f, 1.0f);
    if (dot > 0.999999f)
        return af_quat_identity();
    if (dot < -0.999999f) {
        af_vec3 ortho = fabsf(a.x) < 0.9f ? (af_vec3){1.0f, 0.0f, 0.0f} : (af_vec3){0.0f, 1.0f, 0.0f};
        af_vec3 axis = af_vec3_normalize(af_vec3_cross(a, ortho));
        return (af_vec4){axis.x, axis.y, axis.z, 0.0f};
    }
    af_vec3 c = af_vec3_cross(a, b);
    return af_quat_normalize((af_vec4){c.x, c.y, c.z, 1.0f + dot});
}

af_vec4 af_quat_nlerp(af_vec4 a, af_vec4 b, float t) {
    a = af_quat_normalize(a);
    b = af_quat_normalize(b);
    if (af_vec4_dot(a, b) < 0.0f)
        b = af_vec4_scale(b, -1.0f);
    return af_quat_normalize(af_vec4_lerp(a, b, t));
}

af_vec4 af_quat_slerp(af_vec4 a, af_vec4 b, float t) {
    a = af_quat_normalize(a);
    b = af_quat_normalize(b);
    float dot = af_vec4_dot(a, b);
    if (dot < 0.0f) {
        b = af_vec4_scale(b, -1.0f);
        dot = -dot;
    }
    dot = fminf(1.0f, dot);
    if (dot > 0.9995f)
        return af_quat_normalize(af_vec4_lerp(a, b, t));
    float angle = acosf(dot);
    float sine = sinf(angle);
    float wa = sinf((1.0f - t) * angle) / sine;
    float wb = sinf(t * angle) / sine;
    return af_quat_normalize(af_vec4_add(af_vec4_scale(a, wa), af_vec4_scale(b, wb)));
}

float af_quat_angle_between(af_vec4 a, af_vec4 b) {
    a = af_quat_normalize(a);
    b = af_quat_normalize(b);
    float d = fabsf(af_clamp(af_vec4_dot(a, b), -1.0f, 1.0f));
    return 2.0f * acosf(d);
}
