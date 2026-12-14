/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_NOISE_H
#define AFTERLIGHT_NOISE_H

#include <stdbool.h>
#include <stdint.h>
#include <afterlight/math.h>

/* Deterministic Xoshiro256** PRNG initialized via SplitMix64. */
typedef struct af_rng {
    uint64_t state[4];
} af_rng;

af_rng af_rng_seed(uint64_t seed);
uint64_t af_rng_u64(af_rng *rng);
uint32_t af_rng_u32(af_rng *rng);
/* Uniform float in [0, 1). */
float af_rng_float(af_rng *rng);
float af_rng_range_float(af_rng *rng, float min_val, float max_val);
/* Inclusive integer range [min_val, max_val]. */
int32_t af_rng_range_int(af_rng *rng, int32_t min_val, int32_t max_val);
bool af_rng_bool(af_rng *rng, float probability);
/* Standard normal sample (mean 0, stddev 1) via Box-Muller. */
float af_rng_gaussian(af_rng *rng);
af_vec2 af_rng_unit_disk(af_rng *rng);
af_vec3 af_rng_unit_sphere(af_rng *rng);

/* Seeded deterministic procedural noise in [-1, 1] (or [0, 1] for value/Worley). */
float af_noise_value2(float x, float y, uint32_t seed);
float af_noise_value3(float x, float y, float z, uint32_t seed);
float af_noise_perlin2(float x, float y, uint32_t seed);
float af_noise_perlin3(float x, float y, float z, uint32_t seed);
float af_noise_fbm2(float x, float y, uint32_t seed, int octaves, float lacunarity, float gain);
float af_noise_fbm3(float x, float y, float z, uint32_t seed, int octaves, float lacunarity, float gain);
float af_noise_ridged2(float x, float y, uint32_t seed, int octaves, float lacunarity, float gain);
/* Worley cellular noise returning F1 nearest distance (and optional F2 second-nearest). */
float af_noise_worley2(float x, float y, uint32_t seed, float *out_f2);

#endif
