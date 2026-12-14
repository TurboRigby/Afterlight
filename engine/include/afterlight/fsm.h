/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_FSM_H
#define AFTERLIGHT_FSM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AF_FSM_MAX_STATES 64u
#define AF_FSM_MAX_TRANSITIONS 128u
#define AF_FSM_NAME_CAPACITY 32u
#define AF_FSM_INVALID_STATE UINT32_MAX
#define AF_FSM_ANY_STATE (UINT32_MAX - 1u)

typedef struct af_fsm af_fsm;

typedef void (*af_fsm_state_fn)(af_fsm *fsm, uint32_t state_id, void *user_data);
typedef void (*af_fsm_update_fn)(af_fsm *fsm, uint32_t state_id, float dt, void *user_data);
typedef bool (*af_fsm_guard_fn)(const af_fsm *fsm, void *user_data);

typedef struct af_fsm_state {
    char name[AF_FSM_NAME_CAPACITY];
    af_fsm_state_fn on_enter;
    af_fsm_update_fn on_update;
    af_fsm_state_fn on_exit;
} af_fsm_state;

typedef struct af_fsm_transition {
    uint32_t from_state; /* AF_FSM_ANY_STATE matches any state except to_state. */
    uint32_t to_state;
    char event_name[AF_FSM_NAME_CAPACITY]; /* Empty for polled/timed transitions. */
    af_fsm_guard_fn guard;                 /* Optional predicate; NULL = always true. */
    float after_seconds;                   /* > 0 requires time_in_state >= after_seconds. */
    int priority;                          /* Higher priority evaluated first. */
} af_fsm_transition;

struct af_fsm {
    af_fsm_state states[AF_FSM_MAX_STATES];
    uint32_t state_count;
    af_fsm_transition transitions[AF_FSM_MAX_TRANSITIONS];
    size_t transition_count;
    uint32_t current_state;
    uint32_t previous_state;
    float time_in_state;
    uint64_t transition_counter;
    bool started;
};

void af_fsm_init(af_fsm *fsm);
/* Returns state index (AF_FSM_INVALID_STATE on failure). */
uint32_t af_fsm_add_state(af_fsm *fsm, const char *name, af_fsm_state_fn on_enter, af_fsm_update_fn on_update,
                          af_fsm_state_fn on_exit);
uint32_t af_fsm_find_state(const af_fsm *fsm, const char *name);
bool af_fsm_add_transition(af_fsm *fsm, af_fsm_transition transition);
bool af_fsm_start(af_fsm *fsm, uint32_t initial_state, void *user_data);
bool af_fsm_force_state(af_fsm *fsm, uint32_t target_state, void *user_data);
/* Triggers matching event-based transition (highest priority whose guard passes). */
bool af_fsm_send_event(af_fsm *fsm, const char *event_name, void *user_data);
/* Advances state timer, runs current on_update, and evaluates polled/timed transitions. */
void af_fsm_step(af_fsm *fsm, float dt, void *user_data);
const char *af_fsm_current_name(const af_fsm *fsm);

#endif
