/* SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <afterlight/mesh_gen.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static bool verify_mesh(const af_mesh_buffer *m) {
    if (!m->vertices || !m->indices || m->vertex_count == 0 || m->index_count == 0 || (m->index_count % 3u) != 0)
        return false;
    for (uint32_t i = 0; i < m->index_count; ++i)
        if (m->indices[i] >= m->vertex_count)
            return false;
    for (uint32_t i = 0; i < m->vertex_count; ++i) {
        float nl = af_vec3_length(m->vertices[i].normal);
        if (fabsf(nl - 1.0f) > 1e-3f)
            return false;
    }
    return true;
}

int main(void) {
    af_mesh_buffer box = {0}, plane = {0}, sphere = {0}, cyl = {0}, cone = {0}, cap = {0}, torus = {0};
    CHECK(af_mesh_gen_box((af_vec3){1.0f, 2.0f, 3.0f}, &box) && verify_mesh(&box));
    af_aabb ba = af_mesh_compute_aabb(af_mesh_buffer_view(&box));
    CHECK(fabsf(ba.min.x + 1.0f) < 1e-4f && fabsf(ba.max.y - 2.0f) < 1e-4f && fabsf(ba.max.z - 3.0f) < 1e-4f);

    CHECK(af_mesh_gen_plane(4.0f, 6.0f, 4, 6, &plane) && verify_mesh(&plane));
    CHECK(af_mesh_gen_uv_sphere(1.5f, 16, 8, &sphere) && verify_mesh(&sphere));
    af_aabb sa = af_mesh_compute_aabb(af_mesh_buffer_view(&sphere));
    CHECK(fabsf(sa.max.y - 1.5f) < 1e-3f && fabsf(sa.min.y + 1.5f) < 1e-3f);

    CHECK(af_mesh_gen_cylinder(0.5f, 2.0f, 12, true, &cyl) && verify_mesh(&cyl));
    CHECK(af_mesh_gen_cone(0.75f, 1.5f, 12, true, &cone) && verify_mesh(&cone));
    CHECK(af_mesh_gen_capsule(0.5f, 1.0f, 12, 4, &cap) && verify_mesh(&cap));
    af_aabb ca = af_mesh_compute_aabb(af_mesh_buffer_view(&cap));
    CHECK(fabsf(ca.max.y - 1.5f) < 1e-3f && fabsf(ca.min.y + 1.5f) < 1e-3f);

    CHECK(af_mesh_gen_torus(2.0f, 0.5f, 16, 8, &torus) && verify_mesh(&torus));

    /* Transform, normal recomputation & merge */
    CHECK(af_mesh_transform(box.vertices, box.vertex_count, af_mat4_translation((af_vec3){10, 0, 0})));
    CHECK(af_mesh_recompute_normals(box.vertices, box.vertex_count, box.indices, box.index_count));
    CHECK(verify_mesh(&box));
    af_mesh_data parts[2] = {af_mesh_buffer_view(&box), af_mesh_buffer_view(&sphere)};
    af_mesh_buffer merged = {0};
    CHECK(af_mesh_merge(parts, 2, &merged) && verify_mesh(&merged));
    CHECK(merged.vertex_count == box.vertex_count + sphere.vertex_count);
    CHECK(merged.index_count == box.index_count + sphere.index_count);

    af_mesh_buffer_free(&merged);
    af_mesh_buffer_free(&torus);
    af_mesh_buffer_free(&cap);
    af_mesh_buffer_free(&cone);
    af_mesh_buffer_free(&cyl);
    af_mesh_buffer_free(&sphere);
    af_mesh_buffer_free(&plane);
    af_mesh_buffer_free(&box);
    puts("Afterlight mesh_gen: box, plane, sphere, cylinder, cone, capsule, torus and merge passed.");
    return 0;
}
