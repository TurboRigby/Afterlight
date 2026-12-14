/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/replay.h>
#include <afterlight/simulation.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    af_replay *rep = af_replay_create(987654u, AF_FIXED_DELTA);
    CHECK(rep != NULL);

    /* Record 60 frames holding W, 1 frame pressing Space, 39 frames holding W+D */
    af_input_sample s = {0};
    s.keys[AF_KEY_W] = true;
    for (int i = 0; i < 60; ++i)
        CHECK(af_replay_record(rep, &s));
    s.pressed[AF_KEY_SPACE] = true;
    CHECK(af_replay_record(rep, &s));
    s.pressed[AF_KEY_SPACE] = false;
    s.keys[AF_KEY_D] = true;
    s.axes[0] = 0.75f;
    for (int i = 0; i < 39; ++i)
        CHECK(af_replay_record(rep, &s));

    /* RLE compressed 100 frames into just 3 runs! */
    CHECK(af_replay_frame_count(rep) == 100u && af_replay_run_count(rep) == 3u);

    /* Save & reload binary .afreplay */
    CHECK(af_replay_save(rep, "test.afreplay"));
    af_replay *loaded = af_replay_load("test.afreplay");
    CHECK(loaded != NULL && af_replay_seed(loaded) == 987654u && af_replay_frame_count(loaded) == 100u);

    af_input_sample out = {0};
    CHECK(af_replay_seek(loaded, 60u) && af_replay_next(loaded, &out));
    CHECK(out.keys[AF_KEY_W] && out.pressed[AF_KEY_SPACE] && !out.keys[AF_KEY_D]);
    CHECK(af_replay_next(loaded, &out));
    CHECK(out.keys[AF_KEY_W] && out.keys[AF_KEY_D] && fabsf(out.axes[0] - 0.75f) < 1e-5f);

    /* Rewind plays all 100 frames cleanly then returns false */
    af_replay_rewind(loaded);
    size_t count = 0u;
    while (af_replay_next(loaded, &out))
        count++;
    CHECK(count == 100u);

    remove("test.afreplay");
    af_replay_destroy(loaded);
    af_replay_destroy(rep);
    puts("Afterlight replay: RLE input recording, binary persistence, seeking and playback passed.");
    return 0;
}
