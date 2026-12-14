/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/replay.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AF_REPLAY_MAGIC UINT32_C(0x52504C41) /* "ALPR" */
#define AF_REPLAY_VERSION UINT32_C(1)

typedef struct replay_run {
    uint32_t repeat;
    uint64_t key_bits;
    uint64_t pressed_bits;
    uint32_t button_bits;
    float axes[8];
    af_vec2 mouse;
} replay_run;

struct af_replay {
    uint64_t seed;
    double fixed_delta;
    replay_run *runs;
    size_t run_count;
    size_t run_capacity;
    size_t total_frames;
    size_t cursor_frame;
};

static replay_run pack_sample(const af_input_sample *s) {
    replay_run r = {0};
    r.repeat = 1u;
    for (int i = 0; i < AF_KEY_COUNT && i < 64; ++i) {
        if (s->keys[i])
            r.key_bits |= (UINT64_C(1) << i);
        if (s->pressed[i])
            r.pressed_bits |= (UINT64_C(1) << i);
    }
    for (int i = 0; i < 32; ++i)
        if (s->buttons[i])
            r.button_bits |= (UINT32_C(1) << i);
    memcpy(r.axes, s->axes, sizeof(r.axes));
    r.mouse = s->mouse;
    return r;
}

static void unpack_sample(const replay_run *r, af_input_sample *out) {
    memset(out, 0, sizeof(*out));
    for (int i = 0; i < AF_KEY_COUNT && i < 64; ++i) {
        out->keys[i] = ((r->key_bits >> i) & 1u) != 0u;
        out->pressed[i] = ((r->pressed_bits >> i) & 1u) != 0u;
    }
    for (int i = 0; i < 32; ++i)
        out->buttons[i] = ((r->button_bits >> i) & 1u) != 0u;
    memcpy(out->axes, r->axes, sizeof(out->axes));
    out->mouse = r->mouse;
}

static bool runs_equal_payload(const replay_run *a, const replay_run *b) {
    return a->key_bits == b->key_bits && a->pressed_bits == b->pressed_bits && a->button_bits == b->button_bits &&
           memcmp(a->axes, b->axes, sizeof(a->axes)) == 0 && a->mouse.x == b->mouse.x && a->mouse.y == b->mouse.y;
}

af_replay *af_replay_create(uint64_t seed, double fixed_delta) {
    if (!isfinite(fixed_delta) || fixed_delta <= 0.0 || fixed_delta > 1.0)
        return NULL;
    af_replay *rep = calloc(1, sizeof(*rep));
    if (!rep)
        return NULL;
    rep->seed = seed;
    rep->fixed_delta = fixed_delta;
    return rep;
}

void af_replay_destroy(af_replay *rep) {
    if (!rep)
        return;
    free(rep->runs);
    free(rep);
}

uint64_t af_replay_seed(const af_replay *rep) {
    return rep ? rep->seed : 0u;
}

double af_replay_fixed_delta(const af_replay *rep) {
    return rep ? rep->fixed_delta : 0.0;
}

bool af_replay_record(af_replay *rep, const af_input_sample *sample) {
    if (!rep || !sample)
        return false;
    replay_run packed = pack_sample(sample);
    if (rep->run_count > 0u) {
        replay_run *last = &rep->runs[rep->run_count - 1u];
        if (last->repeat < UINT32_MAX && runs_equal_payload(last, &packed)) {
            last->repeat++;
            rep->total_frames++;
            return true;
        }
    }
    if (rep->run_count == rep->run_capacity) {
        size_t nc = rep->run_capacity ? rep->run_capacity * 2u : 64u;
        replay_run *nr = realloc(rep->runs, nc * sizeof(replay_run));
        if (!nr)
            return false;
        rep->runs = nr;
        rep->run_capacity = nc;
    }
    rep->runs[rep->run_count++] = packed;
    rep->total_frames++;
    return true;
}

size_t af_replay_frame_count(const af_replay *rep) {
    return rep ? rep->total_frames : 0u;
}

size_t af_replay_run_count(const af_replay *rep) {
    return rep ? rep->run_count : 0u;
}

void af_replay_rewind(af_replay *rep) {
    if (rep)
        rep->cursor_frame = 0u;
}

bool af_replay_seek(af_replay *rep, size_t frame_index) {
    if (!rep || frame_index > rep->total_frames)
        return false;
    rep->cursor_frame = frame_index;
    return true;
}

bool af_replay_sample_at(const af_replay *rep, size_t frame_index, af_input_sample *out_sample) {
    if (!rep || !out_sample || frame_index >= rep->total_frames)
        return false;
    size_t acc = 0u;
    for (size_t i = 0; i < rep->run_count; ++i) {
        if (frame_index < acc + rep->runs[i].repeat) {
            unpack_sample(&rep->runs[i], out_sample);
            return true;
        }
        acc += rep->runs[i].repeat;
    }
    return false;
}

bool af_replay_next(af_replay *rep, af_input_sample *out_sample) {
    if (!rep || !out_sample || rep->cursor_frame >= rep->total_frames)
        return false;
    if (!af_replay_sample_at(rep, rep->cursor_frame, out_sample))
        return false;
    rep->cursor_frame++;
    return true;
}

typedef struct replay_file_header {
    uint32_t magic;
    uint32_t version;
    uint64_t seed;
    double fixed_delta;
    uint64_t run_count;
    uint64_t total_frames;
} replay_file_header;

bool af_replay_save(const af_replay *rep, const char *path) {
    if (!rep || !path)
        return false;
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    replay_file_header hdr = {
        .magic = AF_REPLAY_MAGIC,
        .version = AF_REPLAY_VERSION,
        .seed = rep->seed,
        .fixed_delta = rep->fixed_delta,
        .run_count = rep->run_count,
        .total_frames = rep->total_frames,
    };
    bool ok = fwrite(&hdr, sizeof(hdr), 1u, f) == 1u;
    if (ok && rep->run_count > 0u)
        ok = fwrite(rep->runs, sizeof(replay_run), rep->run_count, f) == rep->run_count;
    if (fclose(f) != 0)
        ok = false;
    return ok;
}

af_replay *af_replay_load(const char *path) {
    if (!path)
        return NULL;
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    replay_file_header hdr = {0};
    if (fread(&hdr, sizeof(hdr), 1u, f) != 1u || hdr.magic != AF_REPLAY_MAGIC || hdr.version != AF_REPLAY_VERSION ||
        !isfinite(hdr.fixed_delta) || hdr.fixed_delta <= 0.0 || hdr.run_count > 1000000u) {
        fclose(f);
        return NULL;
    }
    af_replay *rep = af_replay_create(hdr.seed, hdr.fixed_delta);
    if (!rep) {
        fclose(f);
        return NULL;
    }
    if (hdr.run_count > 0u) {
        rep->runs = calloc((size_t)hdr.run_count, sizeof(replay_run));
        if (!rep->runs || fread(rep->runs, sizeof(replay_run), (size_t)hdr.run_count, f) != (size_t)hdr.run_count) {
            fclose(f);
            af_replay_destroy(rep);
            return NULL;
        }
        rep->run_count = (size_t)hdr.run_count;
        rep->run_capacity = (size_t)hdr.run_count;
    }
    fclose(f);
    size_t sum = 0u;
    for (size_t i = 0; i < rep->run_count; ++i) {
        if (rep->runs[i].repeat == 0u) {
            af_replay_destroy(rep);
            return NULL;
        }
        sum += rep->runs[i].repeat;
    }
    if (sum != hdr.total_frames) {
        af_replay_destroy(rep);
        return NULL;
    }
    rep->total_frames = sum;
    return rep;
}
