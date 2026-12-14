/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_QUEST_H
#define AFTERLIGHT_QUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/story.h>

#define AF_QUEST_MAX_COUNT 32u
#define AF_QUEST_MAX_OBJECTIVES 8u
#define AF_QUEST_ID_CAPACITY 32u
#define AF_QUEST_TEXT_CAPACITY 128u

typedef enum af_quest_status {
    AF_QUEST_LOCKED = 0,
    AF_QUEST_ACTIVE = 1,
    AF_QUEST_COMPLETED = 2,
    AF_QUEST_FAILED = 3
} af_quest_status;

typedef struct af_quest_objective {
    char id[AF_QUEST_ID_CAPACITY];
    char description[AF_QUEST_TEXT_CAPACITY];
    uint32_t current_count;
    uint32_t target_count;
    bool optional;
    bool completed;
} af_quest_objective;

typedef struct af_quest {
    char id[AF_QUEST_ID_CAPACITY];
    char title[AF_QUEST_TEXT_CAPACITY];
    char requires_flag[AF_STORY_FLAG_CAPACITY];
    char reward_flag[AF_STORY_FLAG_CAPACITY];
    af_quest_status status;
    af_quest_objective objectives[AF_QUEST_MAX_OBJECTIVES];
    size_t objective_count;
} af_quest;

typedef struct af_quest_log {
    af_quest quests[AF_QUEST_MAX_COUNT];
    size_t count;
} af_quest_log;

void af_quest_log_init(af_quest_log *log);
bool af_quest_add(af_quest_log *log, const char *id, const char *title, const char *requires_flag,
                  const char *reward_flag);
bool af_quest_add_objective(af_quest_log *log, const char *quest_id, const char *objective_id, const char *description,
                            uint32_t target_count, bool optional);
bool af_quest_start(af_quest_log *log, const char *quest_id);
bool af_quest_fail(af_quest_log *log, const char *quest_id);
/* Advances objective progress and automatically completes the quest when all required objectives finish. */
bool af_quest_advance_objective(af_quest_log *log, const char *quest_id, const char *objective_id, uint32_t delta);
const af_quest *af_quest_find(const af_quest_log *log, const char *quest_id);
/* Synchronizes quest unlocks and completion reward flags with scene story flags. */
void af_quest_sync_with_scene(af_quest_log *log, af_scene *scene);

bool af_quest_log_save(const af_quest_log *log, const char *path);
bool af_quest_log_load(af_quest_log *log, const char *path);

#endif
