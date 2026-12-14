/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/behavior_tree.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static bool cond_has_target(af_bt_context *ctx) {
    bool seen = false;
    return af_bb_get_bool(ctx->blackboard, "see_player", &seen) && seen;
}

static af_bt_status act_attack(af_bt_context *ctx) {
    int64_t hits = 0;
    af_bb_get_int(ctx->blackboard, "attacks", &hits);
    af_bb_set_int(ctx->blackboard, "attacks", hits + 1);
    return AF_BT_SUCCESS;
}

static af_bt_status act_patrol(af_bt_context *ctx) {
    int64_t steps = 0;
    af_bb_get_int(ctx->blackboard, "patrols", &steps);
    af_bb_set_int(ctx->blackboard, "patrols", steps + 1);
    return AF_BT_SUCCESS;
}

int main(void) {
    af_blackboard bb = {0};
    CHECK(af_bb_set_bool(&bb, "see_player", false));
    CHECK(af_bb_set_vec3(&bb, "home", (af_vec3){1, 2, 3}));
    CHECK(af_bb_set_id(&bb, "target_id", 42u));
    af_vec3 home = {0};
    uint64_t tid = 0;
    CHECK(af_bb_get_vec3(&bb, "home", &home) && home.z == 3.0f);
    CHECK(af_bb_get_id(&bb, "target_id", &tid) && tid == 42u);

    /* Selector -> [ Sequence(cond_has_target, Cooldown(1.0s, act_attack)), Sequence(Wait(0.2s), act_patrol) ] */
    af_behavior_tree bt;
    af_bt_init(&bt);
    uint32_t root = af_bt_add_node(&bt, AF_BT_SELECTOR);
    uint32_t combat_seq = af_bt_add_node(&bt, AF_BT_SEQUENCE);
    uint32_t seen_cond = af_bt_add_condition(&bt, cond_has_target);
    uint32_t cd = af_bt_add_cooldown(&bt, 1.0f);
    uint32_t atk = af_bt_add_action(&bt, act_attack);
    uint32_t patrol_seq = af_bt_add_node(&bt, AF_BT_SEQUENCE);
    uint32_t wait = af_bt_add_wait(&bt, 0.2f);
    uint32_t patrol = af_bt_add_action(&bt, act_patrol);

    CHECK(af_bt_add_child(&bt, cd, atk));
    CHECK(af_bt_add_child(&bt, combat_seq, seen_cond) && af_bt_add_child(&bt, combat_seq, cd));
    CHECK(af_bt_add_child(&bt, patrol_seq, wait) && af_bt_add_child(&bt, patrol_seq, patrol));
    CHECK(af_bt_add_child(&bt, root, combat_seq) && af_bt_add_child(&bt, root, patrol_seq));

    /* No target -> runs wait (RUNNING) then patrol (SUCCESS) */
    CHECK(af_bt_tick(&bt, &bb, NULL, 0.1f) == AF_BT_RUNNING);
    CHECK(af_bt_tick(&bt, &bb, NULL, 0.15f) == AF_BT_SUCCESS);
    int64_t patrols = 0, attacks = 0;
    CHECK(af_bb_get_int(&bb, "patrols", &patrols) && patrols == 1);

    /* Target spotted -> attacks immediately, then cooldown blocks attack for 1.0s */
    CHECK(af_bb_set_bool(&bb, "see_player", true));
    CHECK(af_bt_tick(&bt, &bb, NULL, 0.016f) == AF_BT_SUCCESS);
    CHECK(af_bb_get_int(&bb, "attacks", &attacks) && attacks == 1);
    /* During cooldown, combat branch fails and falls back to patrol wait */
    CHECK(af_bt_tick(&bt, &bb, NULL, 0.1f) == AF_BT_RUNNING);
    CHECK(af_bb_get_int(&bb, "attacks", &attacks) && attacks == 1);
    /* After cooldown expires, resets and attacks again */
    af_bt_reset(&bt);
    CHECK(af_bt_tick(&bt, &bb, NULL, 1.1f) == AF_BT_SUCCESS);
    CHECK(af_bb_get_int(&bb, "attacks", &attacks) && attacks == 2);

    puts("Afterlight behavior_tree: blackboard, selector/sequence, wait, cooldown and reset passed.");
    return 0;
}
