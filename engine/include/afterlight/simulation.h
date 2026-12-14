/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_SIMULATION_H
#define AFTERLIGHT_SIMULATION_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define AF_FIXED_DELTA (1.0 / 60.0)
#define AF_FIXED_MAX_STEPS 8u
#define AF_FRAME_PROFILER_CAPACITY 128u

typedef struct af_fixed_clock {
    double accumulator, alpha, dropped_seconds;
    uint64_t ticks;
    unsigned steps;
} af_fixed_clock;
/* Drops excess elapsed time rather than accumulating unbounded catch-up work.
   A paused single step advances exactly one tick and presents the current pose. */
unsigned af_fixed_clock_advance(af_fixed_clock *clock, double elapsed, bool paused, bool single_step);

/* Time-scale and hit-stop freeze controller for gameplay feel. */
typedef struct af_time_controller {
    double time_scale;
    double target_scale;
    double blend_speed;        /* Exponential blend speed toward target_scale (0 = instant). */
    double hit_stop_remaining; /* Real-time seconds remaining in freeze frame. */
    double total_real_seconds;
    double total_scaled_seconds;
} af_time_controller;

af_time_controller af_time_controller_default(void);
void af_time_controller_set_scale(af_time_controller *ctrl, double target_scale, double blend_speed);
void af_time_controller_trigger_hit_stop(af_time_controller *ctrl, double duration_seconds);
bool af_time_controller_in_hit_stop(const af_time_controller *ctrl);
double af_time_controller_step(af_time_controller *ctrl, double real_delta);

/* Rolling frame-time ring buffer with percentile statistics. */
typedef struct af_frame_profiler {
    double samples_ms[AF_FRAME_PROFILER_CAPACITY];
    size_t head;
    size_t count;
    double budget_ms;
    uint64_t total_frames;
    uint64_t over_budget_frames;
} af_frame_profiler;

typedef struct af_frame_profile_summary {
    double min_ms, max_ms, avg_ms, p95_ms, p99_ms, fps;
    size_t sample_count;
    uint64_t total_frames, over_budget_frames;
} af_frame_profile_summary;

af_frame_profiler af_frame_profiler_init(double budget_ms);
void af_frame_profiler_push(af_frame_profiler *profiler, double frame_ms);
af_frame_profile_summary af_frame_profiler_summary(const af_frame_profiler *profiler);
void af_frame_profiler_reset(af_frame_profiler *profiler);
#endif
