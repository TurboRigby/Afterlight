/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "landscape_internal.h"
#include <afterlight/noise.h>
#include <afterlight/spline.h>
#include <math.h>
#include <stdlib.h>

static uint32_t grid_width(const af_landscape *ls) {
    return ls->chunk_count_x * AF_LANDSCAPE_CHUNK_QUADS + 1u;
}

static uint32_t grid_depth(const af_landscape *ls) {
    return ls->chunk_count_z * AF_LANDSCAPE_CHUNK_QUADS + 1u;
}

static float *extract_grid(const af_landscape *ls, uint32_t *out_w, uint32_t *out_d) {
    uint32_t w = grid_width(ls);
    uint32_t d = grid_depth(ls);
    float *grid = calloc((size_t)w * (size_t)d, sizeof(float));
    if (!grid)
        return NULL;
    for (uint32_t cz = 0; cz < ls->chunk_count_z; ++cz) {
        for (uint32_t cx = 0; cx < ls->chunk_count_x; ++cx) {
            const af_terrain_chunk *ch = &ls->chunks[cz * ls->chunk_count_x + cx];
            for (uint32_t lz = 0; lz < AF_LANDSCAPE_CHUNK_VERTICES; ++lz) {
                uint32_t gz = cz * AF_LANDSCAPE_CHUNK_QUADS + lz;
                for (uint32_t lx = 0; lx < AF_LANDSCAPE_CHUNK_VERTICES; ++lx) {
                    uint32_t gx = cx * AF_LANDSCAPE_CHUNK_QUADS + lx;
                    grid[(size_t)gz * w + gx] = ch->heights[lz * AF_LANDSCAPE_CHUNK_VERTICES + lx];
                }
            }
        }
    }
    *out_w = w;
    *out_d = d;
    return grid;
}

static void commit_grid(af_landscape *ls, const float *grid, uint32_t w) {
    for (uint32_t cz = 0; cz < ls->chunk_count_z; ++cz) {
        for (uint32_t cx = 0; cx < ls->chunk_count_x; ++cx) {
            af_terrain_chunk *ch = &ls->chunks[cz * ls->chunk_count_x + cx];
            float min_y = 1e30f, max_y = -1e30f;
            for (uint32_t lz = 0; lz < AF_LANDSCAPE_CHUNK_VERTICES; ++lz) {
                uint32_t gz = cz * AF_LANDSCAPE_CHUNK_QUADS + lz;
                for (uint32_t lx = 0; lx < AF_LANDSCAPE_CHUNK_VERTICES; ++lx) {
                    uint32_t gx = cx * AF_LANDSCAPE_CHUNK_QUADS + lx;
                    float h = grid[(size_t)gz * w + gx];
                    ch->heights[lz * AF_LANDSCAPE_CHUNK_VERTICES + lx] = h;
                    if (h < min_y)
                        min_y = h;
                    if (h > max_y)
                        max_y = h;
                }
            }
            ch->bounds_min.y = min_y;
            ch->bounds_max.y = max_y;
            ch->dirty_mesh = true;
        }
    }
    af_landscape_recompute_normals(ls, 0, 0, (int32_t)ls->chunk_count_x - 1, (int32_t)ls->chunk_count_z - 1);
    ls->modification_version++;
}

bool af_landscape_generate_fbm(af_landscape *ls, float frequency, float amplitude, int octaves, float lacunarity,
                               float gain, bool ridged, uint32_t seed) {
    if (!ls || !ls->chunks || !isfinite(frequency) || frequency <= 0.0f || !isfinite(amplitude) ||
        !isfinite(lacunarity) || lacunarity <= 0.0f || !isfinite(gain) || gain <= 0.0f)
        return false;
    if (!ls_make_unique(ls))
        return false;
    uint32_t w = 0, d = 0;
    float *grid = extract_grid(ls, &w, &d);
    if (!grid)
        return false;
    for (uint32_t gz = 0; gz < d; ++gz) {
        float wz = ls->origin.z + (float)gz * ls->vertex_spacing;
        for (uint32_t gx = 0; gx < w; ++gx) {
            float wx = ls->origin.x + (float)gx * ls->vertex_spacing;
            float n = ridged ? af_noise_ridged2(wx * frequency, wz * frequency, seed, octaves, lacunarity, gain)
                             : af_noise_fbm2(wx * frequency, wz * frequency, seed, octaves, lacunarity, gain);
            grid[(size_t)gz * w + gx] = n * amplitude;
        }
    }
    commit_grid(ls, grid, w);
    free(grid);
    return true;
}

bool af_landscape_erode_thermal(af_landscape *ls, uint32_t iterations, float talus_angle_rad, float rate) {
    if (!ls || !ls->chunks || iterations == 0u || !isfinite(talus_angle_rad) || talus_angle_rad <= 0.0f ||
        talus_angle_rad >= AF_PI * 0.49f || !isfinite(rate) || rate <= 0.0f)
        return false;
    if (!ls_make_unique(ls))
        return false;
    uint32_t w = 0, d = 0;
    float *grid = extract_grid(ls, &w, &d);
    float *delta = calloc((size_t)w * (size_t)d, sizeof(float));
    if (!grid || !delta) {
        free(grid);
        free(delta);
        return false;
    }
    float talus = tanf(talus_angle_rad) * ls->vertex_spacing;
    float clamped_rate = af_clamp(rate, 0.01f, 0.5f);
    static const int dx[4] = {-1, 1, 0, 0};
    static const int dz[4] = {0, 0, -1, 1};
    for (uint32_t it = 0; it < iterations; ++it) {
        for (size_t i = 0; i < (size_t)w * d; ++i)
            delta[i] = 0.0f;
        for (uint32_t z = 1; z + 1u < d; ++z) {
            for (uint32_t x = 1; x + 1u < w; ++x) {
                float h = grid[(size_t)z * w + x];
                float diffs[4] = {0};
                float max_diff = 0.0f;
                float sum_excess = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    float nh = grid[(size_t)(z + (uint32_t)dz[k]) * w + (x + (uint32_t)dx[k])];
                    float diff = h - nh;
                    if (diff > talus) {
                        diffs[k] = diff - talus;
                        sum_excess += diffs[k];
                        if (diff > max_diff)
                            max_diff = diff;
                    }
                }
                if (sum_excess > 0.0f) {
                    float move = clamped_rate * (max_diff - talus);
                    delta[(size_t)z * w + x] -= move;
                    for (int k = 0; k < 4; ++k) {
                        if (diffs[k] > 0.0f) {
                            delta[(size_t)(z + (uint32_t)dz[k]) * w + (x + (uint32_t)dx[k])] +=
                                move * (diffs[k] / sum_excess);
                        }
                    }
                }
            }
        }
        for (size_t i = 0; i < (size_t)w * d; ++i)
            grid[i] += delta[i];
    }
    commit_grid(ls, grid, w);
    free(grid);
    free(delta);
    return true;
}

static void sample_height_grad(const float *grid, uint32_t w, uint32_t d, float px, float pz, float *out_h,
                               float *out_gx, float *out_gz) {
    uint32_t ix = (uint32_t)af_clamp(floorf(px), 0.0f, (float)(w - 2u));
    uint32_t iz = (uint32_t)af_clamp(floorf(pz), 0.0f, (float)(d - 2u));
    float u = af_saturate(px - (float)ix);
    float v = af_saturate(pz - (float)iz);
    float h00 = grid[(size_t)iz * w + ix];
    float h10 = grid[(size_t)iz * w + ix + 1u];
    float h01 = grid[(size_t)(iz + 1u) * w + ix];
    float h11 = grid[(size_t)(iz + 1u) * w + ix + 1u];
    *out_gx = (h10 - h00) * (1.0f - v) + (h11 - h01) * v;
    *out_gz = (h01 - h00) * (1.0f - u) + (h11 - h10) * u;
    *out_h = af_lerp(af_lerp(h00, h10, u), af_lerp(h01, h11, u), v);
}

bool af_landscape_erode_hydraulic(af_landscape *ls, uint32_t droplets, float erosion_rate, float deposition_rate,
                                  float evaporation, uint32_t seed) {
    if (!ls || !ls->chunks || droplets == 0u || !isfinite(erosion_rate) || erosion_rate < 0.0f ||
        !isfinite(deposition_rate) || deposition_rate < 0.0f || !isfinite(evaporation) || evaporation < 0.0f)
        return false;
    if (!ls_make_unique(ls))
        return false;
    uint32_t w = 0, d = 0;
    float *grid = extract_grid(ls, &w, &d);
    if (!grid)
        return false;
    if (w < 4u || d < 4u) {
        free(grid);
        return false;
    }
    af_rng rng = af_rng_seed(seed ? (uint64_t)seed : 1337u);
    float erode = af_clamp(erosion_rate, 0.0f, 1.0f);
    float deposit = af_clamp(deposition_rate, 0.0f, 1.0f);
    float evap = af_clamp(evaporation, 0.001f, 0.5f);
    const float inertia = 0.05f;
    const float capacity_factor = 4.0f;
    const float min_slope = 0.01f;
    const float gravity = 4.0f;
    const uint32_t max_steps = 48u;

    for (uint32_t drop = 0; drop < droplets; ++drop) {
        float px = af_rng_range_float(&rng, 1.0f, (float)(w - 2u));
        float pz = af_rng_range_float(&rng, 1.0f, (float)(d - 2u));
        float dir_x = 0.0f, dir_z = 0.0f;
        float speed = 1.0f, water = 1.0f, sediment = 0.0f;

        for (uint32_t step = 0; step < max_steps; ++step) {
            float h_old, gx, gz;
            sample_height_grad(grid, w, d, px, pz, &h_old, &gx, &gz);
            dir_x = dir_x * inertia - gx * (1.0f - inertia);
            dir_z = dir_z * inertia - gz * (1.0f - inertia);
            float len = hypotf(dir_x, dir_z);
            if (len < 1e-6f) {
                float a = af_rng_float(&rng) * AF_TAU;
                dir_x = cosf(a);
                dir_z = sinf(a);
            } else {
                dir_x /= len;
                dir_z /= len;
            }
            float nx = px + dir_x;
            float nz = pz + dir_z;
            if (nx < 1.0f || nz < 1.0f || nx >= (float)(w - 2u) || nz >= (float)(d - 2u))
                break;

            float h_new, ngx, ngz;
            sample_height_grad(grid, w, d, nx, nz, &h_new, &ngx, &ngz);
            float dh = h_new - h_old;
            float cap = fmaxf(-dh, min_slope) * speed * water * capacity_factor;

            uint32_t ix = (uint32_t)floorf(px);
            uint32_t iz = (uint32_t)floorf(pz);
            float u = px - (float)ix;
            float v = pz - (float)iz;

            if (sediment > cap || dh > 0.0f) {
                float amount = dh > 0.0f ? fminf(dh, sediment) : (sediment - cap) * deposit;
                sediment -= amount;
                grid[(size_t)iz * w + ix] += amount * (1.0f - u) * (1.0f - v);
                grid[(size_t)iz * w + ix + 1u] += amount * u * (1.0f - v);
                grid[(size_t)(iz + 1u) * w + ix] += amount * (1.0f - u) * v;
                grid[(size_t)(iz + 1u) * w + ix + 1u] += amount * u * v;
            } else {
                float amount = fminf((cap - sediment) * erode, -dh);
                sediment += amount;
                grid[(size_t)iz * w + ix] -= amount * (1.0f - u) * (1.0f - v);
                grid[(size_t)iz * w + ix + 1u] -= amount * u * (1.0f - v);
                grid[(size_t)(iz + 1u) * w + ix] -= amount * (1.0f - u) * v;
                grid[(size_t)(iz + 1u) * w + ix + 1u] -= amount * u * v;
            }
            speed = sqrtf(fmaxf(0.01f, speed * speed + (-dh) * gravity));
            water *= (1.0f - evap);
            px = nx;
            pz = nz;
            if (water < 0.01f)
                break;
        }
    }
    commit_grid(ls, grid, w);
    free(grid);
    return true;
}

bool af_landscape_terrace(af_landscape *ls, float step_height, float sharpness) {
    if (!ls || !ls->chunks || !isfinite(step_height) || step_height <= 1e-4f || !isfinite(sharpness))
        return false;
    if (!ls_make_unique(ls))
        return false;
    uint32_t w = 0, d = 0;
    float *grid = extract_grid(ls, &w, &d);
    if (!grid)
        return false;
    float sharp = af_saturate(sharpness);
    for (size_t i = 0; i < (size_t)w * d; ++i) {
        float h = grid[i];
        float band = floorf(h / step_height);
        float frac = (h / step_height) - band;
        float stepped = (band + af_smoothstep(0.5f - 0.5f * (1.0f - sharp), 0.5f + 0.5f * (1.0f - sharp), frac)) *
                        step_height;
        grid[i] = af_lerp(h, stepped, sharp);
    }
    commit_grid(ls, grid, w);
    free(grid);
    return true;
}

bool af_landscape_carve_spline(af_landscape *ls, const af_spline *spline, float half_width, float bank_width,
                               float height_offset, int paint_layer) {
    if (!ls || !ls->chunks || !spline || !isfinite(half_width) || half_width <= 0.0f || !isfinite(bank_width) ||
        bank_width < 0.0f || !isfinite(height_offset) || paint_layer < -1 ||
        paint_layer >= (int)AF_LANDSCAPE_MAX_LAYERS)
        return false;
    float total_len = af_spline_length(spline);
    if (total_len <= 1e-4f)
        return false;
    if (!ls_make_unique(ls))
        return false;
    size_t sample_count = (size_t)ceilf(total_len / fmaxf(ls->vertex_spacing * 0.5f, 0.25f)) + 2u;
    if (sample_count > 4096u)
        sample_count = 4096u;
    af_vec3 *pts = malloc(sample_count * sizeof(af_vec3));
    if (!pts)
        return false;
    for (size_t i = 0; i < sample_count; ++i) {
        float dist = total_len * ((float)i / (float)(sample_count - 1u));
        pts[i] = af_spline_sample_distance(spline, dist, (af_vec3){0, 1, 0}).position;
    }
    float outer = half_width + bank_width;
    float outer_sq = outer * outer;
    uint32_t w = 0, d = 0;
    float *grid = extract_grid(ls, &w, &d);
    if (!grid) {
        free(pts);
        return false;
    }
    for (uint32_t gz = 0; gz < d; ++gz) {
        float wz = ls->origin.z + (float)gz * ls->vertex_spacing;
        for (uint32_t gx = 0; gx < w; ++gx) {
            float wx = ls->origin.x + (float)gx * ls->vertex_spacing;
            float best_d2 = outer_sq + 1.0f;
            float best_y = 0.0f;
            for (size_t i = 0; i + 1u < sample_count; ++i) {
                float ax = pts[i].x, az = pts[i].z;
                float bx = pts[i + 1u].x, bz = pts[i + 1u].z;
                float vx = bx - ax, vz = bz - az;
                float seg_len2 = vx * vx + vz * vz;
                float t = seg_len2 > 1e-10f ? af_saturate(((wx - ax) * vx + (wz - az) * vz) / seg_len2) : 0.0f;
                float px = ax + vx * t;
                float pz = az + vz * t;
                float d2 = (wx - px) * (wx - px) + (wz - pz) * (wz - pz);
                if (d2 < best_d2) {
                    best_d2 = d2;
                    best_y = af_lerp(pts[i].y, pts[i + 1u].y, t);
                }
            }
            if (best_d2 <= outer_sq) {
                float dist = sqrtf(best_d2);
                float blend = 1.0f;
                if (dist > half_width && bank_width > 1e-5f)
                    blend = 1.0f - af_smoothstep(half_width, outer, dist);
                float target_h = best_y + height_offset;
                grid[(size_t)gz * w + gx] = af_lerp(grid[(size_t)gz * w + gx], target_h, blend);
            }
        }
    }
    commit_grid(ls, grid, w);
    free(grid);
    if (paint_layer >= 0) {
        size_t paint_step = sample_count > 128u ? (sample_count / 128u) : 1u;
        for (size_t i = 0; i < sample_count; i += paint_step) {
            af_landscape_paint_layer(ls, pts[i], half_width + bank_width * 0.5f, (size_t)paint_layer, 0.9f,
                                     AF_FALLOFF_SMOOTH);
        }
    }
    free(pts);
    return true;
}
