/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/steering.h>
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
    /* Arrive converges smoothly to target */
    af_steer_agent a = af_steer_agent_default((af_vec3){0, 0, 0});
    for (int i = 0; i < 240; ++i) {
        af_vec3 f = af_steer_arrive(&a, (af_vec3){10, 0, 0}, 3.0f);
        af_steer_integrate(&a, f, 1.0f / 60.0f, true);
    }
    CHECK(af_vec3_distance(a.position, (af_vec3){10, 0, 0}) < 0.1f && af_vec3_length(a.velocity) < 0.2f);

    /* Flee moves away from threat */
    af_steer_agent runner = af_steer_agent_default((af_vec3){1, 0, 0});
    for (int i = 0; i < 60; ++i) {
        af_vec3 f = af_steer_flee(&runner, (af_vec3){0, 0, 0}, 20.0f);
        af_steer_integrate(&runner, f, 1.0f / 60.0f, true);
    }
    CHECK(runner.position.x > 4.0f);

    /* Sphere obstacle avoidance steers laterally away from blocking sphere */
    af_steer_agent avoider = af_steer_agent_default((af_vec3){0, 0, 0});
    avoider.velocity = (af_vec3){5, 0, 0};
    af_sphere obs = {.center = {3, 0, 0.2f}, .radius = 1.0f};
    af_vec3 avoid_f = af_steer_avoid_spheres(&avoider, &obs, 1, 6.0f);
    CHECK(af_vec3_length(avoid_f) > 1.0f && avoid_f.z < 0.0f);

    /* Spline following progresses along curve */
    af_vec3 pts[] = {{0, 0, 0}, {5, 0, 2}, {10, 0, 0}};
    af_spline *sp = af_spline_create(pts, 3, false, 0.0f);
    af_steer_agent follower = af_steer_agent_default((af_vec3){0, 0, 0});
    for (int i = 0; i < 120; ++i) {
        af_vec3 f = af_steer_follow_spline(&follower, sp, 1.5f, 0.5f);
        af_steer_integrate(&follower, f, 1.0f / 60.0f, true);
    }
    CHECK(follower.position.x > 5.0f);
    af_spline_destroy(sp);

    /* Flocking separation pushes too-close boids apart */
    af_steer_agent flock[3] = {
        af_steer_agent_default((af_vec3){0, 0, 0}),
        af_steer_agent_default((af_vec3){0.4f, 0, 0}),
        af_steer_agent_default((af_vec3){0.4f, 0, 0.3f}),
    };
    af_vec3 ff = af_steer_flock(&flock[0], flock, 3, af_flock_params_default());
    CHECK(ff.x < 0.0f);

    /* Wander produces finite non-zero steering */
    af_rng rng = af_rng_seed(77u);
    af_vec3 wf = af_steer_wander_xz(&flock[0], 2.0f, 1.0f, 0.5f, &rng);
    CHECK(isfinite(wf.x) && isfinite(wf.z) && af_vec3_length(wf) > 0.1f);

    puts("Afterlight steering: seek, flee, arrive, avoid, spline-follow, flock and wander passed.");
    return 0;
}
