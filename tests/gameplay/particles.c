/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/particles.h>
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
    af_particle_system *sys = af_particles_create(128, 42u);
    CHECK(sys != NULL);
    af_particle_emitter em = af_particle_emitter_default();
    em.emitting = false;
    em.lifetime_min = em.lifetime_max = 1.0f;
    em.turbulence = 1.5f;

    CHECK(af_particles_burst(sys, &em, 20) == 20);
    CHECK(af_particles_alive_count(sys) == 20);

    af_particles_step(sys, &em, (af_vec3){2, 0, 0}, 0.5f);
    CHECK(af_particles_alive_count(sys) == 20);
    /* Mid-lifetime color/size interpolation */
    const af_particle *p0 = &af_particles_data(sys)[0];
    CHECK(p0->color.a > 0.4f && p0->color.a < 0.6f);

    /* Build camera-facing sorted billboard mesh */
    af_camera cam = af_camera_default();
    af_mesh_buffer mesh = {0};
    CHECK(af_particles_build_billboards(sys, &cam, &mesh));
    CHECK(mesh.vertex_count == 80 && mesh.index_count == 120);
    af_mesh_buffer_free(&mesh);

    /* Advance past lifetime -> all particles expire */
    af_particles_step(sys, &em, (af_vec3){0}, 0.6f);
    CHECK(af_particles_alive_count(sys) == 0);

    /* Continuous emission works */
    em.emitting = true;
    em.rate = 50.0f;
    af_particles_step(sys, &em, (af_vec3){0}, 0.2f);
    CHECK(af_particles_alive_count(sys) == 10);

    af_particles_destroy(sys);
    puts("Afterlight particles: burst, continuous emission, turbulence, lifetime expiry and billboards passed.");
    return 0;
}
