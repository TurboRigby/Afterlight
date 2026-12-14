/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/atmosphere.h>
#include <math.h>

af_fog_settings af_fog_settings_default(void) {
    return (af_fog_settings){
        .mode = AF_FOG_NONE,
        .color = {0.65f, 0.74f, 0.85f},
        .density = 0.015f,
        .start_distance = 15.0f,
        .end_distance = 120.0f,
        .base_height = 0.0f,
        .height_falloff = 0.0f,
    };
}

float af_fog_evaluate(af_fog_settings fog, af_vec3 camera_pos, af_vec3 world_pos) {
    if (fog.mode == AF_FOG_NONE)
        return 0.0f;
    float dist = af_vec3_distance(camera_pos, world_pos);
    if (!isfinite(dist) || dist <= 0.0f)
        return 0.0f;
    float height_scale = 1.0f;
    if (fog.height_falloff > 0.0f && isfinite(fog.height_falloff)) {
        float avg_h = 0.5f * (camera_pos.y + world_pos.y) - fog.base_height;
        height_scale = expf(-fog.height_falloff * fmaxf(0.0f, avg_h));
    }
    float factor = 0.0f;
    if (fog.mode == AF_FOG_LINEAR) {
        factor = af_saturate(af_inverse_lerp(fog.start_distance, fog.end_distance, dist)) * height_scale;
    } else if (fog.mode == AF_FOG_EXP) {
        float d = fmaxf(0.0f, fog.density) * height_scale * dist;
        factor = 1.0f - expf(-d);
    } else if (fog.mode == AF_FOG_EXP2) {
        float d = fmaxf(0.0f, fog.density) * height_scale * dist;
        factor = 1.0f - expf(-(d * d));
    }
    return af_saturate(factor);
}

af_time_of_day af_time_of_day_default(void) {
    return (af_time_of_day){.hour = 10.5f, .latitude_deg = 38.0f, .azimuth_deg = 0.0f, .cloudiness = 0.1f};
}

af_atmosphere_state af_atmosphere_evaluate(af_time_of_day tod) {
    af_atmosphere_state out = {0};
    float hour = isfinite(tod.hour) ? fmodf(tod.hour, 24.0f) : 12.0f;
    if (hour < 0.0f)
        hour += 24.0f;
    float lat = af_deg_to_rad(af_clamp(isfinite(tod.latitude_deg) ? tod.latitude_deg : 38.0f, -85.0f, 85.0f));
    float az_off = af_deg_to_rad(isfinite(tod.azimuth_deg) ? tod.azimuth_deg : 0.0f);
    float cloud = af_saturate(isfinite(tod.cloudiness) ? tod.cloudiness : 0.0f);

    /* Solar hour angle: -PI at midnight, 0 at noon, +PI at midnight. */
    float hour_angle = ((hour - 12.0f) / 12.0f) * AF_PI;
    float sin_elev = cosf(lat) * cosf(hour_angle);
    float elev = asinf(af_clamp(sin_elev, -1.0f, 1.0f));
    float azimuth = atan2f(sinf(hour_angle), sinf(lat) * cosf(hour_angle)) + az_off;

    /* Vector FROM scene TO sun, then negate to obtain light travel direction. */
    float cos_e = cosf(elev);
    af_vec3 to_sun = af_vec3_normalize((af_vec3){sinf(azimuth) * cos_e, sinf(elev), cosf(azimuth) * cos_e});
    af_vec3 light_dir = af_vec3_neg(to_sun);
    if (elev < -0.05f) {
        /* Moon/night fill light angled softly from above so scene lighting remains well-posed. */
        light_dir = af_vec3_normalize((af_vec3){-light_dir.x, -0.45f, -light_dir.z});
    }
    out.sun_direction = light_dir;
    out.sun_elevation_rad = elev;

    float day_t = af_smoothstep(-0.08f, 0.35f, elev);
    float horizon_t = 1.0f - af_smoothstep(0.0f, 0.45f, fabsf(elev));

    /* Physically inspired sky & sun color ramp (linear RGB). */
    af_vec3 night_sun = {0.22f, 0.30f, 0.50f};
    af_vec3 warm_sun = {1.00f, 0.56f, 0.28f};
    af_vec3 noon_sun = {1.00f, 0.96f, 0.90f};
    af_vec3 day_sun = af_vec3_lerp(noon_sun, warm_sun, horizon_t * 0.85f);
    out.sun_color = af_vec3_lerp(night_sun, day_sun, day_t);
    out.sun_color = af_vec3_lerp(out.sun_color, (af_vec3){0.85f, 0.88f, 0.92f}, cloud * 0.55f);

    float clear_intensity = af_lerp(0.25f, 3.8f, day_t) * (1.0f - 0.55f * cloud);
    out.sun_intensity = fmaxf(0.1f, clear_intensity);
    out.ambient_intensity = af_lerp(0.08f, 0.32f, day_t) * af_lerp(1.0f, 1.35f, cloud);

    af_vec3 night_zenith = {0.02f, 0.03f, 0.08f};
    af_vec3 day_zenith = {0.14f, 0.34f, 0.72f};
    af_vec3 night_horizon = {0.05f, 0.07f, 0.14f};
    af_vec3 sunset_horizon = {0.88f, 0.42f, 0.22f};
    af_vec3 noon_horizon = {0.58f, 0.74f, 0.90f};
    af_vec3 day_horizon = af_vec3_lerp(noon_horizon, sunset_horizon, horizon_t * 0.9f);
    out.zenith_color = af_vec3_lerp(af_vec3_lerp(night_zenith, day_zenith, day_t), (af_vec3){0.42f, 0.46f, 0.52f}, cloud);
    out.horizon_color = af_vec3_lerp(af_vec3_lerp(night_horizon, day_horizon, day_t), (af_vec3){0.56f, 0.60f, 0.65f}, cloud);

    if (cloud >= 0.65f)
        out.environment_profile = 2u; /* overcast */
    else if (horizon_t > 0.55f && elev > -0.15f)
        out.environment_profile = 1u; /* sunset */
    else
        out.environment_profile = 0u; /* studio/clear */

    out.exposure_stops = af_lerp(-0.6f, 0.0f, day_t);
    out.fog = af_fog_settings_default();
    out.fog.mode = AF_FOG_EXP;
    out.fog.color = out.horizon_color;
    out.fog.density = af_lerp(0.004f, 0.022f, cloud) + horizon_t * 0.004f;
    out.fog.height_falloff = 0.02f;
    return out;
}

af_atmosphere_state af_atmosphere_preset(af_atmosphere_preset_id preset) {
    af_time_of_day tod = af_time_of_day_default();
    switch (preset) {
    case AF_ATMO_DAWN:
        tod = (af_time_of_day){.hour = 6.2f, .latitude_deg = 38.0f, .azimuth_deg = 0.0f, .cloudiness = 0.2f};
        break;
    case AF_ATMO_MORNING:
        tod = (af_time_of_day){.hour = 9.0f, .latitude_deg = 38.0f, .azimuth_deg = 0.0f, .cloudiness = 0.1f};
        break;
    case AF_ATMO_NOON:
        tod = (af_time_of_day){.hour = 12.5f, .latitude_deg = 32.0f, .azimuth_deg = 0.0f, .cloudiness = 0.05f};
        break;
    case AF_ATMO_GOLDEN_HOUR:
        tod = (af_time_of_day){.hour = 17.4f, .latitude_deg = 38.0f, .azimuth_deg = 0.0f, .cloudiness = 0.15f};
        break;
    case AF_ATMO_DUSK:
        tod = (af_time_of_day){.hour = 18.6f, .latitude_deg = 38.0f, .azimuth_deg = 0.0f, .cloudiness = 0.25f};
        break;
    case AF_ATMO_NIGHT:
        tod = (af_time_of_day){.hour = 23.5f, .latitude_deg = 38.0f, .azimuth_deg = 0.0f, .cloudiness = 0.1f};
        break;
    case AF_ATMO_OVERCAST:
        tod = (af_time_of_day){.hour = 13.0f, .latitude_deg = 45.0f, .azimuth_deg = 0.0f, .cloudiness = 0.9f};
        break;
    default:
        break;
    }
    return af_atmosphere_evaluate(tod);
}

bool af_atmosphere_apply_to_scene(af_scene *scene, const af_atmosphere_state *state) {
    if (!scene || !state)
        return false;
    af_directional_light sun = af_scene_get_light(scene);
    sun.direction = state->sun_direction;
    sun.color = state->sun_color;
    sun.intensity = state->sun_intensity;
    sun.ambient = state->ambient_intensity;
    if (!af_scene_set_light(scene, sun))
        return false;
    af_render_settings rs = af_scene_get_render_settings(scene);
    rs.environment_enabled = true;
    rs.environment_profile = state->environment_profile;
    rs.exposure = af_clamp(state->exposure_stops, -10.0f, 10.0f);
    rs.skybox = true;
    return af_scene_set_render_settings(scene, rs);
}
