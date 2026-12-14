/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/animation_blend.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool af_bone_mask_create(af_bone_mask *mask, size_t node_count, float initial_weight) {
    if (!mask || node_count == 0u || node_count > AF_ANIMATION_MAX_NODES || !isfinite(initial_weight))
        return false;
    mask->weights = malloc(node_count * sizeof(float));
    if (!mask->weights)
        return false;
    mask->node_count = node_count;
    float w = af_saturate(initial_weight);
    for (size_t i = 0; i < node_count; ++i)
        mask->weights[i] = w;
    return true;
}

void af_bone_mask_free(af_bone_mask *mask) {
    if (!mask)
        return;
    free(mask->weights);
    *mask = (af_bone_mask){0};
}

static bool is_node_descendant(const af_animation_file *file, uint32_t node, uint32_t ancestor) {
    int32_t cur = (int32_t)node;
    for (size_t hop = 0; hop < file->node_count && cur >= 0; ++hop) {
        if ((uint32_t)cur == ancestor)
            return true;
        cur = file->parents[cur];
    }
    return false;
}

bool af_bone_mask_set_subtree(af_bone_mask *mask, const af_animation_file *file, uint32_t root_node, float weight) {
    if (!mask || !mask->weights || !file || !file->parents || mask->node_count != file->node_count ||
        root_node >= file->node_count || !isfinite(weight))
        return false;
    float w = af_saturate(weight);
    for (size_t i = 0; i < file->node_count; ++i) {
        if (is_node_descendant(file, (uint32_t)i, root_node))
            mask->weights[i] = w;
    }
    return true;
}

static af_animation_pose blend_two_poses(af_animation_pose a, af_animation_pose b, float t) {
    af_animation_pose r = a;
    r.translation = af_vec3_lerp(a.translation, b.translation, t);
    r.scale = af_vec3_lerp(a.scale, b.scale, t);
    r.rotation = af_quat_slerp(a.rotation, b.rotation, t);
    uint32_t mc = a.morph_count > b.morph_count ? a.morph_count : b.morph_count;
    if (mc > AF_ANIMATION_MAX_MORPHS)
        mc = AF_ANIMATION_MAX_MORPHS;
    r.morph_count = mc;
    for (uint32_t m = 0; m < mc; ++m)
        r.morph_weights[m] = af_lerp(a.morph_weights[m], b.morph_weights[m], t);
    return r;
}

bool af_animation_blend_masked(const af_animation_pose *base, const af_animation_pose *overlay, size_t node_count,
                               float weight, const af_bone_mask *mask, af_animation_pose *out) {
    if (!base || !overlay || !out || node_count == 0u || !isfinite(weight))
        return false;
    if (mask && (!mask->weights || mask->node_count != node_count))
        return false;
    float gw = af_saturate(weight);
    for (size_t i = 0; i < node_count; ++i) {
        float w = mask ? af_saturate(gw * mask->weights[i]) : gw;
        out[i] = blend_two_poses(base[i], overlay[i], w);
    }
    return true;
}

bool af_animation_pose_make_additive(const af_animation_pose *reference, const af_animation_pose *target,
                                     size_t node_count, af_animation_pose *out_delta) {
    if (!reference || !target || !out_delta || node_count == 0u)
        return false;
    for (size_t i = 0; i < node_count; ++i) {
        af_animation_pose d = {0};
        d.translation = af_vec3_sub(target[i].translation, reference[i].translation);
        d.scale = (af_vec3){
            fabsf(reference[i].scale.x) > 1e-6f ? (target[i].scale.x / reference[i].scale.x) : 1.0f,
            fabsf(reference[i].scale.y) > 1e-6f ? (target[i].scale.y / reference[i].scale.y) : 1.0f,
            fabsf(reference[i].scale.z) > 1e-6f ? (target[i].scale.z / reference[i].scale.z) : 1.0f,
        };
        d.rotation = af_quat_normalize(af_quat_mul(target[i].rotation, af_quat_inverse(reference[i].rotation)));
        uint32_t mc = target[i].morph_count > reference[i].morph_count ? target[i].morph_count : reference[i].morph_count;
        if (mc > AF_ANIMATION_MAX_MORPHS)
            mc = AF_ANIMATION_MAX_MORPHS;
        d.morph_count = mc;
        for (uint32_t m = 0; m < mc; ++m)
            d.morph_weights[m] = target[i].morph_weights[m] - reference[i].morph_weights[m];
        out_delta[i] = d;
    }
    return true;
}

bool af_animation_pose_apply_additive(const af_animation_pose *base, const af_animation_pose *delta, size_t node_count,
                                      float weight, const af_bone_mask *mask, af_animation_pose *out) {
    if (!base || !delta || !out || node_count == 0u || !isfinite(weight))
        return false;
    if (mask && (!mask->weights || mask->node_count != node_count))
        return false;
    float gw = af_saturate(weight);
    af_vec4 qid = af_quat_identity();
    for (size_t i = 0; i < node_count; ++i) {
        float w = mask ? af_saturate(gw * mask->weights[i]) : gw;
        af_animation_pose r = base[i];
        r.translation = af_vec3_add(base[i].translation, af_vec3_scale(delta[i].translation, w));
        af_vec3 sc_blend = af_vec3_lerp((af_vec3){1, 1, 1}, delta[i].scale, w);
        r.scale = af_vec3_mul(base[i].scale, sc_blend);
        af_vec4 q_add = af_quat_slerp(qid, delta[i].rotation, w);
        r.rotation = af_quat_normalize(af_quat_mul(q_add, base[i].rotation));
        uint32_t mc = base[i].morph_count > delta[i].morph_count ? base[i].morph_count : delta[i].morph_count;
        if (mc > AF_ANIMATION_MAX_MORPHS)
            mc = AF_ANIMATION_MAX_MORPHS;
        r.morph_count = mc;
        for (uint32_t m = 0; m < mc; ++m)
            r.morph_weights[m] = base[i].morph_weights[m] + delta[i].morph_weights[m] * w;
        out[i] = r;
    }
    return true;
}

bool af_blend_space_1d_add(af_blend_space_1d *bs, size_t clip, float position) {
    if (!bs || bs->count >= AF_BLEND_SPACE_MAX_SAMPLES || !isfinite(position))
        return false;
    size_t idx = bs->count++;
    bs->samples[idx] = (af_blend_sample_1d){.clip = clip, .position = position};
    /* Keep sorted by ascending position. */
    while (idx > 0u && bs->samples[idx - 1u].position > bs->samples[idx].position) {
        af_blend_sample_1d tmp = bs->samples[idx - 1u];
        bs->samples[idx - 1u] = bs->samples[idx];
        bs->samples[idx] = tmp;
        idx--;
    }
    return true;
}

static bool sample_clip_at_phase(const af_animation_file *file, size_t clip, double phase, af_animation_pose *out,
                                 size_t cap) {
    if (clip >= file->clip_count)
        return false;
    double p = fmod(phase, 1.0);
    if (p < 0.0)
        p += 1.0;
    double t = p * file->clips[clip].duration;
    return af_animation_sample(file, clip, t, out, cap);
}

bool af_blend_space_1d_sample(const af_blend_space_1d *bs, const af_animation_file *file, float param,
                              double normalized_phase, af_animation_pose *out, size_t capacity) {
    if (!bs || bs->count == 0u || !file || !out || capacity < file->node_count || !isfinite(param) ||
        !isfinite(normalized_phase))
        return false;
    if (bs->count == 1u || param <= bs->samples[0].position)
        return sample_clip_at_phase(file, bs->samples[0].clip, normalized_phase, out, capacity);
    if (param >= bs->samples[bs->count - 1u].position)
        return sample_clip_at_phase(file, bs->samples[bs->count - 1u].clip, normalized_phase, out, capacity);
    size_t lo = 0u;
    while (lo + 1u < bs->count && bs->samples[lo + 1u].position < param)
        lo++;
    float span = bs->samples[lo + 1u].position - bs->samples[lo].position;
    float alpha = span > 1e-6f ? af_saturate((param - bs->samples[lo].position) / span) : 0.0f;
    af_animation_pose *tmp = malloc(file->node_count * sizeof(af_animation_pose));
    if (!tmp)
        return false;
    bool ok = sample_clip_at_phase(file, bs->samples[lo].clip, normalized_phase, out, capacity) &&
              sample_clip_at_phase(file, bs->samples[lo + 1u].clip, normalized_phase, tmp, file->node_count) &&
              af_animation_blend_masked(out, tmp, file->node_count, alpha, NULL, out);
    free(tmp);
    return ok;
}

bool af_blend_space_2d_add(af_blend_space_2d *bs, size_t clip, af_vec2 position) {
    if (!bs || bs->count >= AF_BLEND_SPACE_MAX_SAMPLES || !isfinite(position.x) || !isfinite(position.y))
        return false;
    bs->samples[bs->count++] = (af_blend_sample_2d){.clip = clip, .position = position};
    return true;
}

bool af_blend_space_2d_sample(const af_blend_space_2d *bs, const af_animation_file *file, af_vec2 param,
                              double normalized_phase, af_animation_pose *out, size_t capacity) {
    if (!bs || bs->count == 0u || !file || !out || capacity < file->node_count || !isfinite(param.x) ||
        !isfinite(param.y) || !isfinite(normalized_phase))
        return false;
    float weights[AF_BLEND_SPACE_MAX_SAMPLES] = {0};
    float weight_sum = 0.0f;
    for (size_t i = 0; i < bs->count; ++i) {
        float d = af_vec2_distance(param, bs->samples[i].position);
        if (d < 1e-4f)
            return sample_clip_at_phase(file, bs->samples[i].clip, normalized_phase, out, capacity);
        weights[i] = 1.0f / (d * d);
        weight_sum += weights[i];
    }
    if (weight_sum <= 0.0f)
        return false;
    af_animation_pose *tmp = malloc(file->node_count * sizeof(af_animation_pose));
    if (!tmp)
        return false;
    /* Accumulate normalized weighted blend iteratively. */
    float accum_w = 0.0f;
    bool ok = true;
    for (size_t i = 0; i < bs->count && ok; ++i) {
        float w = weights[i] / weight_sum;
        if (w < 1e-5f)
            continue;
        if (accum_w == 0.0f) {
            ok = sample_clip_at_phase(file, bs->samples[i].clip, normalized_phase, out, capacity);
            accum_w = w;
        } else {
            ok = sample_clip_at_phase(file, bs->samples[i].clip, normalized_phase, tmp, file->node_count) &&
                 af_animation_blend_masked(out, tmp, file->node_count, w / (accum_w + w), NULL, out);
            accum_w += w;
        }
    }
    free(tmp);
    return ok;
}
