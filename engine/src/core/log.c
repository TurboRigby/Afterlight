/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/log.h>

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *af_log_level_name(af_log_level level) {
    switch (level) {
        case AF_LOG_TRACE: return "TRACE";
        case AF_LOG_DEBUG: return "DEBUG";
        case AF_LOG_INFO: return "INFO";
        case AF_LOG_WARN: return "WARN";
        case AF_LOG_ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

bool af_logger_init(af_logger *logger, uint32_t ring_capacity) {
    if (!logger) {
        return false;
    }
    memset(logger, 0, sizeof(*logger));
    uint32_t cap = (ring_capacity == 0U) ? 256U : ring_capacity;
    logger->entries = (af_log_entry *)calloc(cap, sizeof(af_log_entry));
    if (!logger->entries) {
        return false;
    }
    SDL_Mutex *mtx = SDL_CreateMutex();
    if (!mtx) {
        free(logger->entries);
        memset(logger, 0, sizeof(*logger));
        return false;
    }
    logger->mutex = mtx;
    logger->capacity = cap;
    logger->min_level = AF_LOG_TRACE;
    logger->next_sequence = 1ULL;
    return true;
}

void af_logger_destroy(af_logger *logger) {
    if (!logger) {
        return;
    }
    if (logger->mutex) {
        SDL_DestroyMutex((SDL_Mutex *)logger->mutex);
    }
    free(logger->entries);
    memset(logger, 0, sizeof(*logger));
}

void af_logger_set_min_level(af_logger *logger, af_log_level min_level) {
    if (!logger || !logger->mutex) {
        return;
    }
    SDL_LockMutex((SDL_Mutex *)logger->mutex);
    logger->min_level = min_level;
    SDL_UnlockMutex((SDL_Mutex *)logger->mutex);
}

void af_logger_set_sink(af_logger *logger, af_log_sink_fn sink, void *user_data) {
    if (!logger || !logger->mutex) {
        return;
    }
    SDL_LockMutex((SDL_Mutex *)logger->mutex);
    logger->sink = sink;
    logger->sink_user_data = user_data;
    SDL_UnlockMutex((SDL_Mutex *)logger->mutex);
}

void af_logger_clear(af_logger *logger) {
    if (!logger || !logger->mutex) {
        return;
    }
    SDL_LockMutex((SDL_Mutex *)logger->mutex);
    logger->count = 0U;
    logger->write_cursor = 0U;
    memset(logger->level_counts, 0, sizeof(logger->level_counts));
    SDL_UnlockMutex((SDL_Mutex *)logger->mutex);
}

void af_logger_vwrite(af_logger *logger, af_log_level level, const char *category, const char *fmt, va_list args) {
    if (!logger || !logger->mutex || !fmt) {
        return;
    }
    if (level < AF_LOG_TRACE || level > AF_LOG_ERROR) {
        level = AF_LOG_INFO;
    }

    af_log_entry entry;
    memset(&entry, 0, sizeof(entry));
    entry.level = level;
    entry.timestamp_ms = (uint64_t)SDL_GetTicks();
    if (category && category[0] != '\0') {
        snprintf(entry.category, sizeof(entry.category), "%s", category);
    } else {
        snprintf(entry.category, sizeof(entry.category), "core");
    }
    vsnprintf(entry.message, sizeof(entry.message), fmt, args);

    af_log_sink_fn sink = NULL;
    void *sink_ud = NULL;

    SDL_LockMutex((SDL_Mutex *)logger->mutex);
    if (level < logger->min_level) {
        SDL_UnlockMutex((SDL_Mutex *)logger->mutex);
        return;
    }
    entry.sequence = logger->next_sequence++;
    logger->level_counts[(int)level]++;
    logger->entries[logger->write_cursor] = entry;
    logger->write_cursor = (logger->write_cursor + 1U) % logger->capacity;
    if (logger->count < logger->capacity) {
        logger->count++;
    }
    sink = logger->sink;
    sink_ud = logger->sink_user_data;
    SDL_UnlockMutex((SDL_Mutex *)logger->mutex);

    if (sink) {
        sink(&entry, sink_ud);
    }
}

void af_logger_write(af_logger *logger, af_log_level level, const char *category, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    af_logger_vwrite(logger, level, category, fmt, args);
    va_end(args);
}

uint32_t af_logger_snapshot(af_logger *logger, af_log_level min_level, const char *category_filter,
                            af_log_entry *out_entries, uint32_t max_entries) {
    if (!logger || !logger->mutex) {
        return 0U;
    }
    SDL_LockMutex((SDL_Mutex *)logger->mutex);
    uint32_t start = (logger->count == logger->capacity) ? logger->write_cursor : 0U;
    uint32_t matched = 0U;
    for (uint32_t i = 0U; i < logger->count; ++i) {
        uint32_t idx = (start + i) % logger->capacity;
        const af_log_entry *e = &logger->entries[idx];
        if (e->level < min_level) {
            continue;
        }
        if (category_filter && category_filter[0] != '\0' && strcmp(e->category, category_filter) != 0) {
            continue;
        }
        if (out_entries && matched < max_entries) {
            out_entries[matched] = *e;
        }
        ++matched;
    }
    SDL_UnlockMutex((SDL_Mutex *)logger->mutex);
    return matched;
}

uint64_t af_logger_count_by_level(af_logger *logger, af_log_level level) {
    if (!logger || !logger->mutex || level < AF_LOG_TRACE || level > AF_LOG_ERROR) {
        return 0ULL;
    }
    SDL_LockMutex((SDL_Mutex *)logger->mutex);
    uint64_t count = logger->level_counts[(int)level];
    SDL_UnlockMutex((SDL_Mutex *)logger->mutex);
    return count;
}
