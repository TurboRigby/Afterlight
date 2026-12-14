/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/noise.h>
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
    /* Deterministic PRNG repeatability & bounds */
    af_rng r1 = af_rng_seed(42u);
    af_rng r2 = af_rng_seed(42u);
    af_rng r3 = af_rng_seed(99u);
    for (int i = 0; i < 64; ++i)
        CHECK(af_rng_u64(&r1) == af_rng_u64(&r2));
    CHECK(af_rng_u64(&r1) != af_rng_u64(&r3));

    double mean = 0.0;
    for (int i = 0; i < 1000; ++i) {
        float f = af_rng_float(&r1);
        CHECK(f >= 0.0f && f < 1.0f);
        mean += f;
        int32_t v = af_rng_range_int(&r1, -5, 7);
        CHECK(v >= -5 && v <= 7);
        af_vec2 d = af_rng_unit_disk(&r1);
        CHECK(af_vec2_length(d) <= 1.0001f);
        af_vec3 s = af_rng_unit_sphere(&r1);
        CHECK(fabsf(af_vec3_length(s) - 1.0f) < 1e-4f);
        CHECK(isfinite(af_rng_gaussian(&r1)));
    }
    mean /= 1000.0;
    CHECK(mean > 0.4 && mean < 0.6);

    /* Procedural noise bounds, continuity & determinism */
    for (int i = 0; i < 100; ++i) {
        float x = (float)i * 0.13f - 5.0f;
        float y = (float)i * 0.17f + 2.0f;
        float z = (float)i * 0.11f - 1.0f;
        float v2 = af_noise_value2(x, y, 7u);
        float v3 = af_noise_value3(x, y, z, 7u);
        float p2 = af_noise_perlin2(x, y, 7u);
        float p3 = af_noise_perlin3(x, y, z, 7u);
        float f2 = af_noise_fbm2(x, y, 7u, 5, 2.0f, 0.5f);
        float f3 = af_noise_fbm3(x, y, z, 7u, 4, 2.0f, 0.5f);
        float rg = af_noise_ridged2(x, y, 7u, 4, 2.0f, 0.5f);
        float w2 = 0.0f;
        float w1 = af_noise_worley2(x, y, 7u, &w2);
        CHECK(v2 >= 0.0f && v2 <= 1.0f);
        CHECK(v3 >= 0.0f && v3 <= 1.0f);
        CHECK(p2 >= -1.0f && p2 <= 1.0f);
        CHECK(p3 >= -1.0f && p3 <= 1.0f);
        CHECK(f2 >= -1.0f && f2 <= 1.0f);
        CHECK(f3 >= -1.0f && f3 <= 1.0f);
        CHECK(rg >= 0.0f && rg <= 1.0f);
        CHECK(w1 >= 0.0f && w2 >= w1);
    }
    CHECK(af_noise_perlin2(1.25f, 2.5f, 123u) == af_noise_perlin2(1.25f, 2.5f, 123u));
    CHECK(fabsf(af_noise_perlin2(1.25f, 2.5f, 123u) - af_noise_perlin2(1.251f, 2.5f, 123u)) < 0.05f);

    puts("Afterlight noise: Xoshiro256** PRNG, value/Perlin/FBM/ridged/Worley noise passed.");
    return 0;
}
