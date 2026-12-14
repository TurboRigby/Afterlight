/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/easing.h>
#include <math.h>

static float ease_out_bounce(float x) {
    const float n1 = 7.5625f;
    const float d1 = 2.75f;
    if (x < 1.0f / d1)
        return n1 * x * x;
    if (x < 2.0f / d1) {
        x -= 1.5f / d1;
        return n1 * x * x + 0.75f;
    }
    if (x < 2.5f / d1) {
        x -= 2.25f / d1;
        return n1 * x * x + 0.9375f;
    }
    x -= 2.625f / d1;
    return n1 * x * x + 0.984375f;
}

float af_ease(af_ease_type type, float t) {
    if (!isfinite(t))
        return 0.0f;
    float x = af_saturate(t);
    const float c1 = 1.70158f;
    const float c2 = c1 * 1.525f;
    const float c3 = c1 + 1.0f;
    const float c4 = AF_TAU / 3.0f;
    const float c5 = AF_TAU / 4.5f;

    switch (type) {
    case AF_EASE_LINEAR:
        return x;
    case AF_EASE_IN_QUAD:
        return x * x;
    case AF_EASE_OUT_QUAD:
        return 1.0f - (1.0f - x) * (1.0f - x);
    case AF_EASE_IN_OUT_QUAD:
        return x < 0.5f ? 2.0f * x * x : 1.0f - powf(-2.0f * x + 2.0f, 2.0f) * 0.5f;
    case AF_EASE_IN_CUBIC:
        return x * x * x;
    case AF_EASE_OUT_CUBIC:
        return 1.0f - powf(1.0f - x, 3.0f);
    case AF_EASE_IN_OUT_CUBIC:
        return x < 0.5f ? 4.0f * x * x * x : 1.0f - powf(-2.0f * x + 2.0f, 3.0f) * 0.5f;
    case AF_EASE_IN_QUART:
        return x * x * x * x;
    case AF_EASE_OUT_QUART:
        return 1.0f - powf(1.0f - x, 4.0f);
    case AF_EASE_IN_OUT_QUART:
        return x < 0.5f ? 8.0f * x * x * x * x : 1.0f - powf(-2.0f * x + 2.0f, 4.0f) * 0.5f;
    case AF_EASE_IN_QUINT:
        return x * x * x * x * x;
    case AF_EASE_OUT_QUINT:
        return 1.0f - powf(1.0f - x, 5.0f);
    case AF_EASE_IN_OUT_QUINT:
        return x < 0.5f ? 16.0f * x * x * x * x * x : 1.0f - powf(-2.0f * x + 2.0f, 5.0f) * 0.5f;
    case AF_EASE_IN_SINE:
        return 1.0f - cosf((x * AF_PI) * 0.5f);
    case AF_EASE_OUT_SINE:
        return sinf((x * AF_PI) * 0.5f);
    case AF_EASE_IN_OUT_SINE:
        return -(cosf(AF_PI * x) - 1.0f) * 0.5f;
    case AF_EASE_IN_EXPO:
        return x == 0.0f ? 0.0f : powf(2.0f, 10.0f * x - 10.0f);
    case AF_EASE_OUT_EXPO:
        return x == 1.0f ? 1.0f : 1.0f - powf(2.0f, -10.0f * x);
    case AF_EASE_IN_OUT_EXPO:
        if (x == 0.0f || x == 1.0f)
            return x;
        return x < 0.5f ? powf(2.0f, 20.0f * x - 10.0f) * 0.5f : (2.0f - powf(2.0f, -20.0f * x + 10.0f)) * 0.5f;
    case AF_EASE_IN_CIRC:
        return 1.0f - sqrtf(fmaxf(0.0f, 1.0f - x * x));
    case AF_EASE_OUT_CIRC:
        return sqrtf(fmaxf(0.0f, 1.0f - (x - 1.0f) * (x - 1.0f)));
    case AF_EASE_IN_OUT_CIRC:
        return x < 0.5f ? (1.0f - sqrtf(fmaxf(0.0f, 1.0f - 4.0f * x * x))) * 0.5f
                        : (sqrtf(fmaxf(0.0f, 1.0f - powf(-2.0f * x + 2.0f, 2.0f))) + 1.0f) * 0.5f;
    case AF_EASE_IN_BACK:
        return c3 * x * x * x - c1 * x * x;
    case AF_EASE_OUT_BACK:
        return 1.0f + c3 * powf(x - 1.0f, 3.0f) + c1 * powf(x - 1.0f, 2.0f);
    case AF_EASE_IN_OUT_BACK:
        return x < 0.5f ? (powf(2.0f * x, 2.0f) * ((c2 + 1.0f) * 2.0f * x - c2)) * 0.5f
                        : (powf(2.0f * x - 2.0f, 2.0f) * ((c2 + 1.0f) * (x * 2.0f - 2.0f) + c2) + 2.0f) * 0.5f;
    case AF_EASE_IN_ELASTIC:
        if (x == 0.0f || x == 1.0f)
            return x;
        return -powf(2.0f, 10.0f * x - 10.0f) * sinf((x * 10.0f - 10.75f) * c4);
    case AF_EASE_OUT_ELASTIC:
        if (x == 0.0f || x == 1.0f)
            return x;
        return powf(2.0f, -10.0f * x) * sinf((x * 10.0f - 0.75f) * c4) + 1.0f;
    case AF_EASE_IN_OUT_ELASTIC:
        if (x == 0.0f || x == 1.0f)
            return x;
        return x < 0.5f ? -(powf(2.0f, 20.0f * x - 10.0f) * sinf((20.0f * x - 11.125f) * c5)) * 0.5f
                        : (powf(2.0f, -20.0f * x + 10.0f) * sinf((20.0f * x - 11.125f) * c5)) * 0.5f + 1.0f;
    case AF_EASE_IN_BOUNCE:
        return 1.0f - ease_out_bounce(1.0f - x);
    case AF_EASE_OUT_BOUNCE:
        return ease_out_bounce(x);
    case AF_EASE_IN_OUT_BOUNCE:
        return x < 0.5f ? (1.0f - ease_out_bounce(1.0f - 2.0f * x)) * 0.5f
                        : (1.0f + ease_out_bounce(2.0f * x - 1.0f)) * 0.5f;
    default:
        return x;
    }
}

float af_damp(float current, float target, float lambda, float dt) {
    if (!isfinite(lambda) || lambda <= 0.0f || !isfinite(dt) || dt <= 0.0f)
        return current;
    return af_lerp(current, target, 1.0f - expf(-lambda * dt));
}

af_vec3 af_damp_vec3(af_vec3 current, af_vec3 target, float lambda, float dt) {
    if (!isfinite(lambda) || lambda <= 0.0f || !isfinite(dt) || dt <= 0.0f)
        return current;
    return af_vec3_lerp(current, target, 1.0f - expf(-lambda * dt));
}

float af_damp_angle(float current, float target, float lambda, float dt) {
    if (!isfinite(lambda) || lambda <= 0.0f || !isfinite(dt) || dt <= 0.0f)
        return current;
    float delta = af_wrap_angle(target - current);
    return current + delta * (1.0f - expf(-lambda * dt));
}

static void step_scalar_spring(float *val, float *vel, float target, float freq_hz, float zeta, float dt) {
    if (!isfinite(dt) || dt <= 0.0f || !isfinite(freq_hz) || freq_hz <= 0.0f || !isfinite(zeta) || zeta < 0.0f)
        return;
    /* Implicit Euler second-order harmonic oscillator (unconditionally stable for any dt). */
    float omega = AF_TAU * freq_hz;
    float f = 1.0f + 2.0f * dt * zeta * omega;
    float oo = omega * omega;
    float hoo = dt * oo;
    float hhoo = dt * hoo;
    float det_inv = 1.0f / (f + hhoo);
    float new_val = (f * (*val) + dt * (*vel) + hhoo * target) * det_inv;
    float new_vel = ((*vel) + hoo * (target - (*val))) * det_inv;
    *val = new_val;
    *vel = new_vel;
}

af_spring_float af_spring_float_init(float initial, float frequency_hz, float damping_ratio) {
    return (af_spring_float){
        .value = initial,
        .velocity = 0.0f,
        .frequency = frequency_hz > 0.0f ? frequency_hz : 4.0f,
        .damping_ratio = damping_ratio >= 0.0f ? damping_ratio : 1.0f,
    };
}

void af_spring_step_float(af_spring_float *spring, float target, float dt) {
    if (!spring)
        return;
    step_scalar_spring(&spring->value, &spring->velocity, target, spring->frequency, spring->damping_ratio, dt);
}

af_spring_vec3 af_spring_vec3_init(af_vec3 initial, float frequency_hz, float damping_ratio) {
    return (af_spring_vec3){
        .value = initial,
        .velocity = {0},
        .frequency = frequency_hz > 0.0f ? frequency_hz : 4.0f,
        .damping_ratio = damping_ratio >= 0.0f ? damping_ratio : 1.0f,
    };
}

void af_spring_step_vec3(af_spring_vec3 *spring, af_vec3 target, float dt) {
    if (!spring)
        return;
    step_scalar_spring(&spring->value.x, &spring->velocity.x, target.x, spring->frequency, spring->damping_ratio, dt);
    step_scalar_spring(&spring->value.y, &spring->velocity.y, target.y, spring->frequency, spring->damping_ratio, dt);
    step_scalar_spring(&spring->value.z, &spring->velocity.z, target.z, spring->frequency, spring->damping_ratio, dt);
}
