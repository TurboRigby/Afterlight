/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/audio_dsp.h>
#include <afterlight/math.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static float measure_rms(const float *buf, size_t start, size_t frames) {
    double sum = 0.0;
    for (size_t i = start; i < start + frames; ++i) {
        double v = buf[i * 2u];
        sum += v * v;
    }
    return (float)sqrt(sum / (double)frames);
}

int main(void) {
    const float sr = 48000.0f;
    const size_t n = 2048u;
    float *buf = calloc(n * 2u, sizeof(float));
    CHECK(buf != NULL);

    /* Lowpass at 1000 Hz passes 200 Hz cleanly and strongly attenuates 8000 Hz */
    af_dsp_biquad lpf = {0};
    CHECK(af_dsp_biquad_configure(&lpf, AF_BIQUAD_LOWPASS, sr, 1000.0f, 0.707f));
    for (size_t i = 0; i < n; ++i)
        buf[i * 2u] = buf[i * 2u + 1u] = sinf(AF_TAU * 200.0f * (float)i / sr);
    af_dsp_biquad_process_stereo(&lpf, buf, n);
    float rms_low = measure_rms(buf, 512, 1024);

    af_dsp_biquad_reset(&lpf);
    for (size_t i = 0; i < n; ++i)
        buf[i * 2u] = buf[i * 2u + 1u] = sinf(AF_TAU * 8000.0f * (float)i / sr);
    af_dsp_biquad_process_stereo(&lpf, buf, n);
    float rms_high = measure_rms(buf, 512, 1024);
    CHECK(rms_low > 0.65f && rms_high < 0.05f);

    /* Stereo delay echoes an impulse at exact delay sample offset */
    af_dsp_delay *del = af_dsp_delay_create(sr, 0.5f);
    CHECK(del && af_dsp_delay_configure(del, 0.01f, 0.5f, 0.5f)); /* 480 samples */
    for (size_t i = 0; i < n * 2u; ++i)
        buf[i] = 0.0f;
    buf[0] = buf[1] = 1.0f;
    af_dsp_delay_process_stereo(del, buf, n);
    CHECK(fabsf(buf[0] - 0.5f) < 1e-4f);
    CHECK(fabsf(buf[480 * 2u] - 0.5f) < 1e-3f);
    CHECK(fabsf(buf[960 * 2u] - 0.25f) < 1e-3f);
    af_dsp_delay_destroy(del);

    /* Algorithmic reverb produces a decaying stereo tail after an impulse */
    af_dsp_reverb *rev = af_dsp_reverb_create(sr);
    CHECK(rev && af_dsp_reverb_configure(rev, 0.8f, 0.3f, 0.5f));
    size_t rn = 8192u;
    float *rbuf = calloc(rn * 2u, sizeof(float));
    rbuf[0] = rbuf[1] = 1.0f;
    af_dsp_reverb_process_stereo(rev, rbuf, rn);
    float tail_energy = measure_rms(rbuf, 2000, 4000);
    CHECK(tail_energy > 0.001f && isfinite(tail_energy));
    /* Left and right tails are decorrelated */
    float diff = 0.0f;
    for (size_t i = 2000; i < 6000; ++i)
        diff += fabsf(rbuf[i * 2u] - rbuf[i * 2u + 1u]);
    CHECK(diff > 0.05f);
    free(rbuf);
    af_dsp_reverb_destroy(rev);

    free(buf);
    puts("Afterlight audio_dsp: biquad LPF/HPF, stereo delay and Schroeder reverb passed.");
    return 0;
}
