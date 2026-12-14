/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/scene_audit.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    af_scene *s = af_scene_create();
    CHECK(af_scene_set_asset(s, "hero_mesh", AF_ASSET_MESH, "assets/hero.glb"));
    CHECK(af_scene_set_asset(s, "hero_tex", AF_ASSET_TEXTURE, "assets/hero.png"));
    CHECK(af_scene_set_asset(s, "orphan_tex", AF_ASSET_TEXTURE, "assets/unused.png"));

    af_object_id a = af_scene_add_object(s, "Hero", "hero_mesh");
    af_material mat = af_material_default();
    snprintf(mat.texture, sizeof(mat.texture), "%s", "hero_tex");
    snprintf(mat.normal_map, sizeof(mat.normal_map), "%s", "missing_nrm");
    CHECK(af_scene_set_object_material(s, a, mat));

    af_object_id b = af_scene_add_object(s, "Hero", "unregistered_prop");
    af_transform t = af_transform_identity();
    t.scale = (af_vec3){1, 0, 1};
    CHECK(af_scene_set_object_transform(s, b, t));

    af_scene_audit_issue issues[16] = {0};
    af_scene_audit_summary sum = {0};
    size_t total = af_scene_audit(s, true, issues, 16, &sum);
    CHECK(total == 5); /* missing normal_map, missing mesh asset, degenerate scale, duplicate name, unused asset */
    CHECK(sum.errors == 2 && sum.warnings == 2 && sum.unused_assets == 1);

    /* Prune unused removes orphan_tex and keeps hero_mesh + hero_tex */
    CHECK(af_scene_prune_unused_assets(s) == 1);
    CHECK(af_scene_find_asset(s, "orphan_tex") == NULL);
    CHECK(af_scene_find_asset(s, "hero_tex") != NULL);
    CHECK(af_scene_find_asset(s, "hero_mesh") != NULL);

    /* Re-audit has zero unused assets */
    af_scene_audit(s, true, issues, 16, &sum);
    CHECK(sum.unused_assets == 0);

    af_scene_destroy(s);
    puts("Afterlight scene_audit: missing refs, degenerate scale, duplicate names and pruning passed.");
    return 0;
}
