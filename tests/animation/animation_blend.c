/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/animation_blend.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static af_animation_pose id_pose(af_vec3 t, af_vec4 r) {
    af_animation_pose p = {.translation = t, .scale = {1, 1, 1}, .rotation = r};
    return p;
}

int main(void) {
    /* 3-node rig: 0 (hips) -> 1 (spine) -> 2 (arm) */
    af_animation_file file = {0};
    file.node_count = 3u;
    file.bind_pose = calloc(3, sizeof(af_animation_pose));
    file.parents = calloc(3, sizeof(int32_t));
    for (int i = 0; i < 3; ++i) {
        file.bind_pose[i] = id_pose((af_vec3){0, (float)i, 0}, af_quat_identity());
        file.parents[i] = i - 1;
    }
    CHECK(af_animation_clip_add(&file, "Idle", 1.0));
    CHECK(af_animation_clip_add(&file, "Run", 1.0));
    CHECK(af_animation_key_set(&file, 0, 0, AF_ANIM_TRANSLATION, 0.0f, (af_vec4){0, 0, 0, 0}, AF_ANIM_LINEAR));
    CHECK(af_animation_key_set(&file, 1, 0, AF_ANIM_TRANSLATION, 0.0f, (af_vec4){10, 0, 0, 0}, AF_ANIM_LINEAR));
    CHECK(af_animation_key_set(&file, 1, 2, AF_ANIM_TRANSLATION, 0.0f, (af_vec4){0, 4, 0, 0}, AF_ANIM_LINEAR));

    /* Subtree bone mask isolates upper body (nodes 1 and 2) */
    af_bone_mask mask = {0};
    CHECK(af_bone_mask_create(&mask, 3, 0.0f));
    CHECK(af_bone_mask_set_subtree(&mask, &file, 1u, 1.0f));
    CHECK(mask.weights[0] == 0.0f && mask.weights[1] == 1.0f && mask.weights[2] == 1.0f);

    af_animation_pose base[3], over[3], blended[3];
    CHECK(af_animation_sample(&file, 0, 0.0, base, 3) && af_animation_sample(&file, 1, 0.0, over, 3));
    CHECK(af_animation_blend_masked(base, over, 3, 1.0f, &mask, blended));
    CHECK(fabsf(blended[0].translation.x - 0.0f) < 1e-4f); /* Hips kept from base */
    CHECK(fabsf(blended[2].translation.y - 4.0f) < 1e-4f); /* Arm taken from overlay */

    /* Additive delta round-trip */
    af_animation_pose delta[3], applied[3];
    CHECK(af_animation_pose_make_additive(base, over, 3, delta));
    CHECK(af_animation_pose_apply_additive(base, delta, 3, 0.5f, NULL, applied));
    CHECK(fabsf(applied[0].translation.x - 5.0f) < 1e-3f);

    /* 1D & 2D blend spaces */
    af_blend_space_1d bs1 = {0};
    CHECK(af_blend_space_1d_add(&bs1, 0, 0.0f) && af_blend_space_1d_add(&bs1, 1, 6.0f));
    CHECK(af_blend_space_1d_sample(&bs1, &file, 3.0f, 0.0, blended, 3));
    CHECK(fabsf(blended[0].translation.x - 5.0f) < 1e-3f);

    af_blend_space_2d bs2 = {0};
    CHECK(af_blend_space_2d_add(&bs2, 0, (af_vec2){0, 0}) && af_blend_space_2d_add(&bs2, 1, (af_vec2){0, 4}));
    CHECK(af_blend_space_2d_sample(&bs2, &file, (af_vec2){0, 2}, 0.0, blended, 3));
    CHECK(fabsf(blended[0].translation.x - 5.0f) < 1e-3f);

    af_bone_mask_free(&mask);
    af_animation_file_free(&file);
    puts("Afterlight animation_blend: bone masks, additive poses and 1D/2D blend spaces passed.");
    return 0;
}
