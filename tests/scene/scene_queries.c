/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/scene.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    af_scene *s = af_scene_create();
    CHECK(s != NULL);
    af_object_id root = af_scene_add_object(s, "Tower", "cube");
    af_object_id c1 = af_scene_add_object(s, "Beacon", "sphere");
    af_object_id c2 = af_scene_add_object(s, "Crate", "cube");
    CHECK(af_scene_set_parent(s, c1, root) && af_scene_set_parent(s, c2, root));
    af_transform rt = af_transform_identity();
    rt.position = (af_vec3){10, 2, -4};
    af_transform ct = af_transform_identity();
    ct.position = (af_vec3){0, 5, 0};
    CHECK(af_scene_set_object_transform(s, root, rt));
    CHECK(af_scene_set_object_transform(s, c1, ct));

    CHECK(af_scene_set_object_tag(s, c1, "interactable"));
    CHECK(af_scene_set_object_tag(s, c2, "interactable"));
    CHECK(!af_scene_set_object_tag(s, c1, "this_tag_name_is_way_too_long_for_32_bytes_limit"));

    CHECK(af_scene_find_by_name(s, "Beacon") == c1);
    CHECK(af_scene_find_by_name(s, "Missing") == AF_OBJECT_NONE);

    af_object_id tagged[4] = {0};
    CHECK(af_scene_find_by_tag(s, "interactable", tagged, 4) == 2);
    CHECK(tagged[0] == c1 && tagged[1] == c2);
    CHECK(af_scene_find_by_tag(s, "interactable", tagged, 1) == 2);

    af_object_id kids[4] = {0};
    CHECK(af_scene_find_children(s, root, kids, 4) == 2);
    CHECK(af_scene_find_children(s, AF_OBJECT_NONE, kids, 4) == 1 && kids[0] == root);

    af_vec3 wp = {0};
    CHECK(af_scene_world_position(s, c1, &wp));
    CHECK(fabsf(wp.x - 10.0f) < 1e-4f && fabsf(wp.y - 7.0f) < 1e-4f && fabsf(wp.z + 4.0f) < 1e-4f);

    /* Persist and reload tags in v30 JSON */
    af_scene_error err = {0};
    CHECK(af_scene_save(s, "scene-queries-test.json", &err));
    af_scene *loaded = af_scene_load("scene-queries-test.json", &err);
    CHECK(loaded != NULL);
    CHECK(strcmp(af_scene_get_object(loaded, c1)->tag, "interactable") == 0);
    CHECK(af_scene_get_object(loaded, root)->tag[0] == '\0');
    CHECK(af_scene_find_by_tag(loaded, "interactable", tagged, 4) == 2);

    /* Clearing a tag works */
    CHECK(af_scene_set_object_tag(loaded, c1, ""));
    CHECK(af_scene_find_by_tag(loaded, "interactable", tagged, 4) == 1);

    /* Single object and full hierarchy deep duplication */
    af_object_id dup_single = af_scene_duplicate_object(s, c2);
    CHECK(dup_single != AF_OBJECT_NONE && dup_single != c2);
    CHECK(af_scene_get_object(s, dup_single)->parent == root);
    CHECK(strcmp(af_scene_get_object(s, dup_single)->tag, "interactable") == 0);

    size_t before_count = af_scene_object_count(s);
    af_object_id dup_tree = af_scene_duplicate_hierarchy(s, root);
    CHECK(dup_tree != AF_OBJECT_NONE && dup_tree != root);
    /* root + c1 + c2 + dup_single = 4 objects duplicated */
    CHECK(af_scene_object_count(s) == before_count + 4u);
    af_object_id dup_kids[8] = {0};
    CHECK(af_scene_find_children(s, dup_tree, dup_kids, 8) == 3u);
    CHECK(af_scene_is_descendant(s, dup_kids[0], dup_tree));
    CHECK(!af_scene_is_descendant(s, dup_kids[0], root));

    /* Layer masks and radius queries + v30 persistence */
    CHECK(af_scene_set_object_layer_mask(s, root, 1u << 2));
    CHECK(af_scene_set_object_layer_mask(s, c1, (1u << 2) | (1u << 4)));
    af_object_id layered[8] = {0};
    CHECK(af_scene_find_by_layer(s, 1u << 4, layered, 8) >= 1u);
    CHECK(af_scene_find_in_radius(s, (af_vec3){10, 7, -4}, 2.0f, 1u << 4, layered, 8) >= 1u && layered[0] == c1);
    CHECK(af_scene_save(s, "scene-queries-test.json", &err));
    af_scene *reloaded = af_scene_load("scene-queries-test.json", &err);
    CHECK(reloaded != NULL);
    CHECK(af_scene_get_object(reloaded, root)->layer_mask == (1u << 2));
    CHECK(af_scene_get_object(reloaded, c1)->layer_mask == ((1u << 2) | (1u << 4)));
    CHECK(af_scene_get_object(reloaded, c2)->layer_mask == UINT32_MAX);
    af_scene_destroy(reloaded);

    remove("scene-queries-test.json");
    af_scene_destroy(loaded);
    af_scene_destroy(s);
    puts("Afterlight scene_queries: tags, find_by_name/tag/children, world_position and v30 JSON passed.");
    return 0;
}
