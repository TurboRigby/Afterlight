/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/ik.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    /* Two-bone IK: 1m upper + 1m lower arm reaching (1, 1, 0) with pole +Z */
    af_vec3 root = {0, 0, 0}, mid = {0, 1, 0}, end = {0, 2, 0};
    af_vec3 target = {1.0f, 1.0f, 0.0f};
    af_vec3 pole = {0.5f, 0.5f, 2.0f};
    af_ik_two_bone_result res = {0};
    CHECK(af_ik_solve_two_bone(root, mid, end, target, pole, &res));
    CHECK(res.reached);
    CHECK(af_vec3_distance(res.end_pos, target) < 1e-3f);
    CHECK(fabsf(af_vec3_distance(root, res.mid_pos) - 1.0f) < 1e-3f);
    CHECK(fabsf(af_vec3_distance(res.mid_pos, res.end_pos) - 1.0f) < 1e-3f);
    CHECK(res.mid_pos.z > 0.1f); /* Pole bends elbow toward +Z */

    /* FABRIK 4-joint chain reaches target and preserves all segment lengths */
    af_vec3 chain[4] = {{0, 0, 0}, {0, 1, 0}, {0, 2, 0}, {0, 3, 0}};
    af_vec3 fab_target = {1.5f, 1.2f, 0.8f};
    CHECK(af_ik_solve_fabrik(chain, 4, fab_target, 1e-3f, 32u));
    CHECK(af_vec3_distance(chain[0], (af_vec3){0, 0, 0}) < 1e-5f);
    CHECK(af_vec3_distance(chain[3], fab_target) < 2e-3f);
    for (int i = 0; i < 3; ++i)
        CHECK(fabsf(af_vec3_distance(chain[i], chain[i + 1]) - 1.0f) < 1e-3f);

    /* Look-at constraint with 30-degree cone limit */
    af_vec4 base = af_quat_identity();
    af_vec4 limited = af_ik_look_at_rotation(base, (af_vec3){0, 0, -1}, (af_vec3){1, 0, 0}, af_deg_to_rad(30.0f), 1.0f);
    float ang = af_quat_angle_between(base, limited);
    CHECK(fabsf(ang - af_deg_to_rad(30.0f)) < 1e-3f);

    puts("Afterlight ik: analytical two-bone IK, FABRIK chain and clamped look-at passed.");
    return 0;
}
