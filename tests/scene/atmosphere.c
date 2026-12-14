/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/atmosphere.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    /* Fog evaluation across modes and height falloff */
    af_fog_settings fog = af_fog_settings_default();
    CHECK(af_fog_evaluate(fog, (af_vec3){0, 0, 0}, (af_vec3){0, 0, -50}) == 0.0f);
    fog.mode = AF_FOG_LINEAR;
    fog.start_distance = 10.0f;
    fog.end_distance = 30.0f;
    CHECK(fabsf(af_fog_evaluate(fog, (af_vec3){0, 0, 0}, (af_vec3){0, 0, -20}) - 0.5f) < 1e-4f);
    fog.mode = AF_FOG_EXP;
    fog.density = 0.05f;
    fog.height_falloff = 0.1f;
    float low_fog = af_fog_evaluate(fog, (af_vec3){0, 0, 0}, (af_vec3){0, 0, -20});
    float high_fog = af_fog_evaluate(fog, (af_vec3){0, 30, 0}, (af_vec3){0, 30, -20});
    CHECK(low_fog > high_fog && high_fog > 0.0f);

    /* Presets: noon brighter than night, golden hour warmer than noon, overcast selects profile 2 */
    af_atmosphere_state noon = af_atmosphere_preset(AF_ATMO_NOON);
    af_atmosphere_state golden = af_atmosphere_preset(AF_ATMO_GOLDEN_HOUR);
    af_atmosphere_state night = af_atmosphere_preset(AF_ATMO_NIGHT);
    af_atmosphere_state overcast = af_atmosphere_preset(AF_ATMO_OVERCAST);
    CHECK(noon.sun_intensity > night.sun_intensity * 4.0f);
    CHECK(noon.sun_direction.y < -0.5f);
    CHECK(golden.sun_color.x > golden.sun_color.z);
    CHECK(golden.environment_profile == 1u);
    CHECK(overcast.environment_profile == 2u);

    /* Applying atmosphere updates scene light & render settings cleanly */
    af_scene *s = af_scene_create();
    CHECK(af_atmosphere_apply_to_scene(s, &golden));
    CHECK(af_scene_get_render_settings(s).environment_profile == 1u);
    CHECK(fabsf(af_scene_get_light(s).intensity - golden.sun_intensity) < 1e-4f);
    af_scene_destroy(s);

    puts("Afterlight atmosphere: fog modes, time-of-day solar model, presets and scene application passed.");
    return 0;
}
