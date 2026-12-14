/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/simulation.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
unsigned af_fixed_clock_advance(af_fixed_clock *clock, double elapsed, bool paused, bool single_step) {
    if (!clock)
        return 0;
    clock->steps = 0;
    if (!isfinite(elapsed) || elapsed < 0)
        elapsed = 0;
    if (paused) {
        clock->accumulator = 0;
        clock->alpha = 1;
        clock->steps = single_step ? 1u : 0u;
    } else {
        double accepted = fmin(elapsed, 0.25);
        clock->dropped_seconds += elapsed - accepted;
        clock->accumulator += accepted;
        while (clock->accumulator + 1e-12 >= AF_FIXED_DELTA && clock->steps < AF_FIXED_MAX_STEPS) {
            clock->accumulator -= AF_FIXED_DELTA;
            ++clock->steps;
        }
        if (clock->accumulator >= AF_FIXED_DELTA) {
            double dropped = floor(clock->accumulator / AF_FIXED_DELTA) * AF_FIXED_DELTA;
            clock->accumulator -= dropped;
            clock->dropped_seconds += dropped;
        }
        clock->accumulator = fmax(0, clock->accumulator);
        clock->alpha = fmin(clock->accumulator / AF_FIXED_DELTA, 1);
    }
    clock->ticks += clock->steps;
    return clock->steps;
}

af_time_controller af_time_controller_default(void) {
    return (af_time_controller){
        .time_scale = 1.0,
        .target_scale = 1.0,
        .blend_speed = 0.0,
        .hit_stop_remaining = 0.0,
        .total_real_seconds = 0.0,
        .total_scaled_seconds = 0.0,
    };
}

void af_time_controller_set_scale(af_time_controller *ctrl, double target_scale, double blend_speed) {
    if (!ctrl || !isfinite(target_scale) || target_scale < 0.0)
        return;
    ctrl->target_scale = fmin(target_scale, 16.0);
    ctrl->blend_speed = (isfinite(blend_speed) && blend_speed > 0.0) ? blend_speed : 0.0;
    if (ctrl->blend_speed == 0.0)
        ctrl->time_scale = ctrl->target_scale;
}

void af_time_controller_trigger_hit_stop(af_time_controller *ctrl, double duration_seconds) {
    if (!ctrl || !isfinite(duration_seconds) || duration_seconds <= 0.0)
        return;
    if (duration_seconds > ctrl->hit_stop_remaining)
        ctrl->hit_stop_remaining = fmin(duration_seconds, 5.0);
}

bool af_time_controller_in_hit_stop(const af_time_controller *ctrl) {
    return ctrl && ctrl->hit_stop_remaining > 0.0;
}

double af_time_controller_step(af_time_controller *ctrl, double real_delta) {
    if (!ctrl || !isfinite(real_delta) || real_delta <= 0.0)
        return 0.0;
    ctrl->total_real_seconds += real_delta;
    if (ctrl->hit_stop_remaining > 0.0) {
        if (real_delta <= ctrl->hit_stop_remaining) {
            ctrl->hit_stop_remaining -= real_delta;
            return 0.0;
        }
        real_delta -= ctrl->hit_stop_remaining;
        ctrl->hit_stop_remaining = 0.0;
    }
    if (ctrl->blend_speed > 0.0) {
        double alpha = 1.0 - exp(-ctrl->blend_speed * real_delta);
        ctrl->time_scale += (ctrl->target_scale - ctrl->time_scale) * alpha;
    } else {
        ctrl->time_scale = ctrl->target_scale;
    }
    double scaled = real_delta * ctrl->time_scale;
    ctrl->total_scaled_seconds += scaled;
    return scaled;
}

af_frame_profiler af_frame_profiler_init(double budget_ms) {
    af_frame_profiler p = {0};
    p.budget_ms = (isfinite(budget_ms) && budget_ms > 0.0) ? budget_ms : (1000.0 / 60.0);
    return p;
}

void af_frame_profiler_push(af_frame_profiler *profiler, double frame_ms) {
    if (!profiler || !isfinite(frame_ms) || frame_ms < 0.0)
        return;
    profiler->samples_ms[profiler->head] = frame_ms;
    profiler->head = (profiler->head + 1u) % AF_FRAME_PROFILER_CAPACITY;
    if (profiler->count < AF_FRAME_PROFILER_CAPACITY)
        profiler->count++;
    profiler->total_frames++;
    if (frame_ms > profiler->budget_ms)
        profiler->over_budget_frames++;
}

static int cmp_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da > db) - (da < db);
}

af_frame_profile_summary af_frame_profiler_summary(const af_frame_profiler *profiler) {
    af_frame_profile_summary s = {0};
    if (!profiler || profiler->count == 0)
        return s;
    double sorted[AF_FRAME_PROFILER_CAPACITY];
    double sum = 0.0;
    for (size_t i = 0; i < profiler->count; ++i) {
        sorted[i] = profiler->samples_ms[i];
        sum += sorted[i];
    }
    qsort(sorted, profiler->count, sizeof(double), cmp_double);
    s.sample_count = profiler->count;
    s.total_frames = profiler->total_frames;
    s.over_budget_frames = profiler->over_budget_frames;
    s.min_ms = sorted[0];
    s.max_ms = sorted[profiler->count - 1u];
    s.avg_ms = sum / (double)profiler->count;
    s.fps = s.avg_ms > 1e-6 ? 1000.0 / s.avg_ms : 0.0;
    size_t idx95 = (size_t)ceil(0.95 * (double)profiler->count);
    if (idx95 > 0)
        idx95--;
    if (idx95 >= profiler->count)
        idx95 = profiler->count - 1u;
    size_t idx99 = (size_t)ceil(0.99 * (double)profiler->count);
    if (idx99 > 0)
        idx99--;
    if (idx99 >= profiler->count)
        idx99 = profiler->count - 1u;
    s.p95_ms = sorted[idx95];
    s.p99_ms = sorted[idx99];
    return s;
}

void af_frame_profiler_reset(af_frame_profiler *profiler) {
    if (!profiler)
        return;
    double budget = profiler->budget_ms;
    memset(profiler, 0, sizeof(*profiler));
    profiler->budget_ms = budget;
}
