/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/nav.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct nav_cell {
    bool walkable;
    float cost;
    float height;
} nav_cell;

struct af_nav_grid {
    uint32_t width, height;
    float cell_size;
    af_vec3 origin;
    nav_cell *cells;
};

typedef struct heap_item {
    size_t idx;
    float f;
} heap_item;

typedef struct min_heap {
    heap_item *data;
    size_t count, capacity;
} min_heap;

static bool heap_push(min_heap *h, size_t idx, float f) {
    if (h->count == h->capacity) {
        size_t nc = h->capacity ? h->capacity * 2u : 64u;
        heap_item *nd = realloc(h->data, nc * sizeof(heap_item));
        if (!nd)
            return false;
        h->data = nd;
        h->capacity = nc;
    }
    size_t i = h->count++;
    h->data[i] = (heap_item){idx, f};
    while (i > 0u) {
        size_t p = (i - 1u) / 2u;
        if (h->data[p].f <= h->data[i].f)
            break;
        heap_item tmp = h->data[p];
        h->data[p] = h->data[i];
        h->data[i] = tmp;
        i = p;
    }
    return true;
}

static heap_item heap_pop(min_heap *h) {
    heap_item top = h->data[0];
    h->count--;
    if (h->count > 0u) {
        h->data[0] = h->data[h->count];
        size_t i = 0u;
        for (;;) {
            size_t l = i * 2u + 1u, r = l + 1u, s = i;
            if (l < h->count && h->data[l].f < h->data[s].f)
                s = l;
            if (r < h->count && h->data[r].f < h->data[s].f)
                s = r;
            if (s == i)
                break;
            heap_item tmp = h->data[i];
            h->data[i] = h->data[s];
            h->data[s] = tmp;
            i = s;
        }
    }
    return top;
}

af_nav_grid *af_nav_grid_create(uint32_t width, uint32_t height, float cell_size, af_vec3 origin) {
    if (width == 0u || height == 0u || width > 2048u || height > 2048u || !isfinite(cell_size) || cell_size <= 1e-4f)
        return NULL;
    af_nav_grid *g = calloc(1, sizeof(*g));
    if (!g)
        return NULL;
    size_t total = (size_t)width * (size_t)height;
    g->cells = calloc(total, sizeof(nav_cell));
    if (!g->cells) {
        free(g);
        return NULL;
    }
    g->width = width;
    g->height = height;
    g->cell_size = cell_size;
    g->origin = origin;
    for (size_t i = 0; i < total; ++i) {
        g->cells[i].walkable = true;
        g->cells[i].cost = 1.0f;
        g->cells[i].height = origin.y;
    }
    return g;
}

void af_nav_grid_destroy(af_nav_grid *grid) {
    if (!grid)
        return;
    free(grid->cells);
    free(grid);
}

bool af_nav_grid_set_cell(af_nav_grid *grid, uint32_t x, uint32_t z, bool walkable, float cost, float y_height) {
    if (!grid || x >= grid->width || z >= grid->height || !isfinite(cost) || cost <= 0.0f || !isfinite(y_height))
        return false;
    nav_cell *c = &grid->cells[(size_t)z * grid->width + x];
    c->walkable = walkable;
    c->cost = cost;
    c->height = y_height;
    return true;
}

bool af_nav_grid_is_walkable(const af_nav_grid *grid, uint32_t x, uint32_t z) {
    if (!grid || x >= grid->width || z >= grid->height)
        return false;
    return grid->cells[(size_t)z * grid->width + x].walkable;
}

static af_vec3 cell_center(const af_nav_grid *g, uint32_t x, uint32_t z) {
    const nav_cell *c = &g->cells[(size_t)z * g->width + x];
    return (af_vec3){g->origin.x + ((float)x + 0.5f) * g->cell_size, c->height,
                     g->origin.z + ((float)z + 0.5f) * g->cell_size};
}

static bool world_to_cell(const af_nav_grid *g, af_vec3 pos, uint32_t *out_x, uint32_t *out_z) {
    float fx = floorf((pos.x - g->origin.x) / g->cell_size);
    float fz = floorf((pos.z - g->origin.z) / g->cell_size);
    if (!isfinite(fx) || !isfinite(fz) || fx < 0.0f || fz < 0.0f || fx >= (float)g->width || fz >= (float)g->height)
        return false;
    *out_x = (uint32_t)fx;
    *out_z = (uint32_t)fz;
    return true;
}

bool af_nav_grid_bake_landscape(af_nav_grid *grid, const af_landscape *ls, float max_slope_rad) {
    if (!grid || !ls || !isfinite(max_slope_rad) || max_slope_rad <= 0.0f)
        return false;
    float min_ny = cosf(max_slope_rad);
    for (uint32_t z = 0; z < grid->height; ++z) {
        for (uint32_t x = 0; x < grid->width; ++x) {
            float wx = grid->origin.x + ((float)x + 0.5f) * grid->cell_size;
            float wz = grid->origin.z + ((float)z + 0.5f) * grid->cell_size;
            float h = af_landscape_get_height(ls, wx, wz);
            af_vec3 nrm = {0, 1, 0};
            bool ok = af_landscape_get_normal(ls, wx, wz, &nrm);
            bool walk = ok && nrm.y >= min_ny;
            float slope_cost = walk ? (1.0f + (1.0f - af_saturate(nrm.y)) * 2.0f) : 1.0f;
            af_nav_grid_set_cell(grid, x, z, walk, slope_cost, h);
        }
    }
    return true;
}

static bool grid_line_clear(const af_nav_grid *g, int x0, int z0, int x1, int z1) {
    int dx = abs(x1 - x0), dz = abs(z1 - z0);
    int sx = x0 < x1 ? 1 : -1;
    int sz = z0 < z1 ? 1 : -1;
    int err = dx - dz;
    int x = x0, z = z0;
    for (;;) {
        if (!af_nav_grid_is_walkable(g, (uint32_t)x, (uint32_t)z))
            return false;
        if (x == x1 && z == z1)
            return true;
        int e2 = 2 * err;
        int nx = x, nz = z;
        if (e2 > -dz) {
            err -= dz;
            nx += sx;
        }
        if (e2 < dx) {
            err += dx;
            nz += sz;
        }
        if (nx != x && nz != z) {
            /* Prevent corner clipping when moving diagonally in LOS checks. */
            if (!af_nav_grid_is_walkable(g, (uint32_t)nx, (uint32_t)z) ||
                !af_nav_grid_is_walkable(g, (uint32_t)x, (uint32_t)nz))
                return false;
        }
        x = nx;
        z = nz;
    }
}

size_t af_nav_grid_find_path(const af_nav_grid *g, af_vec3 start, af_vec3 goal, bool allow_diagonal, bool smooth,
                             af_vec3 *out_points, size_t capacity) {
    if (!g)
        return 0u;
    uint32_t sx = 0, sz = 0, gx = 0, gz = 0;
    if (!world_to_cell(g, start, &sx, &sz) || !world_to_cell(g, goal, &gx, &gz))
        return 0u;
    if (!af_nav_grid_is_walkable(g, sx, sz) || !af_nav_grid_is_walkable(g, gx, gz))
        return 0u;
    size_t total = (size_t)g->width * (size_t)g->height;
    size_t start_idx = (size_t)sz * g->width + sx;
    size_t goal_idx = (size_t)gz * g->width + gx;

    float *g_score = malloc(total * sizeof(float));
    size_t *came_from = malloc(total * sizeof(size_t));
    uint8_t *closed = calloc(total, 1u);
    if (!g_score || !came_from || !closed) {
        free(g_score);
        free(came_from);
        free(closed);
        return 0u;
    }
    for (size_t i = 0; i < total; ++i) {
        g_score[i] = FLT_MAX;
        came_from[i] = SIZE_MAX;
    }
    min_heap open = {0};
    g_score[start_idx] = 0.0f;
    heap_push(&open, start_idx, hypotf((float)((int)gx - (int)sx), (float)((int)gz - (int)sz)));

    static const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    int dir_count = allow_diagonal ? 8 : 4;
    bool found = false;

    while (open.count > 0u) {
        heap_item cur = heap_pop(&open);
        if (closed[cur.idx])
            continue;
        closed[cur.idx] = 1u;
        if (cur.idx == goal_idx) {
            found = true;
            break;
        }
        int cx = (int)(cur.idx % g->width);
        int cz = (int)(cur.idx / g->width);
        for (int d = 0; d < dir_count; ++d) {
            int nx = cx + dirs[d][0];
            int nz = cz + dirs[d][1];
            if (nx < 0 || nz < 0 || nx >= (int)g->width || nz >= (int)g->height)
                continue;
            if (!af_nav_grid_is_walkable(g, (uint32_t)nx, (uint32_t)nz))
                continue;
            bool diag = d >= 4;
            if (diag) {
                if (!af_nav_grid_is_walkable(g, (uint32_t)nx, (uint32_t)cz) ||
                    !af_nav_grid_is_walkable(g, (uint32_t)cx, (uint32_t)nz))
                    continue;
            }
            size_t nidx = (size_t)nz * g->width + (size_t)nx;
            if (closed[nidx])
                continue;
            float step = (diag ? 1.41421356f : 1.0f) * g->cells[nidx].cost;
            float tentative = g_score[cur.idx] + step;
            if (tentative < g_score[nidx]) {
                g_score[nidx] = tentative;
                came_from[nidx] = cur.idx;
                float h = hypotf((float)((int)gx - nx), (float)((int)gz - nz));
                if (!heap_push(&open, nidx, tentative + h))
                    break;
            }
        }
    }

    size_t result_count = 0u;
    if (found) {
        size_t raw_len = 0u;
        for (size_t at = goal_idx; at != SIZE_MAX; at = came_from[at])
            raw_len++;
        size_t *raw = malloc(raw_len * sizeof(size_t));
        if (raw) {
            size_t k = raw_len;
            for (size_t at = goal_idx; at != SIZE_MAX; at = came_from[at])
                raw[--k] = at;
            if (smooth && raw_len > 2u) {
                size_t anchor = 0u;
                size_t write = 0u;
                raw[write++] = raw[0];
                while (anchor + 1u < raw_len) {
                    size_t farthest = anchor + 1u;
                    int ax = (int)(raw[anchor] % g->width), az = (int)(raw[anchor] / g->width);
                    for (size_t probe = raw_len - 1u; probe > anchor + 1u; --probe) {
                        int px = (int)(raw[probe] % g->width), pz = (int)(raw[probe] / g->width);
                        if (grid_line_clear(g, ax, az, px, pz)) {
                            farthest = probe;
                            break;
                        }
                    }
                    raw[write++] = raw[farthest];
                    anchor = farthest;
                }
                raw_len = write;
            }
            result_count = raw_len;
            if (out_points && capacity > 0u) {
                size_t copy = raw_len < capacity ? raw_len : capacity;
                for (size_t i = 0; i < copy; ++i) {
                    uint32_t px = (uint32_t)(raw[i] % g->width);
                    uint32_t pz = (uint32_t)(raw[i] / g->width);
                    out_points[i] = cell_center(g, px, pz);
                }
            }
            free(raw);
        }
    }
    free(open.data);
    free(g_score);
    free(came_from);
    free(closed);
    return result_count;
}

typedef struct nav_edge {
    size_t to;
    float cost;
} nav_edge;

typedef struct nav_node {
    af_vec3 position;
    nav_edge *edges;
    size_t edge_count, edge_cap;
} nav_node;

struct af_nav_graph {
    nav_node *nodes;
    size_t count, capacity;
};

af_nav_graph *af_nav_graph_create(size_t initial_capacity) {
    af_nav_graph *g = calloc(1, sizeof(*g));
    if (!g)
        return NULL;
    if (initial_capacity > 0u) {
        g->nodes = calloc(initial_capacity, sizeof(nav_node));
        if (!g->nodes) {
            free(g);
            return NULL;
        }
        g->capacity = initial_capacity;
    }
    return g;
}

void af_nav_graph_destroy(af_nav_graph *graph) {
    if (!graph)
        return;
    for (size_t i = 0; i < graph->count; ++i)
        free(graph->nodes[i].edges);
    free(graph->nodes);
    free(graph);
}

size_t af_nav_graph_add_node(af_nav_graph *graph, af_vec3 position) {
    if (!graph || !isfinite(position.x) || !isfinite(position.y) || !isfinite(position.z))
        return SIZE_MAX;
    if (graph->count == graph->capacity) {
        size_t nc = graph->capacity ? graph->capacity * 2u : 16u;
        nav_node *nn = realloc(graph->nodes, nc * sizeof(nav_node));
        if (!nn)
            return SIZE_MAX;
        graph->nodes = nn;
        graph->capacity = nc;
    }
    size_t id = graph->count++;
    graph->nodes[id] = (nav_node){.position = position};
    return id;
}

static bool add_directed_edge(nav_node *node, size_t to, float cost) {
    if (node->edge_count == node->edge_cap) {
        size_t nc = node->edge_cap ? node->edge_cap * 2u : 4u;
        nav_edge *ne = realloc(node->edges, nc * sizeof(nav_edge));
        if (!ne)
            return false;
        node->edges = ne;
        node->edge_cap = nc;
    }
    node->edges[node->edge_count++] = (nav_edge){.to = to, .cost = cost};
    return true;
}

bool af_nav_graph_connect(af_nav_graph *graph, size_t from, size_t to, float cost_multiplier, bool bidirectional) {
    if (!graph || from >= graph->count || to >= graph->count || from == to || !isfinite(cost_multiplier) ||
        cost_multiplier <= 0.0f)
        return false;
    float dist = af_vec3_distance(graph->nodes[from].position, graph->nodes[to].position) * cost_multiplier;
    if (!add_directed_edge(&graph->nodes[from], to, dist))
        return false;
    if (bidirectional && !add_directed_edge(&graph->nodes[to], from, dist))
        return false;
    return true;
}

size_t af_nav_graph_nearest_node(const af_nav_graph *graph, af_vec3 position) {
    if (!graph || graph->count == 0u)
        return SIZE_MAX;
    size_t best = 0u;
    float best_d2 = FLT_MAX;
    for (size_t i = 0; i < graph->count; ++i) {
        float d2 = af_vec3_distance_sq(graph->nodes[i].position, position);
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

size_t af_nav_graph_find_path(const af_nav_graph *graph, size_t start_node, size_t goal_node, size_t *out_nodes,
                              size_t capacity) {
    if (!graph || start_node >= graph->count || goal_node >= graph->count)
        return 0u;
    size_t n = graph->count;
    float *g_score = malloc(n * sizeof(float));
    size_t *came_from = malloc(n * sizeof(size_t));
    uint8_t *closed = calloc(n, 1u);
    if (!g_score || !came_from || !closed) {
        free(g_score);
        free(came_from);
        free(closed);
        return 0u;
    }
    for (size_t i = 0; i < n; ++i) {
        g_score[i] = FLT_MAX;
        came_from[i] = SIZE_MAX;
    }
    min_heap open = {0};
    g_score[start_node] = 0.0f;
    heap_push(&open, start_node, af_vec3_distance(graph->nodes[start_node].position, graph->nodes[goal_node].position));

    bool found = false;
    while (open.count > 0u) {
        heap_item cur = heap_pop(&open);
        if (closed[cur.idx])
            continue;
        closed[cur.idx] = 1u;
        if (cur.idx == goal_node) {
            found = true;
            break;
        }
        const nav_node *node = &graph->nodes[cur.idx];
        for (size_t i = 0; i < node->edge_count; ++i) {
            size_t nxt = node->edges[i].to;
            if (closed[nxt])
                continue;
            float tentative = g_score[cur.idx] + node->edges[i].cost;
            if (tentative < g_score[nxt]) {
                g_score[nxt] = tentative;
                came_from[nxt] = cur.idx;
                float h = af_vec3_distance(graph->nodes[nxt].position, graph->nodes[goal_node].position);
                if (!heap_push(&open, nxt, tentative + h))
                    break;
            }
        }
    }

    size_t path_len = 0u;
    if (found) {
        for (size_t at = goal_node; at != SIZE_MAX; at = came_from[at])
            path_len++;
        if (out_nodes && capacity > 0u) {
            size_t *tmp = malloc(path_len * sizeof(size_t));
            if (tmp) {
                size_t k = path_len;
                for (size_t at = goal_node; at != SIZE_MAX; at = came_from[at])
                    tmp[--k] = at;
                size_t copy = path_len < capacity ? path_len : capacity;
                memcpy(out_nodes, tmp, copy * sizeof(size_t));
                free(tmp);
            }
        }
    }
    free(open.data);
    free(g_score);
    free(came_from);
    free(closed);
    return path_len;
}
