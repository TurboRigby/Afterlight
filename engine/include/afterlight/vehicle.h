/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_VEHICLE_H
#define AFTERLIGHT_VEHICLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <afterlight/physics.h>

#define AF_VEHICLE_MAX_WHEELS 8u

typedef struct af_vehicle_wheel {
    af_vec3 local_mount;  /* Chassis-local suspension mount point. */
    float rest_length;    /* Uncompressed suspension length (m). */
    float radius;         /* Wheel radius (m). */
    float stiffness;      /* Suspension spring constant (N/m). */
    float damping;        /* Suspension damper constant (N*s/m). */
    float grip;           /* Lateral tire friction coefficient. */
    bool steerable;
    bool driven;
    /* Runtime outputs for rendering & telemetry */
    bool grounded;
    float compression;    /* [0, rest_length] */
    float steer_angle;    /* Current steer angle in radians. */
    float spin_angle;     /* Cumulative wheel rotation in radians. */
    af_vec3 contact_point;
    af_vec3 contact_normal;
} af_vehicle_wheel;

typedef struct af_vehicle_input {
    float throttle;   /* [-1, 1] */
    float brake;      /* [0, 1] */
    float steer;      /* [-1, 1] */
    bool handbrake;
} af_vehicle_input;

typedef struct af_vehicle {
    af_object_id chassis;
    af_vehicle_wheel wheels[AF_VEHICLE_MAX_WHEELS];
    size_t wheel_count;
    float max_steer_angle; /* Radians */
    float engine_force;    /* Total drive force distributed across driven wheels (N). */
    float brake_force;     /* Peak braking force per wheel (N). */
    float max_speed;       /* Speed governor (m/s). */
    float forward_speed;   /* Runtime signed forward speed (m/s). */
    size_t grounded_wheels;
} af_vehicle;

af_vehicle af_vehicle_default_4wd(af_object_id chassis, float half_width, float half_length, float mount_y);
/* Steps suspension raycasts and applies tire/spring forces to the chassis rigid body. */
bool af_vehicle_step(af_vehicle *vehicle, af_physics *physics, af_scene *scene, af_vehicle_input input, float dt);

#endif
