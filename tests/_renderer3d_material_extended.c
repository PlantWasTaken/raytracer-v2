#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <renderer3d/material/scatter.h>
#include <renderer3d/texture/texture.h>
#include <vec3d/vec3d.h>
#include <rt2constants.h>

void test_renderer3d_material_extended(void);

static void mat_assert_near(float actual, float expected, float tolerance)
{
    assert(fabsf(actual - expected) <= tolerance);
}

static void mat_assert_color_near(
    color actual,
    color expected,
    float tolerance
)
{
    mat_assert_near(actual.r, expected.r, tolerance);
    mat_assert_near(actual.g, expected.g, tolerance);
    mat_assert_near(actual.b, expected.b, tolerance);
}

static void mat_assert_vec_near(vec3d actual, vec3d expected, float tolerance)
{
    mat_assert_near(actual.x, expected.x, tolerance);
    mat_assert_near(actual.y, expected.y, tolerance);
    mat_assert_near(actual.z, expected.z, tolerance);
}

static int vec_is_finite(vec3d v)
{
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static int color_is_finite(color c)
{
    return isfinite(c.r) && isfinite(c.g) && isfinite(c.b);
}

static material make_diffuse(color albedo)
{
    material m = {0};
    m.albedo = albedo;
    m.emission = (color){0.0f, 0.0f, 0.0f};
    m.type = MATERIAL_DIFFUSE;
    m.ior = 1.0f;
    return m;
}

static void test_material_resolve_and_opacity(void)
{
    puts("Testing material map resolution, opacity and legacy defaults");
    const color pixel[1] = {{0.5f, 0.25f, 0.75f}};
    const float alpha[1] = {0.25f};
    const texture2d texture = {
        .width = 1U,
        .height = 1U,
        .pixels = (color *)pixel,
        .alpha = (float *)alpha,
        .has_alpha = 1
    };

    material base = {0};
    base.albedo = (color){0.8f, 0.4f, 1.0f};
    base.emission = (color){2.0f, 2.0f, 2.0f};
    base.specular = (color){0.5f, 0.5f, 0.5f};
    base.type = MATERIAL_DIFFUSE;
    base.ior = 1.0f;
    base.opacity = 0.8f;
    base.albedo_map = &texture;
    base.emission_map = &texture;
    base.specular_map = &texture;
    base.opacity_map = &texture;
    base.opacity_map_invert = 0;

    material resolved = material_resolve(base, (vec2d){0.5f, 0.5f});
    mat_assert_color_near(resolved.albedo, (color){0.4f, 0.1f, 0.75f}, 1e-4f);
    mat_assert_color_near(resolved.emission, (color){1.0f, 0.5f, 1.5f}, 1e-4f);
    mat_assert_color_near(resolved.specular, (color){0.25f, 0.125f, 0.375f},
                          1e-4f);
    mat_assert_near(resolved.opacity, 0.2f, 1e-4f);
    assert(resolved.albedo_map == NULL);
    assert(resolved.emission_map == NULL);
    assert(resolved.specular_map == NULL);
    assert(resolved.opacity_map == NULL);
    assert(resolved.opacity_map_invert == 0);

    base.opacity_map_invert = 1;
    material inverted = material_resolve(base, (vec2d){0.5f, 0.5f});
    mat_assert_near(inverted.opacity, 0.6f, 1e-4f);
    assert(inverted.opacity_map_invert == 0);

    /* Maps applied to black emission/specular replace them directly. */
    material black = {0};
    black.albedo = (color){1.0f, 1.0f, 1.0f};
    black.type = MATERIAL_DIFFUSE;
    black.ior = 1.0f;
    black.emission_map = &texture;
    black.specular_map = &texture;
    material filled = material_resolve(black, (vec2d){0.5f, 0.5f});
    mat_assert_color_near(filled.emission, (color){0.5f, 0.25f, 0.75f}, 1e-4f);
    mat_assert_color_near(filled.specular, (color){0.5f, 0.25f, 0.75f}, 1e-4f);
    mat_assert_near(filled.opacity, 1.0f, 1e-5f);

    /* Legacy zero opacity means opaque. */
    material legacy = make_diffuse((color){0.5f, 0.5f, 0.5f});
    mat_assert_near(legacy.opacity, 0.0f, 1e-6f);
    mat_assert_near(material_opacity(&legacy), 1.0f, 1e-6f);
    assert(material_needs_alpha(&legacy) == 0);
    assert(material_needs_alpha(NULL) == 0);
    mat_assert_near(material_opacity(NULL), 1.0f, 1e-6f);
    material negative = legacy;
    negative.opacity = -0.5f;
    mat_assert_near(material_opacity(&negative), 1.0f, 1e-6f);
    material resolved_legacy = material_resolve(legacy, (vec2d){0.0f, 0.0f});
    mat_assert_near(resolved_legacy.opacity, 1.0f, 1e-6f);

    material translucent = legacy;
    translucent.opacity = 0.5f;
    assert(material_needs_alpha(&translucent) == 1);
    mat_assert_near(material_opacity(&translucent), 0.5f, 1e-6f);
    translucent.opacity = 1.0f;
    assert(material_needs_alpha(&translucent) == 0);
    translucent.opacity_map = &texture;
    assert(material_needs_alpha(&translucent) == 1);
}

static void test_rough_metal_bsdf_and_eval(void)
{
    puts("Testing metallic BSDF sampling, delta mirror and eval consistency");
    material metal = {0};
    metal.albedo = (color){0.9f, 0.6f, 0.2f};
    metal.type = MATERIAL_METALLIC;
    metal.ior = 1.0f;
    metal.roughness = 0.5f;

    const vec3d incident = {0.0f, 0.0f, -1.0f};
    const vec3d normal = {0.0f, 0.0f, 1.0f};
    const vec3d wo = {0.0f, 0.0f, 1.0f};
    const vec3d random = {0.25f, 0.7f, 0.0f};

    const material_scatter_result result =
        material_bsdf_sample(metal, incident, normal, random);
    assert(result.delta == 0);
    assert(result.pdf > 0.0f);
    assert(result.direction.z > 0.0f);
    assert(vec_is_finite(result.direction));
    assert(color_is_finite(result.attenuation));

    color f_cos;
    float pdf = 0.0f;
    material_bsdf_eval(&metal, wo, result.direction, normal, &f_cos, &pdf);
    assert(pdf > 0.0f);
    mat_assert_near(f_cos.r / pdf, result.attenuation.r, 2e-3f);
    mat_assert_near(f_cos.g / pdf, result.attenuation.g, 2e-3f);
    mat_assert_near(f_cos.b / pdf, result.attenuation.b, 2e-3f);

    /* Smooth metal keeps the legacy mirror delta lobe. */
    material mirror = metal;
    mirror.roughness = 0.0f;
    const material_scatter_result mirror_result =
        material_bsdf_sample(mirror, incident, normal, random);
    assert(mirror_result.delta == 1);
    mat_assert_near(mirror_result.pdf, 0.0f, 1e-6f);
    mat_assert_vec_near(
        mirror_result.direction,
        (vec3d){0.0f, 0.0f, 1.0f},
        1e-4f
    );
    mat_assert_color_near(
        mirror_result.attenuation,
        mirror.albedo,
        1e-4f
    );

    /* Sampled directions always stay in the upper hemisphere. */
    material tilted = metal;
    tilted.roughness = 0.35f;
    const vec3d tilted_normal = vec3d_normalize((vec3d){0.2f, 1.0f, 0.3f});
    const vec3d tilted_incident =
        vec3d_normalize((vec3d){-0.4f, -1.0f, -0.2f});
    assert(vec3d_dot(tilted_incident, tilted_normal) < 0.0f);
    for (int i = 0; i < 32; ++i) {
        const float u = 0.05f + 0.9f * (float)i / 32.0f;
        const float v = 0.95f - 0.9f * (float)i / 32.0f;
        const material_scatter_result sample = material_bsdf_sample(
            tilted,
            tilted_incident,
            tilted_normal,
            (vec3d){u, v, 0.0f}
        );
        assert(vec_is_finite(sample.direction));
        assert(color_is_finite(sample.attenuation));
        assert(sample.attenuation.r >= 0.0f);
        assert(sample.attenuation.g >= 0.0f);
        assert(sample.attenuation.b >= 0.0f);
        assert(vec3d_dot(sample.direction, tilted_normal) >= -1e-4f);
        assert(sample.pdf >= 0.0f);
        assert(isfinite(sample.pdf));
    }
}

static void test_specular_coat_opacity_and_dielectric(void)
{
    puts("Testing diffuse specular coat, opacity mixing and rough glass");
    const vec3d incident = {0.0f, 0.0f, -1.0f};
    const vec3d normal = {0.0f, 0.0f, 1.0f};
    const vec3d wo = {0.0f, 0.0f, 1.0f};

    /* Smooth dielectric coat: mirror branch and diffuse branch. */
    material coat = make_diffuse((color){0.6f, 0.6f, 0.6f});
    coat.specular = (color){0.04f, 0.04f, 0.04f};
    coat.roughness = 0.0f;

    const material_scatter_result mirror_branch = material_bsdf_sample(
        coat,
        incident,
        normal,
        (vec3d){0.01f, 0.5f, 0.5f}
    );
    assert(mirror_branch.delta == 1);
    mat_assert_near(mirror_branch.pdf, 0.0f, 1e-6f);
    mat_assert_vec_near(
        mirror_branch.direction,
        (vec3d){0.0f, 0.0f, 1.0f},
        1e-4f
    );
    mat_assert_color_near(
        mirror_branch.attenuation,
        (color){0.04f, 0.04f, 0.04f},
        1e-4f
    );

    const material_scatter_result diffuse_branch = material_bsdf_sample(
        coat,
        incident,
        normal,
        (vec3d){0.5f, 0.5f, 0.5f}
    );
    assert(diffuse_branch.delta == 0);
    assert(diffuse_branch.direction.z > 0.0f);
    assert(diffuse_branch.pdf > 0.0f);

    const float diffuse_reflectance = 0.6f * (1.0f - 0.04f);
    const float p_spec = 0.04f / (0.04f + diffuse_reflectance);
    const float expected_weight = 0.04f + diffuse_reflectance;
    mat_assert_color_near(
        diffuse_branch.attenuation,
        (color){expected_weight, expected_weight, expected_weight},
        1e-3f
    );

    color f_cos;
    float pdf = 0.0f;
    material_bsdf_eval(
        &coat,
        wo,
        diffuse_branch.direction,
        normal,
        &f_cos,
        &pdf
    );
    const float ndotl = diffuse_branch.direction.z;
    mat_assert_near(f_cos.r, diffuse_reflectance * ndotl / PI, 1e-4f);
    mat_assert_near(pdf, (1.0f - p_spec) * ndotl / PI, 1e-4f);
    mat_assert_near(
        diffuse_branch.pdf,
        pdf,
        1e-4f
    );
    mat_assert_near(diffuse_branch.attenuation.r, f_cos.r / pdf, 1e-3f);

    /* Rough specular coat stays consistent between sampling and eval. */
    material rough_coat = make_diffuse((color){0.6f, 0.6f, 0.6f});
    rough_coat.specular = (color){0.3f, 0.3f, 0.3f};
    rough_coat.roughness = 0.4f;
    const material_scatter_result rough_sample = material_bsdf_sample(
        rough_coat,
        incident,
        normal,
        (vec3d){0.5f, 0.5f, 0.5f}
    );
    assert(rough_sample.delta == 0);
    assert(vec_is_finite(rough_sample.direction));
    assert(color_is_finite(rough_sample.attenuation));
    assert(rough_sample.pdf >= 0.0f);
    if (rough_sample.pdf > 0.0f) {
        material_bsdf_eval(
            &rough_coat,
            wo,
            rough_sample.direction,
            normal,
            &f_cos,
            &pdf
        );
        mat_assert_near(pdf, rough_sample.pdf, 1e-5f);
        mat_assert_near(
            rough_sample.attenuation.r,
            f_cos.r / pdf,
            2e-3f
        );
    }

    /* Opacity mixes pass-through with the surface BSDF. */
    material ghost = make_diffuse((color){0.8f, 0.2f, 0.4f});
    ghost.opacity = 0.25f;
    assert(material_needs_alpha(&ghost) == 1);

    const material_scatter_result pass = material_bsdf_sample(
        ghost,
        incident,
        normal,
        (vec3d){0.5f, 0.5f, 0.1f}
    );
    assert(pass.delta == 1);
    mat_assert_near(pass.pdf, 0.0f, 1e-6f);
    mat_assert_vec_near(pass.direction, incident, 1e-5f);
    mat_assert_color_near(pass.attenuation, (color){1.0f, 1.0f, 1.0f},
                          1e-5f);

    const material_scatter_result hit = material_bsdf_sample(
        ghost,
        incident,
        normal,
        (vec3d){0.5f, 0.5f, 0.9f}
    );
    assert(hit.delta == 0);
    assert(hit.direction.z > 0.0f);
    assert(hit.pdf > 0.0f);
    mat_assert_color_near(
        hit.attenuation,
        ghost.albedo,
        1e-4f
    );
    mat_assert_near(
        hit.pdf,
        0.25f * hit.direction.z / PI,
        1e-4f
    );

    const vec3d wi = vec3d_normalize((vec3d){0.3f, 0.0f, 1.0f});
    material_bsdf_eval(&ghost, wo, wi, normal, &f_cos, &pdf);
    mat_assert_near(f_cos.r, 0.25f * 0.8f * wi.z / PI, 1e-4f);
    mat_assert_near(f_cos.g, 0.25f * 0.2f * wi.z / PI, 1e-4f);
    mat_assert_near(f_cos.b, 0.25f * 0.4f * wi.z / PI, 1e-4f);
    mat_assert_near(pdf, 0.25f * wi.z / PI, 1e-4f);

    /* Rough dielectric remains a delta scatterer for MIS but roughens. */
    material glass = {0};
    glass.albedo = (color){0.9f, 0.95f, 1.0f};
    glass.type = MATERIAL_DIELECTRIC;
    glass.ior = 1.5f;
    glass.roughness = 0.5f;
    const material_scatter_result glass_result = material_bsdf_sample(
        glass,
        incident,
        normal,
        (vec3d){0.3f, 0.6f, 0.5f}
    );
    assert(glass_result.delta == 1);
    mat_assert_near(glass_result.pdf, 0.0f, 1e-6f);
    mat_assert_near(vec3d_length(glass_result.direction), 1.0f, 1e-4f);
    assert(vec_is_finite(glass_result.direction));
    mat_assert_color_near(glass_result.attenuation, glass.albedo, 1e-4f);
    material_bsdf_eval(&glass, wo, wi, normal, &f_cos, &pdf);
    mat_assert_color_near(f_cos, (color){0.0f, 0.0f, 0.0f}, 1e-6f);
    mat_assert_near(pdf, 0.0f, 1e-6f);

    /* Direct light uses the BSDF evaluation and respects opacity. */
    material lambert = make_diffuse((color){1.0f, 0.5f, 0.25f});
    const directional_light light = {
        .direction = {0.0f, -1.0f, 0.0f},
        .c = {1.0f, 1.0f, 1.0f}
    };
    const vec3d up = {0.0f, 1.0f, 0.0f};
    color direct = material_direct_light(&lambert, light, up, up);
    mat_assert_color_near(
        direct,
        (color){1.0f / PI, 0.5f / PI, 0.25f / PI},
        1e-4f
    );
    /* Two-sided normal flip for the outgoing direction below the face. */
    const vec3d down = {0.0f, -1.0f, 0.0f};
    direct = material_direct_light(&lambert, light, down, up);
    mat_assert_color_near(
        direct,
        (color){1.0f / PI, 0.5f / PI, 0.25f / PI},
        1e-4f
    );
    mat_assert_color_near(
        material_direct_light(NULL, light, up, up),
        (color){0.0f, 0.0f, 0.0f},
        1e-6f
    );
    lambert.opacity = 0.5f;
    direct = material_direct_light(&lambert, light, up, up);
    mat_assert_color_near(
        direct,
        (color){0.5f / PI, 0.25f / PI, 0.125f / PI},
        1e-4f
    );
}

static void test_material_x8_parity(void)
{
    puts("Testing material sample x8 parity with scalar sampling");
    material materials[8];
    vec3dx8 incident = {0};
    vec3dx8 normal = {0};
    vec3dx8 random = {0};

    for (int lane = 0; lane < 8; ++lane) {
        material m = {0};
        m.ior = 1.0f;
        m.albedo = (color){0.8f, 0.5f, 0.3f};
        m.emission = (color){0.0f, 0.0f, 0.0f};
        m.type = MATERIAL_DIFFUSE;
        m.roughness = 0.4f;

        switch (lane) {
        case 0:
            m.type = MATERIAL_METALLIC;
            m.roughness = 0.3f;
            break;
        case 1:
            m.type = MATERIAL_METALLIC;
            m.roughness = 0.0f;
            break;
        case 2:
            m.specular = (color){0.3f, 0.3f, 0.3f};
            m.roughness = 0.45f;
            break;
        case 3:
            m.opacity = 0.4f;
            break;
        case 4:
            m.type = MATERIAL_DIELECTRIC;
            m.ior = 1.5f;
            m.roughness = 0.35f;
            break;
        case 5:
            m.specular = (color){0.04f, 0.04f, 0.04f};
            m.roughness = 0.0f;
            break;
        case 6:
            m.roughness = 0.0f;
            break;
        default:
            m.type = MATERIAL_METALLIC;
            m.roughness = 0.7f;
            break;
        }

        materials[lane] = m;
        incident.x[lane] = 0.1f * (float)(lane - 3);
        incident.y[lane] = -1.0f;
        incident.z[lane] = -0.2f;
        normal.x[lane] = 0.0f;
        normal.y[lane] = 1.0f;
        normal.z[lane] = 0.0f;
        random.x[lane] = 0.08f + 0.11f * (float)lane;
        random.y[lane] = 0.9f - 0.09f * (float)lane;
        random.z[lane] = 0.05f + 0.12f * (float)lane;
    }

    vec3dx8 directions = {0};
    colorx8 attenuation = {0};
    float pdf[8] = {0};
    int delta[8] = {0};
    material_sample_x8(
        materials,
        &incident,
        &normal,
        &random,
        &directions,
        &attenuation,
        pdf,
        delta
    );

    vec3dx8 legacy_directions = {0};
    colorx8 legacy_attenuation = {0};
    material_scatter_x8(
        materials,
        &incident,
        &normal,
        &random,
        &legacy_directions,
        &legacy_attenuation
    );

    for (int lane = 0; lane < 8; ++lane) {
        const material_scatter_result expected = material_bsdf_sample(
            materials[lane],
            (vec3d){
                incident.x[lane],
                incident.y[lane],
                incident.z[lane]
            },
            (vec3d){normal.x[lane], normal.y[lane], normal.z[lane]},
            (vec3d){random.x[lane], random.y[lane], random.z[lane]}
        );

        mat_assert_near(directions.x[lane], expected.direction.x, 1e-5f);
        mat_assert_near(directions.y[lane], expected.direction.y, 1e-5f);
        mat_assert_near(directions.z[lane], expected.direction.z, 1e-5f);
        mat_assert_near(attenuation.r[lane], expected.attenuation.r, 1e-5f);
        mat_assert_near(attenuation.g[lane], expected.attenuation.g, 1e-5f);
        mat_assert_near(attenuation.b[lane], expected.attenuation.b, 1e-5f);
        mat_assert_near(pdf[lane], expected.pdf, 1e-5f);
        assert(delta[lane] == expected.delta);

        color legacy_att = {0};
        const vec3d legacy_dir = material_scatter(
            materials[lane],
            (vec3d){
                incident.x[lane],
                incident.y[lane],
                incident.z[lane]
            },
            (vec3d){normal.x[lane], normal.y[lane], normal.z[lane]},
            (vec3d){random.x[lane], random.y[lane], random.z[lane]},
            &legacy_att
        );
        mat_assert_near(legacy_directions.x[lane], legacy_dir.x, 1e-5f);
        mat_assert_near(legacy_directions.y[lane], legacy_dir.y, 1e-5f);
        mat_assert_near(legacy_directions.z[lane], legacy_dir.z, 1e-5f);
        mat_assert_near(legacy_attenuation.r[lane], legacy_att.r, 1e-5f);
        mat_assert_near(legacy_attenuation.g[lane], legacy_att.g, 1e-5f);
        mat_assert_near(legacy_attenuation.b[lane], legacy_att.b, 1e-5f);
    }
}

void test_renderer3d_material_extended(void)
{
    test_material_resolve_and_opacity();
    test_rough_metal_bsdf_and_eval();
    test_specular_coat_opacity_and_dielectric();
    test_material_x8_parity();
}
