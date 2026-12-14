/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_GAMEPLAY_SYSTEMS_H
#define AFTERLIGHT_GAMEPLAY_SYSTEMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AF_INVENTORY_MAX_SLOTS 64u
#define AF_STAT_MAX_MODIFIERS 32u
#define AF_ABILITY_MAX_COUNT 32u
#define AF_GAMEPLAY_ID_CAPACITY 32u

/* Stacking weight-limited inventory. */
typedef struct af_item_stack {
    char item_id[AF_GAMEPLAY_ID_CAPACITY];
    uint32_t quantity;
    uint32_t max_stack;
    float unit_weight;
} af_item_stack;

typedef struct af_inventory {
    af_item_stack slots[AF_INVENTORY_MAX_SLOTS];
    size_t slot_capacity;
    float max_weight; /* <= 0 means unlimited weight. */
} af_inventory;

void af_inventory_init(af_inventory *inv, size_t slot_capacity, float max_weight);
/* Returns quantity actually added (may be less than requested if full/overweight). */
uint32_t af_inventory_add(af_inventory *inv, const char *item_id, uint32_t quantity, uint32_t max_stack,
                          float unit_weight);
/* Returns quantity actually removed. */
uint32_t af_inventory_remove(af_inventory *inv, const char *item_id, uint32_t quantity);
uint32_t af_inventory_count(const af_inventory *inv, const char *item_id);
float af_inventory_total_weight(const af_inventory *inv);
size_t af_inventory_used_slots(const af_inventory *inv);

/* Attribute / Stat modifier stack with timed buffs. */
typedef enum af_stat_mod_op {
    AF_STAT_ADD = 0,          /* Added to base before multipliers. */
    AF_STAT_MULTIPLY = 1,     /* Multiplicative factor (e.g. 1.25 = +25%). */
    AF_STAT_POST_ADD = 2      /* Added after multipliers. */
} af_stat_mod_op;

typedef struct af_stat_modifier {
    uint32_t handle;
    af_stat_mod_op op;
    float value;
    float remaining_seconds; /* < 0 means permanent until removed. */
} af_stat_modifier;

typedef struct af_stat {
    float base;
    float min_value;
    float max_value;
    af_stat_modifier modifiers[AF_STAT_MAX_MODIFIERS];
    size_t count;
    uint32_t next_handle;
} af_stat;

af_stat af_stat_init(float base, float min_value, float max_value);
/* Returns non-zero handle on success (0 on failure). duration_seconds < 0 = permanent. */
uint32_t af_stat_add_modifier(af_stat *stat, af_stat_mod_op op, float value, float duration_seconds);
bool af_stat_remove_modifier(af_stat *stat, uint32_t handle);
void af_stat_tick(af_stat *stat, float dt);
float af_stat_value(const af_stat *stat);

/* Cooldown & multi-charge ability manager. */
typedef struct af_ability_slot {
    char name[AF_GAMEPLAY_ID_CAPACITY];
    float cooldown_seconds;
    float remaining;
    uint32_t charges;
    uint32_t max_charges;
} af_ability_slot;

typedef struct af_ability_set {
    af_ability_slot items[AF_ABILITY_MAX_COUNT];
    size_t count;
} af_ability_set;

void af_ability_set_init(af_ability_set *set);
bool af_ability_register(af_ability_set *set, const char *name, float cooldown_seconds, uint32_t max_charges);
bool af_ability_ready(const af_ability_set *set, const char *name);
bool af_ability_trigger(af_ability_set *set, const char *name);
void af_ability_tick(af_ability_set *set, float dt);
/* Returns recharge progress [0, 1] (1 = full / ready). */
float af_ability_progress(const af_ability_set *set, const char *name);

#endif
