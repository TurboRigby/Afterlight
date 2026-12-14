/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_TRIGGER_H
#define AFTERLIGHT_TRIGGER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/collision.h>
#include <afterlight/scene.h>

#define AF_TRIGGER_MAX_ACTIVE 128u

typedef enum af_trigger_event_type {
    AF_TRIGGER_ENTER = 0,
    AF_TRIGGER_STAY = 1,
    AF_TRIGGER_EXIT = 2
} af_trigger_event_type;

typedef struct af_trigger_event {
    af_trigger_event_type type;
    af_object_id actor;
    af_object_id trigger;
    float dwell_seconds;
} af_trigger_event;

typedef struct af_trigger_pair {
    af_object_id actor;
    af_object_id trigger;
    float dwell_seconds;
    bool seen_this_step;
} af_trigger_pair;

typedef struct af_trigger_tracker {
    af_trigger_pair active[AF_TRIGGER_MAX_ACTIVE];
    size_t active_count;
} af_trigger_tracker;

void af_trigger_tracker_reset(af_trigger_tracker *tracker);

/* Steps trigger overlap tracking for one actor's upright capsule (half_height=0 for sphere).
   Emits ENTER/STAY/EXIT events; returns total events produced (writes up to capacity). */
size_t af_trigger_tracker_update_capsule(af_trigger_tracker *tracker, const af_scene *scene, af_object_id actor,
                                         af_vec3 center, float radius, float half_height, uint32_t layer_mask,
                                         float dt, af_trigger_event *out_events, size_t capacity);

bool af_trigger_tracker_is_inside(const af_trigger_tracker *tracker, af_object_id actor, af_object_id trigger);
float af_trigger_tracker_dwell(const af_trigger_tracker *tracker, af_object_id actor, af_object_id trigger);

#endif
