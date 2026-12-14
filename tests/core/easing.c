/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/easing.h>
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
    /* All easing curves must start at 0, end at 1, and remain finite everywhere */
    for (int i = 0; i < (int)AF_EASE_COUNT; ++i) {
        af_ease_type type = (af_ease_type)i;
        CHECK(fabsf(af_ease(type, 0.0f)) < 1e-4f);
        CHECK(fabsf(af_ease(type, 1.0f) - 1.0f) < 1e-4f);
        CHECK(isfinite(af_ease(type, 0.25f)));
        CHECK(isfinite(af_ease(type, 0.5f)));
        CHECK(isfinite(af_ease(type, 0.75f)));
    }
    /* Symmetric InOut curves pass through 0.5 at t=0.5 */
    CHECK(fabsf(af_ease(AF_EASE_IN_OUT_CUBIC, 0.5f) - 0.5f) < 1e-4f);
    CHECK(fabsf(af_ease(AF_EASE_IN_OUT_SINE, 0.5f) - 0.5f) < 1e-4f);
    /* Back curve overshoots > 1 on OutBack */
    CHECK(af_ease(AF_EASE_OUT_BACK, 0.6f) > 1.0f);

    /* Frame-rate independence of exponential damping */
    float single = af_damp(0.0f, 10.0f, 5.0f, 0.1f);
    float multi = 0.0f;
    for (int i = 0; i < 10; ++i)
        multi = af_damp(multi, 10.0f, 5.0f, 0.01f);
    CHECK(fabsf(single - multi) < 1e-4f);

    /* Shortest-arc angle damping across +-PI seam */
    float ang = af_damp_angle(AF_PI - 0.1f, -AF_PI + 0.1f, 10.0f, 0.1f);
    CHECK(fabsf(af_wrap_angle(ang - AF_PI)) < 0.15f);

    /* Critically damped spring converges monotonically without overshoot */
    af_spring_float sf = af_spring_float_init(0.0f, 3.0f, 1.0f);
    for (int i = 0; i < 180; ++i) {
        af_spring_step_float(&sf, 5.0f, 1.0f / 60.0f);
        CHECK(sf.value <= 5.001f);
    }
    CHECK(fabsf(sf.value - 5.0f) < 1e-3f);

    /* Underdamped spring overshoots then settles */
    af_spring_float su = af_spring_float_init(0.0f, 3.0f, 0.25f);
    bool overshot = false;
    for (int i = 0; i < 300; ++i) {
        af_spring_step_float(&su, 5.0f, 1.0f / 60.0f);
        if (su.value > 5.2f)
            overshot = true;
    }
    CHECK(overshot && fabsf(su.value - 5.0f) < 0.05f);

    /* Vec3 spring */
    af_spring_vec3 sv = af_spring_vec3_init((af_vec3){0, 0, 0}, 4.0f, 1.0f);
    for (int i = 0; i < 120; ++i)
        af_spring_step_vec3(&sv, (af_vec3){1, -2, 3}, 1.0f / 60.0f);
    CHECK(af_vec3_distance(sv.value, (af_vec3){1, -2, 3}) < 1e-2f);

    puts("Afterlight easing: 31 curves, frame-rate-independent damping and springs passed.");
    return 0;
}
