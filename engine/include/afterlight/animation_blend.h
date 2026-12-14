/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_ANIMATION_BLEND_H
#define AFTERLIGHT_ANIMATION_BLEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/animation.h>

#define AF_BLEND_SPACE_MAX_SAMPLES 16u

typedef struct af_bone_mask {
    float *weights;
    size_t node_count;
} af_bone_mask;

bool af_bone_mask_create(af_bone_mask *mask, size_t node_count, float initial_weight);
void af_bone_mask_free(af_bone_mask *mask);
/* Sets weight on root_node and all descendants using file->parents. */
bool af_bone_mask_set_subtree(af_bone_mask *mask, const af_animation_file *file, uint32_t root_node, float weight);

/* Per-bone masked blend: out[i] = lerp(base[i], overlay[i], weight * mask->weights[i]).
   mask may be NULL (uniform weight across all nodes). */
bool af_animation_blend_masked(const af_animation_pose *base, const af_animation_pose *overlay, size_t node_count,
                               float weight, const af_bone_mask *mask, af_animation_pose *out);

/* Computes additive delta = target - reference (q_delta = target * inverse(ref)). */
bool af_animation_pose_make_additive(const af_animation_pose *reference, const af_animation_pose *target,
                                     size_t node_count, af_animation_pose *out_delta);

/* Applies scaled additive delta onto base pose (optional mask). */
bool af_animation_pose_apply_additive(const af_animation_pose *base, const af_animation_pose *delta, size_t node_count,
                                      float weight, const af_bone_mask *mask, af_animation_pose *out);

/* 1D parameter blend space (e.g., speed -> idle/walk/run). */
typedef struct af_blend_sample_1d {
    size_t clip;
    float position;
} af_blend_sample_1d;

typedef struct af_blend_space_1d {
    af_blend_sample_1d samples[AF_BLEND_SPACE_MAX_SAMPLES];
    size_t count;
} af_blend_space_1d;

bool af_blend_space_1d_add(af_blend_space_1d *bs, size_t clip, float position);
/* Samples blended pose at parameter x and normalized phase in [0, 1]. */
bool af_blend_space_1d_sample(const af_blend_space_1d *bs, const af_animation_file *file, float param,
                              double normalized_phase, af_animation_pose *out, size_t capacity);

/* 2D inverse-distance-weighted blend space (e.g., strafe X, forward Y). */
typedef struct af_blend_sample_2d {
    size_t clip;
    af_vec2 position;
} af_blend_sample_2d;

typedef struct af_blend_space_2d {
    af_blend_sample_2d samples[AF_BLEND_SPACE_MAX_SAMPLES];
    size_t count;
} af_blend_space_2d;

bool af_blend_space_2d_add(af_blend_space_2d *bs, size_t clip, af_vec2 position);
bool af_blend_space_2d_sample(const af_blend_space_2d *bs, const af_animation_file *file, af_vec2 param,
                              double normalized_phase, af_animation_pose *out, size_t capacity);

#endif
