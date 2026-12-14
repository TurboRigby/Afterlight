/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/fsm.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

void af_fsm_init(af_fsm *fsm) {
    if (!fsm)
        return;
    memset(fsm, 0, sizeof(*fsm));
    fsm->current_state = AF_FSM_INVALID_STATE;
    fsm->previous_state = AF_FSM_INVALID_STATE;
}

uint32_t af_fsm_add_state(af_fsm *fsm, const char *name, af_fsm_state_fn on_enter, af_fsm_update_fn on_update,
                          af_fsm_state_fn on_exit) {
    if (!fsm || !name || !name[0] || strlen(name) >= AF_FSM_NAME_CAPACITY || fsm->state_count >= AF_FSM_MAX_STATES)
        return AF_FSM_INVALID_STATE;
    if (af_fsm_find_state(fsm, name) != AF_FSM_INVALID_STATE)
        return AF_FSM_INVALID_STATE;
    uint32_t idx = fsm->state_count++;
    af_fsm_state *s = &fsm->states[idx];
    memset(s, 0, sizeof(*s));
    snprintf(s->name, sizeof(s->name), "%s", name);
    s->on_enter = on_enter;
    s->on_update = on_update;
    s->on_exit = on_exit;
    return idx;
}

uint32_t af_fsm_find_state(const af_fsm *fsm, const char *name) {
    if (!fsm || !name || !name[0])
        return AF_FSM_INVALID_STATE;
    for (uint32_t i = 0; i < fsm->state_count; ++i)
        if (strcmp(fsm->states[i].name, name) == 0)
            return i;
    return AF_FSM_INVALID_STATE;
}

bool af_fsm_add_transition(af_fsm *fsm, af_fsm_transition t) {
    if (!fsm || fsm->transition_count >= AF_FSM_MAX_TRANSITIONS || t.to_state >= fsm->state_count)
        return false;
    if (t.from_state != AF_FSM_ANY_STATE && t.from_state >= fsm->state_count)
        return false;
    if (!isfinite(t.after_seconds) || t.after_seconds < 0.0f)
        return false;
    size_t idx = fsm->transition_count++;
    fsm->transitions[idx] = t;
    /* Keep transitions sorted by descending priority. */
    while (idx > 0u && fsm->transitions[idx - 1u].priority < fsm->transitions[idx].priority) {
        af_fsm_transition tmp = fsm->transitions[idx - 1u];
        fsm->transitions[idx - 1u] = fsm->transitions[idx];
        fsm->transitions[idx] = tmp;
        idx--;
    }
    return true;
}

static void enter_state(af_fsm *fsm, uint32_t target, void *user_data) {
    if (fsm->started && fsm->current_state < fsm->state_count) {
        if (fsm->states[fsm->current_state].on_exit)
            fsm->states[fsm->current_state].on_exit(fsm, fsm->current_state, user_data);
        fsm->previous_state = fsm->current_state;
        fsm->transition_counter++;
    }
    fsm->current_state = target;
    fsm->time_in_state = 0.0f;
    fsm->started = true;
    if (fsm->states[target].on_enter)
        fsm->states[target].on_enter(fsm, target, user_data);
}

bool af_fsm_start(af_fsm *fsm, uint32_t initial_state, void *user_data) {
    if (!fsm || initial_state >= fsm->state_count)
        return false;
    fsm->started = false;
    fsm->previous_state = AF_FSM_INVALID_STATE;
    fsm->transition_counter = 0u;
    enter_state(fsm, initial_state, user_data);
    return true;
}

bool af_fsm_force_state(af_fsm *fsm, uint32_t target_state, void *user_data) {
    if (!fsm || !fsm->started || target_state >= fsm->state_count || target_state == fsm->current_state)
        return false;
    enter_state(fsm, target_state, user_data);
    return true;
}

bool af_fsm_send_event(af_fsm *fsm, const char *event_name, void *user_data) {
    if (!fsm || !fsm->started || !event_name || !event_name[0])
        return false;
    for (size_t i = 0; i < fsm->transition_count; ++i) {
        const af_fsm_transition *t = &fsm->transitions[i];
        if (!t->event_name[0] || strcmp(t->event_name, event_name) != 0)
            continue;
        if (t->from_state != AF_FSM_ANY_STATE && t->from_state != fsm->current_state)
            continue;
        if (t->from_state == AF_FSM_ANY_STATE && t->to_state == fsm->current_state)
            continue;
        if (t->after_seconds > 0.0f && fsm->time_in_state < t->after_seconds)
            continue;
        if (t->guard && !t->guard(fsm, user_data))
            continue;
        enter_state(fsm, t->to_state, user_data);
        return true;
    }
    return false;
}

void af_fsm_step(af_fsm *fsm, float dt, void *user_data) {
    if (!fsm || !fsm->started || fsm->current_state >= fsm->state_count)
        return;
    float safe_dt = (isfinite(dt) && dt > 0.0f) ? dt : 0.0f;
    fsm->time_in_state += safe_dt;
    if (fsm->states[fsm->current_state].on_update)
        fsm->states[fsm->current_state].on_update(fsm, fsm->current_state, safe_dt, user_data);

    for (size_t i = 0; i < fsm->transition_count; ++i) {
        const af_fsm_transition *t = &fsm->transitions[i];
        if (t->event_name[0])
            continue; /* Event-driven transitions fire via af_fsm_send_event. */
        if (t->from_state != AF_FSM_ANY_STATE && t->from_state != fsm->current_state)
            continue;
        if (t->from_state == AF_FSM_ANY_STATE && t->to_state == fsm->current_state)
            continue;
        if (t->after_seconds > 0.0f && fsm->time_in_state < t->after_seconds)
            continue;
        if (!t->guard && t->after_seconds <= 0.0f)
            continue;
        if (t->guard && !t->guard(fsm, user_data))
            continue;
        enter_state(fsm, t->to_state, user_data);
        return;
    }
}

const char *af_fsm_current_name(const af_fsm *fsm) {
    if (!fsm || !fsm->started || fsm->current_state >= fsm->state_count)
        return "";
    return fsm->states[fsm->current_state].name;
}
