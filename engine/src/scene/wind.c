/* SPDX-License-Identifier: MPL-2.0 */
#include "scene_internal.h"
#include <afterlight/noise.h>
#include <afterlight/wind.h>
#include <math.h>
static bool range(float v, float lo, float hi) {
    return isfinite(v) && v >= lo && v <= hi;
}
af_wind af_wind_default(void) {
    return (af_wind){
        .direction = {1, 0, 0}, .speed = 5, .gust_strength = .25f, .gust_frequency = .2f, .air_density = 1.225f};
}
bool af_wind_valid(af_wind w) {
    return range(w.direction.x, -1, 1) && range(w.direction.z, -1, 1) && w.direction.y == 0 &&
           hypotf(w.direction.x, w.direction.z) > .001f && range(w.speed, 0, 60) && range(w.gust_strength, 0, 1) &&
           range(w.gust_frequency, 0, 2) && range(w.air_density, .01f, 10);
}
af_vec3 af_wind_velocity(af_wind w, double seconds) {
    if (!af_wind_valid(w) || !w.enabled || !isfinite(seconds) || seconds < 0)
        return (af_vec3){0};
    double phase =
        w.gust_frequency > 0 ? fmod(seconds, 100.0 / w.gust_frequency) * w.gust_frequency * 2 * 3.141592653589793 : 0;
    float gust = w.gust_frequency > 0 ? (float)(.65 * sin(phase) + .35 * sin(phase * 1.73)) : 0;
    return af_vec3_scale(af_vec3_normalize(w.direction), w.speed * (1 + w.gust_strength * gust));
}
bool af_scene_set_wind(af_scene *s, af_wind w) {
    if (!s || !af_wind_valid(w))
        return false;
    s->wind = w;
    return true;
}
af_wind af_scene_get_wind(const af_scene *s) {
    return s ? s->wind : af_wind_default();
}

af_vec3 af_wind_velocity_at(af_wind w, af_vec3 position, double seconds) {
    af_vec3 base = af_wind_velocity(w, seconds);
    if (af_vec3_length_sq(base) == 0.0f || !isfinite(position.x) || !isfinite(position.y) || !isfinite(position.z))
        return base;
    if (w.gust_strength <= 0.0f)
        return base;
    af_vec3 dir = af_vec3_normalize(w.direction);
    float advect = (float)(fmod(seconds, 1000.0) * (double)fmaxf(w.speed, 1.0f) * 0.15);
    float sx = position.x * 0.08f - dir.x * advect;
    float sz = position.z * 0.08f - dir.z * advect;
    float sy = position.y * 0.08f;
    float n_along = af_noise_perlin3(sx, sy, sz, 19u);
    float n_cross = af_noise_perlin3(sx + 13.7f, sy, sz - 7.3f, 53u);
    af_vec3 side = {-dir.z, 0.0f, dir.x};
    float scale = w.speed * w.gust_strength;
    return af_vec3_add(base, af_vec3_add(af_vec3_scale(dir, n_along * scale * 0.4f),
                                         af_vec3_scale(side, n_cross * scale * 0.25f)));
}

af_wind_zone af_wind_zone_default(af_wind_zone_type type) {
    return (af_wind_zone){
        .enabled = true,
        .type = type,
        .position = {0, 0, 0},
        .direction = type == AF_WIND_ZONE_DIRECTIONAL ? (af_vec3){1, 0, 0} : (af_vec3){0, 1, 0},
        .radius = 10.0f,
        .strength = 8.0f,
        .turbulence = 0.0f,
    };
}

af_vec3 af_wind_zone_sample(af_wind_zone zone, af_vec3 position, double seconds) {
    if (!zone.enabled || !isfinite(zone.radius) || zone.radius <= 1e-5f || !isfinite(zone.strength) ||
        !isfinite(position.x) || !isfinite(position.y) || !isfinite(position.z))
        return (af_vec3){0};
    af_vec3 rel = af_vec3_sub(position, zone.position);
    float dist = af_vec3_length(rel);
    if (dist >= zone.radius)
        return (af_vec3){0};
    float falloff = 1.0f - af_smoothstep(0.0f, zone.radius, dist);
    af_vec3 vel = {0};
    if (zone.type == AF_WIND_ZONE_DIRECTIONAL) {
        vel = af_vec3_scale(af_vec3_normalize(zone.direction), zone.strength * falloff);
    } else if (zone.type == AF_WIND_ZONE_RADIAL) {
        af_vec3 radial = dist > 1e-5f ? af_vec3_scale(rel, 1.0f / dist) : (af_vec3){0, 1, 0};
        vel = af_vec3_scale(radial, zone.strength * falloff);
    } else if (zone.type == AF_WIND_ZONE_VORTEX) {
        af_vec3 axis = af_vec3_normalize(zone.direction);
        if (af_vec3_length_sq(axis) == 0.0f)
            axis = (af_vec3){0, 1, 0};
        af_vec3 tangent = af_vec3_normalize(af_vec3_cross(axis, rel));
        vel = af_vec3_scale(tangent, zone.strength * falloff);
    } else if (zone.type == AF_WIND_ZONE_UPDRAFT) {
        af_vec3 up = af_vec3_normalize(zone.direction);
        if (af_vec3_length_sq(up) == 0.0f)
            up = (af_vec3){0, 1, 0};
        vel = af_vec3_scale(up, zone.strength * falloff);
    }
    if (zone.turbulence > 0.0f && isfinite(zone.turbulence) && isfinite(seconds)) {
        float t = (float)fmod(seconds, 1000.0);
        af_vec3 turb = {
            af_noise_perlin3(position.x * 0.25f + t, position.y * 0.25f, position.z * 0.25f, 101u),
            af_noise_perlin3(position.x * 0.25f, position.y * 0.25f + t, position.z * 0.25f, 211u),
            af_noise_perlin3(position.x * 0.25f, position.y * 0.25f, position.z * 0.25f + t, 307u),
        };
        vel = af_vec3_add(vel, af_vec3_scale(turb, zone.turbulence * falloff));
    }
    return vel;
}

af_vec3 af_wind_field_sample(af_wind global_wind, const af_wind_zone *zones, size_t zone_count, af_vec3 position,
                             double seconds) {
    af_vec3 total = af_wind_velocity_at(global_wind, position, seconds);
    if (!zones)
        return total;
    for (size_t i = 0; i < zone_count; ++i)
        total = af_vec3_add(total, af_wind_zone_sample(zones[i], position, seconds));
    return total;
}
