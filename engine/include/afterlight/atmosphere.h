/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef AFTERLIGHT_ATMOSPHERE_H
#define AFTERLIGHT_ATMOSPHERE_H

#include <stdbool.h>
#include <stdint.h>
#include <afterlight/math.h>
#include <afterlight/scene.h>

typedef enum af_fog_mode {
    AF_FOG_NONE = 0,
    AF_FOG_LINEAR = 1,
    AF_FOG_EXP = 2,
    AF_FOG_EXP2 = 3
} af_fog_mode;

typedef struct af_fog_settings {
    af_fog_mode mode;
    af_vec3 color;
    float density;
    float start_distance;
    float end_distance;
    float base_height;
    float height_falloff; /* >= 0; 0 disables height attenuation. */
} af_fog_settings;

typedef enum af_atmosphere_preset_id {
    AF_ATMO_DAWN = 0,
    AF_ATMO_MORNING,
    AF_ATMO_NOON,
    AF_ATMO_GOLDEN_HOUR,
    AF_ATMO_DUSK,
    AF_ATMO_NIGHT,
    AF_ATMO_OVERCAST,
    AF_ATMO_PRESET_COUNT
} af_atmosphere_preset_id;

typedef struct af_time_of_day {
    float hour;          /* Local solar hour in [0, 24); 6=sunrise, 12=noon, 18=sunset. */
    float latitude_deg;  /* Latitude in [-85, 85] degrees; affects max sun elevation. */
    float azimuth_deg;   /* North/east rotation offset in degrees. */
    float cloudiness;    /* [0, 1]; softens sun intensity and shifts toward overcast. */
} af_time_of_day;

typedef struct af_atmosphere_state {
    af_vec3 sun_direction; /* Direction light travels (pointing downward when sun is above horizon). */
    af_vec3 sun_color;
    float sun_intensity;
    float ambient_intensity;
    af_vec3 zenith_color;
    af_vec3 horizon_color;
    uint32_t environment_profile; /* 0=studio, 1=sunset, 2=overcast */
    float exposure_stops;
    float sun_elevation_rad;
    af_fog_settings fog;
} af_atmosphere_state;

af_fog_settings af_fog_settings_default(void);
/* Returns fog blend factor in [0, 1] (0 = clear, 1 = fully obscured by fog). */
float af_fog_evaluate(af_fog_settings fog, af_vec3 camera_pos, af_vec3 world_pos);

af_time_of_day af_time_of_day_default(void);
af_atmosphere_state af_atmosphere_evaluate(af_time_of_day tod);
af_atmosphere_state af_atmosphere_preset(af_atmosphere_preset_id preset);
bool af_atmosphere_apply_to_scene(af_scene *scene, const af_atmosphere_state *state);

#endif
