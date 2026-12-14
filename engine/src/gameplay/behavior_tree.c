/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/behavior_tree.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static af_bb_entry *bb_find_or_add(af_blackboard *bb, const char *key) {
    if (!bb || !key || !key[0] || strlen(key) >= AF_BB_KEY_CAPACITY)
        return NULL;
    for (size_t i = 0; i < bb->count; ++i)
        if (strcmp(bb->entries[i].key, key) == 0)
            return &bb->entries[i];
    if (bb->count >= AF_BB_MAX_ENTRIES)
        return NULL;
    af_bb_entry *e = &bb->entries[bb->count++];
    memset(e, 0, sizeof(*e));
    snprintf(e->key, sizeof(e->key), "%s", key);
    return e;
}

static const af_bb_entry *bb_find(const af_blackboard *bb, const char *key, af_bb_type type) {
    if (!bb || !key || !key[0])
        return NULL;
    for (size_t i = 0; i < bb->count; ++i)
        if (strcmp(bb->entries[i].key, key) == 0 && (type == AF_BB_NONE || bb->entries[i].type == type))
            return &bb->entries[i];
    return NULL;
}

bool af_bb_set_bool(af_blackboard *bb, const char *key, bool value) {
    af_bb_entry *e = bb_find_or_add(bb, key);
    if (!e)
        return false;
    e->type = AF_BB_BOOL;
    e->value.b = value;
    return true;
}

bool af_bb_set_int(af_blackboard *bb, const char *key, int64_t value) {
    af_bb_entry *e = bb_find_or_add(bb, key);
    if (!e)
        return false;
    e->type = AF_BB_INT;
    e->value.i = value;
    return true;
}

bool af_bb_set_float(af_blackboard *bb, const char *key, float value) {
    af_bb_entry *e = bb_find_or_add(bb, key);
    if (!e || !isfinite(value))
        return false;
    e->type = AF_BB_FLOAT;
    e->value.f = value;
    return true;
}

bool af_bb_set_vec3(af_blackboard *bb, const char *key, af_vec3 value) {
    af_bb_entry *e = bb_find_or_add(bb, key);
    if (!e)
        return false;
    e->type = AF_BB_VEC3;
    e->value.v = value;
    return true;
}

bool af_bb_set_id(af_blackboard *bb, const char *key, uint64_t value) {
    af_bb_entry *e = bb_find_or_add(bb, key);
    if (!e)
        return false;
    e->type = AF_BB_ID;
    e->value.id = value;
    return true;
}

bool af_bb_get_bool(const af_blackboard *bb, const char *key, bool *out) {
    const af_bb_entry *e = bb_find(bb, key, AF_BB_BOOL);
    if (!e || !out)
        return false;
    *out = e->value.b;
    return true;
}

bool af_bb_get_int(const af_blackboard *bb, const char *key, int64_t *out) {
    const af_bb_entry *e = bb_find(bb, key, AF_BB_INT);
    if (!e || !out)
        return false;
    *out = e->value.i;
    return true;
}

bool af_bb_get_float(const af_blackboard *bb, const char *key, float *out) {
    const af_bb_entry *e = bb_find(bb, key, AF_BB_FLOAT);
    if (!e || !out)
        return false;
    *out = e->value.f;
    return true;
}

bool af_bb_get_vec3(const af_blackboard *bb, const char *key, af_vec3 *out) {
    const af_bb_entry *e = bb_find(bb, key, AF_BB_VEC3);
    if (!e || !out)
        return false;
    *out = e->value.v;
    return true;
}

bool af_bb_get_id(const af_blackboard *bb, const char *key, uint64_t *out) {
    const af_bb_entry *e = bb_find(bb, key, AF_BB_ID);
    if (!e || !out)
        return false;
    *out = e->value.id;
    return true;
}

bool af_bb_has(const af_blackboard *bb, const char *key) {
    return bb_find(bb, key, AF_BB_NONE) != NULL;
}

void af_bb_clear(af_blackboard *bb) {
    if (bb)
        bb->count = 0;
}

void af_bt_init(af_behavior_tree *bt) {
    if (!bt)
        return;
    memset(bt, 0, sizeof(*bt));
    bt->root = UINT32_MAX;
}

uint32_t af_bt_add_node(af_behavior_tree *bt, af_bt_node_type type) {
    if (!bt || bt->node_count >= AF_BT_MAX_NODES)
        return UINT32_MAX;
    uint32_t idx = bt->node_count++;
    memset(&bt->nodes[idx], 0, sizeof(bt->nodes[idx]));
    bt->nodes[idx].type = type;
    if (bt->root == UINT32_MAX)
        bt->root = idx;
    return idx;
}

uint32_t af_bt_add_condition(af_behavior_tree *bt, af_bt_condition_fn fn) {
    if (!fn)
        return UINT32_MAX;
    uint32_t idx = af_bt_add_node(bt, AF_BT_CONDITION);
    if (idx != UINT32_MAX)
        bt->nodes[idx].condition = fn;
    return idx;
}

uint32_t af_bt_add_action(af_behavior_tree *bt, af_bt_action_fn fn) {
    if (!fn)
        return UINT32_MAX;
    uint32_t idx = af_bt_add_node(bt, AF_BT_ACTION);
    if (idx != UINT32_MAX)
        bt->nodes[idx].action = fn;
    return idx;
}

uint32_t af_bt_add_wait(af_behavior_tree *bt, float seconds) {
    if (!isfinite(seconds) || seconds < 0.0f)
        return UINT32_MAX;
    uint32_t idx = af_bt_add_node(bt, AF_BT_WAIT);
    if (idx != UINT32_MAX)
        bt->nodes[idx].param_seconds = seconds;
    return idx;
}

uint32_t af_bt_add_cooldown(af_behavior_tree *bt, float seconds) {
    if (!isfinite(seconds) || seconds < 0.0f)
        return UINT32_MAX;
    uint32_t idx = af_bt_add_node(bt, AF_BT_COOLDOWN);
    if (idx != UINT32_MAX)
        bt->nodes[idx].param_seconds = seconds;
    return idx;
}

uint32_t af_bt_add_repeater(af_behavior_tree *bt, uint32_t count) {
    uint32_t idx = af_bt_add_node(bt, AF_BT_REPEATER);
    if (idx != UINT32_MAX)
        bt->nodes[idx].param_count = count;
    return idx;
}

bool af_bt_add_child(af_behavior_tree *bt, uint32_t parent, uint32_t child) {
    if (!bt || parent >= bt->node_count || child >= bt->node_count || parent == child)
        return false;
    af_bt_node *p = &bt->nodes[parent];
    if (p->child_count >= AF_BT_MAX_CHILDREN)
        return false;
    p->children[p->child_count++] = child;
    return true;
}

void af_bt_set_root(af_behavior_tree *bt, uint32_t root) {
    if (bt && root < bt->node_count)
        bt->root = root;
}

void af_bt_reset(af_behavior_tree *bt) {
    if (!bt)
        return;
    for (uint32_t i = 0; i < bt->node_count; ++i) {
        bt->nodes[i].active_child = 0;
        bt->nodes[i].repeat_done = 0;
        bt->nodes[i].timer = 0.0f;
    }
}

static af_bt_status tick_node(af_behavior_tree *bt, uint32_t idx, af_bt_context *ctx, uint32_t depth) {
    if (idx >= bt->node_count || depth > 32u)
        return AF_BT_FAILURE;
    af_bt_node *n = &bt->nodes[idx];

    switch (n->type) {
    case AF_BT_SEQUENCE: {
        for (uint32_t i = n->active_child; i < n->child_count; ++i) {
            af_bt_status st = tick_node(bt, n->children[i], ctx, depth + 1u);
            if (st == AF_BT_RUNNING) {
                n->active_child = i;
                return AF_BT_RUNNING;
            }
            if (st == AF_BT_FAILURE) {
                n->active_child = 0;
                return AF_BT_FAILURE;
            }
        }
        n->active_child = 0;
        return AF_BT_SUCCESS;
    }
    case AF_BT_SELECTOR: {
        for (uint32_t i = n->active_child; i < n->child_count; ++i) {
            af_bt_status st = tick_node(bt, n->children[i], ctx, depth + 1u);
            if (st == AF_BT_RUNNING) {
                n->active_child = i;
                return AF_BT_RUNNING;
            }
            if (st == AF_BT_SUCCESS) {
                n->active_child = 0;
                return AF_BT_SUCCESS;
            }
        }
        n->active_child = 0;
        return AF_BT_FAILURE;
    }
    case AF_BT_PARALLEL: {
        uint32_t req = n->param_count > 0u ? n->param_count : n->child_count;
        uint32_t succ = 0, fail = 0;
        for (uint32_t i = 0; i < n->child_count; ++i) {
            af_bt_status st = tick_node(bt, n->children[i], ctx, depth + 1u);
            if (st == AF_BT_SUCCESS)
                succ++;
            else if (st == AF_BT_FAILURE)
                fail++;
        }
        if (succ >= req)
            return AF_BT_SUCCESS;
        if (n->child_count - fail < req)
            return AF_BT_FAILURE;
        return AF_BT_RUNNING;
    }
    case AF_BT_INVERTER: {
        if (n->child_count == 0u)
            return AF_BT_FAILURE;
        af_bt_status st = tick_node(bt, n->children[0], ctx, depth + 1u);
        if (st == AF_BT_SUCCESS)
            return AF_BT_FAILURE;
        if (st == AF_BT_FAILURE)
            return AF_BT_SUCCESS;
        return AF_BT_RUNNING;
    }
    case AF_BT_SUCCEEDER: {
        if (n->child_count == 0u)
            return AF_BT_SUCCESS;
        af_bt_status st = tick_node(bt, n->children[0], ctx, depth + 1u);
        return st == AF_BT_RUNNING ? AF_BT_RUNNING : AF_BT_SUCCESS;
    }
    case AF_BT_REPEATER: {
        if (n->child_count == 0u)
            return AF_BT_FAILURE;
        af_bt_status st = tick_node(bt, n->children[0], ctx, depth + 1u);
        if (st == AF_BT_RUNNING)
            return AF_BT_RUNNING;
        if (st == AF_BT_FAILURE) {
            n->repeat_done = 0;
            return AF_BT_FAILURE;
        }
        n->repeat_done++;
        if (n->param_count > 0u && n->repeat_done >= n->param_count) {
            n->repeat_done = 0;
            return AF_BT_SUCCESS;
        }
        return AF_BT_RUNNING;
    }
    case AF_BT_COOLDOWN: {
        if (n->child_count == 0u)
            return AF_BT_FAILURE;
        if (n->timer > 0.0f)
            return AF_BT_FAILURE;
        af_bt_status st = tick_node(bt, n->children[0], ctx, depth + 1u);
        if (st == AF_BT_SUCCESS)
            n->timer = n->param_seconds;
        return st;
    }
    case AF_BT_WAIT: {
        n->timer += ctx->dt;
        if (n->timer >= n->param_seconds) {
            n->timer = 0.0f;
            return AF_BT_SUCCESS;
        }
        return AF_BT_RUNNING;
    }
    case AF_BT_CONDITION:
        return (n->condition && n->condition(ctx)) ? AF_BT_SUCCESS : AF_BT_FAILURE;
    case AF_BT_ACTION:
        return n->action ? n->action(ctx) : AF_BT_FAILURE;
    }
    return AF_BT_FAILURE;
}

af_bt_status af_bt_tick(af_behavior_tree *bt, af_blackboard *blackboard, void *user_data, float dt) {
    if (!bt || bt->root >= bt->node_count)
        return AF_BT_FAILURE;
    float safe_dt = (isfinite(dt) && dt > 0.0f) ? dt : 0.0f;
    /* Advance all cooldown timers each tick regardless of active branch. */
    for (uint32_t i = 0; i < bt->node_count; ++i) {
        if (bt->nodes[i].type == AF_BT_COOLDOWN && bt->nodes[i].timer > 0.0f) {
            bt->nodes[i].timer -= safe_dt;
            if (bt->nodes[i].timer < 0.0f)
                bt->nodes[i].timer = 0.0f;
        }
    }
    bt->ticks++;
    af_bt_context ctx = {.blackboard = blackboard, .user_data = user_data, .dt = safe_dt, .tick = bt->ticks};
    return tick_node(bt, bt->root, &ctx, 0u);
}
