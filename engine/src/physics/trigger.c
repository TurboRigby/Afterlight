/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/trigger.h>
#include <math.h>
#include <string.h>

void af_trigger_tracker_reset(af_trigger_tracker *tracker) {
    if (tracker)
        memset(tracker, 0, sizeof(*tracker));
}

static af_trigger_pair *find_pair(af_trigger_tracker *tracker, af_object_id actor, af_object_id trigger) {
    for (size_t i = 0; i < tracker->active_count; ++i)
        if (tracker->active[i].actor == actor && tracker->active[i].trigger == trigger)
            return &tracker->active[i];
    return NULL;
}

static void push_event(af_trigger_event *out, size_t cap, size_t *total, af_trigger_event_type type, af_object_id actor,
                       af_object_id trigger, float dwell) {
    if (out && *total < cap)
        out[*total] = (af_trigger_event){.type = type, .actor = actor, .trigger = trigger, .dwell_seconds = dwell};
    (*total)++;
}

size_t af_trigger_tracker_update_capsule(af_trigger_tracker *tracker, const af_scene *scene, af_object_id actor,
                                         af_vec3 center, float radius, float half_height, uint32_t layer_mask,
                                         float dt, af_trigger_event *out_events, size_t capacity) {
    if (!tracker || !scene)
        return 0u;
    float safe_dt = (isfinite(dt) && dt > 0.0f) ? dt : 0.0f;
    for (size_t i = 0; i < tracker->active_count; ++i)
        if (tracker->active[i].actor == actor)
            tracker->active[i].seen_this_step = false;

    af_query_filter flt = af_query_filter_default();
    flt.ignore = actor;
    flt.mask = layer_mask;
    flt.include_triggers = true;

    af_collision_hit hits[64];
    size_t hit_count = af_scene_overlap_capsule(scene, center, radius, half_height, flt, hits, 64u);
    if (hit_count > 64u)
        hit_count = 64u;

    size_t events = 0u;
    for (size_t i = 0; i < hit_count; ++i) {
        if (!hits[i].trigger)
            continue;
        af_object_id trig = hits[i].object;
        /* Deduplicate multiple compound parts belonging to the same trigger object. */
        bool dup = false;
        for (size_t j = 0; j < i; ++j)
            if (hits[j].trigger && hits[j].object == trig) {
                dup = true;
                break;
            }
        if (dup)
            continue;
        af_trigger_pair *pair = find_pair(tracker, actor, trig);
        if (pair) {
            pair->seen_this_step = true;
            pair->dwell_seconds += safe_dt;
            push_event(out_events, capacity, &events, AF_TRIGGER_STAY, actor, trig, pair->dwell_seconds);
        } else if (tracker->active_count < AF_TRIGGER_MAX_ACTIVE) {
            tracker->active[tracker->active_count++] =
                (af_trigger_pair){.actor = actor, .trigger = trig, .dwell_seconds = 0.0f, .seen_this_step = true};
            push_event(out_events, capacity, &events, AF_TRIGGER_ENTER, actor, trig, 0.0f);
        }
    }

    size_t write = 0u;
    for (size_t i = 0; i < tracker->active_count; ++i) {
        af_trigger_pair p = tracker->active[i];
        if (p.actor == actor && !p.seen_this_step) {
            push_event(out_events, capacity, &events, AF_TRIGGER_EXIT, p.actor, p.trigger, p.dwell_seconds);
        } else {
            tracker->active[write++] = p;
        }
    }
    tracker->active_count = write;
    return events;
}

bool af_trigger_tracker_is_inside(const af_trigger_tracker *tracker, af_object_id actor, af_object_id trigger) {
    if (!tracker)
        return false;
    for (size_t i = 0; i < tracker->active_count; ++i)
        if (tracker->active[i].actor == actor && tracker->active[i].trigger == trigger)
            return true;
    return false;
}

float af_trigger_tracker_dwell(const af_trigger_tracker *tracker, af_object_id actor, af_object_id trigger) {
    if (!tracker)
        return 0.0f;
    for (size_t i = 0; i < tracker->active_count; ++i)
        if (tracker->active[i].actor == actor && tracker->active[i].trigger == trigger)
            return tracker->active[i].dwell_seconds;
    return 0.0f;
}
