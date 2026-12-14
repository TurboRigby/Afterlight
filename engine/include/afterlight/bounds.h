/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_BOUNDS_H
#define AFTERLIGHT_BOUNDS_H

#include <stdbool.h>
#include <stddef.h>
#include <afterlight/math.h>

typedef struct af_aabb {
    af_vec3 min;
    af_vec3 max;
} af_aabb;

typedef struct af_sphere {
    af_vec3 center;
    float radius;
} af_sphere;

typedef struct af_plane {
    af_vec3 normal;
    float d; /* Plane equation: dot(normal, p) + d = 0, positive side is inside. */
} af_plane;

typedef struct af_ray {
    af_vec3 origin;
    af_vec3 direction; /* Should be unit length for distance-calibrated t. */
} af_ray;

typedef struct af_frustum {
    af_plane planes[6]; /* Left, Right, Bottom, Top, Near, Far (inward normals). */
} af_frustum;

/* AABB helpers */
af_aabb af_aabb_empty(void);
af_aabb af_aabb_from_center_extents(af_vec3 center, af_vec3 half_extents);
af_aabb af_aabb_from_points(const af_vec3 *points, size_t count);
bool af_aabb_is_valid(af_aabb box);
af_aabb af_aabb_expand_point(af_aabb box, af_vec3 point);
af_aabb af_aabb_merge(af_aabb a, af_aabb b);
af_vec3 af_aabb_center(af_aabb box);
af_vec3 af_aabb_extents(af_aabb box);
float af_aabb_surface_area(af_aabb box);
bool af_aabb_contains_point(af_aabb box, af_vec3 point);
bool af_aabb_intersects_aabb(af_aabb a, af_aabb b);
af_vec3 af_aabb_closest_point(af_aabb box, af_vec3 point);
af_aabb af_aabb_transform(af_aabb box, af_mat4 matrix);

/* Sphere helpers */
bool af_sphere_contains_point(af_sphere sphere, af_vec3 point);
bool af_sphere_intersects_sphere(af_sphere a, af_sphere b);
bool af_sphere_intersects_aabb(af_sphere sphere, af_aabb box);

/* Plane & Ray helpers */
af_plane af_plane_from_point_normal(af_vec3 point, af_vec3 normal);
float af_plane_signed_distance(af_plane plane, af_vec3 point);
af_vec3 af_ray_point_at(af_ray ray, float t);
bool af_ray_intersect_aabb(af_ray ray, af_aabb box, float *out_tmin, float *out_tmax);
bool af_ray_intersect_sphere(af_ray ray, af_sphere sphere, float *out_t);
bool af_ray_intersect_plane(af_ray ray, af_plane plane, float *out_t);
bool af_ray_intersect_triangle(af_ray ray, af_vec3 v0, af_vec3 v1, af_vec3 v2, float *out_t, float *out_u,
                               float *out_v);

/* Frustum extraction (Vulkan/Metal [0,1] depth, Y-flipped clip space) and culling */
af_frustum af_frustum_from_view_proj(af_mat4 view_proj);
bool af_frustum_contains_point(const af_frustum *frustum, af_vec3 point);
bool af_frustum_intersects_sphere(const af_frustum *frustum, af_sphere sphere);
bool af_frustum_intersects_aabb(const af_frustum *frustum, af_aabb box);

#endif
