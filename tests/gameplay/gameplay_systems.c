/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/gameplay_systems.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    /* Inventory stacking & weight cap */
    af_inventory inv;
    af_inventory_init(&inv, 4, 10.0f);
    CHECK(af_inventory_add(&inv, "bolt", 7, 5, 1.0f) == 7);
    CHECK(af_inventory_used_slots(&inv) == 2 && af_inventory_count(&inv, "bolt") == 7);
    /* Remaining weight capacity is 3.0 -> only 3 more fit */
    CHECK(af_inventory_add(&inv, "bolt", 5, 5, 1.0f) == 3);
    CHECK(af_inventory_count(&inv, "bolt") == 10 && fabsf(af_inventory_total_weight(&inv) - 10.0f) < 1e-4f);
    CHECK(af_inventory_remove(&inv, "bolt", 6) == 6 && af_inventory_count(&inv, "bolt") == 4);
    CHECK(af_inventory_used_slots(&inv) == 1);

    /* Attribute modifier stack & timed buffs */
    af_stat spd = af_stat_init(10.0f, 0.0f, 50.0f);
    uint32_t perm = af_stat_add_modifier(&spd, AF_STAT_ADD, 5.0f, -1.0f);
    uint32_t buff = af_stat_add_modifier(&spd, AF_STAT_MULTIPLY, 1.5f, 2.0f);
    CHECK(perm != 0 && buff != 0);
    CHECK(fabsf(af_stat_value(&spd) - 22.5f) < 1e-4f);
    af_stat_tick(&spd, 2.1f); /* Timed multiplier expires */
    CHECK(fabsf(af_stat_value(&spd) - 15.0f) < 1e-4f);
    CHECK(af_stat_remove_modifier(&spd, perm) && fabsf(af_stat_value(&spd) - 10.0f) < 1e-4f);

    /* Multi-charge ability cooldowns */
    af_ability_set ab;
    af_ability_set_init(&ab);
    CHECK(af_ability_register(&ab, "Dash", 2.0f, 2u));
    CHECK(af_ability_ready(&ab, "Dash"));
    CHECK(af_ability_trigger(&ab, "Dash") && af_ability_trigger(&ab, "Dash"));
    CHECK(!af_ability_ready(&ab, "Dash") && !af_ability_trigger(&ab, "Dash"));
    af_ability_tick(&ab, 1.0f);
    CHECK(fabsf(af_ability_progress(&ab, "Dash") - 0.5f) < 1e-4f);
    af_ability_tick(&ab, 1.1f);
    CHECK(af_ability_ready(&ab, "Dash"));
    af_ability_tick(&ab, 2.0f);
    CHECK(fabsf(af_ability_progress(&ab, "Dash") - 1.0f) < 1e-4f);

    puts("Afterlight gameplay_systems: inventory, stat modifiers and multi-charge abilities passed.");
    return 0;
}
