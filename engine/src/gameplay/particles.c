/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/particles.h>
#include <math.h>
#include <stdlib.h>

struct af_particle_system {
    af_particle *items;
    size_t count;
    size_t capacity;
    af_rng rng;
    float emit_accum;
    float elapsed;
};

af_particle_emitter af_particle_emitter_default(void) {
    return (af_particle_emitter){
        .shape = AF_EMIT_CONE,
        .position = {0, 0, 0},
        .direction = {0, 1, 0},
        .box_extents = {0.5f, 0.5f, 0.5f},
        .shape_radius = 0.25f,
        .cone_angle_rad = af_deg_to_rad(25.0f),
        .rate = 25.0f,
        .lifetime_min = 0.6f,
        .lifetime_max = 1.4f,
        .speed_min = 2.0f,
        .speed_max = 5.0f,
        .size_start = 0.2f,
        .size_end = 0.02f,
        .color_start = {1.0f, 0.8f, 0.4f, 1.0f},
        .color_end = {0.4f, 0.1f, 0.05f, 0.0f},
        .gravity = {0.0f, -9.81f, 0.0f},
        .drag = 0.15f,
        .wind_scale = 0.5f,
        .turbulence = 0.0f,
        .emitting = true,
    };
}

af_particle_system *af_particles_create(size_t capacity, uint64_t seed) {
    if (capacity == 0u || capacity > 65536u)
        return NULL;
    af_particle_system *sys = calloc(1, sizeof(*sys));
    if (!sys)
        return NULL;
    sys->items = calloc(capacity, sizeof(af_particle));
    if (!sys->items) {
        free(sys);
        return NULL;
    }
    sys->capacity = capacity;
    sys->rng = af_rng_seed(seed ? seed : 2026u);
    return sys;
}

void af_particles_destroy(af_particle_system *sys) {
    if (!sys)
        return;
    free(sys->items);
    free(sys);
}

void af_particles_clear(af_particle_system *sys) {
    if (!sys)
        return;
    sys->count = 0u;
    sys->emit_accum = 0.0f;
}

static af_vec3 random_cone_dir(af_rng *rng, af_vec3 axis, float max_angle) {
    af_vec3 fwd = af_vec3_normalize(axis);
    if (af_vec3_length_sq(fwd) == 0.0f)
        fwd = (af_vec3){0, 1, 0};
    if (max_angle <= 1e-4f)
        return fwd;
    af_vec3 alt = fabsf(fwd.y) < 0.9f ? (af_vec3){0, 1, 0} : (af_vec3){1, 0, 0};
    af_vec3 u = af_vec3_normalize(af_vec3_cross(fwd, alt));
    af_vec3 v = af_vec3_cross(fwd, u);
    float cos_max = cosf(af_clamp(max_angle, 0.0f, AF_PI));
    float cos_theta = af_rng_range_float(rng, cos_max, 1.0f);
    float sin_theta = sqrtf(fmaxf(0.0f, 1.0f - cos_theta * cos_theta));
    float phi = af_rng_range_float(rng, 0.0f, AF_TAU);
    return af_vec3_normalize(
        af_vec3_add(af_vec3_scale(fwd, cos_theta),
                    af_vec3_add(af_vec3_scale(u, sin_theta * cosf(phi)), af_vec3_scale(v, sin_theta * sinf(phi)))));
}

static void spawn_one(af_particle_system *sys, const af_particle_emitter *e) {
    if (sys->count >= sys->capacity)
        return;
    af_vec3 pos = e->position;
    af_vec3 dir = af_vec3_normalize(e->direction);
    if (af_vec3_length_sq(dir) == 0.0f)
        dir = (af_vec3){0, 1, 0};
    if (e->shape == AF_EMIT_SPHERE) {
        af_vec3 s = af_rng_unit_sphere(&sys->rng);
        float r = cbrtf(af_rng_float(&sys->rng)) * fmaxf(0.0f, e->shape_radius);
        pos = af_vec3_add(pos, af_vec3_scale(s, r));
        dir = s;
    } else if (e->shape == AF_EMIT_CONE) {
        dir = random_cone_dir(&sys->rng, dir, e->cone_angle_rad);
    } else if (e->shape == AF_EMIT_BOX) {
        pos.x += af_rng_range_float(&sys->rng, -e->box_extents.x, e->box_extents.x);
        pos.y += af_rng_range_float(&sys->rng, -e->box_extents.y, e->box_extents.y);
        pos.z += af_rng_range_float(&sys->rng, -e->box_extents.z, e->box_extents.z);
    }
    float spd = af_rng_range_float(&sys->rng, fminf(e->speed_min, e->speed_max), fmaxf(e->speed_min, e->speed_max));
    float life =
        fmaxf(0.01f, af_rng_range_float(&sys->rng, fminf(e->lifetime_min, e->lifetime_max),
                                        fmaxf(e->lifetime_min, e->lifetime_max)));
    sys->items[sys->count++] = (af_particle){
        .position = pos,
        .velocity = af_vec3_scale(dir, spd),
        .age = 0.0f,
        .lifetime = life,
        .size = e->size_start,
        .color = e->color_start,
    };
}

size_t af_particles_burst(af_particle_system *sys, const af_particle_emitter *emitter, size_t count) {
    if (!sys || !emitter || count == 0u)
        return 0u;
    size_t before = sys->count;
    for (size_t i = 0; i < count && sys->count < sys->capacity; ++i)
        spawn_one(sys, emitter);
    return sys->count - before;
}

void af_particles_step(af_particle_system *sys, const af_particle_emitter *e, af_vec3 wind_velocity, float dt) {
    if (!sys || !e || !isfinite(dt) || dt <= 0.0f)
        return;
    sys->elapsed += dt;
    /* Emit continuous particles. */
    if (e->emitting && isfinite(e->rate) && e->rate > 0.0f) {
        sys->emit_accum += e->rate * dt;
        while (sys->emit_accum >= 1.0f) {
            sys->emit_accum -= 1.0f;
            if (sys->count < sys->capacity)
                spawn_one(sys, e);
        }
    }
    /* Integrate and compact live particles. */
    size_t write = 0u;
    float drag_factor = expf(-fmaxf(0.0f, e->drag) * dt);
    for (size_t i = 0; i < sys->count; ++i) {
        af_particle p = sys->items[i];
        p.age += dt;
        if (p.age >= p.lifetime)
            continue;
        float t = af_saturate(p.age / p.lifetime);
        af_vec3 accel = af_vec3_add(e->gravity, af_vec3_scale(wind_velocity, e->wind_scale));
        if (e->turbulence > 0.0f) {
            float tx = af_noise_perlin3(p.position.x * 0.5f, p.position.y * 0.5f, sys->elapsed, 31u);
            float ty = af_noise_perlin3(p.position.x * 0.5f, p.position.y * 0.5f, sys->elapsed + 17.0f, 67u);
            float tz = af_noise_perlin3(p.position.x * 0.5f, p.position.y * 0.5f, sys->elapsed + 37.0f, 97u);
            accel = af_vec3_add(accel, af_vec3_scale((af_vec3){tx, ty, tz}, e->turbulence));
        }
        p.velocity = af_vec3_scale(af_vec3_add(p.velocity, af_vec3_scale(accel, dt)), drag_factor);
        p.position = af_vec3_add(p.position, af_vec3_scale(p.velocity, dt));
        p.size = af_lerp(e->size_start, e->size_end, t);
        p.color = (af_color){
            af_lerp(e->color_start.r, e->color_end.r, t),
            af_lerp(e->color_start.g, e->color_end.g, t),
            af_lerp(e->color_start.b, e->color_end.b, t),
            af_lerp(e->color_start.a, e->color_end.a, t),
        };
        sys->items[write++] = p;
    }
    sys->count = write;
}

size_t af_particles_alive_count(const af_particle_system *sys) {
    return sys ? sys->count : 0u;
}

const af_particle *af_particles_data(const af_particle_system *sys) {
    return sys ? sys->items : NULL;
}

typedef struct sort_entry {
    size_t idx;
    float dist_sq;
} sort_entry;

static int cmp_desc(const void *a, const void *b) {
    float da = ((const sort_entry *)a)->dist_sq;
    float db = ((const sort_entry *)b)->dist_sq;
    return (db > da) - (db < da);
}

bool af_particles_build_billboards(const af_particle_system *sys, const af_camera *camera, af_mesh_buffer *out) {
    if (!sys || !camera || !out || sys->count == 0u || !af_camera_is_valid(camera))
        return false;
    uint32_t vcount = (uint32_t)(sys->count * 4u);
    uint32_t icount = (uint32_t)(sys->count * 6u);
    af_vertex *verts = calloc(vcount, sizeof(af_vertex));
    uint32_t *indices = calloc(icount, sizeof(uint32_t));
    sort_entry *order = malloc(sys->count * sizeof(sort_entry));
    if (!verts || !indices || !order) {
        free(verts);
        free(indices);
        free(order);
        return false;
    }
    for (size_t i = 0; i < sys->count; ++i)
        order[i] = (sort_entry){.idx = i, .dist_sq = af_vec3_distance_sq(sys->items[i].position, camera->position)};
    qsort(order, sys->count, sizeof(sort_entry), cmp_desc);

    af_vec3 right = af_camera_right(camera);
    af_vec3 up = af_camera_up(camera);
    af_vec3 normal = af_vec3_neg(af_camera_forward(camera));
    static const float ox[4] = {-0.5f, 0.5f, 0.5f, -0.5f};
    static const float oy[4] = {-0.5f, -0.5f, 0.5f, 0.5f};
    static const af_vec2 uvs[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};

    for (size_t k = 0; k < sys->count; ++k) {
        const af_particle *p = &sys->items[order[k].idx];
        uint32_t vb = (uint32_t)(k * 4u);
        uint32_t ib = (uint32_t)(k * 6u);
        for (uint32_t c = 0; c < 4u; ++c) {
            af_vec3 corner = af_vec3_add(p->position, af_vec3_add(af_vec3_scale(right, ox[c] * p->size),
                                                                  af_vec3_scale(up, oy[c] * p->size)));
            verts[vb + c] = (af_vertex){.position = corner, .color = p->color, .normal = normal, .uv = uvs[c]};
        }
        indices[ib + 0] = vb + 0;
        indices[ib + 1] = vb + 1;
        indices[ib + 2] = vb + 2;
        indices[ib + 3] = vb + 0;
        indices[ib + 4] = vb + 2;
        indices[ib + 5] = vb + 3;
    }
    free(order);
    *out = (af_mesh_buffer){.vertices = verts, .vertex_count = vcount, .indices = indices, .index_count = icount};
    return true;
}
