/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/bounds.h>
#include <float.h>
#include <math.h>

af_aabb af_aabb_empty(void) {
    return (af_aabb){.min = {FLT_MAX, FLT_MAX, FLT_MAX}, .max = {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
}

af_aabb af_aabb_from_center_extents(af_vec3 center, af_vec3 half_extents) {
    af_vec3 e = {fabsf(half_extents.x), fabsf(half_extents.y), fabsf(half_extents.z)};
    return (af_aabb){.min = af_vec3_sub(center, e), .max = af_vec3_add(center, e)};
}

af_aabb af_aabb_from_points(const af_vec3 *points, size_t count) {
    af_aabb box = af_aabb_empty();
    if (!points)
        return box;
    for (size_t i = 0; i < count; ++i)
        box = af_aabb_expand_point(box, points[i]);
    return box;
}

bool af_aabb_is_valid(af_aabb box) {
    return isfinite(box.min.x) && isfinite(box.min.y) && isfinite(box.min.z) && isfinite(box.max.x) &&
           isfinite(box.max.y) && isfinite(box.max.z) && box.min.x <= box.max.x && box.min.y <= box.max.y &&
           box.min.z <= box.max.z;
}

af_aabb af_aabb_expand_point(af_aabb box, af_vec3 point) {
    return (af_aabb){.min = af_vec3_min(box.min, point), .max = af_vec3_max(box.max, point)};
}

af_aabb af_aabb_merge(af_aabb a, af_aabb b) {
    return (af_aabb){.min = af_vec3_min(a.min, b.min), .max = af_vec3_max(a.max, b.max)};
}

af_vec3 af_aabb_center(af_aabb box) {
    return af_vec3_scale(af_vec3_add(box.min, box.max), 0.5f);
}

af_vec3 af_aabb_extents(af_aabb box) {
    return af_vec3_scale(af_vec3_sub(box.max, box.min), 0.5f);
}

float af_aabb_surface_area(af_aabb box) {
    if (!af_aabb_is_valid(box))
        return 0.0f;
    af_vec3 d = af_vec3_sub(box.max, box.min);
    return 2.0f * (d.x * d.y + d.y * d.z + d.z * d.x);
}

bool af_aabb_contains_point(af_aabb box, af_vec3 point) {
    return point.x >= box.min.x && point.x <= box.max.x && point.y >= box.min.y && point.y <= box.max.y &&
           point.z >= box.min.z && point.z <= box.max.z;
}

bool af_aabb_intersects_aabb(af_aabb a, af_aabb b) {
    return a.min.x <= b.max.x && a.max.x >= b.min.x && a.min.y <= b.max.y && a.max.y >= b.min.y && a.min.z <= b.max.z &&
           a.max.z >= b.min.z;
}

af_vec3 af_aabb_closest_point(af_aabb box, af_vec3 point) {
    return af_vec3_clamp(point, box.min, box.max);
}

af_aabb af_aabb_transform(af_aabb box, af_mat4 matrix) {
    if (!af_aabb_is_valid(box))
        return af_aabb_empty();
    af_vec3 center = af_aabb_center(box);
    af_vec3 ext = af_aabb_extents(box);
    af_vec3 new_center = af_mat4_transform_point(matrix, center);
    const float *m = matrix.elements;
    af_vec3 new_ext = {
        fabsf(m[0]) * ext.x + fabsf(m[4]) * ext.y + fabsf(m[8]) * ext.z,
        fabsf(m[1]) * ext.x + fabsf(m[5]) * ext.y + fabsf(m[9]) * ext.z,
        fabsf(m[2]) * ext.x + fabsf(m[6]) * ext.y + fabsf(m[10]) * ext.z,
    };
    return af_aabb_from_center_extents(new_center, new_ext);
}

bool af_sphere_contains_point(af_sphere sphere, af_vec3 point) {
    return sphere.radius >= 0.0f && af_vec3_distance_sq(sphere.center, point) <= sphere.radius * sphere.radius;
}

bool af_sphere_intersects_sphere(af_sphere a, af_sphere b) {
    if (a.radius < 0.0f || b.radius < 0.0f)
        return false;
    float sum = a.radius + b.radius;
    return af_vec3_distance_sq(a.center, b.center) <= sum * sum;
}

bool af_sphere_intersects_aabb(af_sphere sphere, af_aabb box) {
    if (sphere.radius < 0.0f || !af_aabb_is_valid(box))
        return false;
    af_vec3 closest = af_aabb_closest_point(box, sphere.center);
    return af_vec3_distance_sq(closest, sphere.center) <= sphere.radius * sphere.radius;
}

af_plane af_plane_from_point_normal(af_vec3 point, af_vec3 normal) {
    af_vec3 n = af_vec3_normalize(normal);
    return (af_plane){.normal = n, .d = -af_vec3_dot(n, point)};
}

float af_plane_signed_distance(af_plane plane, af_vec3 point) {
    return af_vec3_dot(plane.normal, point) + plane.d;
}

af_vec3 af_ray_point_at(af_ray ray, float t) {
    return af_vec3_add(ray.origin, af_vec3_scale(ray.direction, t));
}

bool af_ray_intersect_aabb(af_ray ray, af_aabb box, float *out_tmin, float *out_tmax) {
    if (!af_aabb_is_valid(box))
        return false;
    float tmin = 0.0f;
    float tmax = FLT_MAX;
    const float o[3] = {ray.origin.x, ray.origin.y, ray.origin.z};
    const float d[3] = {ray.direction.x, ray.direction.y, ray.direction.z};
    const float bmin[3] = {box.min.x, box.min.y, box.min.z};
    const float bmax[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; ++i) {
        if (fabsf(d[i]) < 1e-12f) {
            if (o[i] < bmin[i] || o[i] > bmax[i])
                return false;
        } else {
            float inv = 1.0f / d[i];
            float t1 = (bmin[i] - o[i]) * inv;
            float t2 = (bmax[i] - o[i]) * inv;
            if (t1 > t2) {
                float tmp = t1;
                t1 = t2;
                t2 = tmp;
            }
            if (t1 > tmin)
                tmin = t1;
            if (t2 < tmax)
                tmax = t2;
            if (tmin > tmax)
                return false;
        }
    }
    if (out_tmin)
        *out_tmin = tmin;
    if (out_tmax)
        *out_tmax = tmax;
    return true;
}

bool af_ray_intersect_sphere(af_ray ray, af_sphere sphere, float *out_t) {
    if (sphere.radius < 0.0f)
        return false;
    float a = af_vec3_dot(ray.direction, ray.direction);
    if (a <= 1e-12f)
        return false;
    af_vec3 oc = af_vec3_sub(ray.origin, sphere.center);
    float b = 2.0f * af_vec3_dot(oc, ray.direction);
    float c = af_vec3_dot(oc, oc) - sphere.radius * sphere.radius;
    float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f)
        return false;
    float sq = sqrtf(disc);
    float t0 = (-b - sq) / (2.0f * a);
    float t1 = (-b + sq) / (2.0f * a);
    float hit = t0 >= 0.0f ? t0 : t1;
    if (hit < 0.0f)
        return false;
    if (out_t)
        *out_t = hit;
    return true;
}

bool af_ray_intersect_plane(af_ray ray, af_plane plane, float *out_t) {
    float denom = af_vec3_dot(plane.normal, ray.direction);
    if (fabsf(denom) < 1e-8f)
        return false;
    float t = -(af_vec3_dot(plane.normal, ray.origin) + plane.d) / denom;
    if (t < 0.0f)
        return false;
    if (out_t)
        *out_t = t;
    return true;
}

bool af_ray_intersect_triangle(af_ray ray, af_vec3 v0, af_vec3 v1, af_vec3 v2, float *out_t, float *out_u,
                               float *out_v) {
    af_vec3 e1 = af_vec3_sub(v1, v0);
    af_vec3 e2 = af_vec3_sub(v2, v0);
    af_vec3 p = af_vec3_cross(ray.direction, e2);
    float det = af_vec3_dot(e1, p);
    if (fabsf(det) < 1e-8f)
        return false;
    float inv_det = 1.0f / det;
    af_vec3 tvec = af_vec3_sub(ray.origin, v0);
    float u = af_vec3_dot(tvec, p) * inv_det;
    if (u < 0.0f || u > 1.0f)
        return false;
    af_vec3 q = af_vec3_cross(tvec, e1);
    float v = af_vec3_dot(ray.direction, q) * inv_det;
    if (v < 0.0f || u + v > 1.0f)
        return false;
    float t = af_vec3_dot(e2, q) * inv_det;
    if (t < 0.0f)
        return false;
    if (out_t)
        *out_t = t;
    if (out_u)
        *out_u = u;
    if (out_v)
        *out_v = v;
    return true;
}

static af_plane normalize_plane_vec4(af_vec4 p) {
    float len = af_vec3_length((af_vec3){p.x, p.y, p.z});
    if (len <= 1e-12f || !isfinite(len))
        return (af_plane){0};
    return (af_plane){.normal = {p.x / len, p.y / len, p.z / len}, .d = p.w / len};
}

af_frustum af_frustum_from_view_proj(af_mat4 vp) {
    const float *m = vp.elements;
    af_vec4 r0 = {m[0], m[4], m[8], m[12]};
    af_vec4 r1 = {m[1], m[5], m[9], m[13]};
    af_vec4 r2 = {m[2], m[6], m[10], m[14]};
    af_vec4 r3 = {m[3], m[7], m[11], m[15]};
    af_frustum f;
    /* Clip space: -w <= x <= w, -w <= y <= w, 0 <= z <= w (Vulkan/Metal depth [0,1]). */
    f.planes[0] = normalize_plane_vec4(af_vec4_add(r3, r0)); /* Left: x + w >= 0 */
    f.planes[1] = normalize_plane_vec4(af_vec4_sub(r3, r0)); /* Right: w - x >= 0 */
    f.planes[2] = normalize_plane_vec4(af_vec4_add(r3, r1)); /* Bottom/Top (y + w >= 0) */
    f.planes[3] = normalize_plane_vec4(af_vec4_sub(r3, r1)); /* Top/Bottom (w - y >= 0) */
    f.planes[4] = normalize_plane_vec4(r2);                  /* Near: z >= 0 */
    f.planes[5] = normalize_plane_vec4(af_vec4_sub(r3, r2)); /* Far: w - z >= 0 */
    return f;
}

bool af_frustum_contains_point(const af_frustum *frustum, af_vec3 point) {
    if (!frustum)
        return false;
    for (int i = 0; i < 6; ++i)
        if (af_plane_signed_distance(frustum->planes[i], point) < 0.0f)
            return false;
    return true;
}

bool af_frustum_intersects_sphere(const af_frustum *frustum, af_sphere sphere) {
    if (!frustum || sphere.radius < 0.0f)
        return false;
    for (int i = 0; i < 6; ++i)
        if (af_plane_signed_distance(frustum->planes[i], sphere.center) < -sphere.radius)
            return false;
    return true;
}

bool af_frustum_intersects_aabb(const af_frustum *frustum, af_aabb box) {
    if (!frustum || !af_aabb_is_valid(box))
        return false;
    for (int i = 0; i < 6; ++i) {
        af_plane p = frustum->planes[i];
        af_vec3 pos_v = {
            p.normal.x >= 0.0f ? box.max.x : box.min.x,
            p.normal.y >= 0.0f ? box.max.y : box.min.y,
            p.normal.z >= 0.0f ? box.max.z : box.min.z,
        };
        if (af_plane_signed_distance(p, pos_v) < 0.0f)
            return false;
    }
    return true;
}
