/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/quest.h>
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void af_quest_log_init(af_quest_log *log) {
    if (log)
        memset(log, 0, sizeof(*log));
}

static af_quest *find_mut(af_quest_log *log, const char *id) {
    if (!log || !id || !id[0])
        return NULL;
    for (size_t i = 0; i < log->count; ++i)
        if (strcmp(log->quests[i].id, id) == 0)
            return &log->quests[i];
    return NULL;
}

const af_quest *af_quest_find(const af_quest_log *log, const char *id) {
    if (!log || !id || !id[0])
        return NULL;
    for (size_t i = 0; i < log->count; ++i)
        if (strcmp(log->quests[i].id, id) == 0)
            return &log->quests[i];
    return NULL;
}

bool af_quest_add(af_quest_log *log, const char *id, const char *title, const char *requires_flag,
                  const char *reward_flag) {
    if (!log || !id || !id[0] || !title || !title[0] || strlen(id) >= AF_QUEST_ID_CAPACITY ||
        strlen(title) >= AF_QUEST_TEXT_CAPACITY || log->count >= AF_QUEST_MAX_COUNT || find_mut(log, id))
        return false;
    if (requires_flag && strlen(requires_flag) >= AF_STORY_FLAG_CAPACITY)
        return false;
    if (reward_flag && strlen(reward_flag) >= AF_STORY_FLAG_CAPACITY)
        return false;
    af_quest *q = &log->quests[log->count++];
    memset(q, 0, sizeof(*q));
    snprintf(q->id, sizeof(q->id), "%s", id);
    snprintf(q->title, sizeof(q->title), "%s", title);
    if (requires_flag && requires_flag[0])
        snprintf(q->requires_flag, sizeof(q->requires_flag), "%s", requires_flag);
    if (reward_flag && reward_flag[0])
        snprintf(q->reward_flag, sizeof(q->reward_flag), "%s", reward_flag);
    q->status = (q->requires_flag[0] != '\0') ? AF_QUEST_LOCKED : AF_QUEST_ACTIVE;
    return true;
}

bool af_quest_add_objective(af_quest_log *log, const char *quest_id, const char *objective_id, const char *description,
                            uint32_t target_count, bool optional) {
    af_quest *q = find_mut(log, quest_id);
    if (!q || !objective_id || !objective_id[0] || !description || !description[0] ||
        strlen(objective_id) >= AF_QUEST_ID_CAPACITY || strlen(description) >= AF_QUEST_TEXT_CAPACITY ||
        target_count == 0u || q->objective_count >= AF_QUEST_MAX_OBJECTIVES)
        return false;
    for (size_t i = 0; i < q->objective_count; ++i)
        if (strcmp(q->objectives[i].id, objective_id) == 0)
            return false;
    af_quest_objective *o = &q->objectives[q->objective_count++];
    memset(o, 0, sizeof(*o));
    snprintf(o->id, sizeof(o->id), "%s", objective_id);
    snprintf(o->description, sizeof(o->description), "%s", description);
    o->target_count = target_count;
    o->optional = optional;
    return true;
}

bool af_quest_start(af_quest_log *log, const char *quest_id) {
    af_quest *q = find_mut(log, quest_id);
    if (!q || q->status == AF_QUEST_COMPLETED)
        return false;
    q->status = AF_QUEST_ACTIVE;
    return true;
}

bool af_quest_fail(af_quest_log *log, const char *quest_id) {
    af_quest *q = find_mut(log, quest_id);
    if (!q || q->status != AF_QUEST_ACTIVE)
        return false;
    q->status = AF_QUEST_FAILED;
    return true;
}

bool af_quest_advance_objective(af_quest_log *log, const char *quest_id, const char *objective_id, uint32_t delta) {
    af_quest *q = find_mut(log, quest_id);
    if (!q || q->status != AF_QUEST_ACTIVE || !objective_id || delta == 0u)
        return false;
    af_quest_objective *target = NULL;
    for (size_t i = 0; i < q->objective_count; ++i)
        if (strcmp(q->objectives[i].id, objective_id) == 0) {
            target = &q->objectives[i];
            break;
        }
    if (!target)
        return false;
    if (target->current_count + delta >= target->target_count) {
        target->current_count = target->target_count;
        target->completed = true;
    } else {
        target->current_count += delta;
    }
    /* Auto-complete quest if at least one required objective exists and all required objectives are completed. */
    bool has_required = false;
    bool all_required_done = true;
    for (size_t i = 0; i < q->objective_count; ++i) {
        if (!q->objectives[i].optional) {
            has_required = true;
            if (!q->objectives[i].completed)
                all_required_done = false;
        }
    }
    if (has_required && all_required_done)
        q->status = AF_QUEST_COMPLETED;
    return true;
}

void af_quest_sync_with_scene(af_quest_log *log, af_scene *scene) {
    if (!log || !scene)
        return;
    for (size_t i = 0; i < log->count; ++i) {
        af_quest *q = &log->quests[i];
        if (q->status == AF_QUEST_LOCKED && q->requires_flag[0] && af_scene_story_flag(scene, q->requires_flag))
            q->status = AF_QUEST_ACTIVE;
        if (q->status == AF_QUEST_COMPLETED && q->reward_flag[0] && !af_scene_story_flag(scene, q->reward_flag))
            (void)af_scene_set_story_flag(scene, q->reward_flag, true);
    }
}

bool af_quest_log_save(const af_quest_log *log, const char *path) {
    if (!log || !path)
        return false;
    cJSON *root = cJSON_CreateArray();
    if (!root)
        return false;
    for (size_t i = 0; i < log->count; ++i) {
        const af_quest *q = &log->quests[i];
        cJSON *jq = cJSON_CreateObject();
        cJSON *jobs = cJSON_CreateArray();
        if (!jq || !jobs) {
            cJSON_Delete(jq);
            cJSON_Delete(jobs);
            cJSON_Delete(root);
            return false;
        }
        cJSON_AddStringToObject(jq, "id", q->id);
        cJSON_AddStringToObject(jq, "title", q->title);
        cJSON_AddStringToObject(jq, "requires_flag", q->requires_flag);
        cJSON_AddStringToObject(jq, "reward_flag", q->reward_flag);
        cJSON_AddNumberToObject(jq, "status", (double)q->status);
        for (size_t j = 0; j < q->objective_count; ++j) {
            const af_quest_objective *o = &q->objectives[j];
            cJSON *jo = cJSON_CreateObject();
            cJSON_AddStringToObject(jo, "id", o->id);
            cJSON_AddStringToObject(jo, "description", o->description);
            cJSON_AddNumberToObject(jo, "current", (double)o->current_count);
            cJSON_AddNumberToObject(jo, "target", (double)o->target_count);
            cJSON_AddBoolToObject(jo, "optional", o->optional);
            cJSON_AddBoolToObject(jo, "completed", o->completed);
            cJSON_AddItemToArray(jobs, jo);
        }
        cJSON_AddItemToObject(jq, "objectives", jobs);
        cJSON_AddItemToArray(root, jq);
    }
    char *text = cJSON_Print(root);
    cJSON_Delete(root);
    if (!text)
        return false;
    FILE *f = fopen(path, "wb");
    bool ok = f != NULL && fwrite(text, 1, strlen(text), f) == strlen(text);
    if (f && fclose(f) != 0)
        ok = false;
    cJSON_free(text);
    return ok;
}

bool af_quest_log_load(af_quest_log *log, const char *path) {
    if (!log || !path)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    rewind(f);
    if (sz <= 0 || sz > 1024 * 1024) {
        fclose(f);
        return false;
    }
    char *buf = malloc((size_t)sz + 1u);
    if (!buf) {
        fclose(f);
        return false;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    cJSON *root = cJSON_Parse(buf);
    free(buf);
    if (!cJSON_IsArray(root)) {
        cJSON_Delete(root);
        return false;
    }
    af_quest_log parsed;
    af_quest_log_init(&parsed);
    const cJSON *jq = NULL;
    cJSON_ArrayForEach(jq, root) {
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(jq, "id");
        const cJSON *title = cJSON_GetObjectItemCaseSensitive(jq, "title");
        const cJSON *req = cJSON_GetObjectItemCaseSensitive(jq, "requires_flag");
        const cJSON *rew = cJSON_GetObjectItemCaseSensitive(jq, "reward_flag");
        const cJSON *st = cJSON_GetObjectItemCaseSensitive(jq, "status");
        if (!cJSON_IsString(id) || !cJSON_IsString(title) || !cJSON_IsNumber(st))
            continue;
        if (!af_quest_add(&parsed, id->valuestring, title->valuestring, cJSON_IsString(req) ? req->valuestring : "",
                          cJSON_IsString(rew) ? rew->valuestring : ""))
            continue;
        af_quest *q = &parsed.quests[parsed.count - 1u];
        q->status = (af_quest_status)(int)st->valuedouble;
        const cJSON *jobs = cJSON_GetObjectItemCaseSensitive(jq, "objectives");
        const cJSON *jo = NULL;
        cJSON_ArrayForEach(jo, jobs) {
            const cJSON *oid = cJSON_GetObjectItemCaseSensitive(jo, "id");
            const cJSON *desc = cJSON_GetObjectItemCaseSensitive(jo, "description");
            const cJSON *cur = cJSON_GetObjectItemCaseSensitive(jo, "current");
            const cJSON *tgt = cJSON_GetObjectItemCaseSensitive(jo, "target");
            const cJSON *opt = cJSON_GetObjectItemCaseSensitive(jo, "optional");
            const cJSON *comp = cJSON_GetObjectItemCaseSensitive(jo, "completed");
            if (!cJSON_IsString(oid) || !cJSON_IsString(desc) || !cJSON_IsNumber(tgt))
                continue;
            if (af_quest_add_objective(&parsed, q->id, oid->valuestring, desc->valuestring,
                                       (uint32_t)tgt->valuedouble, cJSON_IsTrue(opt) != 0)) {
                af_quest_objective *o = &q->objectives[q->objective_count - 1u];
                o->current_count = cJSON_IsNumber(cur) ? (uint32_t)cur->valuedouble : 0u;
                o->completed = cJSON_IsTrue(comp) != 0;
            }
        }
    }
    cJSON_Delete(root);
    *log = parsed;
    return true;
}
