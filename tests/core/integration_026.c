/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/arena.h>
#include <afterlight/atmosphere.h>
#include <afterlight/audio_dsp.h>
#include <afterlight/audio_synth.h>
#include <afterlight/bounds.h>
#include <afterlight/bvh.h>
#include <afterlight/camera.h>
#include <afterlight/color.h>
#include <afterlight/debug_draw.h>
#include <afterlight/easing.h>
#include <afterlight/fsm.h>
#include <afterlight/hash.h>
#include <afterlight/ik.h>
#include <afterlight/landscape.h>
#include <afterlight/locale.h>
#include <afterlight/log.h>
#include <afterlight/mesh_gen.h>
#include <afterlight/nav.h>
#include <afterlight/noise.h>
#include <afterlight/particles.h>
#include <afterlight/quest.h>
#include <afterlight/replay.h>
#include <afterlight/save_slot.h>
#include <afterlight/scene.h>
#include <afterlight/scene_audit.h>
#include <afterlight/spline.h>
#include <afterlight/steering.h>
#include <afterlight/texture_gen.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *msg) {
    fprintf(stderr, "integration_026 failed: %s\n", msg);
    return 1;
}

int main(void) {
    /* 1. Arena, generational handles & structured logger. */
    af_arena arena;
    af_handle_pool handles;
    af_logger logger;
    if (!af_arena_init(&arena, 2048U) || !af_handle_pool_init(&handles, 16U) || !af_logger_init(&logger, 32U)) {
        return fail("core infrastructure init failed");
    }
    af_handle entity_h = af_handle_pool_alloc(&handles);
    char *tag = af_arena_strdup(&arena, "hero");
    if (!af_handle_pool_valid(&handles, entity_h) || !tag || strcmp(tag, "hero") != 0) {
        return fail("arena/handle setup failed");
    }
    af_logger_write(&logger, AF_LOG_INFO, "boot", "spawned entity %u (%s)", entity_h.index, tag);

    /* 2. Procedural mesh + SAH BVH + debug draw + color science + texture gen + SHA-256. */
    af_mesh_buffer sphere;
    if (!af_mesh_gen_uv_sphere(1.5f, 16U, 12U, &sphere)) {
        return fail("procedural sphere failed");
    }
    af_bvh bvh;
    if (!af_bvh_build_mesh(&bvh, af_mesh_buffer_view(&sphere), 4U)) {
        return fail("mesh bvh build failed");
    }
    af_bvh_tri_hit thit;
    if (!af_bvh_raycast_mesh(&bvh, af_mesh_buffer_view(&sphere), (af_ray){{0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, -1.0f}},
                             20.0f, &thit)) {
        return fail("mesh bvh raycast missed");
    }

    af_color warm_sun = af_color_from_kelvin(3200.0f);
    af_vec3 tm = af_tonemap_aces((af_vec3){warm_sun.r * 3.0f, warm_sun.g * 3.0f, warm_sun.b * 3.0f});
    if (!(tm.x > tm.z && tm.x <= 1.0f)) {
        return fail("kelvin/aces color pipeline failed");
    }

    af_debug_draw dd;
    af_debug_draw_init(&dd);
    af_debug_draw_aabb(&dd, af_mesh_compute_aabb(af_mesh_buffer_view(&sphere)), warm_sun, 0.0f);
    af_mesh_buffer dd_mesh;
    if (!af_debug_draw_build_mesh(&dd, (af_vec3){0.0f, 2.0f, 8.0f}, &dd_mesh) || dd_mesh.index_count == 0U) {
        return fail("debug draw ribbon mesh failed");
    }
    af_mesh_buffer_free(&dd_mesh);
    af_debug_draw_destroy(&dd);
    af_bvh_destroy(&bvh);
    af_mesh_buffer_free(&sphere);

    af_texture_buffer fbm_tex, nrm_tex;
    if (!af_texgen_fbm(32U, 32U, 4.0f, 3, 7U, af_color_rgba(0.1f, 0.1f, 0.1f, 1.0f),
                       af_color_rgba(0.9f, 0.9f, 0.9f, 1.0f), &fbm_tex) ||
        !af_texgen_height_to_normal(fbm_tex.rgba, 32U, 32U, 2.0f, true, &nrm_tex)) {
        return fail("texture/normal generation failed");
    }
    af_sha256_digest tex_digest = af_sha256(nrm_tex.rgba, (size_t)nrm_tex.width * nrm_tex.height * 4U);
    char tex_hex[AF_SHA256_HEX_SIZE];
    af_sha256_to_hex(&tex_digest, tex_hex);
    if (strlen(tex_hex) != 64U) {
        return fail("texture sha256 hex invalid");
    }
    af_texture_buffer_free(&nrm_tex);
    af_texture_buffer_free(&fbm_tex);

    /* 3. Scene + Atmosphere + Eroded Landscape + Spline Carving + Nav Grid A* + Audit. */
    af_scene *scene = af_scene_create();
    if (!scene) {
        return fail("scene create failed");
    }
    af_atmosphere_state atmo = af_atmosphere_preset(AF_ATMO_GOLDEN_HOUR);
    if (!af_atmosphere_apply_to_scene(scene, &atmo)) {
        return fail("atmosphere apply failed");
    }
    af_landscape *ls = af_landscape_create(1U, 1U, 1.0f);
    if (!ls) {
        return fail("landscape create failed");
    }
    ls->origin = (af_vec3){0.0f, 0.0f, 0.0f};
    if (!af_landscape_generate_fbm(ls, 0.08f, 2.0f, 3, 2.0f, 0.5f, false, 11U) ||
        !af_landscape_erode_thermal(ls, 6U, 0.6f, 0.3f)) {
        return fail("landscape fbm/erosion failed");
    }
    af_vec3 road_pts[4] = {{2.0f, 1.0f, 2.0f}, {6.0f, 1.0f, 5.0f}, {10.0f, 1.0f, 8.0f}, {14.0f, 1.0f, 13.0f}};
    af_spline *road = af_spline_create(road_pts, 4U, false, 0.5f);
    if (!road || !af_landscape_carve_spline(ls, road, 1.5f, 1.5f, 0.0f, -1)) {
        return fail("spline road carving failed");
    }
    af_nav_grid *nav = af_nav_grid_create(16U, 16U, 1.0f, (af_vec3){0.0f, 0.0f, 0.0f});
    if (!nav || !af_nav_grid_bake_landscape(nav, ls, 1.2f)) {
        return fail("nav grid bake failed");
    }
    af_vec3 path[64];
    size_t path_len = af_nav_grid_find_path(nav, (af_vec3){2.5f, 0.0f, 2.5f}, (af_vec3){13.5f, 0.0f, 12.5f}, true, true,
                                            path, 64U);
    if (path_len < 2U) {
        return fail("nav grid failed to find path along carved terrain");
    }

    af_scene_audit_summary audit_sum = {0};
    af_scene_audit(scene, false, NULL, 0U, &audit_sum);
    if (audit_sum.errors != 0U) {
        return fail("clean scene audit reported errors");
    }
    af_nav_grid_destroy(nav);
    af_spline_destroy(road);
    af_landscape_destroy(ls);
    af_scene_destroy(scene);

    /* 4. Steering, particles, IK, audio synth + DSP. */
    af_steer_agent agent = af_steer_agent_default((af_vec3){0.0f, 0.0f, 0.0f});
    af_vec3 force = af_steer_seek(&agent, (af_vec3){10.0f, 0.0f, 0.0f});
    if (force.x <= 0.0f) {
        return fail("steering seek force invalid");
    }

    af_particle_system *ps = af_particles_create(64U, 123ULL);
    af_particle_emitter em = af_particle_emitter_default();
    if (!ps || af_particles_burst(ps, &em, 12U) != 12U) {
        return fail("particle burst failed");
    }
    af_particles_step(ps, &em, (af_vec3){1.0f, 0.0f, 0.0f}, 0.1f);
    af_particles_destroy(ps);

    af_ik_two_bone_result ik_res;
    if (!af_ik_solve_two_bone((af_vec3){0, 0, 0}, (af_vec3){0, 1, 0}, (af_vec3){0, 2, 0}, (af_vec3){1, 1, 0},
                              (af_vec3){0, 0, 1}, &ik_res) ||
        !ik_res.reached) {
        return fail("two-bone IK failed");
    }

    af_synth_buffer sfx;
    if (!af_synth_generate_preset(AF_SFX_CHIME, 42U, &sfx) || sfx.frames == 0U) {
        return fail("audio synth chime preset failed");
    }
    af_dsp_biquad lpf;
    af_dsp_biquad_configure(&lpf, AF_BIQUAD_LOWPASS, (float)sfx.sample_rate, 1200.0f, 0.707f);
    af_dsp_biquad_process_stereo(&lpf, sfx.samples, sfx.frames);
    af_synth_buffer_free(&sfx);

    /* 5. FSM + Quest + Locale + Replay + Atomic Save-Slot Persistence. */
    af_fsm fsm;
    af_fsm_init(&fsm);
    uint32_t s_idle = af_fsm_add_state(&fsm, "idle", NULL, NULL, NULL);
    uint32_t s_done = af_fsm_add_state(&fsm, "done", NULL, NULL, NULL);
    af_fsm_transition tr = {s_idle, s_done, "finish", NULL, 0.0f, 0};
    af_fsm_add_transition(&fsm, tr);
    af_fsm_start(&fsm, s_idle, NULL);
    if (!af_fsm_send_event(&fsm, "finish", NULL) || fsm.current_state != s_done) {
        return fail("FSM transition failed");
    }

    af_quest_log qlog;
    af_quest_log_init(&qlog);
    af_quest_add(&qlog, "q_intro", "Intro", NULL, "flag_intro_done");
    af_quest_add_objective(&qlog, "q_intro", "o1", "Reach summit", 1U, false);
    af_quest_start(&qlog, "q_intro");
    af_quest_advance_objective(&qlog, "q_intro", "o1", 1U);
    const af_quest *q = af_quest_find(&qlog, "q_intro");
    if (!q || q->status != AF_QUEST_COMPLETED) {
        return fail("quest completion failed");
    }

    af_locale *loc = af_locale_create("en");
    af_locale_set(loc, "greet", "Welcome, {0}!");
    const char *fmt_args[1] = {tag};
    char formatted[64];
    af_locale_format(loc, "greet", fmt_args, 1U, formatted, sizeof(formatted));
    if (strcmp(formatted, "Welcome, hero!") != 0) {
        return fail("locale formatting failed");
    }
    af_locale_destroy(loc);

    af_replay *rep = af_replay_create(999ULL, 1.0 / 60.0);
    af_input_sample inp = {0};
    inp.keys[AF_KEY_W] = true;
    af_replay_record(rep, &inp);
    af_replay_record(rep, &inp);
    if (af_replay_frame_count(rep) != 2U || af_replay_run_count(rep) != 1U) {
        return fail("replay RLE recording failed");
    }
    af_replay_destroy(rep);

    const char *save_dir = "afterlight_integration_026_saves";
    af_save_meta smeta;
    memset(&smeta, 0, sizeof(smeta));
    smeta.game_version = 26U;
    smeta.timestamp_unix = 1700001234ULL;
    smeta.play_seconds = (double)af_ease(AF_EASE_OUT_CUBIC, 0.5f) * 100.0;
    snprintf(smeta.slot_id, sizeof(smeta.slot_id), "int026");
    snprintf(smeta.label, sizeof(smeta.label), "%s", formatted);
    snprintf(smeta.scene_name, sizeof(smeta.scene_name), "summit.afterlight.json");
    if (af_save_slot_write(save_dir, &smeta, tex_hex, strlen(tex_hex)) != AF_SAVE_OK) {
        return fail("save slot write failed");
    }
    uint8_t *loaded_data = NULL;
    size_t loaded_len = 0U;
    af_save_meta loaded_meta;
    if (af_save_slot_read(save_dir, "int026", &loaded_meta, &loaded_data, &loaded_len, NULL) != AF_SAVE_OK ||
        loaded_len != 64U || memcmp(loaded_data, tex_hex, 64U) != 0) {
        free(loaded_data);
        return fail("save slot read/verify failed");
    }
    free(loaded_data);
    af_save_slot_delete(save_dir, "int026");
    remove(save_dir);

    af_logger_write(&logger, AF_LOG_INFO, "boot", "integration_026 complete");
    if (af_logger_count_by_level(&logger, AF_LOG_INFO) != 2ULL) {
        return fail("logger count mismatch");
    }
    af_logger_destroy(&logger);
    af_handle_pool_destroy(&handles);
    af_arena_destroy(&arena);
    return 0;
}
