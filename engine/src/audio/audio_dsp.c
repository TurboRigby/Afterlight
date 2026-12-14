/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/audio_dsp.h>
#include <afterlight/math.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool af_dsp_biquad_configure(af_dsp_biquad *f, af_biquad_mode mode, float sample_rate, float cutoff_hz, float q) {
    if (!f || !isfinite(sample_rate) || sample_rate < 1000.0f || !isfinite(cutoff_hz) || !isfinite(q) || q <= 0.01f)
        return false;
    float fc = af_clamp(cutoff_hz, 10.0f, sample_rate * 0.48f);
    float w0 = AF_TAU * fc / sample_rate;
    float cw = cosf(w0), sw = sinf(w0);
    float alpha = sw / (2.0f * q);
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a0 = 1.0f, a1 = 0.0f, a2 = 0.0f;
    switch (mode) {
    case AF_BIQUAD_LOWPASS:
        b0 = (1.0f - cw) * 0.5f;
        b1 = 1.0f - cw;
        b2 = (1.0f - cw) * 0.5f;
        a0 = 1.0f + alpha;
        a1 = -2.0f * cw;
        a2 = 1.0f - alpha;
        break;
    case AF_BIQUAD_HIGHPASS:
        b0 = (1.0f + cw) * 0.5f;
        b1 = -(1.0f + cw);
        b2 = (1.0f + cw) * 0.5f;
        a0 = 1.0f + alpha;
        a1 = -2.0f * cw;
        a2 = 1.0f - alpha;
        break;
    case AF_BIQUAD_BANDPASS:
        b0 = alpha;
        b1 = 0.0f;
        b2 = -alpha;
        a0 = 1.0f + alpha;
        a1 = -2.0f * cw;
        a2 = 1.0f - alpha;
        break;
    case AF_BIQUAD_NOTCH:
        b0 = 1.0f;
        b1 = -2.0f * cw;
        b2 = 1.0f;
        a0 = 1.0f + alpha;
        a1 = -2.0f * cw;
        a2 = 1.0f - alpha;
        break;
    default:
        return false;
    }
    f->b0 = b0 / a0;
    f->b1 = b1 / a0;
    f->b2 = b2 / a0;
    f->a1 = a1 / a0;
    f->a2 = a2 / a0;
    return true;
}

void af_dsp_biquad_reset(af_dsp_biquad *f) {
    if (!f)
        return;
    f->z1[0] = f->z1[1] = 0.0f;
    f->z2[0] = f->z2[1] = 0.0f;
}

void af_dsp_biquad_process_stereo(af_dsp_biquad *f, float *samples, size_t frames) {
    if (!f || !samples)
        return;
    for (size_t i = 0; i < frames; ++i) {
        for (int ch = 0; ch < 2; ++ch) {
            float x = samples[i * 2u + (size_t)ch];
            float y = f->b0 * x + f->z1[ch];
            f->z1[ch] = f->b1 * x - f->a1 * y + f->z2[ch];
            f->z2[ch] = f->b2 * x - f->a2 * y;
            samples[i * 2u + (size_t)ch] = y;
        }
    }
}

struct af_dsp_delay {
    float sample_rate;
    float *buf_l, *buf_r;
    size_t capacity;
    size_t write_pos;
    size_t delay_samples;
    float feedback;
    float wet_mix;
};

af_dsp_delay *af_dsp_delay_create(float sample_rate, float max_delay_seconds) {
    if (!isfinite(sample_rate) || sample_rate < 1000.0f || !isfinite(max_delay_seconds) || max_delay_seconds <= 0.001f ||
        max_delay_seconds > 10.0f)
        return NULL;
    size_t cap = (size_t)ceilf(sample_rate * max_delay_seconds) + 2u;
    af_dsp_delay *d = calloc(1, sizeof(*d));
    if (!d)
        return NULL;
    d->buf_l = calloc(cap, sizeof(float));
    d->buf_r = calloc(cap, sizeof(float));
    if (!d->buf_l || !d->buf_r) {
        af_dsp_delay_destroy(d);
        return NULL;
    }
    d->sample_rate = sample_rate;
    d->capacity = cap;
    d->delay_samples = cap / 2u;
    d->feedback = 0.35f;
    d->wet_mix = 0.3f;
    return d;
}

void af_dsp_delay_destroy(af_dsp_delay *d) {
    if (!d)
        return;
    free(d->buf_l);
    free(d->buf_r);
    free(d);
}

void af_dsp_delay_reset(af_dsp_delay *d) {
    if (!d)
        return;
    memset(d->buf_l, 0, d->capacity * sizeof(float));
    memset(d->buf_r, 0, d->capacity * sizeof(float));
    d->write_pos = 0u;
}

bool af_dsp_delay_configure(af_dsp_delay *d, float delay_seconds, float feedback, float wet_mix) {
    if (!d || !isfinite(delay_seconds) || delay_seconds < 0.0f || !isfinite(feedback) || !isfinite(wet_mix))
        return false;
    size_t s = (size_t)roundf(delay_seconds * d->sample_rate);
    if (s >= d->capacity)
        s = d->capacity - 1u;
    if (s == 0u)
        s = 1u;
    d->delay_samples = s;
    d->feedback = af_clamp(feedback, 0.0f, 0.95f);
    d->wet_mix = af_saturate(wet_mix);
    return true;
}

void af_dsp_delay_process_stereo(af_dsp_delay *d, float *samples, size_t frames) {
    if (!d || !samples)
        return;
    float dry = 1.0f - d->wet_mix;
    for (size_t i = 0; i < frames; ++i) {
        size_t read_pos = (d->write_pos + d->capacity - d->delay_samples) % d->capacity;
        float xl = samples[i * 2u], xr = samples[i * 2u + 1u];
        float dl = d->buf_l[read_pos], dr = d->buf_r[read_pos];
        d->buf_l[d->write_pos] = xl + dl * d->feedback;
        d->buf_r[d->write_pos] = xr + dr * d->feedback;
        samples[i * 2u] = xl * dry + dl * d->wet_mix;
        samples[i * 2u + 1u] = xr * dry + dr * d->wet_mix;
        d->write_pos = (d->write_pos + 1u) % d->capacity;
    }
}

typedef struct comb_filter {
    float *buf;
    size_t len, idx;
    float filter_store;
} comb_filter;

typedef struct allpass_filter {
    float *buf;
    size_t len, idx;
} allpass_filter;

struct af_dsp_reverb {
    comb_filter comb_l[4], comb_r[4];
    allpass_filter ap_l[2], ap_r[2];
    float room_size;
    float damping;
    float wet_mix;
};

static bool alloc_comb(comb_filter *c, size_t len) {
    c->buf = calloc(len, sizeof(float));
    c->len = len;
    c->idx = 0u;
    c->filter_store = 0.0f;
    return c->buf != NULL;
}

static bool alloc_ap(allpass_filter *a, size_t len) {
    a->buf = calloc(len, sizeof(float));
    a->len = len;
    a->idx = 0u;
    return a->buf != NULL;
}

af_dsp_reverb *af_dsp_reverb_create(float sample_rate) {
    if (!isfinite(sample_rate) || sample_rate < 8000.0f || sample_rate > 192000.0f)
        return NULL;
    af_dsp_reverb *r = calloc(1, sizeof(*r));
    if (!r)
        return NULL;
    float scale = sample_rate / 44100.0f;
    static const size_t comb_lens[4] = {1116, 1188, 1277, 1356};
    static const size_t ap_lens[2] = {556, 441};
    const size_t spread = 23u;
    bool ok = true;
    for (int i = 0; i < 4 && ok; ++i) {
        size_t ll = (size_t)fmaxf(16.0f, roundf((float)comb_lens[i] * scale));
        size_t lr = (size_t)fmaxf(16.0f, roundf((float)(comb_lens[i] + spread) * scale));
        ok = alloc_comb(&r->comb_l[i], ll) && alloc_comb(&r->comb_r[i], lr);
    }
    for (int i = 0; i < 2 && ok; ++i) {
        size_t ll = (size_t)fmaxf(16.0f, roundf((float)ap_lens[i] * scale));
        size_t lr = (size_t)fmaxf(16.0f, roundf((float)(ap_lens[i] + spread) * scale));
        ok = alloc_ap(&r->ap_l[i], ll) && alloc_ap(&r->ap_r[i], lr);
    }
    if (!ok) {
        af_dsp_reverb_destroy(r);
        return NULL;
    }
    r->room_size = 0.72f;
    r->damping = 0.35f;
    r->wet_mix = 0.28f;
    return r;
}

void af_dsp_reverb_destroy(af_dsp_reverb *r) {
    if (!r)
        return;
    for (int i = 0; i < 4; ++i) {
        free(r->comb_l[i].buf);
        free(r->comb_r[i].buf);
    }
    for (int i = 0; i < 2; ++i) {
        free(r->ap_l[i].buf);
        free(r->ap_r[i].buf);
    }
    free(r);
}

void af_dsp_reverb_reset(af_dsp_reverb *r) {
    if (!r)
        return;
    for (int i = 0; i < 4; ++i) {
        memset(r->comb_l[i].buf, 0, r->comb_l[i].len * sizeof(float));
        memset(r->comb_r[i].buf, 0, r->comb_r[i].len * sizeof(float));
        r->comb_l[i].idx = r->comb_r[i].idx = 0u;
        r->comb_l[i].filter_store = r->comb_r[i].filter_store = 0.0f;
    }
    for (int i = 0; i < 2; ++i) {
        memset(r->ap_l[i].buf, 0, r->ap_l[i].len * sizeof(float));
        memset(r->ap_r[i].buf, 0, r->ap_r[i].len * sizeof(float));
        r->ap_l[i].idx = r->ap_r[i].idx = 0u;
    }
}

bool af_dsp_reverb_configure(af_dsp_reverb *r, float room_size, float damping, float wet_mix) {
    if (!r || !isfinite(room_size) || !isfinite(damping) || !isfinite(wet_mix))
        return false;
    r->room_size = af_clamp(room_size, 0.0f, 0.96f);
    r->damping = af_clamp(damping, 0.0f, 0.95f);
    r->wet_mix = af_saturate(wet_mix);
    return true;
}

static float process_comb(comb_filter *c, float in, float feedback, float damp) {
    float out = c->buf[c->idx];
    c->filter_store = out * (1.0f - damp) + c->filter_store * damp;
    c->buf[c->idx] = in + c->filter_store * feedback;
    c->idx = (c->idx + 1u) % c->len;
    return out;
}

static float process_allpass(allpass_filter *a, float in) {
    float bufout = a->buf[a->idx];
    float out = -in + bufout;
    a->buf[a->idx] = in + bufout * 0.5f;
    a->idx = (a->idx + 1u) % a->len;
    return out;
}

void af_dsp_reverb_process_stereo(af_dsp_reverb *r, float *samples, size_t frames) {
    if (!r || !samples)
        return;
    float fb = 0.5f + r->room_size * 0.44f;
    float dry = 1.0f - r->wet_mix;
    for (size_t i = 0; i < frames; ++i) {
        float xl = samples[i * 2u], xr = samples[i * 2u + 1u];
        float mono = (xl + xr) * 0.125f;
        float out_l = 0.0f, out_r = 0.0f;
        for (int c = 0; c < 4; ++c) {
            out_l += process_comb(&r->comb_l[c], mono, fb, r->damping);
            out_r += process_comb(&r->comb_r[c], mono, fb, r->damping);
        }
        for (int a = 0; a < 2; ++a) {
            out_l = process_allpass(&r->ap_l[a], out_l);
            out_r = process_allpass(&r->ap_r[a], out_r);
        }
        samples[i * 2u] = xl * dry + out_l * r->wet_mix;
        samples[i * 2u + 1u] = xr * dry + out_r * r->wet_mix;
    }
}
