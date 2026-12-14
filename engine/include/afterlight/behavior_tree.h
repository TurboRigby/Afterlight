/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_BEHAVIOR_TREE_H
#define AFTERLIGHT_BEHAVIOR_TREE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/math.h>

#define AF_BB_MAX_ENTRIES 64u
#define AF_BB_KEY_CAPACITY 32u
#define AF_BT_MAX_NODES 128u
#define AF_BT_MAX_CHILDREN 16u

typedef enum af_bb_type {
    AF_BB_NONE = 0,
    AF_BB_BOOL,
    AF_BB_INT,
    AF_BB_FLOAT,
    AF_BB_VEC3,
    AF_BB_ID
} af_bb_type;

typedef struct af_bb_entry {
    char key[AF_BB_KEY_CAPACITY];
    af_bb_type type;
    union {
        bool b;
        int64_t i;
        float f;
        af_vec3 v;
        uint64_t id;
    } value;
} af_bb_entry;

typedef struct af_blackboard {
    af_bb_entry entries[AF_BB_MAX_ENTRIES];
    size_t count;
} af_blackboard;

bool af_bb_set_bool(af_blackboard *bb, const char *key, bool value);
bool af_bb_set_int(af_blackboard *bb, const char *key, int64_t value);
bool af_bb_set_float(af_blackboard *bb, const char *key, float value);
bool af_bb_set_vec3(af_blackboard *bb, const char *key, af_vec3 value);
bool af_bb_set_id(af_blackboard *bb, const char *key, uint64_t value);
bool af_bb_get_bool(const af_blackboard *bb, const char *key, bool *out);
bool af_bb_get_int(const af_blackboard *bb, const char *key, int64_t *out);
bool af_bb_get_float(const af_blackboard *bb, const char *key, float *out);
bool af_bb_get_vec3(const af_blackboard *bb, const char *key, af_vec3 *out);
bool af_bb_get_id(const af_blackboard *bb, const char *key, uint64_t *out);
bool af_bb_has(const af_blackboard *bb, const char *key);
void af_bb_clear(af_blackboard *bb);

typedef enum af_bt_status {
    AF_BT_SUCCESS = 0,
    AF_BT_FAILURE = 1,
    AF_BT_RUNNING = 2
} af_bt_status;

typedef enum af_bt_node_type {
    AF_BT_SEQUENCE = 0,
    AF_BT_SELECTOR,
    AF_BT_PARALLEL,
    AF_BT_INVERTER,
    AF_BT_SUCCEEDER,
    AF_BT_REPEATER,
    AF_BT_COOLDOWN,
    AF_BT_WAIT,
    AF_BT_CONDITION,
    AF_BT_ACTION
} af_bt_node_type;

typedef struct af_bt_context {
    af_blackboard *blackboard;
    void *user_data;
    float dt;
    uint64_t tick;
} af_bt_context;

typedef bool (*af_bt_condition_fn)(af_bt_context *ctx);
typedef af_bt_status (*af_bt_action_fn)(af_bt_context *ctx);

typedef struct af_bt_node {
    af_bt_node_type type;
    uint32_t children[AF_BT_MAX_CHILDREN];
    uint32_t child_count;
    af_bt_condition_fn condition;
    af_bt_action_fn action;
    uint32_t param_count;  /* Parallel threshold or Repeater target count (0 = infinite). */
    float param_seconds;   /* Cooldown or Wait duration. */
    /* Runtime per-node state */
    uint32_t active_child;
    uint32_t repeat_done;
    float timer;
} af_bt_node;

typedef struct af_behavior_tree {
    af_bt_node nodes[AF_BT_MAX_NODES];
    uint32_t node_count;
    uint32_t root;
    uint64_t ticks;
} af_behavior_tree;

void af_bt_init(af_behavior_tree *bt);
/* Returns node index (UINT32_MAX on failure). */
uint32_t af_bt_add_node(af_behavior_tree *bt, af_bt_node_type type);
uint32_t af_bt_add_condition(af_behavior_tree *bt, af_bt_condition_fn fn);
uint32_t af_bt_add_action(af_behavior_tree *bt, af_bt_action_fn fn);
uint32_t af_bt_add_wait(af_behavior_tree *bt, float seconds);
uint32_t af_bt_add_cooldown(af_behavior_tree *bt, float seconds);
uint32_t af_bt_add_repeater(af_behavior_tree *bt, uint32_t count);
bool af_bt_add_child(af_behavior_tree *bt, uint32_t parent, uint32_t child);
void af_bt_set_root(af_behavior_tree *bt, uint32_t root);
void af_bt_reset(af_behavior_tree *bt);
af_bt_status af_bt_tick(af_behavior_tree *bt, af_blackboard *blackboard, void *user_data, float dt);

#endif
