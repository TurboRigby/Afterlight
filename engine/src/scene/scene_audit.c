/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/scene_audit.h>
#include <afterlight/landscape.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void emit_issue(af_scene_audit_issue *out, size_t cap, af_scene_audit_summary *sum, af_audit_severity sev,
                       af_audit_code code, af_object_id oid, const char *asset_name, const char *msg) {
    if (out && sum->total_issues < cap) {
        af_scene_audit_issue *dst = &out[sum->total_issues];
        memset(dst, 0, sizeof(*dst));
        dst->severity = sev;
        dst->code = code;
        dst->object_id = oid;
        if (asset_name)
            snprintf(dst->asset_name, sizeof(dst->asset_name), "%s", asset_name);
        if (msg)
            snprintf(dst->message, sizeof(dst->message), "%s", msg);
    }
    sum->total_issues++;
    if (sev == AF_AUDIT_ERROR)
        sum->errors++;
    else if (sev == AF_AUDIT_WARNING)
        sum->warnings++;
    if (code == AF_AUDIT_UNUSED_ASSET)
        sum->unused_assets++;
}

static bool asset_is_referenced(const af_scene *scene, const char *name) {
    if (!name || !name[0])
        return false;
    af_render_settings rs = af_scene_get_render_settings(scene);
    if (rs.environment_asset[0] && strcmp(rs.environment_asset, name) == 0)
        return true;
    size_t obj_count = af_scene_object_count(scene);
    for (size_t i = 0; i < obj_count; ++i) {
        const af_scene_object *o = af_scene_object_at(scene, i);
        if (strcmp(o->mesh, name) == 0)
            return true;
        if (o->material.texture[0] && strcmp(o->material.texture, name) == 0)
            return true;
        if (o->material.normal_map[0] && strcmp(o->material.normal_map, name) == 0)
            return true;
        if (o->material.metallic_roughness_map[0] && strcmp(o->material.metallic_roughness_map, name) == 0)
            return true;
        if (o->material.shader[0] && strcmp(o->material.shader, name) == 0)
            return true;
        if (o->animation.asset[0] && strcmp(o->animation.asset, name) == 0)
            return true;
    }
    const af_landscape *ls = af_scene_get_landscape(scene);
    if (ls) {
        for (size_t i = 0; i < ls->layer_count; ++i) {
            if (strcmp(ls->layers[i].diffuse_texture, name) == 0 || strcmp(ls->layers[i].normal_texture, name) == 0)
                return true;
        }
        for (size_t i = 0; i < ls->foliage_layer_count; ++i) {
            if (strcmp(ls->foliage_layers[i].mesh, name) == 0 ||
                strcmp(ls->foliage_layers[i].material.texture, name) == 0 ||
                strcmp(ls->foliage_layers[i].material.normal_map, name) == 0)
                return true;
        }
    }
    return false;
}

static bool is_builtin_mesh(const char *name) {
    return strcmp(name, "cube") == 0 || strcmp(name, "sphere") == 0 || strcmp(name, "plane") == 0 ||
           strcmp(name, "cylinder") == 0 || strcmp(name, "capsule") == 0 || strcmp(name, "quad") == 0;
}

size_t af_scene_audit(const af_scene *scene, bool check_mesh_assets, af_scene_audit_issue *out_issues, size_t capacity,
                      af_scene_audit_summary *out_summary) {
    af_scene_audit_summary sum = {0};
    if (!scene) {
        if (out_summary)
            *out_summary = sum;
        return 0u;
    }
    size_t obj_count = af_scene_object_count(scene);
    char msg[160];

    af_render_settings rs = af_scene_get_render_settings(scene);
    if (rs.environment_asset[0] && !af_scene_find_asset(scene, rs.environment_asset)) {
        snprintf(msg, sizeof(msg), "Environment asset '%s' is not registered in scene assets.", rs.environment_asset);
        emit_issue(out_issues, capacity, &sum, AF_AUDIT_ERROR, AF_AUDIT_MISSING_ENVIRONMENT, AF_OBJECT_NONE,
                   rs.environment_asset, msg);
    }

    for (size_t i = 0; i < obj_count; ++i) {
        const af_scene_object *o = af_scene_object_at(scene, i);
        if (o->parent != AF_OBJECT_NONE && !af_scene_get_object(scene, o->parent)) {
            snprintf(msg, sizeof(msg), "Object '%s' references missing parent ID %llu.", o->name,
                     (unsigned long long)o->parent);
            emit_issue(out_issues, capacity, &sum, AF_AUDIT_ERROR, AF_AUDIT_ORPHAN_PARENT, o->id, NULL, msg);
        }
        af_vec3 sc = o->transform.scale;
        if (!isfinite(sc.x) || !isfinite(sc.y) || !isfinite(sc.z) || fabsf(sc.x) < 1e-6f || fabsf(sc.y) < 1e-6f ||
            fabsf(sc.z) < 1e-6f) {
            snprintf(msg, sizeof(msg), "Object '%s' has zero or non-finite scale.", o->name);
            emit_issue(out_issues, capacity, &sum, AF_AUDIT_WARNING, AF_AUDIT_DEGENERATE_SCALE, o->id, NULL, msg);
        }
        if (check_mesh_assets && o->mesh[0] && !is_builtin_mesh(o->mesh) && !af_scene_find_asset(scene, o->mesh)) {
            snprintf(msg, sizeof(msg), "Object '%s' mesh '%s' is not registered.", o->name, o->mesh);
            emit_issue(out_issues, capacity, &sum, AF_AUDIT_ERROR, AF_AUDIT_MISSING_MESH_ASSET, o->id, o->mesh, msg);
        }
        if (o->material.texture[0] && !af_scene_find_asset(scene, o->material.texture)) {
            snprintf(msg, sizeof(msg), "Object '%s' references missing texture '%s'.", o->name, o->material.texture);
            emit_issue(out_issues, capacity, &sum, AF_AUDIT_ERROR, AF_AUDIT_MISSING_TEXTURE, o->id, o->material.texture,
                       msg);
        }
        if (o->material.normal_map[0] && !af_scene_find_asset(scene, o->material.normal_map)) {
            snprintf(msg, sizeof(msg), "Object '%s' references missing normal map '%s'.", o->name,
                     o->material.normal_map);
            emit_issue(out_issues, capacity, &sum, AF_AUDIT_ERROR, AF_AUDIT_MISSING_NORMAL_MAP, o->id,
                       o->material.normal_map, msg);
        }
        if (o->material.metallic_roughness_map[0] && !af_scene_find_asset(scene, o->material.metallic_roughness_map)) {
            snprintf(msg, sizeof(msg), "Object '%s' references missing metallic-roughness map '%s'.", o->name,
                     o->material.metallic_roughness_map);
            emit_issue(out_issues, capacity, &sum, AF_AUDIT_ERROR, AF_AUDIT_MISSING_MR_MAP, o->id,
                       o->material.metallic_roughness_map, msg);
        }
        if (o->animation.asset[0] && !af_scene_find_asset(scene, o->animation.asset)) {
            snprintf(msg, sizeof(msg), "Object '%s' references missing animation '%s'.", o->name, o->animation.asset);
            emit_issue(out_issues, capacity, &sum, AF_AUDIT_ERROR, AF_AUDIT_MISSING_ANIMATION, o->id, o->animation.asset,
                       msg);
        }
        for (size_t j = 0; j < i; ++j) {
            if (strcmp(af_scene_object_at(scene, j)->name, o->name) == 0) {
                snprintf(msg, sizeof(msg), "Duplicate object display name '%s'.", o->name);
                emit_issue(out_issues, capacity, &sum, AF_AUDIT_INFO, AF_AUDIT_DUPLICATE_NAME, o->id, NULL, msg);
                break;
            }
        }
    }

    size_t asset_count = af_scene_asset_count(scene);
    for (size_t i = 0; i < asset_count; ++i) {
        const af_scene_asset *a = af_scene_asset_at(scene, i);
        if (!asset_is_referenced(scene, a->name)) {
            snprintf(msg, sizeof(msg), "Registered asset '%s' is unused.", a->name);
            emit_issue(out_issues, capacity, &sum, AF_AUDIT_WARNING, AF_AUDIT_UNUSED_ASSET, AF_OBJECT_NONE, a->name,
                       msg);
        }
    }

    if (out_summary)
        *out_summary = sum;
    return sum.total_issues;
}

size_t af_scene_prune_unused_assets(af_scene *scene) {
    if (!scene)
        return 0u;
    size_t count = af_scene_asset_count(scene);
    if (count == 0u)
        return 0u;
    char (*unused)[AF_MESH_NAME_CAPACITY] = calloc(count, sizeof(*unused));
    if (!unused)
        return 0u;
    size_t unused_count = 0u;
    for (size_t i = 0; i < count; ++i) {
        const af_scene_asset *a = af_scene_asset_at(scene, i);
        if (!asset_is_referenced(scene, a->name)) {
            snprintf(unused[unused_count], sizeof(unused[unused_count]), "%s", a->name);
            unused_count++;
        }
    }
    size_t pruned = 0u;
    for (size_t i = 0; i < unused_count; ++i)
        if (af_scene_remove_asset(scene, unused[i]))
            pruned++;
    free(unused);
    return pruned;
}
