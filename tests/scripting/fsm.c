/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/fsm.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

typedef struct door_ctx {
    bool has_key;
    int enters, exits, updates;
} door_ctx;

static void on_enter(af_fsm *f, uint32_t s, void *u) {
    (void)f;
    (void)s;
    ((door_ctx *)u)->enters++;
}
static void on_exit(af_fsm *f, uint32_t s, void *u) {
    (void)f;
    (void)s;
    ((door_ctx *)u)->exits++;
}
static void on_update(af_fsm *f, uint32_t s, float dt, void *u) {
    (void)f;
    (void)s;
    (void)dt;
    ((door_ctx *)u)->updates++;
}
static bool guard_key(const af_fsm *f, void *u) {
    (void)f;
    return ((door_ctx *)u)->has_key;
}

int main(void) {
    af_fsm fsm;
    af_fsm_init(&fsm);
    uint32_t locked = af_fsm_add_state(&fsm, "Locked", on_enter, on_update, on_exit);
    uint32_t open = af_fsm_add_state(&fsm, "Open", on_enter, on_update, on_exit);
    uint32_t closing = af_fsm_add_state(&fsm, "Closing", on_enter, on_update, on_exit);
    uint32_t emergency = af_fsm_add_state(&fsm, "Emergency", on_enter, on_update, on_exit);
    CHECK(locked != AF_FSM_INVALID_STATE && af_fsm_find_state(&fsm, "Open") == open);

    CHECK(af_fsm_add_transition(&fsm, (af_fsm_transition){.from_state = locked,
                                                          .to_state = open,
                                                          .event_name = "use",
                                                          .guard = guard_key,
                                                          .priority = 1}));
    CHECK(af_fsm_add_transition(
        &fsm, (af_fsm_transition){.from_state = open, .to_state = closing, .after_seconds = 1.0f, .priority = 1}));
    CHECK(af_fsm_add_transition(&fsm, (af_fsm_transition){.from_state = AF_FSM_ANY_STATE,
                                                          .to_state = emergency,
                                                          .event_name = "alarm",
                                                          .priority = 10}));

    door_ctx ctx = {.has_key = false};
    CHECK(af_fsm_start(&fsm, locked, &ctx));
    CHECK(strcmp(af_fsm_current_name(&fsm), "Locked") == 0 && ctx.enters == 1);

    /* Guard blocks unlock without key */
    CHECK(!af_fsm_send_event(&fsm, "use", &ctx));
    CHECK(fsm.current_state == locked);

    /* With key, unlocks and enters Open */
    ctx.has_key = true;
    CHECK(af_fsm_send_event(&fsm, "use", &ctx));
    CHECK(fsm.current_state == open && fsm.previous_state == locked && ctx.exits == 1 && ctx.enters == 2);

    /* Timed transition fires after 1.0s */
    af_fsm_step(&fsm, 0.6f, &ctx);
    CHECK(fsm.current_state == open);
    af_fsm_step(&fsm, 0.5f, &ctx);
    CHECK(fsm.current_state == closing && ctx.updates == 2);

    /* Wildcard any-state emergency event works from Closing */
    CHECK(af_fsm_send_event(&fsm, "alarm", &ctx));
    CHECK(fsm.current_state == emergency && fsm.transition_counter == 3u);

    puts("Afterlight fsm: states, guards, events, timed transitions and wildcard triggers passed.");
    return 0;
}
