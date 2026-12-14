/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_AUDIO_SYNTH_H
#define AFTERLIGHT_AUDIO_SYNTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/audio.h>

typedef enum af_waveform {
    AF_WAVE_SINE = 0,
    AF_WAVE_SQUARE,
    AF_WAVE_TRIANGLE,
    AF_WAVE_SAWTOOTH,
    AF_WAVE_NOISE
} af_waveform;

typedef enum af_sfx_preset {
    AF_SFX_CHIME = 0,
    AF_SFX_IMPACT,
    AF_SFX_FOOTSTEP,
    AF_SFX_SPLASH,
    AF_SFX_LASER,
    AF_SFX_UI_CLICK,
    AF_SFX_WIND_WHOOSH
} af_sfx_preset;

typedef struct af_synth_spec {
    af_waveform waveform;
    float duration_seconds;
    float freq_start_hz;
    float freq_end_hz;
    float fm_freq_hz;     /* Optional FM modulator frequency (0 = off). */
    float fm_depth_hz;    /* FM frequency deviation in Hz. */
    float attack;         /* Seconds */
    float decay;          /* Seconds */
    float sustain_level;  /* [0, 1] */
    float release;        /* Seconds */
    float gain;           /* Peak amplitude [0, 1] */
    float lowpass_hz;     /* Optional post-synth lowpass cutoff (0 = bypassed). */
    uint32_t seed;
} af_synth_spec;

typedef struct af_synth_buffer {
    float *samples; /* Interleaved stereo 48 kHz floats. */
    size_t frames;
    uint32_t sample_rate;
} af_synth_buffer;

af_synth_spec af_synth_spec_default(void);
bool af_synth_generate(af_synth_spec spec, af_synth_buffer *out);
bool af_synth_generate_preset(af_sfx_preset preset, uint32_t seed, af_synth_buffer *out);
void af_synth_buffer_free(af_synth_buffer *buf);

/* Writes a 16-bit PCM stereo WAV file to disk atomically. */
bool af_audio_write_wav(const char *path, const af_synth_buffer *buf);
/* Registers a synthesized buffer directly into an af_audio mixer. */
bool af_synth_load_into_audio(af_audio *audio, const char *name, const af_synth_buffer *buf, af_asset_error *error);

#endif
