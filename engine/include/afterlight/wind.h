/* SPDX-License-Identifier: MPL-2.0 */
#ifndef AFTERLIGHT_WIND_H
#define AFTERLIGHT_WIND_H
#include <afterlight/math.h>
#include <stdbool.h>
#include <stddef.h>
/* Direction points downwind in world XZ. Speed is m/s, frequency Hz and
   density kg/m3. Gust strength is a fraction of the base speed. */
typedef struct af_wind {
    bool enabled;
    af_vec3 direction;
    float speed, gust_strength, gust_frequency, air_density;
} af_wind;

typedef enum af_wind_zone_type {
    AF_WIND_ZONE_DIRECTIONAL = 0,
    AF_WIND_ZONE_RADIAL = 1,
    AF_WIND_ZONE_VORTEX = 2,
    AF_WIND_ZONE_UPDRAFT = 3
} af_wind_zone_type;

typedef struct af_wind_zone {
    bool enabled;
    af_wind_zone_type type;
    af_vec3 position;
    af_vec3 direction; /* Used by directional/vortex axis; defaults to +Y for vortex/updraft. */
    float radius;      /* Spherical falloff radius in meters (> 0). */
    float strength;    /* Peak wind speed in m/s (negative pulls inward for radial). */
    float turbulence;  /* Optional Perlin turbulence amplitude in m/s. */
} af_wind_zone;

af_wind af_wind_default(void);
bool af_wind_valid(af_wind);
af_vec3 af_wind_velocity(af_wind, double seconds);
/* Position-dependent global wind with downwind-advected spatial gust turbulence. */
af_vec3 af_wind_velocity_at(af_wind, af_vec3 position, double seconds);
af_wind_zone af_wind_zone_default(af_wind_zone_type type);
af_vec3 af_wind_zone_sample(af_wind_zone zone, af_vec3 position, double seconds);
af_vec3 af_wind_field_sample(af_wind global_wind, const af_wind_zone *zones, size_t zone_count, af_vec3 position,
                             double seconds);
#endif
