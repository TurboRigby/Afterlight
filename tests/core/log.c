/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/log.h>

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int fail(const char *msg) {
    fprintf(stderr, "log test failed: %s\n", msg);
    return 1;
}

typedef struct sink_state {
    uint32_t calls;
    af_log_level last_level;
} sink_state;

static void test_sink(const af_log_entry *entry, void *user_data) {
    sink_state *st = (sink_state *)user_data;
    st->calls++;
    st->last_level = entry->level;
}

typedef struct worker_ctx {
    af_logger *logger;
    int worker_id;
} worker_ctx;

static int SDLCALL log_worker(void *data) {
    worker_ctx *ctx = (worker_ctx *)data;
    for (int i = 0; i < 40; ++i) {
        af_logger_write(ctx->logger, AF_LOG_INFO, "worker", "w%d msg %d", ctx->worker_id, i);
    }
    return 0;
}

int main(void) {
    af_logger logger;
    if (!af_logger_init(&logger, 4U)) {
        return fail("logger init failed");
    }

    sink_state sink = {0U, AF_LOG_TRACE};
    af_logger_set_sink(&logger, test_sink, &sink);
    af_logger_set_min_level(&logger, AF_LOG_INFO);

    /* Filtered below min_level. */
    af_logger_write(&logger, AF_LOG_DEBUG, "render", "ignored debug");
    if (sink.calls != 0U) {
        return fail("min_level filter failed");
    }

    /* Ring wrap-around with capacity 4 after 6 messages. */
    af_logger_write(&logger, AF_LOG_INFO, "render", "msg 1");
    af_logger_write(&logger, AF_LOG_WARN, "audio", "msg 2");
    af_logger_write(&logger, AF_LOG_ERROR, "render", "msg 3");
    af_logger_write(&logger, AF_LOG_INFO, "physics", "msg 4");
    af_logger_write(&logger, AF_LOG_WARN, "render", "msg 5");
    af_logger_write(&logger, AF_LOG_ERROR, "audio", "msg 6");

    if (sink.calls != 6U || sink.last_level != AF_LOG_ERROR) {
        return fail("sink tracking mismatch");
    }
    if (af_logger_count_by_level(&logger, AF_LOG_ERROR) != 2ULL) {
        return fail("error level count mismatch");
    }

    /* Snapshot should return chronological messages 3, 4, 5, 6. */
    af_log_entry snap[8];
    uint32_t n = af_logger_snapshot(&logger, AF_LOG_TRACE, NULL, snap, 8U);
    if (n != 4U || strcmp(snap[0].message, "msg 3") != 0 || strcmp(snap[3].message, "msg 6") != 0) {
        return fail("ring buffer chronological order mismatch");
    }
    if (!(snap[0].sequence < snap[1].sequence && snap[1].sequence < snap[2].sequence &&
          snap[2].sequence < snap[3].sequence)) {
        return fail("sequence numbers not monotonically increasing");
    }

    /* Category & level filter on snapshot. */
    uint32_t render_warns = af_logger_snapshot(&logger, AF_LOG_WARN, "render", snap, 8U);
    if (render_warns != 2U || strcmp(snap[0].message, "msg 3") != 0 || strcmp(snap[1].message, "msg 5") != 0) {
        return fail("category/level snapshot filter failed");
    }

    /* Level names check. */
    if (strcmp(af_log_level_name(AF_LOG_WARN), "WARN") != 0) {
        return fail("level name mismatch");
    }

    af_logger_destroy(&logger);

    /* Multi-threaded concurrency test across 4 worker threads. */
    if (!af_logger_init(&logger, 64U)) {
        return fail("concurrent logger init failed");
    }
    SDL_Thread *threads[4];
    worker_ctx wctx[4];
    for (int i = 0; i < 4; ++i) {
        wctx[i].logger = &logger;
        wctx[i].worker_id = i;
        threads[i] = SDL_CreateThread(log_worker, "af_log_worker", &wctx[i]);
        if (!threads[i]) {
            af_logger_destroy(&logger);
            return fail("failed to create worker thread");
        }
    }
    for (int i = 0; i < 4; ++i) {
        SDL_WaitThread(threads[i], NULL);
    }
    if (af_logger_count_by_level(&logger, AF_LOG_INFO) != 160ULL) {
        af_logger_destroy(&logger);
        return fail("concurrent log count mismatch");
    }
    af_log_entry latest[64];
    uint32_t kept = af_logger_snapshot(&logger, AF_LOG_INFO, "worker", latest, 64U);
    if (kept != 64U || latest[63].sequence != 160ULL) {
        af_logger_destroy(&logger);
        return fail("concurrent ring snapshot mismatch");
    }

    af_logger_destroy(&logger);
    return 0;
}
