#include <renderer3d/material/scatter.h>
#include <rt2constants.h>
#include <renderer3d/texture/texture.h>

static float resolve_clampf(float value, float low, float high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

static int resolve_color_is_black(color c)
{
    return c.r <= 0.0f && c.g <= 0.0f && c.b <= 0.0f;
}

material material_resolve(material m, vec2d uv)
{
    if (m.albedo_map != NULL) {
        const color sample = texture2d_sample(m.albedo_map, uv.u, uv.v);
        m.albedo.r *= sample.r;
        m.albedo.g *= sample.g;
        m.albedo.b *= sample.b;
    }

    if (m.emission_map != NULL) {
        const color sample = texture2d_sample(m.emission_map, uv.u, uv.v);
        if (resolve_color_is_black(m.emission)) {
            m.emission = sample;
        } else {
            m.emission.r *= sample.r;
            m.emission.g *= sample.g;
            m.emission.b *= sample.b;
        }
    }

    if (m.specular_map != NULL) {
        const color sample = texture2d_sample(m.specular_map, uv.u, uv.v);
        if (resolve_color_is_black(m.specular)) {
            m.specular = sample;
        } else {
            m.specular.r *= sample.r;
            m.specular.g *= sample.g;
            m.specular.b *= sample.b;
        }
    }

    float opacity = material_opacity(&m);
    if (m.opacity_map != NULL) {
        float mapped = texture2d_sample_alpha(
            m.opacity_map,
            uv.u,
            uv.v
        );
        if (m.opacity_map_invert) {
            mapped = 1.0f - mapped;
        }
        opacity *= mapped;
    }
    m.opacity = resolve_clampf(opacity, 1e-4f, 1.0f);

    m.albedo_map = NULL;
    m.emission_map = NULL;
    m.specular_map = NULL;
    m.opacity_map = NULL;
    m.opacity_map_invert = 0;
    return m;
}

float material_opacity(const material *m)
{
    if (m == NULL || m->opacity <= 0.0f) {
        return 1.0f;
    }
    return resolve_clampf(m->opacity, 1e-4f, 1.0f);
}

int material_needs_alpha(const material *m)
{
    if (m == NULL) {
        return 0;
    }
    if (m->opacity_map != NULL) {
        return 1;
    }
    return m->opacity > 0.0f && m->opacity < 1.0f;
}
