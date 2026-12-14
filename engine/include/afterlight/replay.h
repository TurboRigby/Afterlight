/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_REPLAY_H
#define AFTERLIGHT_REPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/input.h>

typedef struct af_replay af_replay;

af_replay *af_replay_create(uint64_t seed, double fixed_delta);
void af_replay_destroy(af_replay *replay);
uint64_t af_replay_seed(const af_replay *replay);
double af_replay_fixed_delta(const af_replay *replay);

/* Appends one simulation tick's input sample (automatically RLE-coalesces identical consecutive frames). */
bool af_replay_record(af_replay *replay, const af_input_sample *sample);
size_t af_replay_frame_count(const af_replay *replay);
size_t af_replay_run_count(const af_replay *replay);

/* Playback cursor controls. */
void af_replay_rewind(af_replay *replay);
bool af_replay_seek(af_replay *replay, size_t frame_index);
bool af_replay_next(af_replay *replay, af_input_sample *out_sample);
bool af_replay_sample_at(const af_replay *replay, size_t frame_index, af_input_sample *out_sample);

/* Binary persistence with magic + version header validation. */
bool af_replay_save(const af_replay *replay, const char *path);
af_replay *af_replay_load(const char *path);

#endif
