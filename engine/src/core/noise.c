/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/noise.h>
#include <math.h>

static uint64_t splitmix64(uint64_t *x) {
    uint64_t z = (*x += UINT64_C(0x9e3779b97f4a7c15));
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}

static uint64_t rotl64(uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

af_rng af_rng_seed(uint64_t seed) {
    af_rng rng;
    uint64_t s = seed;
    for (int i = 0; i < 4; ++i)
        rng.state[i] = splitmix64(&s);
    return rng;
}

uint64_t af_rng_u64(af_rng *rng) {
    if (!rng)
        return 0;
    uint64_t *s = rng->state;
    if ((s[0] | s[1] | s[2] | s[3]) == 0)
        *rng = af_rng_seed(UINT64_C(0x123456789abcdef));
    uint64_t result = rotl64(s[1] * 5u, 7) * 9u;
    uint64_t t = s[1] << 17;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl64(s[3], 45);
    return result;
}

uint32_t af_rng_u32(af_rng *rng) {
    return (uint32_t)(af_rng_u64(rng) >> 32);
}

float af_rng_float(af_rng *rng) {
    /* 24 bits of mantissa precision in [0, 1). */
    return (float)(af_rng_u64(rng) >> 40) * (1.0f / 16777216.0f);
}

float af_rng_range_float(af_rng *rng, float min_val, float max_val) {
    return min_val + (max_val - min_val) * af_rng_float(rng);
}

int32_t af_rng_range_int(af_rng *rng, int32_t min_val, int32_t max_val) {
    if (max_val <= min_val)
        return min_val;
    uint64_t span = (uint64_t)((int64_t)max_val - (int64_t)min_val) + 1u;
    return (int32_t)((int64_t)min_val + (int64_t)(af_rng_u64(rng) % span));
}

bool af_rng_bool(af_rng *rng, float probability) {
    return af_rng_float(rng) < af_saturate(probability);
}

float af_rng_gaussian(af_rng *rng) {
    float u1 = fmaxf(af_rng_float(rng), 1e-7f);
    float u2 = af_rng_float(rng);
    return sqrtf(-2.0f * logf(u1)) * cosf(AF_TAU * u2);
}

af_vec2 af_rng_unit_disk(af_rng *rng) {
    float r = sqrtf(af_rng_float(rng));
    float theta = AF_TAU * af_rng_float(rng);
    return (af_vec2){r * cosf(theta), r * sinf(theta)};
}

af_vec3 af_rng_unit_sphere(af_rng *rng) {
    float z = af_rng_range_float(rng, -1.0f, 1.0f);
    float theta = AF_TAU * af_rng_float(rng);
    float r = sqrtf(fmaxf(0.0f, 1.0f - z * z));
    return (af_vec3){r * cosf(theta), r * sinf(theta), z};
}

static uint32_t hash3(int32_t x, int32_t y, int32_t z, uint32_t seed) {
    uint32_t h = seed ^ (uint32_t)x * 0x27d4eb2du;
    h = (h ^ (h >> 15)) * 0x85ebca6bu;
    h ^= (uint32_t)y * 0x165667b1u;
    h = (h ^ (h >> 13)) * 0xc2b2ae35u;
    h ^= (uint32_t)z * 0x9e3779b1u;
    h ^= h >> 16;
    return h;
}

static float fade(float t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static float hash_unit(uint32_t h) {
    return (float)(h >> 8) * (1.0f / 16777216.0f);
}

float af_noise_value2(float x, float y, uint32_t seed) {
    int32_t ix = (int32_t)floorf(x);
    int32_t iy = (int32_t)floorf(y);
    float fx = x - (float)ix;
    float fy = y - (float)iy;
    float u = fade(fx);
    float v = fade(fy);
    float a = hash_unit(hash3(ix, iy, 0, seed));
    float b = hash_unit(hash3(ix + 1, iy, 0, seed));
    float c = hash_unit(hash3(ix, iy + 1, 0, seed));
    float d = hash_unit(hash3(ix + 1, iy + 1, 0, seed));
    return af_lerp(af_lerp(a, b, u), af_lerp(c, d, u), v);
}

float af_noise_value3(float x, float y, float z, uint32_t seed) {
    int32_t ix = (int32_t)floorf(x);
    int32_t iy = (int32_t)floorf(y);
    int32_t iz = (int32_t)floorf(z);
    float u = fade(x - (float)ix);
    float v = fade(y - (float)iy);
    float w = fade(z - (float)iz);
    float c000 = hash_unit(hash3(ix, iy, iz, seed));
    float c100 = hash_unit(hash3(ix + 1, iy, iz, seed));
    float c010 = hash_unit(hash3(ix, iy + 1, iz, seed));
    float c110 = hash_unit(hash3(ix + 1, iy + 1, iz, seed));
    float c001 = hash_unit(hash3(ix, iy, iz + 1, seed));
    float c101 = hash_unit(hash3(ix + 1, iy, iz + 1, seed));
    float c011 = hash_unit(hash3(ix, iy + 1, iz + 1, seed));
    float c111 = hash_unit(hash3(ix + 1, iy + 1, iz + 1, seed));
    float x00 = af_lerp(c000, c100, u);
    float x10 = af_lerp(c010, c110, u);
    float x01 = af_lerp(c001, c101, u);
    float x11 = af_lerp(c011, c111, u);
    return af_lerp(af_lerp(x00, x10, v), af_lerp(x01, x11, v), w);
}

static float grad2(uint32_t h, float dx, float dy) {
    static const float gx[8] = {1, -1, 1, -1, 1, -1, 0, 0};
    static const float gy[8] = {1, 1, -1, -1, 0, 0, 1, -1};
    uint32_t idx = h & 7u;
    return gx[idx] * dx + gy[idx] * dy;
}

static float grad3(uint32_t h, float dx, float dy, float dz) {
    uint32_t b = h & 15u;
    float u = b < 8u ? dx : dy;
    float v = b < 4u ? dy : (b == 12u || b == 14u ? dx : dz);
    return ((b & 1u) ? -u : u) + ((b & 2u) ? -v : v);
}

float af_noise_perlin2(float x, float y, uint32_t seed) {
    int32_t ix = (int32_t)floorf(x);
    int32_t iy = (int32_t)floorf(y);
    float fx = x - (float)ix;
    float fy = y - (float)iy;
    float u = fade(fx);
    float v = fade(fy);
    float n00 = grad2(hash3(ix, iy, 0, seed), fx, fy);
    float n10 = grad2(hash3(ix + 1, iy, 0, seed), fx - 1.0f, fy);
    float n01 = grad2(hash3(ix, iy + 1, 0, seed), fx, fy - 1.0f);
    float n11 = grad2(hash3(ix + 1, iy + 1, 0, seed), fx - 1.0f, fy - 1.0f);
    return af_clamp(af_lerp(af_lerp(n00, n10, u), af_lerp(n01, n11, u), v), -1.0f, 1.0f);
}

float af_noise_perlin3(float x, float y, float z, uint32_t seed) {
    int32_t ix = (int32_t)floorf(x);
    int32_t iy = (int32_t)floorf(y);
    int32_t iz = (int32_t)floorf(z);
    float fx = x - (float)ix;
    float fy = y - (float)iy;
    float fz = z - (float)iz;
    float u = fade(fx);
    float v = fade(fy);
    float w = fade(fz);
    float n000 = grad3(hash3(ix, iy, iz, seed), fx, fy, fz);
    float n100 = grad3(hash3(ix + 1, iy, iz, seed), fx - 1.0f, fy, fz);
    float n010 = grad3(hash3(ix, iy + 1, iz, seed), fx, fy - 1.0f, fz);
    float n110 = grad3(hash3(ix + 1, iy + 1, iz, seed), fx - 1.0f, fy - 1.0f, fz);
    float n001 = grad3(hash3(ix, iy, iz + 1, seed), fx, fy, fz - 1.0f);
    float n101 = grad3(hash3(ix + 1, iy, iz + 1, seed), fx - 1.0f, fy, fz - 1.0f);
    float n011 = grad3(hash3(ix, iy + 1, iz + 1, seed), fx, fy - 1.0f, fz - 1.0f);
    float n111 = grad3(hash3(ix + 1, iy + 1, iz + 1, seed), fx - 1.0f, fy - 1.0f, fz - 1.0f);
    float x00 = af_lerp(n000, n100, u);
    float x10 = af_lerp(n010, n110, u);
    float x01 = af_lerp(n001, n101, u);
    float x11 = af_lerp(n011, n111, u);
    return af_clamp(af_lerp(af_lerp(x00, x10, v), af_lerp(x01, x11, v), w), -1.0f, 1.0f);
}

float af_noise_fbm2(float x, float y, uint32_t seed, int octaves, float lacunarity, float gain) {
    if (octaves < 1)
        octaves = 1;
    if (octaves > 16)
        octaves = 16;
    float sum = 0.0f, amp = 1.0f, norm = 0.0f, freq = 1.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * af_noise_perlin2(x * freq, y * freq, seed + (uint32_t)i * 1013u);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

float af_noise_fbm3(float x, float y, float z, uint32_t seed, int octaves, float lacunarity, float gain) {
    if (octaves < 1)
        octaves = 1;
    if (octaves > 16)
        octaves = 16;
    float sum = 0.0f, amp = 1.0f, norm = 0.0f, freq = 1.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * af_noise_perlin3(x * freq, y * freq, z * freq, seed + (uint32_t)i * 1013u);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

float af_noise_ridged2(float x, float y, uint32_t seed, int octaves, float lacunarity, float gain) {
    if (octaves < 1)
        octaves = 1;
    if (octaves > 16)
        octaves = 16;
    float sum = 0.0f, amp = 1.0f, norm = 0.0f, freq = 1.0f;
    for (int i = 0; i < octaves; ++i) {
        float n = 1.0f - fabsf(af_noise_perlin2(x * freq, y * freq, seed + (uint32_t)i * 2027u));
        sum += amp * (n * n);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

float af_noise_worley2(float x, float y, uint32_t seed, float *out_f2) {
    int32_t ix = (int32_t)floorf(x);
    int32_t iy = (int32_t)floorf(y);
    float f1 = 1e9f, f2 = 1e9f;
    for (int32_t dy = -1; dy <= 1; ++dy) {
        for (int32_t dx = -1; dx <= 1; ++dx) {
            int32_t cx = ix + dx;
            int32_t cy = iy + dy;
            uint32_t h1 = hash3(cx, cy, 17, seed);
            uint32_t h2 = hash3(cx, cy, 53, seed);
            float px = (float)cx + hash_unit(h1);
            float py = (float)cy + hash_unit(h2);
            float dist = hypotf(px - x, py - y);
            if (dist < f1) {
                f2 = f1;
                f1 = dist;
            } else if (dist < f2) {
                f2 = dist;
            }
        }
    }
    if (out_f2)
        *out_f2 = f2;
    return f1;
}
