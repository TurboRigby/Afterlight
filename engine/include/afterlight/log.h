/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_LOG_H
#define AFTERLIGHT_LOG_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AF_LOG_CATEGORY_CAPACITY 32U
#define AF_LOG_MESSAGE_CAPACITY 256U

typedef enum af_log_level {
    AF_LOG_TRACE = 0,
    AF_LOG_DEBUG = 1,
    AF_LOG_INFO = 2,
    AF_LOG_WARN = 3,
    AF_LOG_ERROR = 4
} af_log_level;

typedef struct af_log_entry {
    uint64_t sequence;
    uint64_t timestamp_ms;
    af_log_level level;
    char category[AF_LOG_CATEGORY_CAPACITY];
    char message[AF_LOG_MESSAGE_CAPACITY];
} af_log_entry;

typedef void (*af_log_sink_fn)(const af_log_entry *entry, void *user_data);

typedef struct af_logger {
    void *mutex; /* Internal SDL_Mutex pointer. */
    af_log_entry *entries;
    uint32_t capacity;
    uint32_t count;
    uint32_t write_cursor;
    uint64_t next_sequence;
    af_log_level min_level;
    af_log_sink_fn sink;
    void *sink_user_data;
    uint64_t level_counts[5];
} af_logger;

const char *af_log_level_name(af_log_level level);

bool af_logger_init(af_logger *logger, uint32_t ring_capacity);
void af_logger_destroy(af_logger *logger);
void af_logger_set_min_level(af_logger *logger, af_log_level min_level);
void af_logger_set_sink(af_logger *logger, af_log_sink_fn sink, void *user_data);
void af_logger_clear(af_logger *logger);

void af_logger_vwrite(af_logger *logger, af_log_level level, const char *category, const char *fmt, va_list args);
void af_logger_write(af_logger *logger, af_log_level level, const char *category, const char *fmt, ...);

/* Copies matching entries in chronological (oldest-to-newest) order. Returns total matching entries stored. */
uint32_t af_logger_snapshot(af_logger *logger, af_log_level min_level, const char *category_filter,
                            af_log_entry *out_entries, uint32_t max_entries);
uint64_t af_logger_count_by_level(af_logger *logger, af_log_level level);

#endif
