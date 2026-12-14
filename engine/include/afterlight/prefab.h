/* SPDX-License-Identifier: MPL-2.0 */
#ifndef AFTERLIGHT_PREFAB_H
#define AFTERLIGHT_PREFAB_H
#include <afterlight/scene.h>
/* Prefabs are single-root scene files. Only the selected hierarchy and its
   referenced assets are saved. Instance IDs/references are remapped atomically.
   Placement replaces the prefab root TRS; children retain their local TRS. */
bool af_prefab_save(const af_scene *, af_object_id, const char *source_scene_path, const char *path, af_scene_error *);
bool af_prefab_instantiate(af_scene *, const char *path, af_object_id parent, af_transform placement,
                           af_object_id *root, af_scene_error *);

struct af_spline;
/* Batch prefab placement helpers; return number of spawned root instances (0 on failure). */
size_t af_prefab_spawn_grid(af_scene *scene, const char *path, af_object_id parent, af_vec3 origin, uint32_t cols,
                            uint32_t rows, float spacing_x, float spacing_z, af_object_id *out_roots, size_t capacity,
                            af_scene_error *error);
size_t af_prefab_spawn_along_spline(af_scene *scene, const char *path, af_object_id parent,
                                    const struct af_spline *spline, float spacing, bool align_tangent,
                                    af_object_id *out_roots, size_t capacity, af_scene_error *error);
size_t af_prefab_spawn_scatter(af_scene *scene, const char *path, af_object_id parent, af_vec3 center, float radius,
                               uint32_t count, float min_scale, float max_scale, uint32_t seed, af_object_id *out_roots,
                               size_t capacity, af_scene_error *error);
#endif
