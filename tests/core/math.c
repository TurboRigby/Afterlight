/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/math.h>
#include <afterlight/camera.h>
#include <math.h>
#include <stdio.h>

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition);                            \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)
static int near(float a, float b) {
    return fabsf(a - b) < 0.00001f;
}

int main(void) {
    af_vec3 x = {1, 0, 0}, y = {0, 1, 0};
    af_vec3 cross = af_vec3_cross(x, y);
    CHECK(near(cross.x, 0) && near(cross.y, 0) && near(cross.z, 1));
    CHECK(near(af_vec3_dot(x, y), 0));
    af_vec3 normal = af_vec3_normalize((af_vec3){3, 4, 0});
    CHECK(near(normal.x, 0.6f) && near(normal.y, 0.8f));
    CHECK(near(af_vec3_length(af_vec3_normalize((af_vec3){0})), 0));
    CHECK(near(af_vec3_length(af_vec3_normalize((af_vec3){NAN, 0, 0})), 0));
    af_mat4 model = af_mat4_mul(af_mat4_translation((af_vec3){2, 3, 4}), af_mat4_scale((af_vec3){2, 3, 4}));
    af_vec4 point = af_mat4_transform(model, (af_vec4){1, 1, 1, 1});
    CHECK(near(point.x, 4) && near(point.y, 6) && near(point.z, 8) && near(point.w, 1));
    af_vec4 direction = af_mat4_transform(model, (af_vec4){1, 0, 0, 0});
    CHECK(near(direction.x, 2) && near(direction.y, 0) && near(direction.z, 0));
    af_vec4 rotated = af_mat4_transform(af_mat4_rotation_y(AF_PI / 2), (af_vec4){1, 0, 0, 1});
    CHECK(near(rotated.x, 0) && near(rotated.z, -1));
    rotated = af_mat4_transform(af_mat4_rotation_x(AF_PI / 2), (af_vec4){0, 1, 0, 1});
    CHECK(near(rotated.y, 0) && near(rotated.z, 1));
    af_mat4 view = af_mat4_look_at((af_vec3){2, 3, 4}, (af_vec3){2, 3, 3}, y);
    point = af_mat4_transform(view, (af_vec4){2, 3, 4, 1});
    CHECK(near(point.x, 0) && near(point.y, 0) && near(point.z, 0));
    point = af_mat4_transform(view, (af_vec4){2, 3, 3, 1});
    CHECK(near(point.z, -1));
    af_mat4 projection = af_mat4_perspective(AF_PI / 2, 2, 0.1f, 100);
    af_vec4 near_plane = af_mat4_transform(projection, (af_vec4){0, 0, -0.1f, 1});
    af_vec4 far_plane = af_mat4_transform(projection, (af_vec4){0, 0, -100, 1});
    CHECK(near(near_plane.z / near_plane.w, 0) && near(far_plane.z / far_plane.w, 1));
    point = af_mat4_transform(projection, (af_vec4){2, 1, -1, 1});
    CHECK(near(point.x / point.w, 1) && near(point.y / point.w, -1));
    af_mat4 invalid[] = {af_mat4_perspective(0, 1, 0.1f, 10), af_mat4_perspective(AF_PI, 1, 0.1f, 10),
                         af_mat4_perspective(1, 0, 0.1f, 10), af_mat4_perspective(1, 1, 0, 10),
                         af_mat4_perspective(1, 1, 1, 1),     af_mat4_perspective(NAN, 1, 0.1f, 10)};
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        for (int j = 0; j < 16; ++j)
            CHECK(invalid[i].elements[j] == 0);
    af_mat4 composed = af_mat4_mul(model, af_mat4_rotation_y(0.7f)), inverse;
    CHECK(af_mat4_inverse(composed, &inverse));
    af_mat4 identity = af_mat4_mul(composed, inverse);
    for (int i = 0; i < 16; ++i)
        CHECK(near(identity.elements[i], i % 5 == 0 ? 1.0f : 0.0f));
    CHECK(af_mat4_inverse(projection, &inverse));
    point = af_mat4_transform(inverse, af_mat4_transform(projection, (af_vec4){2, 1, -3, 1}));
    CHECK(near(point.x, 2) && near(point.y, 1) && near(point.z, -3) && near(point.w, 1));
    inverse = af_mat4_identity();
    CHECK(!af_mat4_inverse(af_mat4_scale((af_vec3){1, 0, 1}), &inverse));
    CHECK(inverse.elements[0] == 1 && inverse.elements[5] == 1);
    CHECK(!af_mat4_inverse((af_mat4){0}, &inverse));
    CHECK(!af_mat4_inverse((af_mat4){{NAN}}, &inverse));
    CHECK(!af_mat4_inverse(model, NULL));
    af_camera camera = af_camera_default();
    CHECK(af_camera_is_valid(&camera));
    af_vec3 forward = af_camera_forward(&camera);
    CHECK(near(forward.x, 0) && near(forward.y, 0) && near(forward.z, -1));
    af_camera_move(&camera, (af_vec3){1, 2, 1});
    CHECK(near(camera.position.x, 1) && near(camera.position.y, 2) && near(camera.position.z, 2));
    af_camera_rotate(&camera, AF_PI / 2, 0);
    forward = af_camera_forward(&camera);
    CHECK(near(forward.x, 1) && near(forward.z, 0));
    af_camera_move(&camera, (af_vec3){0, 0, 1});
    CHECK(near(camera.position.x, 2));
    point = af_mat4_transform(af_camera_view(&camera),
                              (af_vec4){camera.position.x, camera.position.y, camera.position.z, 1});
    CHECK(near(point.x, 0) && near(point.y, 0) && near(point.z, 0));
    af_camera_rotate(&camera, 0, 100);
    CHECK(af_camera_is_valid(&camera) && camera.pitch < AF_PI / 2 && camera.pitch > 1.5f);
    af_camera_rotate(&camera, 0, -200);
    CHECK(af_camera_is_valid(&camera) && camera.pitch > -AF_PI / 2 && camera.pitch < -1.5f);
    af_camera original = camera;
    af_camera_rotate(&camera, NAN, 0);
    af_camera_move(&camera, (af_vec3){INFINITY, 0, 0});
    CHECK(camera.yaw == original.yaw && camera.position.x == original.position.x);
    camera.near_clip = -1;
    CHECK(!af_camera_is_valid(&camera));
    CHECK(!af_camera_is_valid(NULL));

    /* Scalar utilities */
    CHECK(near(af_clamp(5.0f, 0.0f, 2.0f), 2.0f));
    CHECK(near(af_clamp(-3.0f, 0.0f, 2.0f), 0.0f));
    CHECK(near(af_saturate(1.5f), 1.0f) && near(af_saturate(-0.5f), 0.0f));
    CHECK(near(af_lerp(10.0f, 20.0f, 0.25f), 12.5f));
    CHECK(near(af_inverse_lerp(10.0f, 20.0f, 12.5f), 0.25f));
    CHECK(near(af_inverse_lerp(5.0f, 5.0f, 5.0f), 0.0f));
    CHECK(near(af_smoothstep(0.0f, 1.0f, 0.5f), 0.5f));
    CHECK(near(af_smoothstep(0.0f, 1.0f, -1.0f), 0.0f));
    CHECK(near(af_smoothstep(0.0f, 1.0f, 2.0f), 1.0f));
    CHECK(near(af_deg_to_rad(180.0f), AF_PI));
    CHECK(near(af_rad_to_deg(AF_PI), 180.0f));
    CHECK(near(af_wrap_angle(3.0f * AF_PI), -AF_PI) || near(fabsf(af_wrap_angle(3.0f * AF_PI)), AF_PI));
    CHECK(near(af_wrap_angle(AF_TAU + 0.5f), 0.5f));

    /* Vec2 operations */
    af_vec2 v2a = {3.0f, 4.0f}, v2b = {1.0f, -2.0f};
    CHECK(near(af_vec2_length(v2a), 5.0f) && near(af_vec2_length_sq(v2a), 25.0f));
    CHECK(near(af_vec2_dot(v2a, v2b), -5.0f));
    af_vec2 v2n = af_vec2_normalize(v2a);
    CHECK(near(v2n.x, 0.6f) && near(v2n.y, 0.8f));
    CHECK(near(af_vec2_distance((af_vec2){1, 2}, (af_vec2){4, 6}), 5.0f));
    af_vec2 v2p = af_vec2_perp(v2a);
    CHECK(near(af_vec2_dot(v2a, v2p), 0.0f));
    af_vec2 v2l = af_vec2_lerp(v2a, v2b, 0.5f);
    CHECK(near(v2l.x, 2.0f) && near(v2l.y, 1.0f));
    CHECK(near(af_vec2_add(v2a, v2b).x, 4.0f) && near(af_vec2_sub(v2a, v2b).y, 6.0f));
    CHECK(near(af_vec2_scale(v2b, 2.0f).y, -4.0f));

    /* Extended Vec3 operations */
    af_vec3 v3a = {1.0f, -2.0f, 3.0f}, v3b = {4.0f, 2.0f, 1.0f};
    CHECK(near(af_vec3_mul(v3a, v3b).x, 4.0f) && near(af_vec3_mul(v3a, v3b).y, -4.0f));
    CHECK(near(af_vec3_neg(v3a).y, 2.0f));
    CHECK(near(af_vec3_distance((af_vec3){0, 0, 0}, (af_vec3){2, 3, 6}), 7.0f));
    CHECK(near(af_vec3_distance_sq((af_vec3){0, 0, 0}, (af_vec3){2, 3, 6}), 49.0f));
    CHECK(near(af_vec3_lerp((af_vec3){0, 0, 0}, (af_vec3){2, 4, 6}, 0.5f).y, 2.0f));
    af_vec3 vmin = af_vec3_min(v3a, v3b), vmax = af_vec3_max(v3a, v3b);
    CHECK(near(vmin.x, 1.0f) && near(vmin.y, -2.0f) && near(vmin.z, 1.0f));
    CHECK(near(vmax.x, 4.0f) && near(vmax.y, 2.0f) && near(vmax.z, 3.0f));
    af_vec3 vcl = af_vec3_clamp((af_vec3){-5, 0, 10}, (af_vec3){-1, -1, -1}, (af_vec3){1, 1, 1});
    CHECK(near(vcl.x, -1.0f) && near(vcl.y, 0.0f) && near(vcl.z, 1.0f));
    af_vec3 ref = af_vec3_reflect((af_vec3){1, -1, 0}, (af_vec3){0, 1, 0});
    CHECK(near(ref.x, 1.0f) && near(ref.y, 1.0f) && near(ref.z, 0.0f));
    af_vec3 proj = af_vec3_project((af_vec3){3, 4, 0}, (af_vec3){1, 0, 0});
    CHECK(near(proj.x, 3.0f) && near(proj.y, 0.0f));
    CHECK(near(af_vec3_length(af_vec3_project((af_vec3){3, 4, 0}, (af_vec3){0, 0, 0})), 0.0f));

    /* Vec4 operations */
    af_vec4 v4a = {1, 2, 2, 0}, v4b = {3, 0, 0, 4};
    CHECK(near(af_vec4_length(v4a), 3.0f));
    CHECK(near(af_vec4_dot(v4a, v4b), 3.0f));
    CHECK(near(af_vec4_length(af_vec4_normalize(v4b)), 1.0f));
    CHECK(near(af_vec4_lerp(v4a, v4b, 0.5f).x, 2.0f));
    CHECK(near(af_vec4_add(v4a, v4b).w, 4.0f) && near(af_vec4_sub(v4a, v4b).y, 2.0f));
    CHECK(near(af_vec4_scale(v4a, 2.0f).z, 4.0f));

    /* Matrix transpose, point/direction transforms & orthographic projection */
    af_mat4 tmat = af_mat4_transpose(model);
    CHECK(near(tmat.elements[3], model.elements[12]) && near(tmat.elements[7], model.elements[13]));
    af_vec3 tp = af_mat4_transform_point(model, (af_vec3){1, 1, 1});
    CHECK(near(tp.x, 4.0f) && near(tp.y, 6.0f) && near(tp.z, 8.0f));
    af_vec3 td = af_mat4_transform_direction(model, (af_vec3){1, 0, 0});
    CHECK(near(td.x, 2.0f) && near(td.y, 0.0f) && near(td.z, 0.0f));
    af_mat4 ortho = af_mat4_orthographic(-10.0f, 10.0f, -5.0f, 5.0f, 1.0f, 101.0f);
    af_vec4 op_near = af_mat4_transform(ortho, (af_vec4){10.0f, 5.0f, -1.0f, 1.0f});
    af_vec4 op_far = af_mat4_transform(ortho, (af_vec4){-10.0f, -5.0f, -101.0f, 1.0f});
    CHECK(near(op_near.x, 1.0f) && near(op_near.y, -1.0f) && near(op_near.z, 0.0f));
    CHECK(near(op_far.x, -1.0f) && near(op_far.y, 1.0f) && near(op_far.z, 1.0f));
    af_mat4 bad_ortho = af_mat4_orthographic(5.0f, 5.0f, -1.0f, 1.0f, 0.1f, 10.0f);
    CHECK(bad_ortho.elements[0] == 0.0f);

    /* Quaternion algebra and conversions */
    af_vec4 qi = af_quat_identity();
    CHECK(near(qi.w, 1.0f) && near(qi.x, 0.0f));
    af_vec4 qy = af_quat_from_axis_angle((af_vec3){0, 1, 0}, AF_PI * 0.5f);
    af_vec3 qr = af_quat_rotate_vec3(qy, (af_vec3){1, 0, 0});
    CHECK(near(qr.x, 0.0f) && near(qr.y, 0.0f) && near(qr.z, -1.0f));
    af_vec4 qinv = af_quat_inverse(qy);
    af_vec3 qr_back = af_quat_rotate_vec3(af_quat_mul(qinv, qy), (af_vec3){1, 2, 3});
    CHECK(near(qr_back.x, 1.0f) && near(qr_back.y, 2.0f) && near(qr_back.z, 3.0f));
    af_vec3 axis_out = {0};
    float angle_out = 0.0f;
    af_quat_to_axis_angle(qy, &axis_out, &angle_out);
    CHECK(near(axis_out.y, 1.0f) && near(angle_out, AF_PI * 0.5f));
    af_vec3 euler_in = {0.3f, -0.5f, 0.7f};
    af_vec4 qe = af_quat_from_euler(euler_in);
    af_mat4 me_from_q = af_quat_to_mat4(qe);
    af_mat4 me_direct = af_transform_matrix((af_transform){.rotation = euler_in, .scale = {1, 1, 1}});
    for (int i = 0; i < 16; ++i)
        CHECK(near(me_from_q.elements[i], me_direct.elements[i]));
    af_vec3 euler_out = af_quat_to_euler(qe);
    CHECK(near(euler_out.x, euler_in.x) && near(euler_out.y, euler_in.y) && near(euler_out.z, euler_in.z));
    af_vec4 q_roundtrip = af_quat_from_mat4(me_from_q);
    CHECK(af_quat_angle_between(qe, q_roundtrip) < 1e-4f);
    af_vec4 qlook = af_quat_look_rotation((af_vec3){1, 0, 0}, (af_vec3){0, 1, 0});
    af_vec3 looked = af_quat_rotate_vec3(qlook, (af_vec3){0, 0, -1});
    CHECK(near(looked.x, 1.0f) && near(looked.y, 0.0f) && near(looked.z, 0.0f));
    af_vec4 qft = af_quat_from_to((af_vec3){1, 0, 0}, (af_vec3){-1, 0, 0});
    af_vec3 flipped = af_quat_rotate_vec3(qft, (af_vec3){1, 0, 0});
    CHECK(near(flipped.x, -1.0f) && near(flipped.y, 0.0f) && near(flipped.z, 0.0f));
    af_vec4 qmid = af_quat_slerp(qi, qy, 0.5f);
    CHECK(near(af_quat_angle_between(qi, qmid), AF_PI * 0.25f));
    af_vec4 qnmid = af_quat_nlerp(qi, qy, 0.5f);
    CHECK(near(af_quat_angle_between(qi, qnmid), AF_PI * 0.25f));

    puts("Afterlight math: vectors, scalar helpers, quaternions, composition, rotations, view, projections passed.");
    return 0;
}
