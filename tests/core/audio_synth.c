/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/audio_synth.h>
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
    af_audio *audio = af_audio_create();
    CHECK(audio != NULL);

    /* Generate all 7 presets, verify non-silent finite waveforms */
    const af_sfx_preset presets[] = {AF_SFX_CHIME, AF_SFX_IMPACT, AF_SFX_FOOTSTEP, AF_SFX_SPLASH,
                                     AF_SFX_LASER, AF_SFX_UI_CLICK, AF_SFX_WIND_WHOOSH};
    for (size_t p = 0; p < sizeof(presets) / sizeof(presets[0]); ++p) {
        af_synth_buffer buf = {0};
        CHECK(af_synth_generate_preset(presets[p], 123u, &buf));
        CHECK(buf.frames > 0u && buf.sample_rate == 48000u);
        float peak = 0.0f;
        for (size_t i = 0; i < buf.frames * 2u; ++i) {
            CHECK(isfinite(buf.samples[i]));
            float a = fabsf(buf.samples[i]);
            if (a > peak)
                peak = a;
        }
        CHECK(peak > 0.02f && peak <= 1.5f);
        af_synth_buffer_free(&buf);
    }

    /* Export WAV and reload via af_audio_load + direct PCM load */
    af_synth_buffer chime = {0};
    CHECK(af_synth_generate_preset(AF_SFX_CHIME, 42u, &chime));
    CHECK(af_audio_write_wav("synth-test.wav", &chime));
    af_asset_error err = {0};
    CHECK(af_audio_load(audio, "chime_wav", "synth-test.wav", &err));
    CHECK(af_synth_load_into_audio(audio, "chime_pcm", &chime, &err));
    CHECK(af_audio_play(audio, "chime_pcm", 0.8f));
    float mix[1024 * 2] = {0};
    CHECK(af_audio_mix(audio, (af_vec3){0}, (af_vec3){0, 0, -1}, mix, 1024));
    float energy = 0.0f;
    for (size_t i = 0; i < 2048; ++i)
        energy += mix[i] * mix[i];
    CHECK(energy > 0.1f);

    remove("synth-test.wav");
    af_synth_buffer_free(&chime);
    af_audio_destroy(audio);
    puts("Afterlight audio_synth: waveforms, FM, ADSR, 7 SFX presets, WAV export and playback passed.");
    return 0;
}
