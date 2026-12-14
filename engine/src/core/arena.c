/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/arena.h>

#include <stdlib.h>
#include <string.h>

static bool is_power_of_two(size_t v) {
    return v != 0U && (v & (v - 1U)) == 0U;
}

static size_t align_up(size_t value, size_t alignment) {
    return (value + (alignment - 1U)) & ~(alignment - 1U);
}

static af_arena_block *arena_block_create(size_t capacity) {
    af_arena_block *block = (af_arena_block *)calloc(1U, sizeof(af_arena_block));
    if (!block) {
        return NULL;
    }
    block->data = (uint8_t *)malloc(capacity);
    if (!block->data) {
        free(block);
        return NULL;
    }
    block->capacity = capacity;
    block->used = 0U;
    return block;
}

bool af_arena_init(af_arena *arena, size_t default_block_size) {
    if (!arena) {
        return false;
    }
    memset(arena, 0, sizeof(*arena));
    size_t sz = (default_block_size < 256U) ? 4096U : default_block_size;
    af_arena_block *head = arena_block_create(sz);
    if (!head) {
        return false;
    }
    arena->head = head;
    arena->current = head;
    arena->default_block_size = sz;
    return true;
}

void af_arena_destroy(af_arena *arena) {
    if (!arena) {
        return;
    }
    af_arena_block *b = arena->head;
    while (b) {
        af_arena_block *next = b->next;
        free(b->data);
        free(b);
        b = next;
    }
    memset(arena, 0, sizeof(*arena));
}

static void *try_alloc_in_block(af_arena_block *block, size_t size, size_t alignment) {
    uintptr_t base = (uintptr_t)(block->data + block->used);
    uintptr_t aligned = (base + (alignment - 1U)) & ~(uintptr_t)(alignment - 1U);
    size_t pad = (size_t)(aligned - base);
    if (pad > block->capacity - block->used || size > block->capacity - block->used - pad) {
        return NULL;
    }
    block->used += pad + size;
    return (void *)aligned;
}

void *af_arena_alloc_aligned(af_arena *arena, size_t size, size_t alignment) {
    if (!arena || !arena->current || size == 0U) {
        return NULL;
    }
    size_t align = is_power_of_two(alignment) ? alignment : 16U;

    void *ptr = try_alloc_in_block(arena->current, size, align);
    if (ptr) {
        return ptr;
    }

    /* Check pre-allocated subsequent blocks (after a rewind/reset) before allocating a new one. */
    af_arena_block *iter = arena->current->next;
    while (iter) {
        ptr = try_alloc_in_block(iter, size, align);
        if (ptr) {
            arena->current = iter;
            return ptr;
        }
        iter = iter->next;
    }

    size_t min_cap = size + align;
    size_t cap = (min_cap > arena->default_block_size) ? align_up(min_cap, 64U) : arena->default_block_size;
    af_arena_block *fresh = arena_block_create(cap);
    if (!fresh) {
        return NULL;
    }

    /* Append at end of block chain so rewind order stays intact. */
    af_arena_block *tail = arena->current;
    while (tail->next) {
        tail = tail->next;
    }
    tail->next = fresh;
    arena->current = fresh;
    return try_alloc_in_block(fresh, size, align);
}

void *af_arena_calloc_aligned(af_arena *arena, size_t size, size_t alignment) {
    void *ptr = af_arena_alloc_aligned(arena, size, alignment);
    if (ptr) {
        memset(ptr, 0, size);
    }
    return ptr;
}

void *af_arena_alloc(af_arena *arena, size_t size) {
    return af_arena_alloc_aligned(arena, size, 16U);
}

char *af_arena_strdup(af_arena *arena, const char *text) {
    if (!arena || !text) {
        return NULL;
    }
    size_t len = strlen(text);
    char *copy = (char *)af_arena_alloc_aligned(arena, len + 1U, 1U);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, text, len + 1U);
    return copy;
}

af_arena_checkpoint af_arena_mark(const af_arena *arena) {
    af_arena_checkpoint cp = {NULL, 0U};
    if (arena && arena->current) {
        cp.block = arena->current;
        cp.used = arena->current->used;
    }
    return cp;
}

void af_arena_rewind(af_arena *arena, af_arena_checkpoint checkpoint) {
    if (!arena || !checkpoint.block) {
        return;
    }
    /* Verify checkpoint belongs to this arena. */
    af_arena_block *b = arena->head;
    while (b && b != checkpoint.block) {
        b = b->next;
    }
    if (!b) {
        return;
    }
    b->used = (checkpoint.used <= b->capacity) ? checkpoint.used : b->capacity;
    arena->current = b;
    for (af_arena_block *after = b->next; after; after = after->next) {
        after->used = 0U;
    }
}

void af_arena_reset(af_arena *arena) {
    if (!arena || !arena->head) {
        return;
    }
    af_arena_checkpoint start = {arena->head, 0U};
    af_arena_rewind(arena, start);
}

size_t af_arena_bytes_used(const af_arena *arena) {
    if (!arena) {
        return 0U;
    }
    size_t total = 0U;
    for (const af_arena_block *b = arena->head; b; b = b->next) {
        total += b->used;
    }
    return total;
}

size_t af_arena_bytes_reserved(const af_arena *arena) {
    if (!arena) {
        return 0U;
    }
    size_t total = 0U;
    for (const af_arena_block *b = arena->head; b; b = b->next) {
        total += b->capacity;
    }
    return total;
}

static bool pool_grow(af_handle_pool *pool, uint32_t new_cap) {
    uint32_t *gens = (uint32_t *)realloc(pool->generations, sizeof(uint32_t) * new_cap);
    if (!gens) {
        return false;
    }
    pool->generations = gens;

    uint8_t *alive = (uint8_t *)realloc(pool->alive, sizeof(uint8_t) * new_cap);
    if (!alive) {
        return false;
    }
    pool->alive = alive;

    uint32_t *fl = (uint32_t *)realloc(pool->free_list, sizeof(uint32_t) * new_cap);
    if (!fl) {
        return false;
    }
    pool->free_list = fl;

    for (uint32_t i = pool->capacity; i < new_cap; ++i) {
        pool->generations[i] = 1U;
        pool->alive[i] = 0U;
    }
    pool->capacity = new_cap;
    return true;
}

bool af_handle_pool_init(af_handle_pool *pool, uint32_t initial_capacity) {
    if (!pool) {
        return false;
    }
    memset(pool, 0, sizeof(*pool));
    uint32_t cap = (initial_capacity == 0U) ? 64U : initial_capacity;
    if (!pool_grow(pool, cap)) {
        af_handle_pool_destroy(pool);
        return false;
    }
    return true;
}

void af_handle_pool_destroy(af_handle_pool *pool) {
    if (!pool) {
        return;
    }
    free(pool->generations);
    free(pool->alive);
    free(pool->free_list);
    memset(pool, 0, sizeof(*pool));
}

af_handle af_handle_pool_alloc(af_handle_pool *pool) {
    if (!pool) {
        return AF_HANDLE_INVALID;
    }
    uint32_t idx = 0U;
    if (pool->free_count > 0U) {
        idx = pool->free_list[--pool->free_count];
    } else {
        if (pool->high_water == pool->capacity) {
            uint32_t next_cap = (pool->capacity == 0U) ? 64U : (pool->capacity * 2U);
            if (!pool_grow(pool, next_cap)) {
                return AF_HANDLE_INVALID;
            }
        }
        idx = pool->high_water++;
    }
    if (pool->generations[idx] == 0U) {
        pool->generations[idx] = 1U;
    }
    pool->alive[idx] = 1U;
    pool->live_count++;
    return (af_handle){idx, pool->generations[idx]};
}

bool af_handle_pool_valid(const af_handle_pool *pool, af_handle handle) {
    if (!pool || handle.generation == 0U || handle.index >= pool->high_water) {
        return false;
    }
    return pool->alive[handle.index] != 0U && pool->generations[handle.index] == handle.generation;
}

bool af_handle_pool_free(af_handle_pool *pool, af_handle handle) {
    if (!af_handle_pool_valid(pool, handle)) {
        return false;
    }
    pool->alive[handle.index] = 0U;
    pool->generations[handle.index]++;
    if (pool->generations[handle.index] == 0U) {
        pool->generations[handle.index] = 1U;
    }
    pool->free_list[pool->free_count++] = handle.index;
    pool->live_count--;
    return true;
}

uint32_t af_handle_pool_live_count(const af_handle_pool *pool) {
    return pool ? pool->live_count : 0U;
}

void af_handle_pool_clear(af_handle_pool *pool) {
    if (!pool) {
        return;
    }
    pool->free_count = 0U;
    for (uint32_t i = 0U; i < pool->high_water; ++i) {
        if (pool->alive[i]) {
            pool->alive[i] = 0U;
            pool->generations[i]++;
            if (pool->generations[i] == 0U) {
                pool->generations[i] = 1U;
            }
        }
        pool->free_list[pool->free_count++] = i;
    }
    pool->live_count = 0U;
}
