/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/landscape.h>
#include <afterlight/spline.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static double average_height(const af_landscape *ls) {
    double sum = 0.0;
    size_t n = 0;
    for (size_t c = 0; c < ls->chunk_count; ++c) {
        for (size_t i = 0; i < AF_LANDSCAPE_CHUNK_VERTICES * AF_LANDSCAPE_CHUNK_VERTICES; ++i) {
            sum += ls->chunks[c].heights[i];
            n++;
        }
    }
    return n ? sum / (double)n : 0.0;
}

int main(void) {
    af_landscape *ls = af_landscape_create(2, 2, 1.0f);
    CHECK(ls != NULL);

    /* FBM synthesis creates non-flat terrain */
    CHECK(af_landscape_generate_fbm(ls, 0.08f, 12.0f, 4, 2.0f, 0.5f, false, 42u));
    float h_center = af_landscape_get_height(ls, 16.0f, 16.0f);
    CHECK(isfinite(h_center));
    double avg_before_thermal = average_height(ls);

    /* Thermal erosion preserves interior mass and stays finite */
    CHECK(af_landscape_erode_thermal(ls, 15, af_deg_to_rad(30.0f), 0.3f));
    double avg_after_thermal = average_height(ls);
    CHECK(fabs(avg_after_thermal - avg_before_thermal) < 0.25);

    /* Hydraulic erosion modifies terrain deterministically */
    uint64_t ver_before = ls->modification_version;
    CHECK(af_landscape_erode_hydraulic(ls, 400, 0.3f, 0.3f, 0.02f, 123u));
    CHECK(ls->modification_version == ver_before + 1u);

    /* Ridged + terracing */
    CHECK(af_landscape_generate_fbm(ls, 0.06f, 10.0f, 4, 2.0f, 0.5f, true, 7u));
    CHECK(af_landscape_terrace(ls, 2.0f, 0.85f));
    af_vec3 nrm = {0};
    CHECK(af_landscape_get_normal(ls, 16.0f, 16.0f, &nrm) && fabsf(af_vec3_length(nrm) - 1.0f) < 1e-3f);

    /* Spline river channel carving + sand layer painting */
    af_vec3 path_pts[] = {{4.0f, 3.0f, 16.0f}, {16.0f, 3.0f, 16.0f}, {28.0f, 3.0f, 16.0f}};
    af_spline *river = af_spline_create(path_pts, 3, false, 0.0f);
    CHECK(river != NULL);
    CHECK(af_landscape_carve_spline(ls, river, 2.0f, 3.0f, -1.5f, 2));
    float bed_h = af_landscape_get_height(ls, 16.0f, 16.0f);
    CHECK(fabsf(bed_h - 1.5f) < 0.1f);
    float weights[4] = {0};
    CHECK(af_landscape_get_layer_weights(ls, 16.0f, 16.0f, weights) && weights[2] > 0.5f);
    af_spline_destroy(river);

    af_landscape_destroy(ls);
    puts("Afterlight landscape_erosion: FBM, erosion, terracing and spline carving passed.");
    return 0;
}
