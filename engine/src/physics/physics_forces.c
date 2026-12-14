/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/physics.h>
#include <math.h>

static bool is_dynamic_object(const af_scene_object *o) {
    return o && o->body.enabled && o->body.type == AF_BODY_DYNAMIC && o->collider.enabled &&
           o->collider.type != AF_COLLIDER_NONE;
}

size_t af_physics_apply_explosion(af_physics *physics, af_scene *scene, af_vec3 origin, float radius,
                                  float peak_impulse, float upward_lift, bool check_occlusion) {
    if (!physics || !scene || !isfinite(radius) || radius <= 1e-4f || !isfinite(peak_impulse) || !isfinite(upward_lift))
        return 0u;
    size_t count = af_scene_object_count(scene);
    size_t affected = 0u;
    for (size_t i = 0; i < count; ++i) {
        const af_scene_object *o = af_scene_object_at(scene, i);
        if (!is_dynamic_object(o))
            continue;
        af_vec3 pos = {0};
        if (!af_scene_world_position(scene, o->id, &pos))
            continue;
        af_vec3 delta = af_vec3_sub(pos, origin);
        float dist = af_vec3_length(delta);
        if (dist >= radius)
            continue;
        af_vec3 dir = dist > 1e-5f ? af_vec3_scale(delta, 1.0f / dist) : (af_vec3){0, 1, 0};
        if (check_occlusion && dist > 0.05f) {
            af_query_filter flt = af_query_filter_default();
            flt.include_triggers = false;
            af_collision_hit hit = {0};
            if (af_scene_raycast(scene, origin, dir, dist, flt, &hit) && hit.object != o->id)
                continue;
        }
        float falloff = 1.0f - (dist / radius);
        falloff = falloff * falloff;
        af_vec3 imp = af_vec3_scale(dir, peak_impulse * falloff);
        imp.y += upward_lift * falloff;
        if (af_physics_apply_impulse(physics, scene, o->id, imp, pos))
            affected++;
    }
    return affected;
}

size_t af_physics_apply_gravity_well(af_physics *physics, af_scene *scene, af_vec3 center, float radius,
                                     float strength) {
    if (!physics || !scene || !isfinite(radius) || radius <= 1e-4f || !isfinite(strength))
        return 0u;
    size_t count = af_scene_object_count(scene);
    size_t affected = 0u;
    for (size_t i = 0; i < count; ++i) {
        const af_scene_object *o = af_scene_object_at(scene, i);
        if (!is_dynamic_object(o))
            continue;
        af_vec3 pos = {0};
        if (!af_scene_world_position(scene, o->id, &pos))
            continue;
        af_vec3 to_center = af_vec3_sub(center, pos);
        float dist = af_vec3_length(to_center);
        if (dist <= 1e-4f || dist >= radius)
            continue;
        float falloff = 1.0f - (dist / radius);
        af_vec3 force = af_vec3_scale(af_vec3_scale(to_center, 1.0f / dist), strength * falloff * o->body.mass);
        if (af_physics_apply_force(physics, scene, o->id, force, pos))
            affected++;
    }
    return affected;
}

size_t af_physics_apply_vortex(af_physics *physics, af_scene *scene, af_vec3 center, af_vec3 axis, float radius,
                               float tangential_force, float inward_force, float lift_force) {
    if (!physics || !scene || !isfinite(radius) || radius <= 1e-4f || !isfinite(tangential_force) ||
        !isfinite(inward_force) || !isfinite(lift_force))
        return 0u;
    af_vec3 ax = af_vec3_normalize(axis);
    if (af_vec3_length_sq(ax) == 0.0f)
        ax = (af_vec3){0, 1, 0};
    size_t count = af_scene_object_count(scene);
    size_t affected = 0u;
    for (size_t i = 0; i < count; ++i) {
        const af_scene_object *o = af_scene_object_at(scene, i);
        if (!is_dynamic_object(o))
            continue;
        af_vec3 pos = {0};
        if (!af_scene_world_position(scene, o->id, &pos))
            continue;
        af_vec3 rel = af_vec3_sub(pos, center);
        /* Radial vector perpendicular to vortex axis. */
        af_vec3 axial = af_vec3_scale(ax, af_vec3_dot(rel, ax));
        af_vec3 radial = af_vec3_sub(rel, axial);
        float dist = af_vec3_length(radial);
        if (dist >= radius)
            continue;
        float falloff = 1.0f - (dist / radius);
        af_vec3 rdir = dist > 1e-5f ? af_vec3_scale(radial, 1.0f / dist) : (af_vec3){1, 0, 0};
        af_vec3 tdir = af_vec3_normalize(af_vec3_cross(ax, rdir));
        af_vec3 force = af_vec3_add(af_vec3_scale(tdir, tangential_force * falloff),
                                    af_vec3_add(af_vec3_scale(rdir, -inward_force * falloff),
                                                af_vec3_scale(ax, lift_force * falloff)));
        if (af_physics_apply_force(physics, scene, o->id, force, pos))
            affected++;
    }
    return affected;
}
