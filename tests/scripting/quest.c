/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/quest.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    af_scene *s = af_scene_create();
    af_quest_log log;
    af_quest_log_init(&log);

    CHECK(af_quest_add(&log, "restore_power", "Restore Archive Power", "", "power_online"));
    CHECK(af_quest_add_objective(&log, "restore_power", "fuses", "Insert 3 fuses", 3, false));
    CHECK(af_quest_add_objective(&log, "restore_power", "logbook", "Read engineer log", 1, true));

    /* Second quest gated by reward flag of first quest */
    CHECK(af_quest_add(&log, "open_sluice", "Open Sluice Gate", "power_online", "sluice_open"));
    CHECK(af_quest_add_objective(&log, "open_sluice", "lever", "Pull main lever", 1, false));
    CHECK(af_quest_find(&log, "open_sluice")->status == AF_QUEST_LOCKED);

    /* Progress fuses -> completes quest even though optional objective untouched */
    CHECK(af_quest_advance_objective(&log, "restore_power", "fuses", 2));
    CHECK(af_quest_find(&log, "restore_power")->status == AF_QUEST_ACTIVE);
    CHECK(af_quest_advance_objective(&log, "restore_power", "fuses", 1));
    CHECK(af_quest_find(&log, "restore_power")->status == AF_QUEST_COMPLETED);

    /* Sync writes power_online flag and unlocks open_sluice */
    af_quest_sync_with_scene(&log, s);
    CHECK(af_scene_story_flag(s, "power_online"));
    af_quest_sync_with_scene(&log, s);
    CHECK(af_quest_find(&log, "open_sluice")->status == AF_QUEST_ACTIVE);

    /* Save & reload quest log JSON */
    CHECK(af_quest_log_save(&log, "quests-test.json"));
    af_quest_log loaded;
    af_quest_log_init(&loaded);
    CHECK(af_quest_log_load(&loaded, "quests-test.json"));
    CHECK(loaded.count == 2u);
    CHECK(af_quest_find(&loaded, "restore_power")->status == AF_QUEST_COMPLETED);
    CHECK(af_quest_find(&loaded, "open_sluice")->status == AF_QUEST_ACTIVE);

    remove("quests-test.json");
    af_scene_destroy(s);
    puts("Afterlight quest: prerequisites, multi-objectives, story flag sync and JSON persistence passed.");
    return 0;
}
