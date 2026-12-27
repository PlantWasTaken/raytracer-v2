#include <assert.h>
#include <stdio.h>
#include <math.h>

#include <renderer3d/material/scatter.h>
#include <vec3d/vec3d.h>

static void assert_near(float a, float b) {
    assert(fabsf(a - b) < 1e-3f);
}

static void test_material_is_metallic(void) {
    puts("Testing material_is_metallic");
    material m1 = {{1,0,0},{0,0,0}, MATERIAL_DIFFUSE, 1.0f};
    material m2 = {{1,0,0},{0,0,0}, MATERIAL_DIELECTRIC, 1.5f};
    material m3 = {{1,0,0},{0,0,0}, MATERIAL_METALLIC, 1.0f};

    assert(material_is_dielectric(m1) == 0);
    assert(material_is_dielectric(m2) == 1);
    assert(material_is_dielectric(m3) == 0);
    assert(material_is_metallic(m1) == 0);
    assert(material_is_metallic(m2) == 0);
    assert(material_is_metallic(m3) == 1);
}

static void test_scalar_metallic_scatter(void) {
    puts("Testing scalar metallic scatter");
    material m = {{0.8f, 0.2f, 0.5f}, {0,0,0}, MATERIAL_METALLIC, 1.0f};
    color att = {0};
    vec3d incident = {0.0f, -1.0f, 0.0f};
    vec3d normal = {0.0f, 1.0f, 0.0f};
    vec3d random = {0.0f, 0.0f, 0.0f};

    vec3d dir = material_scatter(m, incident, normal, random, &att);

    /* Reflect about the face normal -> should be (0,1,0) */
    vec3d expected = {0.0f, 1.0f, 0.0f};
    assert(fabsf(dir.x - expected.x) < 1e-3f);
    assert(fabsf(dir.y - expected.y) < 1e-3f);
    assert(fabsf(dir.z - expected.z) < 1e-3f);

    /* Attenuation should equal albedo */
    assert_near(att.r, m.albedo.r);
    assert_near(att.g, m.albedo.g);
    assert_near(att.b, m.albedo.b);
}

static void test_x8_metallic_lanes(void) {
    puts("Testing x8 metallic lanes");
    material mats[8];
    vec3dx8 incident = {0};
    vec3dx8 normal = {0};
    vec3dx8 random = {0};
    vec3dx8 dirs = {0};
    colorx8 att = {0};

    for (int i = 0; i < 8; ++i) {
        mats[i] = (material){ {0.8f, 0.2f, 0.5f}, {0,0,0}, MATERIAL_METALLIC, 1.0f };
        incident.y[i] = -1.0f;
        normal.y[i] = 1.0f;
        random.x[i] = 0.2f;
        random.y[i] = 0.3f;
        random.z[i] = 0.9f;
    }

    material_scatter_x8(mats, &incident, &normal, &random, &dirs, &att);

    vec3d expected = {0.0f, 1.0f, 0.0f};
    for (int i = 0; i < 8; ++i) {
        assert_near(dirs.x[i], expected.x);
        assert_near(dirs.y[i], expected.y);
        assert_near(dirs.z[i], expected.z);
        assert_near(att.r[i], 0.8f);
        assert_near(att.g[i], 0.2f);
        assert_near(att.b[i], 0.5f);
    }
}

static void test_mixed_lanes(void) {
    puts("Testing mixed material lanes");
    material mats[8];
    vec3dx8 incident = {0};
    vec3dx8 normal = {0};
    vec3dx8 random = {0};
    vec3dx8 dirs = {0};
    colorx8 att = {0};

    for (int i = 0; i < 8; ++i) {
        if (i % 2 == 0) {
            mats[i] = (material){ {0.8f, 0.2f, 0.5f}, {0,0,0}, MATERIAL_METALLIC, 1.0f };
        } else {
            mats[i] = (material){ {1.0f, 1.0f, 1.0f}, {0,0,0}, MATERIAL_DIFFUSE, 1.0f };
        }
        incident.y[i] = -1.0f;
        normal.y[i] = 1.0f;
        random.x[i] = 0.2f;
        random.y[i] = 0.3f;
        random.z[i] = 0.9f;
    }

    material_scatter_x8(mats, &incident, &normal, &random, &dirs, &att);

    vec3d metallic_dir = {0.0f, 1.0f, 0.0f};

    for (int i = 0; i < 8; ++i) {
        if (i % 2 == 0) {  /* metallic lane */
            assert_near(dirs.x[i], metallic_dir.x);
            assert_near(dirs.y[i], metallic_dir.y);
            assert_near(dirs.z[i], metallic_dir.z);
            assert_near(att.r[i], 0.8f);
            assert_near(att.g[i], 0.2f);
            assert_near(att.b[i], 0.5f);
        } else {  /* diffuse lane */
            assert_near(att.r[i], 1.0f);
            assert_near(att.g[i], 1.0f);
            assert_near(att.b[i], 1.0f);
        }
    }
}

void test_renderer3d_material_metallic(void);
void test_renderer3d_material_metallic(void) {
    test_material_is_metallic();
    test_scalar_metallic_scatter();
    test_x8_metallic_lanes();
    test_mixed_lanes();
}
