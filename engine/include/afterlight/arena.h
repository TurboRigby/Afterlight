/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_ARENA_H
#define AFTERLIGHT_ARENA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct af_arena_block {
    struct af_arena_block *next;
    size_t capacity;
    size_t used;
    uint8_t *data;
} af_arena_block;

typedef struct af_arena {
    af_arena_block *head;
    af_arena_block *current;
    size_t default_block_size;
} af_arena;

typedef struct af_arena_checkpoint {
    af_arena_block *block;
    size_t used;
} af_arena_checkpoint;

/* Pointer-stable growable linear scratch arena. */
bool af_arena_init(af_arena *arena, size_t default_block_size);
void af_arena_destroy(af_arena *arena);
void *af_arena_alloc_aligned(af_arena *arena, size_t size, size_t alignment);
void *af_arena_calloc_aligned(af_arena *arena, size_t size, size_t alignment);
void *af_arena_alloc(af_arena *arena, size_t size);
char *af_arena_strdup(af_arena *arena, const char *text);
af_arena_checkpoint af_arena_mark(const af_arena *arena);
void af_arena_rewind(af_arena *arena, af_arena_checkpoint checkpoint);
void af_arena_reset(af_arena *arena);
size_t af_arena_bytes_used(const af_arena *arena);
size_t af_arena_bytes_reserved(const af_arena *arena);

/* O(1) ABA-safe generational handle allocator (generation 0 is always invalid). */
typedef struct af_handle {
    uint32_t index;
    uint32_t generation;
} af_handle;

#define AF_HANDLE_INVALID ((af_handle){0U, 0U})

typedef struct af_handle_pool {
    uint32_t *generations;
    uint8_t *alive;
    uint32_t *free_list;
    uint32_t free_count;
    uint32_t capacity;
    uint32_t high_water;
    uint32_t live_count;
} af_handle_pool;

bool af_handle_pool_init(af_handle_pool *pool, uint32_t initial_capacity);
void af_handle_pool_destroy(af_handle_pool *pool);
af_handle af_handle_pool_alloc(af_handle_pool *pool);
bool af_handle_pool_free(af_handle_pool *pool, af_handle handle);
bool af_handle_pool_valid(const af_handle_pool *pool, af_handle handle);
uint32_t af_handle_pool_live_count(const af_handle_pool *pool);
void af_handle_pool_clear(af_handle_pool *pool);

#endif
