/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_IK_H
#define AFTERLIGHT_IK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/math.h>

typedef struct af_ik_two_bone_result {
    af_vec3 mid_pos;
    af_vec3 end_pos;
    af_vec4 upper_delta_rot; /* World-space delta quaternion from original upper bone to solved upper bone. */
    af_vec4 lower_delta_rot; /* World-space delta quaternion from original lower bone to solved lower bone. */
    bool reached;
} af_ik_two_bone_result;

/* Exact law-of-cosines two-bone IK solver with pole vector bend plane control. */
bool af_ik_solve_two_bone(af_vec3 root, af_vec3 mid, af_vec3 end, af_vec3 target, af_vec3 pole,
                          af_ik_two_bone_result *out);

/* FABRIK (Forward And Backward Reaching IK) chain solver.
   Updates joints[0..count-1] in place while anchoring joints[0] and preserving segment lengths.
   Returns true if the end effector reached within tolerance of target. */
bool af_ik_solve_fabrik(af_vec3 *joints, size_t count, af_vec3 target, float tolerance, uint32_t max_iterations);

/* Computes an angularly-clamped look-at orientation aligning local_forward toward target_dir.
   Blends by weight in [0, 1] from base_rot toward the constrained aim orientation. */
af_vec4 af_ik_look_at_rotation(af_vec4 base_rot, af_vec3 local_forward, af_vec3 target_dir, float max_angle_rad,
                               float weight);

#endif
