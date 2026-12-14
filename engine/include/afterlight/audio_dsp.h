/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_AUDIO_DSP_H
#define AFTERLIGHT_AUDIO_DSP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum af_biquad_mode {
    AF_BIQUAD_LOWPASS = 0,
    AF_BIQUAD_HIGHPASS = 1,
    AF_BIQUAD_BANDPASS = 2,
    AF_BIQUAD_NOTCH = 3
} af_biquad_mode;

typedef struct af_dsp_biquad {
    float b0, b1, b2, a1, a2;
    float z1[2], z2[2]; /* Direct-Form II Transposed stereo state. */
} af_dsp_biquad;

bool af_dsp_biquad_configure(af_dsp_biquad *filter, af_biquad_mode mode, float sample_rate, float cutoff_hz, float q);
void af_dsp_biquad_reset(af_dsp_biquad *filter);
/* Processes interleaved stereo float frames in place. */
void af_dsp_biquad_process_stereo(af_dsp_biquad *filter, float *interleaved_stereo, size_t frames);

/* Stereo feedback delay line. */
typedef struct af_dsp_delay af_dsp_delay;
af_dsp_delay *af_dsp_delay_create(float sample_rate, float max_delay_seconds);
void af_dsp_delay_destroy(af_dsp_delay *delay);
void af_dsp_delay_reset(af_dsp_delay *delay);
bool af_dsp_delay_configure(af_dsp_delay *delay, float delay_seconds, float feedback, float wet_mix);
void af_dsp_delay_process_stereo(af_dsp_delay *delay, float *interleaved_stereo, size_t frames);

/* Stereo Schroeder/Freeverb-style algorithmic reverb (4 comb + 2 allpass per channel). */
typedef struct af_dsp_reverb af_dsp_reverb;
af_dsp_reverb *af_dsp_reverb_create(float sample_rate);
void af_dsp_reverb_destroy(af_dsp_reverb *reverb);
void af_dsp_reverb_reset(af_dsp_reverb *reverb);
bool af_dsp_reverb_configure(af_dsp_reverb *reverb, float room_size, float damping, float wet_mix);
void af_dsp_reverb_process_stereo(af_dsp_reverb *reverb, float *interleaved_stereo, size_t frames);

#endif
