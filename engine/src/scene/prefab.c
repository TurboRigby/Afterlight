/* SPDX-License-Identifier: MPL-2.0 */
#include <afterlight/prefab.h>
#include <afterlight/noise.h>
#include <afterlight/spline.h>
#include "scene_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool fail(af_scene_error *e, const char *text) {
    if (e) {
        e->code = AF_SCENE_ERROR_FORMAT;
        snprintf(e->message, sizeof(e->message), "%s", text);
    }
    return false;
}
static af_object_id mapped(const af_scene *s, const af_object_id *ids, af_object_id old) {
    if (!old)
        return 0;
    for (size_t i = 0; i < s->count; ++i)
        if (s->objects[i].id == old)
            return ids[i];
    return 0;
}
static void exchange(af_scene *a, af_scene *b) {
    af_scene old = *a;
    *a = *b;
    *b = old;
}
static bool uses(const af_scene_object *o, const char *name) {
    return !strcmp(o->mesh, name) || !strcmp(o->material.texture, name) || !strcmp(o->material.normal_map, name) ||
           !strcmp(o->material.metallic_roughness_map, name) || !strcmp(o->animation.asset, name);
}
bool af_prefab_save(const af_scene *s, af_object_id root, const char *source_path, const char *path,
                    af_scene_error *e) {
    if (e)
        *e = (af_scene_error){0};
    if (!s || !path || !af_scene_get_object(s, root))
        return fail(e, "Select a hierarchy to save.");
    af_scene *p = af_scene_clone(s);
    if (!p)
        return false;
    size_t count = 0;
    for (size_t i = 0; i < s->count; ++i)
        if (s->objects[i].id == root || af_scene_is_descendant(s, s->objects[i].id, root)) {
            af_scene_object o = s->objects[i];
            if (o.id == root)
                o.parent = 0;
            p->objects[count++] = o;
        }
    p->count = count;
    if (!af_scene_reindex(p)) {
        af_scene_destroy(p);
        return fail(e, "Cannot index prefab IDs.");
    }
    if (count > 4096) {
        af_scene_destroy(p);
        return fail(e, "Prefab exceeds 4096 objects.");
    }
    for (size_t i = 0; i < count; ++i) {
        af_scene_object *o = &p->objects[i];
        if (o->gameplay.player.spawn && !af_scene_get_object(p, o->gameplay.player.spawn)) {
            af_scene_destroy(p);
            return fail(e, "Prefab spawn must belong to the saved hierarchy.");
        }
        if (o->model.root && !af_scene_get_object(p, o->model.root)) {
            af_scene_destroy(p);
            return fail(e, "Save the complete imported model hierarchy.");
        }
    }

    p->water_count = 0;
    for (size_t i = 0; i < s->water_count; ++i)
        if (af_scene_get_object(p, s->waters[i].owner))
            p->waters[p->water_count++] = s->waters[i];
    p->part_count = 0;
    for (size_t i = 0; i < s->part_count; ++i)
        if (af_scene_get_object(p, s->parts[i].owner))
            p->parts[p->part_count++] = s->parts[i];
    p->joint_count = 0;
    for (size_t i = 0; i < s->joint_count; ++i) {
        af_joint j = s->joints[i];
        bool a = af_scene_get_object(p, j.a) != NULL, b = j.b && af_scene_get_object(p, j.b) != NULL;
        if (!a && !b)
            continue;
        if (!a || !b) {
            af_scene_destroy(p);
            return fail(e, "Prefab joints must connect two bodies inside the saved hierarchy.");
        }
        p->joints[p->joint_count++] = j;
    }
    p->asset_count = 0;
    p->local_light_count = 0;
    for (size_t i = 0; i < s->asset_count; ++i) {
        bool used = false;
        for (size_t j = 0; j < count; ++j)
            used |= uses(&p->objects[j], s->assets[i].name);
        if (!used)
            continue;
        af_scene_asset a = s->assets[i];
        char resolved[4096];
        if (!af_asset_resolve_path(source_path, a.path, resolved, sizeof(resolved))) {
            af_scene_destroy(p);
            return fail(e, "Cannot resolve prefab asset.");
        }
        snprintf(a.path, sizeof(a.path), "%s", resolved);
        p->assets[p->asset_count++] = a;
    }
    bool ok = af_scene_save(p, path, e);
    af_scene_destroy(p);
    return ok;
}
bool af_prefab_instantiate(af_scene *s, const char *path, af_object_id parent, af_transform placement,
                           af_object_id *out, af_scene_error *e) {
    if (e)
        *e = (af_scene_error){0};
    if (out)
        *out = 0;
    if (!s || !path || (parent && !af_scene_get_object(s, parent)))
        return fail(e, "Invalid prefab destination.");
    af_scene *p = af_scene_load(path, e);
    if (!p)
        return false;
    af_scene *next = af_scene_clone(s);
    af_object_id *ids = calloc(p->count ? p->count : 1, sizeof(*ids));
    char (*names)[64] = calloc(p->asset_count ? p->asset_count : 1, 64);
    bool ok = false;
    af_object_id old_root = 0, new_root = 0;
    if (!next || !ids || !names || !p->count || p->count > 4096 || s->count > AF_SCENE_FILE_MAX_OBJECTS - p->count)
        goto done;
    for (size_t i = 0; i < p->count; ++i)
        if (!p->objects[i].parent) {
            if (old_root)
                goto done;
            old_root = p->objects[i].id;
        }
    if (!old_root)
        goto done;
    for (size_t i = 0; i < p->asset_count; ++i) {
        af_scene_asset a = p->assets[i];
        char absolute[4096];
        if (!af_asset_resolve_path(path, a.path, absolute, sizeof(absolute)))
            goto done;
        const af_scene_asset *same = NULL;
        for (size_t j = 0; j < next->asset_count; ++j)
            if (next->assets[j].kind == a.kind && !strcmp(next->assets[j].path, absolute)) {
                same = &next->assets[j];
                break;
            }
        if (same)
            snprintf(names[i], 64, "%s", same->name);
        else {
            snprintf(names[i], 64, "%s", a.name);
            for (unsigned serial = 0; af_scene_find_asset(next, names[i]); ++serial) {
                if (serial > 1024)
                    goto done;
                snprintf(names[i], 64, "pf%llu_%u_%.30s", (unsigned long long)next->next_id, serial, a.name);
            }
            if (!af_scene_set_asset(next, names[i], a.kind, absolute))
                goto done;
        }
    }
    for (size_t i = 0; i < p->count; ++i)
        if (!(ids[i] = af_scene_add_object(next, p->objects[i].name, p->objects[i].mesh)))
            goto done;
    for (size_t i = 0; i < p->count; ++i) {
        af_scene_object o = p->objects[i];
        af_object_id old = o.id;
        o.id = ids[i];
        o.parent = old == old_root ? parent : mapped(p, ids, o.parent);
        o.model.root = mapped(p, ids, o.model.root);
        o.gameplay.player.spawn = mapped(p, ids, o.gameplay.player.spawn);
        char *refs[] = {o.mesh, o.material.texture, o.material.normal_map, o.material.metallic_roughness_map,
                        o.animation.asset};
        for (unsigned ref = 0; ref < 5; ++ref)
            for (size_t j = 0; j < p->asset_count; ++j)
                if (!strcmp(refs[ref], p->assets[j].name)) {
                    snprintf(refs[ref], 64, "%s", names[j]);
                    break;
                }
        if (old == old_root) {
            o.transform = placement;
            new_root = o.id;
        }
        af_scene_object *target = (af_scene_object *)af_scene_get_object(next, o.id);
        *target = o;
    }

    if (next->part_count + p->part_count > AF_SCENE_MAX_COLLIDER_PARTS)
        goto done;
    for (size_t i = 0; i < p->part_count; ++i) {
        af_collider_part part = p->parts[i];
        part.owner = mapped(p, ids, part.owner);
        if (!part.owner || !next->next_part_id)
            goto done;
        part.id = next->next_part_id++;
        next->parts[next->part_count++] = part;
    }
    for (size_t i = 0; i < p->count; ++i)
        if (!af_scene_set_body(next, ids[i], p->objects[i].body))
            goto done;
    if (!af_scene_set_object_transform(next, new_root, placement) || !af_scene_set_parent(next, new_root, parent))
        goto done;
    for (size_t i = 0; i < p->count; ++i) {
        af_mat4 matrix;
        if (!af_scene_world_matrix(next, ids[i], &matrix))
            goto done;
    }

    for (size_t i = 0; i < p->water_count; ++i) {
        af_water w = p->waters[i];
        w.owner = mapped(p, ids, w.owner);
        if (!af_scene_set_water(next, w.owner, w))
            goto done;
    }
    for (size_t i = 0; i < p->joint_count; ++i) {
        af_joint j = p->joints[i];
        j.a = mapped(p, ids, j.a);
        j.b = mapped(p, ids, j.b);
        if (!j.a || !j.b || !af_scene_add_joint(next, j))
            goto done;
    }
    exchange(s, next);
    if (out)
        *out = new_root;
    ok = true;
done:
    free(ids);
    free(names);
    af_scene_destroy(next);
    af_scene_destroy(p);
    return ok || fail(e, "Invalid prefab or instance limits exceeded; destination unchanged.");
}

size_t af_prefab_spawn_grid(af_scene *scene, const char *path, af_object_id parent, af_vec3 origin, uint32_t cols,
                            uint32_t rows, float spacing_x, float spacing_z, af_object_id *out_roots, size_t capacity,
                            af_scene_error *error) {
    if (!scene || !path || cols == 0u || rows == 0u || !isfinite(spacing_x) || !isfinite(spacing_z))
        return 0u;
    size_t spawned = 0u;
    for (uint32_t r = 0; r < rows; ++r) {
        for (uint32_t c = 0; c < cols; ++c) {
            af_transform t = af_transform_identity();
            t.position = (af_vec3){origin.x + (float)c * spacing_x, origin.y, origin.z + (float)r * spacing_z};
            af_object_id root = AF_OBJECT_NONE;
            if (!af_prefab_instantiate(scene, path, parent, t, &root, error))
                break;
            if (out_roots && spawned < capacity)
                out_roots[spawned] = root;
            spawned++;
        }
    }
    return spawned;
}

size_t af_prefab_spawn_along_spline(af_scene *scene, const char *path, af_object_id parent, const af_spline *spline,
                                    float spacing, bool align_tangent, af_object_id *out_roots, size_t capacity,
                                    af_scene_error *error) {
    if (!scene || !path || !spline || !isfinite(spacing) || spacing <= 1e-4f)
        return 0u;
    float total = af_spline_length(spline);
    if (total <= 1e-4f)
        return 0u;
    size_t count = (size_t)floorf(total / spacing) + (af_spline_is_closed(spline) ? 0u : 1u);
    if (count == 0u)
        count = 1u;
    size_t spawned = 0u;
    for (size_t i = 0; i < count; ++i) {
        float dist = fminf((float)i * spacing, total);
        af_spline_sample s = af_spline_sample_distance(spline, dist, (af_vec3){0, 1, 0});
        af_transform t = af_transform_identity();
        t.position = s.position;
        if (align_tangent)
            t.rotation.y = atan2f(s.tangent.x, s.tangent.z);
        af_object_id root = AF_OBJECT_NONE;
        if (!af_prefab_instantiate(scene, path, parent, t, &root, error))
            break;
        if (out_roots && spawned < capacity)
            out_roots[spawned] = root;
        spawned++;
    }
    return spawned;
}

size_t af_prefab_spawn_scatter(af_scene *scene, const char *path, af_object_id parent, af_vec3 center, float radius,
                               uint32_t count, float min_scale, float max_scale, uint32_t seed, af_object_id *out_roots,
                               size_t capacity, af_scene_error *error) {
    if (!scene || !path || count == 0u || !isfinite(radius) || radius < 0.0f || !isfinite(min_scale) ||
        !isfinite(max_scale) || min_scale <= 0.0f || max_scale < min_scale)
        return 0u;
    af_rng rng = af_rng_seed(seed ? (uint64_t)seed : 1u);
    size_t spawned = 0u;
    for (uint32_t i = 0; i < count; ++i) {
        af_vec2 disk = af_rng_unit_disk(&rng);
        float sc = af_rng_range_float(&rng, min_scale, max_scale);
        af_transform t = af_transform_identity();
        t.position = (af_vec3){center.x + disk.x * radius, center.y, center.z + disk.y * radius};
        t.rotation.y = af_rng_range_float(&rng, 0.0f, AF_TAU);
        t.scale = (af_vec3){sc, sc, sc};
        af_object_id root = AF_OBJECT_NONE;
        if (!af_prefab_instantiate(scene, path, parent, t, &root, error))
            break;
        if (out_roots && spawned < capacity)
            out_roots[spawned] = root;
        spawned++;
    }
    return spawned;
}
