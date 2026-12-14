/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/arena.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int fail(const char *msg) {
    fprintf(stderr, "arena test failed: %s\n", msg);
    return 1;
}

int main(void) {
    /* 1. Arena allocation, alignment, growth, pointer stability, checkpoint rewind & warm reuse. */
    af_arena arena;
    if (!af_arena_init(&arena, 512U)) {
        return fail("arena init failed");
    }

    char *s1 = af_arena_strdup(&arena, "afterlight");
    if (!s1 || strcmp(s1, "afterlight") != 0) {
        return fail("arena strdup failed");
    }

    void *a64 = af_arena_calloc_aligned(&arena, 128U, 64U);
    if (!a64 || ((uintptr_t)a64 % 64U) != 0U) {
        return fail("64-byte aligned allocation failed");
    }
    for (size_t i = 0U; i < 128U; ++i) {
        if (((uint8_t *)a64)[i] != 0U) {
            return fail("calloc_aligned did not zero memory");
        }
    }

    af_arena_checkpoint cp = af_arena_mark(&arena);
    size_t used_at_cp = af_arena_bytes_used(&arena);

    /* Force growth into a second block and verify s1 remains intact. */
    void *big = af_arena_alloc(&arena, 1024U);
    if (!big || strcmp(s1, "afterlight") != 0) {
        return fail("growth broke pointer stability");
    }
    size_t reserved_after_grow = af_arena_bytes_reserved(&arena);
    if (reserved_after_grow < 1536U) {
        return fail("arena reserved bytes too small after growth");
    }

    /* Rewind to checkpoint and allocate again without adding new blocks. */
    af_arena_rewind(&arena, cp);
    if (af_arena_bytes_used(&arena) != used_at_cp) {
        return fail("rewind did not restore bytes_used");
    }
    void *reused = af_arena_alloc(&arena, 900U);
    if (!reused || af_arena_bytes_reserved(&arena) != reserved_after_grow) {
        return fail("warm block reuse allocated unexpectedly");
    }

    af_arena_reset(&arena);
    if (af_arena_bytes_used(&arena) != 0U) {
        return fail("reset did not zero bytes_used");
    }
    af_arena_destroy(&arena);

    /* 2. Generational handle pool: O(1) reuse, ABA safety, auto-growth, clear invalidation. */
    af_handle_pool pool;
    if (!af_handle_pool_init(&pool, 4U)) {
        return fail("handle pool init failed");
    }
    if (af_handle_pool_valid(&pool, AF_HANDLE_INVALID)) {
        return fail("AF_HANDLE_INVALID reported valid");
    }

    af_handle h[8];
    for (int i = 0; i < 8; ++i) {
        h[i] = af_handle_pool_alloc(&pool);
        if (!af_handle_pool_valid(&pool, h[i])) {
            return fail("allocated handle invalid");
        }
    }
    if (af_handle_pool_live_count(&pool) != 8U) {
        return fail("live count mismatch after growth");
    }

    /* Free h[3] and verify stale handle is rejected even after slot reuse. */
    af_handle stale = h[3];
    if (!af_handle_pool_free(&pool, stale)) {
        return fail("free valid handle failed");
    }
    if (af_handle_pool_free(&pool, stale)) {
        return fail("double free succeeded");
    }
    af_handle recycled = af_handle_pool_alloc(&pool);
    if (recycled.index != stale.index || recycled.generation == stale.generation) {
        return fail("slot reuse did not bump generation");
    }
    if (af_handle_pool_valid(&pool, stale) || !af_handle_pool_valid(&pool, recycled)) {
        return fail("ABA generation check failed");
    }

    af_handle_pool_clear(&pool);
    if (af_handle_pool_live_count(&pool) != 0U || af_handle_pool_valid(&pool, recycled) ||
        af_handle_pool_valid(&pool, h[0])) {
        return fail("pool clear did not invalidate live handles");
    }

    af_handle_pool_destroy(&pool);
    return 0;
}
