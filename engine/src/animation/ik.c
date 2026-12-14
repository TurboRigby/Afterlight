/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/ik.h>
#include <math.h>
#include <stdlib.h>

bool af_ik_solve_two_bone(af_vec3 root, af_vec3 mid, af_vec3 end, af_vec3 target, af_vec3 pole,
                          af_ik_two_bone_result *out) {
    if (!out)
        return false;
    af_vec3 orig_upper = af_vec3_sub(mid, root);
    af_vec3 orig_lower = af_vec3_sub(end, mid);
    float len1 = af_vec3_length(orig_upper);
    float len2 = af_vec3_length(orig_lower);
    if (!isfinite(len1) || !isfinite(len2) || len1 < 1e-5f || len2 < 1e-5f)
        return false;

    af_vec3 to_target = af_vec3_sub(target, root);
    float dist = af_vec3_length(to_target);
    float max_reach = (len1 + len2) * 0.9999f;
    float min_reach = fabsf(len1 - len2) + 1e-4f;
    af_vec3 dir = dist > 1e-6f ? af_vec3_scale(to_target, 1.0f / dist) : af_vec3_normalize(orig_upper);
    float clamped_dist = af_clamp(dist, min_reach, max_reach);

    /* Orthonormal bend direction in the plane defined by root->target and pole. */
    af_vec3 to_pole = af_vec3_sub(pole, root);
    af_vec3 bend = af_vec3_sub(to_pole, af_vec3_scale(dir, af_vec3_dot(to_pole, dir)));
    if (af_vec3_length_sq(bend) < 1e-8f) {
        af_vec3 alt = fabsf(dir.y) < 0.9f ? (af_vec3){0, 1, 0} : (af_vec3){1, 0, 0};
        bend = af_vec3_cross(dir, alt);
    }
    bend = af_vec3_normalize(bend);

    /* Law of cosines: len2^2 = len1^2 + d^2 - 2*len1*d*cos(alpha). */
    float cos_alpha = af_clamp((len1 * len1 + clamped_dist * clamped_dist - len2 * len2) / (2.0f * len1 * clamped_dist),
                               -1.0f, 1.0f);
    float sin_alpha = sqrtf(fmaxf(0.0f, 1.0f - cos_alpha * cos_alpha));

    af_vec3 new_upper_dir = af_vec3_add(af_vec3_scale(dir, cos_alpha), af_vec3_scale(bend, sin_alpha));
    af_vec3 new_mid = af_vec3_add(root, af_vec3_scale(new_upper_dir, len1));
    af_vec3 new_end = af_vec3_add(root, af_vec3_scale(dir, clamped_dist));
    af_vec3 new_lower_dir = af_vec3_normalize(af_vec3_sub(new_end, new_mid));

    out->mid_pos = new_mid;
    out->end_pos = new_end;
    out->upper_delta_rot = af_quat_from_to(af_vec3_normalize(orig_upper), new_upper_dir);
    out->lower_delta_rot = af_quat_from_to(af_vec3_normalize(orig_lower), new_lower_dir);
    out->reached = (dist <= max_reach && dist >= min_reach);
    return true;
}

bool af_ik_solve_fabrik(af_vec3 *joints, size_t count, af_vec3 target, float tolerance, uint32_t max_iterations) {
    if (!joints || count < 2u || count > 256u || !isfinite(tolerance) || tolerance <= 0.0f || max_iterations == 0u)
        return false;
    float lengths[256];
    float total_len = 0.0f;
    for (size_t i = 0; i + 1u < count; ++i) {
        lengths[i] = af_vec3_distance(joints[i], joints[i + 1u]);
        if (!isfinite(lengths[i]) || lengths[i] < 1e-6f)
            return false;
        total_len += lengths[i];
    }
    af_vec3 root = joints[0];
    float root_to_target = af_vec3_distance(root, target);
    if (root_to_target >= total_len) {
        af_vec3 dir = af_vec3_normalize(af_vec3_sub(target, root));
        if (af_vec3_length_sq(dir) == 0.0f)
            dir = (af_vec3){0, 1, 0};
        for (size_t i = 0; i + 1u < count; ++i)
            joints[i + 1u] = af_vec3_add(joints[i], af_vec3_scale(dir, lengths[i]));
        return false;
    }

    for (uint32_t iter = 0; iter < max_iterations; ++iter) {
        if (af_vec3_distance(joints[count - 1u], target) <= tolerance)
            return true;
        /* Forward pass: pull end effector to target. */
        joints[count - 1u] = target;
        for (size_t i = count - 1u; i > 0u; --i) {
            af_vec3 d = af_vec3_normalize(af_vec3_sub(joints[i - 1u], joints[i]));
            if (af_vec3_length_sq(d) == 0.0f)
                d = (af_vec3){0, 1, 0};
            joints[i - 1u] = af_vec3_add(joints[i], af_vec3_scale(d, lengths[i - 1u]));
        }
        /* Backward pass: re-anchor root. */
        joints[0] = root;
        for (size_t i = 0; i + 1u < count; ++i) {
            af_vec3 d = af_vec3_normalize(af_vec3_sub(joints[i + 1u], joints[i]));
            if (af_vec3_length_sq(d) == 0.0f)
                d = (af_vec3){0, 1, 0};
            joints[i + 1u] = af_vec3_add(joints[i], af_vec3_scale(d, lengths[i]));
        }
    }
    return af_vec3_distance(joints[count - 1u], target) <= tolerance;
}

af_vec4 af_ik_look_at_rotation(af_vec4 base_rot, af_vec3 local_forward, af_vec3 target_dir, float max_angle_rad,
                               float weight) {
    base_rot = af_quat_normalize(base_rot);
    af_vec3 fwd = af_vec3_normalize(af_quat_rotate_vec3(base_rot, local_forward));
    af_vec3 tgt = af_vec3_normalize(target_dir);
    if (af_vec3_length_sq(fwd) == 0.0f || af_vec3_length_sq(tgt) == 0.0f || weight <= 0.0f)
        return base_rot;
    float w = af_saturate(weight);
    af_vec4 delta = af_quat_from_to(fwd, tgt);
    if (isfinite(max_angle_rad) && max_angle_rad > 0.0f) {
        af_vec3 axis = {1, 0, 0};
        float angle = 0.0f;
        af_quat_to_axis_angle(delta, &axis, &angle);
        if (angle > max_angle_rad)
            delta = af_quat_from_axis_angle(axis, max_angle_rad);
    }
    af_vec4 aimed = af_quat_normalize(af_quat_mul(delta, base_rot));
    return af_quat_slerp(base_rot, aimed, w);
}
