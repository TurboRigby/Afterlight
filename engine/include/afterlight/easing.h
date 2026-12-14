/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_EASING_H
#define AFTERLIGHT_EASING_H

#include <afterlight/math.h>

typedef enum af_ease_type {
    AF_EASE_LINEAR = 0,
    AF_EASE_IN_QUAD,
    AF_EASE_OUT_QUAD,
    AF_EASE_IN_OUT_QUAD,
    AF_EASE_IN_CUBIC,
    AF_EASE_OUT_CUBIC,
    AF_EASE_IN_OUT_CUBIC,
    AF_EASE_IN_QUART,
    AF_EASE_OUT_QUART,
    AF_EASE_IN_OUT_QUART,
    AF_EASE_IN_QUINT,
    AF_EASE_OUT_QUINT,
    AF_EASE_IN_OUT_QUINT,
    AF_EASE_IN_SINE,
    AF_EASE_OUT_SINE,
    AF_EASE_IN_OUT_SINE,
    AF_EASE_IN_EXPO,
    AF_EASE_OUT_EXPO,
    AF_EASE_IN_OUT_EXPO,
    AF_EASE_IN_CIRC,
    AF_EASE_OUT_CIRC,
    AF_EASE_IN_OUT_CIRC,
    AF_EASE_IN_BACK,
    AF_EASE_OUT_BACK,
    AF_EASE_IN_OUT_BACK,
    AF_EASE_IN_ELASTIC,
    AF_EASE_OUT_ELASTIC,
    AF_EASE_IN_OUT_ELASTIC,
    AF_EASE_IN_BOUNCE,
    AF_EASE_OUT_BOUNCE,
    AF_EASE_IN_OUT_BOUNCE,
    AF_EASE_COUNT
} af_ease_type;

/* Evaluates an easing curve for t in [0, 1] (clamped). */
float af_ease(af_ease_type type, float t);

/* Frame-rate-independent exponential damping (lambda = decay speed in 1/s). */
float af_damp(float current, float target, float lambda, float dt);
af_vec3 af_damp_vec3(af_vec3 current, af_vec3 target, float lambda, float dt);
float af_damp_angle(float current, float target, float lambda, float dt);

/* Second-order spring-damper state (frequency in Hz, damping_ratio: 1=critical, <1=underdamped). */
typedef struct af_spring_float {
    float value;
    float velocity;
    float frequency;
    float damping_ratio;
} af_spring_float;

typedef struct af_spring_vec3 {
    af_vec3 value;
    af_vec3 velocity;
    float frequency;
    float damping_ratio;
} af_spring_vec3;

af_spring_float af_spring_float_init(float initial, float frequency_hz, float damping_ratio);
void af_spring_step_float(af_spring_float *spring, float target, float dt);

af_spring_vec3 af_spring_vec3_init(af_vec3 initial, float frequency_hz, float damping_ratio);
void af_spring_step_vec3(af_spring_vec3 *spring, af_vec3 target, float dt);

#endif
