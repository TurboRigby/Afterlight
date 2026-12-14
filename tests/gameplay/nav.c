/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/nav.h>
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
    /* 10x10 grid with a vertical wall leaving a gap at z=8 */
    af_nav_grid *grid = af_nav_grid_create(10, 10, 1.0f, (af_vec3){0, 0, 0});
    CHECK(grid != NULL);
    for (uint32_t z = 0; z < 8; ++z)
        CHECK(af_nav_grid_set_cell(grid, 5, z, false, 1.0f, 0.0f));

    af_vec3 path[64] = {0};
    size_t raw_n = af_nav_grid_find_path(grid, (af_vec3){1.5f, 0, 1.5f}, (af_vec3){8.5f, 0, 1.5f}, true, false, path, 64);
    CHECK(raw_n > 8);
    CHECK(fabsf(path[0].x - 1.5f) < 1e-3f && fabsf(path[raw_n - 1u].x - 8.5f) < 1e-3f);

    /* Smoothed path removes collinear intermediate points */
    size_t smooth_n =
        af_nav_grid_find_path(grid, (af_vec3){1.5f, 0, 1.5f}, (af_vec3){8.5f, 0, 1.5f}, true, true, path, 64);
    CHECK(smooth_n >= 3 && smooth_n < raw_n);

    /* Complete wall blocks path cleanly */
    CHECK(af_nav_grid_set_cell(grid, 5, 8, false, 1.0f, 0.0f));
    CHECK(af_nav_grid_set_cell(grid, 5, 9, false, 1.0f, 0.0f));
    CHECK(af_nav_grid_find_path(grid, (af_vec3){1.5f, 0, 1.5f}, (af_vec3){8.5f, 0, 1.5f}, true, true, path, 64) == 0u);

    /* Landscape baking */
    af_landscape *ls = af_landscape_create(1, 1, 1.0f);
    CHECK(af_nav_grid_bake_landscape(grid, ls, af_deg_to_rad(35.0f)));
    CHECK(af_nav_grid_is_walkable(grid, 5, 5));
    af_landscape_destroy(ls);
    af_nav_grid_destroy(grid);

    /* Weighted 3D waypoint graph A* */
    af_nav_graph *graph = af_nav_graph_create(8);
    size_t n0 = af_nav_graph_add_node(graph, (af_vec3){0, 0, 0});
    size_t n1 = af_nav_graph_add_node(graph, (af_vec3){5, 0, 0});  /* expensive shortcut */
    size_t n2 = af_nav_graph_add_node(graph, (af_vec3){5, 0, 3});  /* cheap detour */
    size_t n3 = af_nav_graph_add_node(graph, (af_vec3){10, 0, 0}); /* goal */
    CHECK(af_nav_graph_connect(graph, n0, n1, 10.0f, true));
    CHECK(af_nav_graph_connect(graph, n1, n3, 10.0f, true));
    CHECK(af_nav_graph_connect(graph, n0, n2, 1.0f, true));
    CHECK(af_nav_graph_connect(graph, n2, n3, 1.0f, true));
    CHECK(af_nav_graph_nearest_node(graph, (af_vec3){4.9f, 0, 2.9f}) == n2);

    size_t nodes[8] = {0};
    size_t gn = af_nav_graph_find_path(graph, n0, n3, nodes, 8);
    CHECK(gn == 3 && nodes[0] == n0 && nodes[1] == n2 && nodes[2] == n3);
    af_nav_graph_destroy(graph);

    puts("Afterlight nav: grid A*, smoothing, landscape baking and 3D waypoint graph A* passed.");
    return 0;
}
