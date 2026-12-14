/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_SCENE_AUDIT_H
#define AFTERLIGHT_SCENE_AUDIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/scene.h>

typedef enum af_audit_severity {
    AF_AUDIT_INFO = 0,
    AF_AUDIT_WARNING = 1,
    AF_AUDIT_ERROR = 2
} af_audit_severity;

typedef enum af_audit_code {
    AF_AUDIT_MISSING_TEXTURE = 1,
    AF_AUDIT_MISSING_NORMAL_MAP,
    AF_AUDIT_MISSING_MR_MAP,
    AF_AUDIT_MISSING_ANIMATION,
    AF_AUDIT_MISSING_ENVIRONMENT,
    AF_AUDIT_MISSING_MESH_ASSET,
    AF_AUDIT_DEGENERATE_SCALE,
    AF_AUDIT_ORPHAN_PARENT,
    AF_AUDIT_DUPLICATE_NAME,
    AF_AUDIT_UNUSED_ASSET
} af_audit_code;

typedef struct af_scene_audit_issue {
    af_audit_severity severity;
    af_audit_code code;
    af_object_id object_id;
    char asset_name[AF_MESH_NAME_CAPACITY];
    char message[160];
} af_scene_audit_issue;

typedef struct af_scene_audit_summary {
    size_t total_issues;
    size_t errors;
    size_t warnings;
    size_t unused_assets;
} af_scene_audit_summary;

/* Audits scene references, transforms, hierarchy and unused assets.
   Writes up to capacity issues and populates optional summary. Returns total issues found. */
size_t af_scene_audit(const af_scene *scene, bool check_mesh_assets, af_scene_audit_issue *out_issues, size_t capacity,
                      af_scene_audit_summary *out_summary);

/* Removes scene assets not referenced by any object, landscape, foliage or environment setting.
   Returns the number of pruned asset entries. */
size_t af_scene_prune_unused_assets(af_scene *scene);

#endif
