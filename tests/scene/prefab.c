/* SPDX-License-Identifier: MPL-2.0 */
#include <afterlight/prefab.h>
#include <afterlight/spline.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "Prefab %d: %s\n", __LINE__, #x);                                                          \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)
int main(void) {
    af_scene *s = af_scene_create();
    af_object_id root = af_scene_add_object(s, "Root", "__node"), child = af_scene_add_object(s, "Child", "cube");
    CHECK(af_scene_set_parent(s, child, root));
    af_gameplay_component g = af_gameplay_component_default();
    g.player.spawn = child;
    CHECK(af_scene_set_object_gameplay(s, root, g));
    af_scene_error e;
    CHECK(af_prefab_save(s, root, NULL, "test.afterlight.prefab", &e));
    af_transform t = af_transform_identity();
    t.position.x = 5;
    af_object_id first, second;
    CHECK(af_prefab_instantiate(s, "test.afterlight.prefab", 0, t, &first, &e) &&
          af_prefab_instantiate(s, "test.afterlight.prefab", 0, t, &second, &e));
    CHECK(first != second && af_scene_object_count(s) == 6);
    const af_scene_object *o = af_scene_get_object(s, first);
    CHECK(o->gameplay.player.spawn != child && af_scene_get_object(s, o->gameplay.player.spawn)->parent == first);
    CHECK(af_scene_set_object_visible(s, first, false) && af_scene_get_object(s, second)->visible);
    size_t count = af_scene_object_count(s);
    CHECK(!af_prefab_instantiate(s, "missing.prefab", 0, t, &first, &e) && af_scene_object_count(s) == count);

    /* Batch grid, spline and scatter prefab spawning */
    af_object_id batch[16] = {0};
    size_t grid_n = af_prefab_spawn_grid(s, "test.afterlight.prefab", 0, (af_vec3){0, 0, 0}, 2, 3, 2.0f, 3.0f, batch,
                                         16, &e);
    CHECK(grid_n == 6);
    CHECK(fabsf(af_scene_get_object(s, batch[5])->transform.position.x - 2.0f) < 1e-4f);
    CHECK(fabsf(af_scene_get_object(s, batch[5])->transform.position.z - 6.0f) < 1e-4f);

    af_vec3 sp_pts[] = {{0, 0, 0}, {5, 0, 0}, {10, 0, 0}};
    af_spline *sp = af_spline_create(sp_pts, 3, false, 0.0f);
    CHECK(sp != NULL);
    size_t sp_n = af_prefab_spawn_along_spline(s, "test.afterlight.prefab", 0, sp, 5.0f, true, batch, 16, &e);
    CHECK(sp_n == 3);
    CHECK(fabsf(af_scene_get_object(s, batch[1])->transform.position.x - 5.0f) < 0.05f);
    af_spline_destroy(sp);

    size_t sc_n = af_prefab_spawn_scatter(s, "test.afterlight.prefab", 0, (af_vec3){10, 0, 10}, 4.0f, 5, 0.8f, 1.2f, 42u,
                                          batch, 16, &e);
    CHECK(sc_n == 5);
    for (size_t i = 0; i < sc_n; ++i) {
        const af_scene_object *so = af_scene_get_object(s, batch[i]);
        CHECK(af_vec3_distance(so->transform.position, (af_vec3){10, 0, 10}) <= 4.001f);
        CHECK(so->transform.scale.x >= 0.8f && so->transform.scale.x <= 1.2f);
    }

    remove("test.afterlight.prefab");
    af_scene_destroy(s);
    puts("Prefabs: hierarchy, remapping, overrides, grid/spline/scatter batch spawning passed.");
    return 0;
}
