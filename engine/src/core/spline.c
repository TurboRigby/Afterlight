/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/spline.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define AF_SPLINE_ARC_SAMPLES_PER_SEG 32u

struct af_spline {
    af_vec3 *points;
    size_t count;
    bool closed;
    float tension;
    float *arc_lengths;
    size_t arc_count;
    float total_length;
};

af_vec3 af_bezier3_eval(af_vec3 p0, af_vec3 p1, af_vec3 p2, af_vec3 p3, float t) {
    float u = 1.0f - t;
    float b0 = u * u * u;
    float b1 = 3.0f * u * u * t;
    float b2 = 3.0f * u * t * t;
    float b3 = t * t * t;
    return (af_vec3){
        b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x,
        b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y,
        b0 * p0.z + b1 * p1.z + b2 * p2.z + b3 * p3.z,
    };
}

af_vec3 af_bezier3_tangent(af_vec3 p0, af_vec3 p1, af_vec3 p2, af_vec3 p3, float t) {
    float u = 1.0f - t;
    af_vec3 d0 = af_vec3_scale(af_vec3_sub(p1, p0), 3.0f * u * u);
    af_vec3 d1 = af_vec3_scale(af_vec3_sub(p2, p1), 6.0f * u * t);
    af_vec3 d2 = af_vec3_scale(af_vec3_sub(p3, p2), 3.0f * t * t);
    return af_vec3_normalize(af_vec3_add(d0, af_vec3_add(d1, d2)));
}

static size_t segment_count(const af_spline *s) {
    return s->closed ? s->count : (s->count - 1u);
}

static af_vec3 control_at(const af_spline *s, int64_t idx) {
    if (s->closed) {
        int64_t n = (int64_t)s->count;
        int64_t m = ((idx % n) + n) % n;
        return s->points[(size_t)m];
    }
    if (idx < 0)
        return s->points[0];
    if ((size_t)idx >= s->count)
        return s->points[s->count - 1u];
    return s->points[(size_t)idx];
}

static void segment_points(const af_spline *s, size_t seg, af_vec3 out[4]) {
    int64_t i = (int64_t)seg;
    out[0] = control_at(s, i - 1);
    out[1] = control_at(s, i);
    out[2] = control_at(s, i + 1);
    out[3] = control_at(s, i + 2);
}

static af_vec3 catmull_eval(const af_vec3 p[4], float u, float tension) {
    float s = (1.0f - tension) * 0.5f;
    float u2 = u * u;
    float u3 = u2 * u;
    af_vec3 m0 = af_vec3_scale(af_vec3_sub(p[2], p[0]), s);
    af_vec3 m1 = af_vec3_scale(af_vec3_sub(p[3], p[1]), s);
    float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
    float h10 = u3 - 2.0f * u2 + u;
    float h01 = -2.0f * u3 + 3.0f * u2;
    float h11 = u3 - u2;
    return af_vec3_add(af_vec3_add(af_vec3_scale(p[1], h00), af_vec3_scale(m0, h10)),
                       af_vec3_add(af_vec3_scale(p[2], h01), af_vec3_scale(m1, h11)));
}

static af_vec3 catmull_deriv(const af_vec3 p[4], float u, float tension) {
    float s = (1.0f - tension) * 0.5f;
    float u2 = u * u;
    af_vec3 m0 = af_vec3_scale(af_vec3_sub(p[2], p[0]), s);
    af_vec3 m1 = af_vec3_scale(af_vec3_sub(p[3], p[1]), s);
    float dh00 = 6.0f * u2 - 6.0f * u;
    float dh10 = 3.0f * u2 - 4.0f * u + 1.0f;
    float dh01 = -6.0f * u2 + 6.0f * u;
    float dh11 = 3.0f * u2 - 2.0f * u;
    return af_vec3_add(af_vec3_add(af_vec3_scale(p[1], dh00), af_vec3_scale(m0, dh10)),
                       af_vec3_add(af_vec3_scale(p[2], dh01), af_vec3_scale(m1, dh11)));
}

static float normalize_param(const af_spline *s, float t) {
    if (!isfinite(t))
        return 0.0f;
    if (s->closed) {
        float w = fmodf(t, 1.0f);
        return w < 0.0f ? w + 1.0f : w;
    }
    return af_saturate(t);
}

static void rebuild_arc_table(af_spline *s) {
    size_t segs = segment_count(s);
    size_t n = segs * AF_SPLINE_ARC_SAMPLES_PER_SEG;
    s->arc_lengths[0] = 0.0f;
    af_vec3 prev = af_spline_eval(s, 0.0f);
    float accum = 0.0f;
    for (size_t i = 1; i <= n; ++i) {
        float t = (float)i / (float)n;
        af_vec3 cur = af_spline_eval(s, t);
        accum += af_vec3_distance(prev, cur);
        s->arc_lengths[i] = accum;
        prev = cur;
    }
    s->total_length = accum;
}

af_spline *af_spline_create(const af_vec3 *points, size_t count, bool closed, float tension) {
    if (!points || count < (closed ? 3u : 2u) || !isfinite(tension))
        return NULL;
    for (size_t i = 0; i < count; ++i) {
        if (!isfinite(points[i].x) || !isfinite(points[i].y) || !isfinite(points[i].z))
            return NULL;
    }
    af_spline *s = calloc(1, sizeof(*s));
    if (!s)
        return NULL;
    s->points = malloc(count * sizeof(af_vec3));
    size_t segs = closed ? count : (count - 1u);
    s->arc_count = segs * AF_SPLINE_ARC_SAMPLES_PER_SEG + 1u;
    s->arc_lengths = malloc(s->arc_count * sizeof(float));
    if (!s->points || !s->arc_lengths) {
        af_spline_destroy(s);
        return NULL;
    }
    memcpy(s->points, points, count * sizeof(af_vec3));
    s->count = count;
    s->closed = closed;
    s->tension = af_clamp(tension, -1.0f, 1.0f);
    rebuild_arc_table(s);
    return s;
}

void af_spline_destroy(af_spline *spline) {
    if (!spline)
        return;
    free(spline->points);
    free(spline->arc_lengths);
    free(spline);
}

size_t af_spline_point_count(const af_spline *spline) {
    return spline ? spline->count : 0u;
}

bool af_spline_is_closed(const af_spline *spline) {
    return spline ? spline->closed : false;
}

af_vec3 af_spline_get_point(const af_spline *spline, size_t index) {
    if (!spline || index >= spline->count)
        return (af_vec3){0};
    return spline->points[index];
}

bool af_spline_set_point(af_spline *spline, size_t index, af_vec3 position) {
    if (!spline || index >= spline->count || !isfinite(position.x) || !isfinite(position.y) || !isfinite(position.z))
        return false;
    spline->points[index] = position;
    rebuild_arc_table(spline);
    return true;
}

float af_spline_length(const af_spline *spline) {
    return spline ? spline->total_length : 0.0f;
}

af_vec3 af_spline_eval(const af_spline *spline, float t) {
    if (!spline)
        return (af_vec3){0};
    float nt = normalize_param(spline, t);
    size_t segs = segment_count(spline);
    float scaled = nt * (float)segs;
    size_t seg = (size_t)floorf(scaled);
    float u = scaled - (float)seg;
    if (seg >= segs) {
        seg = segs - 1u;
        u = 1.0f;
    }
    af_vec3 p[4];
    segment_points(spline, seg, p);
    return catmull_eval(p, u, spline->tension);
}

af_vec3 af_spline_tangent(const af_spline *spline, float t) {
    if (!spline)
        return (af_vec3){0, 0, -1};
    float nt = normalize_param(spline, t);
    size_t segs = segment_count(spline);
    float scaled = nt * (float)segs;
    size_t seg = (size_t)floorf(scaled);
    float u = scaled - (float)seg;
    if (seg >= segs) {
        seg = segs - 1u;
        u = 1.0f;
    }
    af_vec3 p[4];
    segment_points(spline, seg, p);
    af_vec3 d = af_vec3_normalize(catmull_deriv(p, u, spline->tension));
    if (af_vec3_length_sq(d) == 0.0f) {
        af_vec3 fallback = af_vec3_normalize(af_vec3_sub(p[2], p[1]));
        return af_vec3_length_sq(fallback) > 0.0f ? fallback : (af_vec3){0, 0, -1};
    }
    return d;
}

static float t_to_distance(const af_spline *s, float t) {
    size_t n = s->arc_count - 1u;
    float f = af_saturate(t) * (float)n;
    size_t i = (size_t)floorf(f);
    if (i >= n)
        return s->total_length;
    float frac = f - (float)i;
    return af_lerp(s->arc_lengths[i], s->arc_lengths[i + 1u], frac);
}

af_spline_sample af_spline_sample_t(const af_spline *spline, float t, af_vec3 up_hint) {
    af_spline_sample out = {0};
    if (!spline)
        return out;
    float nt = normalize_param(spline, t);
    out.t = nt;
    out.distance = t_to_distance(spline, nt);
    out.position = af_spline_eval(spline, nt);
    out.tangent = af_spline_tangent(spline, nt);
    af_vec3 hint = af_vec3_normalize(up_hint);
    if (af_vec3_length_sq(hint) == 0.0f)
        hint = (af_vec3){0.0f, 1.0f, 0.0f};
    af_vec3 right = af_vec3_normalize(af_vec3_cross(out.tangent, hint));
    if (af_vec3_length_sq(right) == 0.0f) {
        af_vec3 alt = fabsf(out.tangent.y) < 0.9f ? (af_vec3){0.0f, 1.0f, 0.0f} : (af_vec3){1.0f, 0.0f, 0.0f};
        right = af_vec3_normalize(af_vec3_cross(out.tangent, alt));
    }
    out.right = right;
    out.up = af_vec3_normalize(af_vec3_cross(right, out.tangent));
    return out;
}

float af_spline_distance_to_t(const af_spline *spline, float distance) {
    if (!spline || spline->total_length <= 1e-8f || !isfinite(distance))
        return 0.0f;
    float d = distance;
    if (spline->closed) {
        d = fmodf(d, spline->total_length);
        if (d < 0.0f)
            d += spline->total_length;
    } else {
        d = af_clamp(d, 0.0f, spline->total_length);
    }
    size_t lo = 0u, hi = spline->arc_count - 1u;
    while (lo + 1u < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        if (spline->arc_lengths[mid] <= d)
            lo = mid;
        else
            hi = mid;
    }
    float span = spline->arc_lengths[hi] - spline->arc_lengths[lo];
    float frac = span > 1e-8f ? (d - spline->arc_lengths[lo]) / span : 0.0f;
    return ((float)lo + af_saturate(frac)) / (float)(spline->arc_count - 1u);
}

af_spline_sample af_spline_sample_distance(const af_spline *spline, float distance, af_vec3 up_hint) {
    return af_spline_sample_t(spline, af_spline_distance_to_t(spline, distance), up_hint);
}

af_spline_sample af_spline_closest_point(const af_spline *spline, af_vec3 point, af_vec3 up_hint) {
    if (!spline)
        return (af_spline_sample){0};
    size_t samples = spline->arc_count;
    float best_t = 0.0f;
    float best_d2 = FLT_MAX;
    for (size_t i = 0; i < samples; ++i) {
        float t = (float)i / (float)(samples - 1u);
        float d2 = af_vec3_distance_sq(af_spline_eval(spline, t), point);
        if (d2 < best_d2) {
            best_d2 = d2;
            best_t = t;
        }
    }
    /* Golden-section local refinement around the best coarse sample. */
    float step = 1.0f / (float)(samples - 1u);
    float a = spline->closed ? (best_t - step) : fmaxf(0.0f, best_t - step);
    float b = spline->closed ? (best_t + step) : fminf(1.0f, best_t + step);
    const float inv_phi = 0.61803398875f;
    for (int iter = 0; iter < 16; ++iter) {
        float c = b - (b - a) * inv_phi;
        float d = a + (b - a) * inv_phi;
        float dc = af_vec3_distance_sq(af_spline_eval(spline, c), point);
        float dd = af_vec3_distance_sq(af_spline_eval(spline, d), point);
        if (dc < dd)
            b = d;
        else
            a = c;
    }
    return af_spline_sample_t(spline, 0.5f * (a + b), up_hint);
}
