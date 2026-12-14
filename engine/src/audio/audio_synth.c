/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/audio_synth.h>
#include <afterlight/audio_dsp.h>
#include <afterlight/noise.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define AF_SYNTH_SAMPLE_RATE 48000u

af_synth_spec af_synth_spec_default(void) {
    return (af_synth_spec){
        .waveform = AF_WAVE_SINE,
        .duration_seconds = 0.35f,
        .freq_start_hz = 440.0f,
        .freq_end_hz = 440.0f,
        .fm_freq_hz = 0.0f,
        .fm_depth_hz = 0.0f,
        .attack = 0.01f,
        .decay = 0.08f,
        .sustain_level = 0.6f,
        .release = 0.12f,
        .gain = 0.7f,
        .lowpass_hz = 0.0f,
        .seed = 42u,
    };
}

static float adsr_envelope(const af_synth_spec *s, float t, float dur) {
    float a = fmaxf(0.0005f, s->attack);
    float d = fmaxf(0.0005f, s->decay);
    float r = fmaxf(0.0005f, s->release);
    float rel_start = fmaxf(a + d, dur - r);
    if (t < a)
        return t / a;
    if (t < a + d)
        return af_lerp(1.0f, af_saturate(s->sustain_level), (t - a) / d);
    if (t < rel_start)
        return af_saturate(s->sustain_level);
    float rt = af_saturate((t - rel_start) / fmaxf(0.0005f, dur - rel_start));
    return af_saturate(s->sustain_level) * (1.0f - rt);
}

static float eval_wave(af_waveform w, float phase, af_rng *rng) {
    float p = phase - floorf(phase);
    switch (w) {
    case AF_WAVE_SINE:
        return sinf(p * AF_TAU);
    case AF_WAVE_SQUARE:
        return p < 0.5f ? 1.0f : -1.0f;
    case AF_WAVE_TRIANGLE:
        return 1.0f - 4.0f * fabsf(p - 0.5f);
    case AF_WAVE_SAWTOOTH:
        return 2.0f * p - 1.0f;
    case AF_WAVE_NOISE:
        return af_rng_range_float(rng, -1.0f, 1.0f);
    default:
        return 0.0f;
    }
}

bool af_synth_generate(af_synth_spec s, af_synth_buffer *out) {
    if (!out || !isfinite(s.duration_seconds) || s.duration_seconds <= 0.001f || s.duration_seconds > 30.0f)
        return false;
    size_t frames = (size_t)ceilf(s.duration_seconds * (float)AF_SYNTH_SAMPLE_RATE);
    float *samples = calloc(frames * 2u, sizeof(float));
    if (!samples)
        return false;
    af_rng rng = af_rng_seed(s.seed ? (uint64_t)s.seed : 1337u);
    float phase = 0.0f;
    float fm_phase = 0.0f;
    float inv_sr = 1.0f / (float)AF_SYNTH_SAMPLE_RATE;
    float f0 = fmaxf(1.0f, isfinite(s.freq_start_hz) ? s.freq_start_hz : 440.0f);
    float f1 = fmaxf(1.0f, isfinite(s.freq_end_hz) ? s.freq_end_hz : f0);
    float gain = af_saturate(isfinite(s.gain) ? s.gain : 0.7f);

    for (size_t i = 0; i < frames; ++i) {
        float t = (float)i * inv_sr;
        float u = (float)i / (float)frames;
        float freq = f0 * powf(f1 / f0, u);
        if (s.fm_freq_hz > 0.0f && s.fm_depth_hz != 0.0f) {
            fm_phase += s.fm_freq_hz * inv_sr;
            freq = fmaxf(1.0f, freq + sinf(fm_phase * AF_TAU) * s.fm_depth_hz);
        }
        phase += freq * inv_sr;
        float env = adsr_envelope(&s, t, s.duration_seconds);
        float v = eval_wave(s.waveform, phase, &rng) * env * gain;
        samples[i * 2u] = v;
        samples[i * 2u + 1u] = v;
    }

    if (s.lowpass_hz > 20.0f && isfinite(s.lowpass_hz)) {
        af_dsp_biquad lpf = {0};
        if (af_dsp_biquad_configure(&lpf, AF_BIQUAD_LOWPASS, (float)AF_SYNTH_SAMPLE_RATE, s.lowpass_hz, 0.707f))
            af_dsp_biquad_process_stereo(&lpf, samples, frames);
    }

    *out = (af_synth_buffer){.samples = samples, .frames = frames, .sample_rate = AF_SYNTH_SAMPLE_RATE};
    return true;
}

bool af_synth_generate_preset(af_sfx_preset preset, uint32_t seed, af_synth_buffer *out) {
    af_synth_spec s = af_synth_spec_default();
    s.seed = seed;
    switch (preset) {
    case AF_SFX_CHIME:
        s.waveform = AF_WAVE_SINE;
        s.duration_seconds = 0.65f;
        s.freq_start_hz = 880.0f;
        s.freq_end_hz = 1320.0f;
        s.fm_freq_hz = 1760.0f;
        s.fm_depth_hz = 140.0f;
        s.attack = 0.005f;
        s.decay = 0.25f;
        s.sustain_level = 0.2f;
        s.release = 0.35f;
        break;
    case AF_SFX_IMPACT:
        s.waveform = AF_WAVE_NOISE;
        s.duration_seconds = 0.22f;
        s.attack = 0.002f;
        s.decay = 0.12f;
        s.sustain_level = 0.1f;
        s.release = 0.09f;
        s.lowpass_hz = 420.0f;
        s.gain = 0.85f;
        break;
    case AF_SFX_FOOTSTEP:
        s.waveform = AF_WAVE_NOISE;
        s.duration_seconds = 0.09f;
        s.attack = 0.003f;
        s.decay = 0.04f;
        s.sustain_level = 0.15f;
        s.release = 0.04f;
        s.lowpass_hz = 650.0f;
        s.gain = 0.55f;
        break;
    case AF_SFX_SPLASH:
        s.waveform = AF_WAVE_NOISE;
        s.duration_seconds = 0.45f;
        s.attack = 0.01f;
        s.decay = 0.2f;
        s.sustain_level = 0.25f;
        s.release = 0.2f;
        s.lowpass_hz = 2200.0f;
        s.gain = 0.65f;
        break;
    case AF_SFX_LASER:
        s.waveform = AF_WAVE_SAWTOOTH;
        s.duration_seconds = 0.25f;
        s.freq_start_hz = 1400.0f;
        s.freq_end_hz = 180.0f;
        s.attack = 0.003f;
        s.decay = 0.1f;
        s.sustain_level = 0.3f;
        s.release = 0.1f;
        s.lowpass_hz = 3500.0f;
        break;
    case AF_SFX_UI_CLICK:
        s.waveform = AF_WAVE_TRIANGLE;
        s.duration_seconds = 0.045f;
        s.freq_start_hz = 1200.0f;
        s.freq_end_hz = 900.0f;
        s.attack = 0.001f;
        s.decay = 0.02f;
        s.sustain_level = 0.05f;
        s.release = 0.02f;
        s.gain = 0.5f;
        break;
    case AF_SFX_WIND_WHOOSH:
        s.waveform = AF_WAVE_NOISE;
        s.duration_seconds = 0.8f;
        s.attack = 0.22f;
        s.decay = 0.2f;
        s.sustain_level = 0.4f;
        s.release = 0.35f;
        s.lowpass_hz = 750.0f;
        s.gain = 0.5f;
        break;
    default:
        return false;
    }
    return af_synth_generate(s, out);
}

void af_synth_buffer_free(af_synth_buffer *buf) {
    if (!buf)
        return;
    free(buf->samples);
    *buf = (af_synth_buffer){0};
}

static void write_u16_le(FILE *f, uint16_t v) {
    uint8_t b[2] = {(uint8_t)(v & 0xffu), (uint8_t)((v >> 8) & 0xffu)};
    fwrite(b, 1, 2, f);
}

static void write_u32_le(FILE *f, uint32_t v) {
    uint8_t b[4] = {(uint8_t)(v & 0xffu), (uint8_t)((v >> 8) & 0xffu), (uint8_t)((v >> 16) & 0xffu),
                    (uint8_t)((v >> 24) & 0xffu)};
    fwrite(b, 1, 4, f);
}

bool af_audio_write_wav(const char *path, const af_synth_buffer *buf) {
    if (!path || !buf || !buf->samples || buf->frames == 0u || buf->sample_rate == 0u)
        return false;
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    uint32_t data_bytes = (uint32_t)(buf->frames * 2u * sizeof(int16_t));
    fwrite("RIFF", 1, 4, f);
    write_u32_le(f, 36u + data_bytes);
    fwrite("WAVEfmt ", 1, 8, f);
    write_u32_le(f, 16u);
    write_u16_le(f, 1u); /* PCM */
    write_u16_le(f, 2u); /* Stereo */
    write_u32_le(f, buf->sample_rate);
    write_u32_le(f, buf->sample_rate * 4u);
    write_u16_le(f, 4u);
    write_u16_le(f, 16u);
    fwrite("data", 1, 4, f);
    write_u32_le(f, data_bytes);
    for (size_t i = 0; i < buf->frames * 2u; ++i) {
        float clamped = af_clamp(buf->samples[i], -1.0f, 1.0f);
        int16_t s16 = (int16_t)roundf(clamped * 32767.0f);
        write_u16_le(f, (uint16_t)s16);
    }
    bool ok = !ferror(f);
    if (fclose(f) != 0)
        ok = false;
    return ok;
}

bool af_synth_load_into_audio(af_audio *audio, const char *name, const af_synth_buffer *buf, af_asset_error *error) {
    if (!buf || !buf->samples || buf->frames == 0u)
        return false;
    return af_audio_load_pcm(audio, name, buf->samples, buf->frames, error);
}
