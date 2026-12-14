/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_NAV_H
#define AFTERLIGHT_NAV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/math.h>
#include <afterlight/landscape.h>

typedef struct af_nav_grid af_nav_grid;
typedef struct af_nav_graph af_nav_graph;

/* Height-aware 2D XZ navigation grid with A* and line-of-sight path smoothing. */
af_nav_grid *af_nav_grid_create(uint32_t width, uint32_t height, float cell_size, af_vec3 origin);
void af_nav_grid_destroy(af_nav_grid *grid);
bool af_nav_grid_set_cell(af_nav_grid *grid, uint32_t x, uint32_t z, bool walkable, float cost, float y_height);
bool af_nav_grid_is_walkable(const af_nav_grid *grid, uint32_t x, uint32_t z);
bool af_nav_grid_bake_landscape(af_nav_grid *grid, const af_landscape *landscape, float max_slope_rad);
/* Returns total path waypoints (0 if unreachable); writes up to capacity world positions. */
size_t af_nav_grid_find_path(const af_nav_grid *grid, af_vec3 start, af_vec3 goal, bool allow_diagonal, bool smooth,
                             af_vec3 *out_points, size_t capacity);

/* Arbitrary 3D weighted waypoint graph with binary-heap A*. */
af_nav_graph *af_nav_graph_create(size_t initial_capacity);
void af_nav_graph_destroy(af_nav_graph *graph);
/* Returns node index (SIZE_MAX on failure). */
size_t af_nav_graph_add_node(af_nav_graph *graph, af_vec3 position);
bool af_nav_graph_connect(af_nav_graph *graph, size_t from, size_t to, float cost_multiplier, bool bidirectional);
size_t af_nav_graph_nearest_node(const af_nav_graph *graph, af_vec3 position);
/* Returns number of node indices along path (0 if unreachable). */
size_t af_nav_graph_find_path(const af_nav_graph *graph, size_t start_node, size_t goal_node, size_t *out_nodes,
                              size_t capacity);

#endif
