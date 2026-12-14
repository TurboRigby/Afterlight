/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/texture_gen.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    af_color white = {1, 1, 1, 1}, black = {0, 0, 0, 1};
    af_texture_buffer chk = {0}, brk = {0}, fbm = {0}, wor = {0}, wood = {0}, nrm = {0}, mr = {0};

    CHECK(af_texgen_checker(64, 64, 4, white, black, &chk));
    CHECK(chk.rgba[0] == 255u && chk.rgba[(16u) * 4u] == 0u);

    CHECK(af_texgen_brick(64, 64, 4, 8, 0.1f, (af_color){0.7f, 0.25f, 0.2f, 1}, (af_color){0.8f, 0.8f, 0.8f, 1}, &brk));
    CHECK(af_texgen_fbm(64, 64, 4.0f, 4, 42u, black, white, &fbm));
    CHECK(af_texgen_worley(64, 64, 5.0f, 42u, black, white, &wor));
    CHECK(af_texgen_wood(64, 64, 8.0f, 0.12f, 42u, (af_color){0.7f, 0.5f, 0.3f, 1}, (af_color){0.3f, 0.18f, 0.08f, 1},
                         &wood));

    /* Sobel normal map from FBM height has positive tangent-space Z (>128) everywhere */
    CHECK(af_texgen_height_to_normal(fbm.rgba, 64, 64, 2.0f, true, &nrm));
    bool has_tilt = false;
    for (size_t i = 0; i < 64u * 64u; ++i) {
        CHECK(nrm.rgba[i * 4u + 2u] >= 128u);
        if (nrm.rgba[i * 4u] != 128u || nrm.rgba[i * 4u + 1u] != 128u)
            has_tilt = true;
    }
    CHECK(has_tilt);

    /* Metallic-roughness channel packing */
    unsigned char rough[16], metal[16];
    for (int i = 0; i < 16; ++i) {
        rough[i] = 180u;
        metal[i] = 40u;
    }
    CHECK(af_texgen_pack_metallic_roughness(rough, metal, 4, 4, &mr));
    CHECK(mr.rgba[1] == 180u && mr.rgba[2] == 40u && mr.rgba[3] == 255u);

    af_texture_buffer_free(&mr);
    af_texture_buffer_free(&nrm);
    af_texture_buffer_free(&wood);
    af_texture_buffer_free(&wor);
    af_texture_buffer_free(&fbm);
    af_texture_buffer_free(&brk);
    af_texture_buffer_free(&chk);
    puts("Afterlight texture_gen: checker, brick, FBM, Worley, wood, Sobel normal and MR packing passed.");
    return 0;
}
