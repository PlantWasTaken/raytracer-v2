#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <obj_loader.h>
#include <renderer3d/mesh/mesh.h>
#include <renderer3d/scene/scene.h>
#include <rt2constants.h>
#include <vec3d/vec3d.h>

void test_renderer3d_obj_loader(void);

static void obj_assert_near(float actual, float expected, float tolerance)
{
    assert(fabsf(actual - expected) <= tolerance);
}

static void obj_assert_color_near(
    color actual,
    color expected,
    float tolerance
)
{
    obj_assert_near(actual.r, expected.r, tolerance);
    obj_assert_near(actual.g, expected.g, tolerance);
    obj_assert_near(actual.b, expected.b, tolerance);
}

static void obj_assert_vec_near(vec3d actual, vec3d expected, float tolerance)
{
    obj_assert_near(actual.x, expected.x, tolerance);
    obj_assert_near(actual.y, expected.y, tolerance);
    obj_assert_near(actual.z, expected.z, tolerance);
}

static int write_text_file(const char *path, const char *content)
{
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        return 0;
    }
    const size_t length = strlen(content);
    const size_t written = fwrite(content, 1U, length, fp);
    fclose(fp);
    return written == length ? 1 : 0;
}

static int write_ppm_file(const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        return 0;
    }
    static const unsigned char pixels[2 * 2 * 3] = {
        255, 0, 0,     0, 255, 0,
        0, 0, 255,     255, 255, 255
    };
    const int header = fprintf(fp, "P6\n2 2\n255\n");
    const size_t written = fwrite(pixels, 1U, sizeof(pixels), fp);
    fclose(fp);
    return header > 0 && written == sizeof(pixels);
}

static const char *QUAD_OBJ =
    "mtllib _tmp_obj_lib.mtl\n"
    "o square_quad\n"
    "v 0 0 0\n"
    "v 1 0 0\n"
    "v 1 1 0\n"
    "v 0 1 0\n"
    "vt 0 0\n"
    "vt 1 0\n"
    "vt 1 1\n"
    "vt 0 1\n"
    "vn 0 0 1\n"
    "g front\n"
    "usemtl red\n"
    "f 1/1/1 2/2/1 3/3/1 4/4/1\n"
    "g side\n"
    "usemtl shiny\n"
    "f 1/1/1 2/2/1 3/3/1\n";

static const char *QUAD_MTL =
    "# test material library\n"
    "newmtl red\n"
    "Kd 0.8 0.1 0.1\n"
    "Ks 0.1 0.1 0.1\n"
    "Ns 64\n"
    "d 0.75\n"
    "map_Kd -clamp on -s 1 1 1 -o 0 0 0 _tmp_obj_albedo.ppm\n"
    "newmtl shiny\n"
    "Kd 0.9 0.8 0.2\n"
    "Ks 1 1 1\n"
    "Ni 1.5\n"
    "illum 4\n"
    "map_Ke glow.ppm\n"
    "map_Tr -mm 0 1 trans.ppm\n";

static void test_obj_quad_materials_and_scene(void)
{
    puts("Testing OBJ quad loading, MTL parsing and scene insertion");
    assert(write_text_file("_tmp_obj_quad.obj", QUAD_OBJ));
    assert(write_text_file("_tmp_obj_lib.mtl", QUAD_MTL));
    assert(write_ppm_file("_tmp_obj_albedo.ppm"));

    obj_model model = {0};
    assert(obj_load_model("_tmp_obj_quad.obj", &model) == 0);
    assert(model.part_count == 2U);
    assert(model.parts != NULL);

    const obj_mesh_part *front = &model.parts[0];
    assert(strcmp(front->name, "front") == 0);
    assert(strcmp(front->material_name, "red") == 0);
    assert(front->vertex_count == 4U);
    assert(front->triangle_count == 2U);
    assert(front->vertices != NULL);
    assert(front->indices != NULL);
    assert(front->vertex_normals != NULL);
    assert(front->uvs != NULL);

    obj_assert_vec_near(front->vertices[0], (vec3d){0, 0, 0}, 1e-6f);
    obj_assert_vec_near(front->vertices[1], (vec3d){1, 0, 0}, 1e-6f);
    obj_assert_vec_near(front->vertices[2], (vec3d){1, 1, 0}, 1e-6f);
    obj_assert_vec_near(front->vertices[3], (vec3d){0, 1, 0}, 1e-6f);
    obj_assert_near(front->uvs[0].u, 0.0f, 1e-6f);
    obj_assert_near(front->uvs[1].u, 1.0f, 1e-6f);
    obj_assert_near(front->uvs[2].v, 1.0f, 1e-6f);
    for (uint32_t i = 0U; i < 4U; ++i) {
        obj_assert_vec_near(
            front->vertex_normals[i],
            (vec3d){0.0f, 0.0f, 1.0f},
            1e-6f
        );
    }

    float quad_area = 0.0f;
    for (uint32_t t = 0U; t < front->triangle_count; ++t) {
        const uint32_t i0 = front->indices[t * 3U + 0U];
        const uint32_t i1 = front->indices[t * 3U + 1U];
        const uint32_t i2 = front->indices[t * 3U + 2U];
        assert(i0 < front->vertex_count);
        assert(i1 < front->vertex_count);
        assert(i2 < front->vertex_count);
        const vec3d edge1 = vec3d_sub(
            front->vertices[i1],
            front->vertices[i0]
        );
        const vec3d edge2 = vec3d_sub(
            front->vertices[i2],
            front->vertices[i0]
        );
        const vec3d cross = vec3d_cross(edge1, edge2);
        assert(cross.z > 0.0f);
        quad_area += 0.5f * cross.z;
    }
    obj_assert_near(quad_area, 1.0f, 1e-5f);

    assert(front->mat.type == MATERIAL_DIFFUSE);
    obj_assert_color_near(front->mat.albedo, (color){0.8f, 0.1f, 0.1f},
                          1e-5f);
    obj_assert_color_near(front->mat.specular, (color){0.1f, 0.1f, 0.1f},
                          1e-5f);
    obj_assert_near(front->mat.opacity, 0.75f, 1e-5f);
    obj_assert_near(front->mat.roughness, sqrtf(2.0f / 66.0f), 1e-5f);
    assert(front->albedo_map_path != NULL);
    assert(strcmp(front->albedo_map_path, "_tmp_obj_albedo.ppm") == 0);
    assert(front->emission_map_path == NULL);
    assert(front->opacity_map_path == NULL);
    assert(front->mat.albedo_map == NULL);
    assert(front->opacity_map_invert == 0);

    const obj_mesh_part *side = &model.parts[1];
    assert(strcmp(side->name, "side") == 0);
    assert(strcmp(side->material_name, "shiny") == 0);
    assert(side->vertex_count == 3U);
    assert(side->triangle_count == 1U);
    assert(side->mat.type == MATERIAL_DIELECTRIC);
    obj_assert_near(side->mat.ior, 1.5f, 1e-5f);
    obj_assert_color_near(side->mat.albedo, (color){0.9f, 0.8f, 0.2f},
                          1e-5f);
    assert(side->emission_map_path != NULL);
    assert(strcmp(side->emission_map_path, "glow.ppm") == 0);
    assert(side->opacity_map_path != NULL);
    assert(strcmp(side->opacity_map_path, "trans.ppm") == 0);
    assert(side->opacity_map_invert == 1);

    /* Legacy MTL loader returns the same material values. */
    material mtl_materials[8] = {0};
    uint32_t mtl_count = 8U;
    assert(obj_load_mtl("_tmp_obj_lib.mtl", mtl_materials, &mtl_count) == 0);
    assert(mtl_count == 2U);
    obj_assert_color_near(
        mtl_materials[0].albedo,
        (color){0.8f, 0.1f, 0.1f},
        1e-5f
    );
    obj_assert_near(mtl_materials[0].opacity, 0.75f, 1e-5f);
    assert(mtl_materials[0].albedo_map == NULL);
    assert(mtl_materials[1].type == MATERIAL_DIELECTRIC);
    obj_assert_near(mtl_materials[1].ior, 1.5f, 1e-5f);

    uint32_t small_count = 1U;
    material small_material[1] = {0};
    assert(obj_load_mtl(
        "_tmp_obj_lib.mtl",
        small_material,
        &small_count
    ) == 0);
    assert(small_count == 1U);
    obj_assert_color_near(
        small_material[0].albedo,
        (color){0.8f, 0.1f, 0.1f},
        1e-5f
    );
    assert(obj_load_mtl(NULL, mtl_materials, &mtl_count) == -1);
    assert(obj_load_mtl("_tmp_obj_missing.mtl", mtl_materials,
                        &mtl_count) == -1);

    /* Scene insertion transforms parts and caches loaded textures. */
    scene s = scene_create();
    const mesh_transform transform = {
        .translation = {0.0f, 0.0f, 1.0f},
        .rotation = {0.0f, 0.0f, 0.0f},
        .scale = {2.0f, 2.0f, 2.0f}
    };
    assert(scene_add_obj_model(&s, &model, transform) == 1);
    assert(s.mesh_count == 2U);
    assert(s.meshes[0].material.albedo_map != NULL);
    assert(s.meshes[0].material.emission_map == NULL);
    assert(s.meshes[0].material.opacity_map == NULL);

    obj_assert_vec_near(s.meshes[0].bounds.min, (vec3d){0, 0, 1}, 1e-5f);
    obj_assert_vec_near(s.meshes[0].bounds.max, (vec3d){2, 2, 1}, 1e-5f);
    obj_assert_vec_near(
        s.meshes[0].vertices[1],
        (vec3d){2.0f, 0.0f, 1.0f},
        1e-5f
    );
    obj_assert_vec_near(
        s.meshes[0].vertex_normals[0],
        (vec3d){0.0f, 0.0f, 1.0f},
        1e-5f
    );
    assert(s.meshes[1].material.emission_map == NULL);
    assert(s.meshes[1].material.opacity_map == NULL);
    assert(s.meshes[1].material.opacity_map_invert == 1);

    /* Cache hit returns the same pointer; failed loads are cached too. */
    const size_t cached_textures = s.texture_count;
    assert(cached_textures == 3U);
    const texture2d *loaded = scene_load_texture(
        &s,
        "_tmp_obj_albedo.ppm"
    );
    assert(loaded != NULL);
    assert(loaded == s.meshes[0].material.albedo_map);
    assert(s.texture_count == cached_textures);
    assert(scene_load_texture(&s, "glow.ppm") == NULL);
    assert(s.texture_count == cached_textures);
    assert(scene_load_texture(&s, "trans.ppm") == NULL);
    assert(s.texture_count == cached_textures);

    scene_destroy(&s);
    obj_model_free(&model);
    assert(model.parts == NULL);
    assert(model.part_count == 0U);
    obj_model_free(&model);

    /* Legacy single-mesh API flattens all parts. */
    vec3d *vertices = NULL;
    vec3d *normals = NULL;
    uint32_t *indices = NULL;
    vec3d *vertex_normals = NULL;
    uint32_t vertex_count = 0U;
    uint32_t normal_count = 0U;
    uint32_t index_count = 0U;
    uint32_t triangle_count = 0U;
    assert(obj_load(
        "_tmp_obj_quad.obj",
        &vertices, &vertex_count,
        &normals, &normal_count,
        &indices, &index_count,
        &triangle_count,
        &vertex_normals
    ) == 0);
    assert(vertex_count == 7U);
    assert(triangle_count == 3U);
    assert(index_count == 9U);
    assert(normal_count == 7U);
    assert(vertices != NULL);
    assert(indices != NULL);
    assert(vertex_normals != NULL);
    assert(normals != NULL);
    assert(indices[6] == 4U);
    assert(indices[7] == 5U);
    assert(indices[8] == 6U);
    for (uint32_t i = 0U; i < index_count; ++i) {
        assert(indices[i] < vertex_count);
    }
    obj_free(vertices, normals, indices, vertex_normals);

    remove("_tmp_obj_quad.obj");
    remove("_tmp_obj_lib.mtl");
    remove("_tmp_obj_albedo.ppm");
}

static void test_obj_negative_indices_and_corner_splits(void)
{
    puts("Testing OBJ negative indices and per-corner de-duplication");
    const char *negative_obj =
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "vt 0.1 0.2\n"
        "vt 0.3 0.4\n"
        "vt 0.5 0.6\n"
        "vn 0 0 2\n"
        "f -3/-3/-1 -2/-2/-1 -1/-1/-1\n";
    assert(write_text_file("_tmp_obj_neg.obj", negative_obj));

    obj_model model = {0};
    assert(obj_load_model("_tmp_obj_neg.obj", &model) == 0);
    assert(model.part_count == 1U);
    const obj_mesh_part *part = &model.parts[0];
    assert(part->vertex_count == 3U);
    assert(part->triangle_count == 1U);
    obj_assert_vec_near(part->vertices[0], (vec3d){0, 0, 0}, 1e-6f);
    obj_assert_vec_near(part->vertices[1], (vec3d){1, 0, 0}, 1e-6f);
    obj_assert_vec_near(part->vertices[2], (vec3d){0, 1, 0}, 1e-6f);
    obj_assert_near(part->uvs[0].u, 0.1f, 1e-6f);
    obj_assert_near(part->uvs[0].v, 0.2f, 1e-6f);
    obj_assert_near(part->uvs[2].u, 0.5f, 1e-6f);
    obj_assert_near(part->uvs[2].v, 0.6f, 1e-6f);
    for (uint32_t i = 0U; i < 3U; ++i) {
        obj_assert_vec_near(
            part->vertex_normals[i],
            (vec3d){0.0f, 0.0f, 2.0f},
            1e-6f
        );
    }
    assert(part->indices[0] == 0U);
    assert(part->indices[1] == 1U);
    assert(part->indices[2] == 2U);
    obj_model_free(&model);
    remove("_tmp_obj_neg.obj");

    const char *split_obj =
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "vt 0 0\n"
        "vt 1 0\n"
        "vt 0 1\n"
        "vt 0.5 0.5\n"
        "vt 0.6 0.5\n"
        "vt 0.5 0.6\n"
        "f 1/1 2/2 3/3\n"
        "f 1/4 2/5 3/6\n";
    assert(write_text_file("_tmp_obj_split.obj", split_obj));
    obj_model split = {0};
    assert(obj_load_model("_tmp_obj_split.obj", &split) == 0);
    assert(split.part_count == 1U);
    const obj_mesh_part *split_part = &split.parts[0];
    assert(split_part->vertex_count == 6U);
    assert(split_part->triangle_count == 2U);
    assert(split_part->vertex_normals == NULL);
    assert(split_part->uvs != NULL);
    obj_assert_vec_near(split_part->vertices[0], (vec3d){0, 0, 0}, 1e-6f);
    obj_assert_vec_near(split_part->vertices[3], (vec3d){0, 0, 0}, 1e-6f);
    obj_assert_vec_near(split_part->vertices[1], (vec3d){1, 0, 0}, 1e-6f);
    obj_assert_vec_near(split_part->vertices[4], (vec3d){1, 0, 0}, 1e-6f);
    obj_assert_near(split_part->uvs[0].u, 0.0f, 1e-6f);
    obj_assert_near(split_part->uvs[3].u, 0.5f, 1e-6f);
    obj_assert_near(split_part->uvs[3].v, 0.5f, 1e-6f);
    obj_assert_near(split_part->uvs[4].u, 0.6f, 1e-6f);
    obj_assert_near(split_part->uvs[5].v, 0.6f, 1e-6f);
    obj_model_free(&split);
    remove("_tmp_obj_split.obj");
}

static int point_in_triangle_2d(
    vec2d p,
    vec2d a,
    vec2d b,
    vec2d c
)
{
    const float d1 =
        (p.u - b.u) * (a.v - b.v) - (a.u - b.u) * (p.v - b.v);
    const float d2 =
        (p.u - c.u) * (b.v - c.v) - (b.u - c.u) * (p.v - c.v);
    const float d3 =
        (p.u - a.u) * (c.v - a.v) - (c.u - a.u) * (p.v - a.v);
    const float tolerance = 1e-4f;
    const int positive =
        d1 > tolerance && d2 > tolerance && d3 > tolerance;
    const int negative =
        d1 < -tolerance && d2 < -tolerance && d3 < -tolerance;
    return positive || negative;
}

static void test_obj_concave_ngon_triangulation(void)
{
    puts("Testing OBJ concave n-gon ear clipping");
    const char *u_shape_obj =
        "v 0 0 0\n"
        "v 3 0 0\n"
        "v 3 3 0\n"
        "v 2 3 0\n"
        "v 2 1 0\n"
        "v 1 1 0\n"
        "v 1 3 0\n"
        "v 0 3 0\n"
        "f 1 2 3 4 5 6 7 8\n";
    assert(write_text_file("_tmp_obj_concave.obj", u_shape_obj));

    obj_model model = {0};
    assert(obj_load_model("_tmp_obj_concave.obj", &model) == 0);
    assert(model.part_count == 1U);
    const obj_mesh_part *part = &model.parts[0];
    assert(part->vertex_count == 8U);
    assert(part->triangle_count == 6U);

    float total_area = 0.0f;
    int covers_left_arm = 0;
    int covers_right_arm = 0;
    for (uint32_t t = 0U; t < part->triangle_count; ++t) {
        const uint32_t i0 = part->indices[t * 3U + 0U];
        const uint32_t i1 = part->indices[t * 3U + 1U];
        const uint32_t i2 = part->indices[t * 3U + 2U];
        assert(i0 < part->vertex_count);
        assert(i1 < part->vertex_count);
        assert(i2 < part->vertex_count);
        const vec3d a = part->vertices[i0];
        const vec3d b = part->vertices[i1];
        const vec3d c = part->vertices[i2];
        const vec3d cross = vec3d_cross(
            vec3d_sub(b, a),
            vec3d_sub(c, a)
        );
        assert(cross.z > 1e-5f);
        total_area += 0.5f * cross.z;

        const vec2d p2 = {a.x, a.y};
        const vec2d q2 = {b.x, b.y};
        const vec2d r2 = {c.x, c.y};
        /* The notch between the two arms must not be covered. */
        assert(!point_in_triangle_2d(
            (vec2d){1.5f, 2.0f}, p2, q2, r2
        ));
        if (point_in_triangle_2d((vec2d){0.6f, 2.0f}, p2, q2, r2)) {
            covers_left_arm = 1;
        }
        if (point_in_triangle_2d((vec2d){2.5f, 0.75f}, p2, q2, r2)) {
            covers_right_arm = 1;
        }
    }
    obj_assert_near(total_area, 7.0f, 1e-4f);
    assert(covers_left_arm == 1);
    assert(covers_right_arm == 1);

    obj_model_free(&model);
    remove("_tmp_obj_concave.obj");
}

static void test_obj_malformed_and_continuation(void)
{
    puts("Testing OBJ line continuation and malformed face tolerance");
    const char *obj_text =
        "v 0 0 0\n"
        "v 1 0 \\\n"
        "0\n"
        "v 0 1 0\n"
        "vt 0 0\n"
        "f 1/1 2/1 3/1 99\n"
        "f 1 bad 3\n"
        "f 1 2\n"
        "f 1/1 2/1 3/1\n";
    assert(write_text_file("_tmp_obj_malformed.obj", obj_text));

    obj_model model = {0};
    assert(obj_load_model("_tmp_obj_malformed.obj", &model) == 0);
    assert(model.part_count == 1U);
    const obj_mesh_part *part = &model.parts[0];
    assert(part->vertex_count == 3U);
    assert(part->triangle_count == 1U);
    obj_assert_vec_near(part->vertices[1], (vec3d){1.0f, 0.0f, 0.0f},
                        1e-6f);
    obj_assert_near(part->uvs[0].u, 0.0f, 1e-6f);
    obj_model_free(&model);
    remove("_tmp_obj_malformed.obj");

    const char *empty_obj = "# no geometry here\nv 0 0 0\n";
    assert(write_text_file("_tmp_obj_empty.obj", empty_obj));
    obj_model empty = {0};
    assert(obj_load_model("_tmp_obj_empty.obj", &empty) == -1);
    assert(empty.part_count == 0U);
    assert(empty.parts == NULL);
    obj_model_free(&empty);
    remove("_tmp_obj_empty.obj");

    obj_model missing = {0};
    assert(obj_load_model("_tmp_obj_missing.obj", &missing) == -1);
    assert(obj_load_model(NULL, &missing) == -1);
    assert(obj_load_model("_tmp_obj_missing.obj", NULL) == -1);
}

static void test_obj_blender_mtl_defaults(void)
{
    puts("Testing Blender MTL Ni/Ks/Ns handling and non-Blender Ni");

    const char *standard_mtl =
        "# standard material library\n"
        "newmtl matte_with_ior\n"
        "Kd 0.8 0.8 0.8\n"
        "Ks 0.2 0.2 0.2\n"
        "Ns 64\n"
        "Ni 1.5\n"
        "illum 2\n";
    assert(write_text_file("_tmp_obj_standard.mtl", standard_mtl));

    material standard_mats[2] = {0};
    uint32_t standard_count = 2U;
    assert(obj_load_mtl(
        "_tmp_obj_standard.mtl",
        standard_mats,
        &standard_count
    ) == 0);
    assert(standard_count == 1U);
    assert(standard_mats[0].type == MATERIAL_DIFFUSE);
    obj_assert_near(standard_mats[0].ior, 1.5f, 1e-5f);
    obj_assert_color_near(
        standard_mats[0].specular,
        (color){0.2f, 0.2f, 0.2f},
        1e-5f
    );
    obj_assert_near(
        standard_mats[0].roughness,
        sqrtf(2.0f / 66.0f),
        1e-5f
    );
    remove("_tmp_obj_standard.mtl");

    const char *blender_mtl =
        "# Blender 5.3.1 MTL File: 'Untitled.blend'\n"
        "newmtl char_body\n"
        "Ns 250.000000\n"
        "Ks 0.500000 0.500000 0.500000\n"
        "Ni 1.500000\n"
        "illum 2\n"
        "newmtl metal_part\n"
        "Ns 250.000000\n"
        "Ks 0.800000 0.700000 0.500000\n"
        "Ni 1.500000\n"
        "illum 3\n"
        "newmtl glass_part\n"
        "Ns 1000.000000\n"
        "Ks 0.500000 0.500000 0.500000\n"
        "Ni 1.500000\n"
        "illum 4\n";
    assert(write_text_file("_tmp_obj_blender.mtl", blender_mtl));

    material blender_mats[4] = {0};
    uint32_t blender_count = 4U;
    assert(obj_load_mtl(
        "_tmp_obj_blender.mtl",
        blender_mats,
        &blender_count
    ) == 0);
    assert(blender_count == 3U);

    assert(blender_mats[0].type == MATERIAL_DIFFUSE);
    obj_assert_near(blender_mats[0].ior, 1.5f, 1e-5f);
    obj_assert_near(blender_mats[0].roughness, 0.5f, 1e-5f);
    obj_assert_color_near(
        blender_mats[0].specular,
        (color){0.04f, 0.04f, 0.04f},
        1e-5f
    );

    assert(blender_mats[1].type == MATERIAL_METALLIC);
    obj_assert_near(blender_mats[1].roughness, 0.5f, 1e-5f);
    obj_assert_color_near(
        blender_mats[1].specular,
        (color){0.8f, 0.7f, 0.5f},
        1e-5f
    );

    assert(blender_mats[2].type == MATERIAL_DIELECTRIC);
    obj_assert_near(blender_mats[2].ior, 1.5f, 1e-5f);
    obj_assert_near(blender_mats[2].roughness, 0.0f, 1e-5f);
    obj_assert_color_near(
        blender_mats[2].specular,
        (color){0.5f, 0.5f, 0.5f},
        1e-5f
    );

    remove("_tmp_obj_blender.mtl");
}

void test_renderer3d_obj_loader(void)
{
    test_obj_quad_materials_and_scene();
    test_obj_negative_indices_and_corner_splits();
    test_obj_concave_ngon_triangulation();
    test_obj_malformed_and_continuation();
    test_obj_blender_mtl_defaults();
}
