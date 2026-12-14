/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/gameplay_systems.h>
#include <afterlight/math.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

void af_inventory_init(af_inventory *inv, size_t slot_capacity, float max_weight) {
    if (!inv)
        return;
    memset(inv, 0, sizeof(*inv));
    if (slot_capacity == 0u || slot_capacity > AF_INVENTORY_MAX_SLOTS)
        slot_capacity = AF_INVENTORY_MAX_SLOTS;
    inv->slot_capacity = slot_capacity;
    inv->max_weight = (isfinite(max_weight) && max_weight > 0.0f) ? max_weight : 0.0f;
}

float af_inventory_total_weight(const af_inventory *inv) {
    if (!inv)
        return 0.0f;
    float total = 0.0f;
    for (size_t i = 0; i < inv->slot_capacity && i < AF_INVENTORY_MAX_SLOTS; ++i)
        if (inv->slots[i].quantity > 0u)
            total += (float)inv->slots[i].quantity * inv->slots[i].unit_weight;
    return total;
}

size_t af_inventory_used_slots(const af_inventory *inv) {
    if (!inv)
        return 0u;
    size_t used = 0u;
    for (size_t i = 0; i < inv->slot_capacity && i < AF_INVENTORY_MAX_SLOTS; ++i)
        if (inv->slots[i].quantity > 0u)
            used++;
    return used;
}

uint32_t af_inventory_add(af_inventory *inv, const char *item_id, uint32_t quantity, uint32_t max_stack,
                          float unit_weight) {
    if (!inv || !item_id || !item_id[0] || strlen(item_id) >= AF_GAMEPLAY_ID_CAPACITY || quantity == 0u ||
        max_stack == 0u || !isfinite(unit_weight) || unit_weight < 0.0f)
        return 0u;
    uint32_t allowed = quantity;
    if (inv->max_weight > 0.0f && unit_weight > 1e-6f) {
        float avail_w = fmaxf(0.0f, inv->max_weight - af_inventory_total_weight(inv));
        uint32_t by_weight = (uint32_t)floorf(avail_w / unit_weight + 1e-5f);
        if (by_weight < allowed)
            allowed = by_weight;
    }
    uint32_t remaining = allowed;
    /* 1. Top up existing matching stacks first. */
    for (size_t i = 0; i < inv->slot_capacity && i < AF_INVENTORY_MAX_SLOTS && remaining > 0u; ++i) {
        af_item_stack *s = &inv->slots[i];
        if (s->quantity > 0u && strcmp(s->item_id, item_id) == 0 && s->quantity < s->max_stack) {
            uint32_t space = s->max_stack - s->quantity;
            uint32_t add = remaining < space ? remaining : space;
            s->quantity += add;
            remaining -= add;
        }
    }
    /* 2. Fill empty slots. */
    for (size_t i = 0; i < inv->slot_capacity && i < AF_INVENTORY_MAX_SLOTS && remaining > 0u; ++i) {
        af_item_stack *s = &inv->slots[i];
        if (s->quantity == 0u) {
            uint32_t add = remaining < max_stack ? remaining : max_stack;
            snprintf(s->item_id, sizeof(s->item_id), "%s", item_id);
            s->quantity = add;
            s->max_stack = max_stack;
            s->unit_weight = unit_weight;
            remaining -= add;
        }
    }
    return allowed - remaining;
}

uint32_t af_inventory_remove(af_inventory *inv, const char *item_id, uint32_t quantity) {
    if (!inv || !item_id || !item_id[0] || quantity == 0u)
        return 0u;
    uint32_t remaining = quantity;
    for (size_t i = 0; i < inv->slot_capacity && i < AF_INVENTORY_MAX_SLOTS && remaining > 0u; ++i) {
        af_item_stack *s = &inv->slots[i];
        if (s->quantity > 0u && strcmp(s->item_id, item_id) == 0) {
            uint32_t take = remaining < s->quantity ? remaining : s->quantity;
            s->quantity -= take;
            remaining -= take;
            if (s->quantity == 0u)
                memset(s, 0, sizeof(*s));
        }
    }
    return quantity - remaining;
}

uint32_t af_inventory_count(const af_inventory *inv, const char *item_id) {
    if (!inv || !item_id || !item_id[0])
        return 0u;
    uint32_t total = 0u;
    for (size_t i = 0; i < inv->slot_capacity && i < AF_INVENTORY_MAX_SLOTS; ++i)
        if (inv->slots[i].quantity > 0u && strcmp(inv->slots[i].item_id, item_id) == 0)
            total += inv->slots[i].quantity;
    return total;
}

af_stat af_stat_init(float base, float min_value, float max_value) {
    af_stat s = {0};
    s.base = isfinite(base) ? base : 0.0f;
    s.min_value = isfinite(min_value) ? min_value : -1e30f;
    s.max_value = isfinite(max_value) ? max_value : 1e30f;
    s.next_handle = 1u;
    return s;
}

uint32_t af_stat_add_modifier(af_stat *stat, af_stat_mod_op op, float value, float duration_seconds) {
    if (!stat || stat->count >= AF_STAT_MAX_MODIFIERS || !isfinite(value) || !isfinite(duration_seconds) ||
        duration_seconds == 0.0f)
        return 0u;
    if (stat->next_handle == 0u)
        stat->next_handle = 1u;
    uint32_t h = stat->next_handle++;
    stat->modifiers[stat->count++] =
        (af_stat_modifier){.handle = h, .op = op, .value = value, .remaining_seconds = duration_seconds};
    return h;
}

bool af_stat_remove_modifier(af_stat *stat, uint32_t handle) {
    if (!stat || handle == 0u)
        return false;
    for (size_t i = 0; i < stat->count; ++i) {
        if (stat->modifiers[i].handle == handle) {
            stat->modifiers[i] = stat->modifiers[stat->count - 1u];
            stat->count--;
            return true;
        }
    }
    return false;
}

void af_stat_tick(af_stat *stat, float dt) {
    if (!stat || !isfinite(dt) || dt <= 0.0f)
        return;
    size_t write = 0u;
    for (size_t i = 0; i < stat->count; ++i) {
        af_stat_modifier m = stat->modifiers[i];
        if (m.remaining_seconds > 0.0f) {
            m.remaining_seconds -= dt;
            if (m.remaining_seconds <= 0.0f)
                continue;
        }
        stat->modifiers[write++] = m;
    }
    stat->count = write;
}

float af_stat_value(const af_stat *stat) {
    if (!stat)
        return 0.0f;
    float base_add = stat->base;
    float mult = 1.0f;
    float post_add = 0.0f;
    for (size_t i = 0; i < stat->count; ++i) {
        if (stat->modifiers[i].op == AF_STAT_ADD)
            base_add += stat->modifiers[i].value;
        else if (stat->modifiers[i].op == AF_STAT_MULTIPLY)
            mult *= stat->modifiers[i].value;
        else if (stat->modifiers[i].op == AF_STAT_POST_ADD)
            post_add += stat->modifiers[i].value;
    }
    return af_clamp(base_add * mult + post_add, stat->min_value, stat->max_value);
}

void af_ability_set_init(af_ability_set *set) {
    if (set)
        memset(set, 0, sizeof(*set));
}

static af_ability_slot *find_ability(af_ability_set *set, const char *name) {
    if (!set || !name || !name[0])
        return NULL;
    for (size_t i = 0; i < set->count; ++i)
        if (strcmp(set->items[i].name, name) == 0)
            return &set->items[i];
    return NULL;
}

bool af_ability_register(af_ability_set *set, const char *name, float cooldown_seconds, uint32_t max_charges) {
    if (!set || !name || !name[0] || strlen(name) >= AF_GAMEPLAY_ID_CAPACITY || !isfinite(cooldown_seconds) ||
        cooldown_seconds < 0.0f || max_charges == 0u)
        return false;
    af_ability_slot *slot = find_ability(set, name);
    if (!slot) {
        if (set->count >= AF_ABILITY_MAX_COUNT)
            return false;
        slot = &set->items[set->count++];
        memset(slot, 0, sizeof(*slot));
        snprintf(slot->name, sizeof(slot->name), "%s", name);
    }
    slot->cooldown_seconds = cooldown_seconds;
    slot->max_charges = max_charges;
    slot->charges = max_charges;
    slot->remaining = 0.0f;
    return true;
}

bool af_ability_ready(const af_ability_set *set, const char *name) {
    if (!set || !name)
        return false;
    for (size_t i = 0; i < set->count; ++i)
        if (strcmp(set->items[i].name, name) == 0)
            return set->items[i].charges > 0u;
    return false;
}

bool af_ability_trigger(af_ability_set *set, const char *name) {
    af_ability_slot *slot = find_ability(set, name);
    if (!slot || slot->charges == 0u)
        return false;
    bool was_full = (slot->charges == slot->max_charges);
    slot->charges--;
    if (was_full && slot->cooldown_seconds > 0.0f)
        slot->remaining = slot->cooldown_seconds;
    else if (slot->cooldown_seconds == 0.0f)
        slot->charges = slot->max_charges;
    return true;
}

void af_ability_tick(af_ability_set *set, float dt) {
    if (!set || !isfinite(dt) || dt <= 0.0f)
        return;
    for (size_t i = 0; i < set->count; ++i) {
        af_ability_slot *s = &set->items[i];
        if (s->charges >= s->max_charges || s->cooldown_seconds <= 0.0f)
            continue;
        s->remaining -= dt;
        while (s->remaining <= 0.0f && s->charges < s->max_charges) {
            s->charges++;
            if (s->charges < s->max_charges)
                s->remaining += s->cooldown_seconds;
            else
                s->remaining = 0.0f;
        }
    }
}

float af_ability_progress(const af_ability_set *set, const char *name) {
    if (!set || !name)
        return 0.0f;
    for (size_t i = 0; i < set->count; ++i) {
        if (strcmp(set->items[i].name, name) == 0) {
            const af_ability_slot *s = &set->items[i];
            if (s->charges >= s->max_charges || s->cooldown_seconds <= 0.0f)
                return 1.0f;
            return af_saturate(1.0f - (s->remaining / s->cooldown_seconds));
        }
    }
    return 0.0f;
}
