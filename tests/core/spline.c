/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/spline.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static bool nearf(float a, float b, float eps) {
    return fabsf(a - b) < eps;
}

int main(void) {
    /* Cubic Bezier straight line and arc */
    af_vec3 b0 = {0, 0, 0}, b1 = {1, 2, 0}, b2 = {2, 2, 0}, b3 = {3, 0, 0};
    af_vec3 bmid = af_bezier3_eval(b0, b1, b2, b3, 0.5f);
    CHECK(nearf(bmid.x, 1.5f, 1e-4f) && nearf(bmid.y, 1.5f, 1e-4f));
    af_vec3 bt = af_bezier3_tangent(b0, b1, b2, b3, 0.5f);
    CHECK(nearf(bt.x, 1.0f, 1e-4f) && nearf(bt.y, 0.0f, 1e-4f));

    /* Straight open Catmull-Rom spline with exact length & arc-length sampling */
    af_vec3 line_pts[] = {{0, 0, 0}, {5, 0, 0}, {10, 0, 0}};
    af_spline *line = af_spline_create(line_pts, 3, false, 0.0f);
    CHECK(line != NULL);
    CHECK(af_spline_point_count(line) == 3 && !af_spline_is_closed(line));
    CHECK(nearf(af_spline_length(line), 10.0f, 1e-2f));
    af_spline_sample s3 = af_spline_sample_distance(line, 3.0f, (af_vec3){0, 1, 0});
    CHECK(nearf(s3.position.x, 3.0f, 2e-2f) && nearf(s3.tangent.x, 1.0f, 1e-3f));
    CHECK(nearf(s3.up.y, 1.0f, 1e-3f) && nearf(af_vec3_dot(s3.right, s3.tangent), 0.0f, 1e-4f));

    /* Closest-point projection */
    af_spline_sample closest = af_spline_closest_point(line, (af_vec3){7.25f, 3.0f, -2.0f}, (af_vec3){0, 1, 0});
    CHECK(nearf(closest.position.x, 7.25f, 2e-2f) && nearf(closest.position.y, 0.0f, 1e-3f));

    /* Control point mutation rebuilds arc table */
    CHECK(af_spline_set_point(line, 2, (af_vec3){20, 0, 0}));
    CHECK(nearf(af_spline_length(line), 20.0f, 5e-2f));
    af_spline_destroy(line);

    /* Closed loop spline */
    af_vec3 loop_pts[] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}};
    af_spline *loop = af_spline_create(loop_pts, 4, true, 0.0f);
    CHECK(loop != NULL && af_spline_is_closed(loop));
    af_vec3 p_start = af_spline_eval(loop, 0.0f);
    af_vec3 p_wrap = af_spline_eval(loop, 1.0f);
    CHECK(af_vec3_distance(p_start, p_wrap) < 1e-4f);
    CHECK(af_spline_length(loop) > 5.7f && af_spline_length(loop) < 6.4f);
    af_spline_sample wrap_dist =
        af_spline_sample_distance(loop, af_spline_length(loop) + 0.5f, (af_vec3){0, 1, 0});
    af_spline_sample base_dist = af_spline_sample_distance(loop, 0.5f, (af_vec3){0, 1, 0});
    CHECK(af_vec3_distance(wrap_dist.position, base_dist.position) < 1e-3f);
    af_spline_destroy(loop);

    /* Validation */
    CHECK(af_spline_create(line_pts, 1, false, 0.0f) == NULL);
    CHECK(af_spline_create(line_pts, 2, true, 0.0f) == NULL);

    puts("Afterlight spline: Bezier, open/closed Catmull-Rom, arc-length and closest-point tests passed.");
    return 0;
}
