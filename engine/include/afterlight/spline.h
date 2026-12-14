/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_SPLINE_H
#define AFTERLIGHT_SPLINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/math.h>

typedef struct af_spline af_spline;

typedef struct af_spline_sample {
    af_vec3 position;
    af_vec3 tangent;
    af_vec3 up;
    af_vec3 right;
    float distance;
    float t; /* Normalized [0, 1] parameter across the entire spline. */
} af_spline_sample;

/* Standalone cubic Bezier curve evaluation (t in [0, 1]). */
af_vec3 af_bezier3_eval(af_vec3 p0, af_vec3 p1, af_vec3 p2, af_vec3 p3, float t);
af_vec3 af_bezier3_tangent(af_vec3 p0, af_vec3 p1, af_vec3 p2, af_vec3 p3, float t);

/* Catmull-Rom 3D spline with precomputed arc-length table.
   Requires at least 2 points (at least 3 for a closed loop). */
af_spline *af_spline_create(const af_vec3 *points, size_t count, bool closed, float tension);
void af_spline_destroy(af_spline *spline);

size_t af_spline_point_count(const af_spline *spline);
bool af_spline_is_closed(const af_spline *spline);
af_vec3 af_spline_get_point(const af_spline *spline, size_t index);
bool af_spline_set_point(af_spline *spline, size_t index, af_vec3 position);
float af_spline_length(const af_spline *spline);

/* Evaluate by normalized parameter t in [0, 1] (wraps if closed, clamps if open). */
af_vec3 af_spline_eval(const af_spline *spline, float t);
af_vec3 af_spline_tangent(const af_spline *spline, float t);
af_spline_sample af_spline_sample_t(const af_spline *spline, float t, af_vec3 up_hint);

/* Arc-length parameterized sampling (distance in meters along curve). */
float af_spline_distance_to_t(const af_spline *spline, float distance);
af_spline_sample af_spline_sample_distance(const af_spline *spline, float distance, af_vec3 up_hint);

/* Finds the closest sample on the spline to a world-space query point. */
af_spline_sample af_spline_closest_point(const af_spline *spline, af_vec3 point, af_vec3 up_hint);

#endif
