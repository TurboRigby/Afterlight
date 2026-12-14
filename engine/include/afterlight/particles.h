/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_PARTICLES_H
#define AFTERLIGHT_PARTICLES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/camera.h>
#include <afterlight/mesh_gen.h>
#include <afterlight/noise.h>

typedef enum af_emitter_shape {
    AF_EMIT_POINT = 0,
    AF_EMIT_SPHERE = 1,
    AF_EMIT_CONE = 2,
    AF_EMIT_BOX = 3
} af_emitter_shape;

typedef struct af_particle_emitter {
    af_emitter_shape shape;
    af_vec3 position;
    af_vec3 direction; /* Mean emission direction (normalized internally). */
    af_vec3 box_extents;
    float shape_radius;
    float cone_angle_rad;
    float rate; /* Particles per second (0 for burst-only). */
    float lifetime_min, lifetime_max;
    float speed_min, speed_max;
    float size_start, size_end;
    af_color color_start, color_end;
    af_vec3 gravity;
    float drag;
    float wind_scale;
    float turbulence;
    bool emitting;
} af_particle_emitter;

typedef struct af_particle {
    af_vec3 position;
    af_vec3 velocity;
    float age;
    float lifetime;
    float size;
    af_color color;
} af_particle;

typedef struct af_particle_system af_particle_system;

af_particle_emitter af_particle_emitter_default(void);
af_particle_system *af_particles_create(size_t capacity, uint64_t seed);
void af_particles_destroy(af_particle_system *sys);
void af_particles_clear(af_particle_system *sys);

size_t af_particles_burst(af_particle_system *sys, const af_particle_emitter *emitter, size_t count);
void af_particles_step(af_particle_system *sys, const af_particle_emitter *emitter, af_vec3 wind_velocity, float dt);
size_t af_particles_alive_count(const af_particle_system *sys);
const af_particle *af_particles_data(const af_particle_system *sys);

/* Generates camera-facing quad billboards sorted back-to-front into an af_mesh_buffer. */
bool af_particles_build_billboards(const af_particle_system *sys, const af_camera *camera, af_mesh_buffer *out);

#endif
