#include <math.h>
#include <stdint.h>

#include <renderer3d/material/scatter.h>

#include <vec3d/vec3d.h>
#include <rt2constants.h>

/*
 * BSDF model
 * ----------
 * MATERIAL_DIFFUSE:
 *   Lambertian `albedo` plus an optional GGX specular coat whose F0 is
 *   `specular`. With `specular` zero (and `roughness` zero) this is the
 *   legacy Lambertian surface: sampling is exactly cosine weighted and
 *   the throughput weight is exactly `albedo`.
 *
 * MATERIAL_METALLIC:
 *   GGX conductor. `roughness <= 0` is a perfect mirror (legacy
 *   behaviour). The conductor F0 is `specular` when non-black, otherwise
 *   `albedo`.
 *
 * MATERIAL_DIELECTRIC:
 *   Smooth Fresnel reflection/refraction when `roughness <= 0` (legacy
 *   glass), with GGX micro-normal scattering for rougher glass. The
 *   material is treated as delta-distributed for MIS, matching the fact
 *   that dielectric surfaces skip direct-light NEE in the path tracer.
 *
 * Opacity:
 *   `opacity` (or the alpha of `opacity_map`, resolved before sampling)
 *   mixes the surface BSDF with straight pass-through:
 *   opacity * BSDF + (1 - opacity) * pass-through. The pass-through
 *   branch continues the ray in its current direction and is delta.
 */

int material_is_dielectric(material m)
{
    return m.type == MATERIAL_DIELECTRIC;
}

int material_is_metallic(material m)
{
    return m.type == MATERIAL_METALLIC;
}

static float scalar_clamp(float value, float low, float high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

static int color_is_black(color c)
{
    return c.r <= 0.0f && c.g <= 0.0f && c.b <= 0.0f;
}

static float color_luminance(color c)
{
    return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
}

static float color_max_component(color c)
{
    float m = c.r;
    if (c.g > m) {
        m = c.g;
    }
    if (c.b > m) {
        m = c.b;
    }
    return m;
}

static color color_scale(color c, float s)
{
    return (color){c.r * s, c.g * s, c.b * s};
}

static color color_lerp(color a, color b, float t)
{
    return (color){
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t
    };
}

static color color_one(void)
{
    return (color){1.0f, 1.0f, 1.0f};
}

static float fresnel_dielectric(float cosine, float ior)
{
    float r0 = (1.0f - ior) / (1.0f + ior);
    r0 = r0 * r0;
    const float m = 1.0f - scalar_clamp(cosine, 0.0f, 1.0f);
    const float m2 = m * m;
    return r0 + (1.0f - r0) * m2 * m2 * m;
}

static color fresnel_schlick(color f0, float cosine)
{
    const float m = 1.0f - scalar_clamp(cosine, 0.0f, 1.0f);
    const float m2 = m * m;
    const float m5 = m2 * m2 * m;
    return color_lerp(f0, color_one(), m5);
}

static void build_basis(vec3d n, vec3d *tangent, vec3d *bitangent)
{
    const vec3d helper = fabsf(n.z) < 0.999f
        ? (vec3d){0.0f, 0.0f, 1.0f}
        : (vec3d){1.0f, 0.0f, 0.0f};
    *tangent = vec3d_normalize(vec3d_cross(helper, n));
    *bitangent = vec3d_cross(n, *tangent);
}

static vec3d sample_cosine_hemisphere(vec3d n, float u1, float u2)
{
    const float clamped_u1 = scalar_clamp(u1, 0.0f, 1.0f);
    const float radius = sqrtf(clamped_u1);
    const float theta = PI2 * u2;
    const float x = radius * cosf(theta);
    const float y = radius * sinf(theta);
    const float z = sqrtf(fmaxf(0.0f, 1.0f - clamped_u1));

    vec3d tangent;
    vec3d bitangent;
    build_basis(n, &tangent, &bitangent);

    return (vec3d){
        x * tangent.x + y * bitangent.x + z * n.x,
        x * tangent.y + y * bitangent.y + z * n.y,
        x * tangent.z + y * bitangent.z + z * n.z
    };
}

static float ggx_alpha(float roughness)
{
    const float clamped = scalar_clamp(roughness, 0.0f, 1.0f);
    return fmaxf(clamped * clamped, 0.002f);
}

static float ggx_distribution(float ndoth, float alpha)
{
    if (ndoth <= 0.0f) {
        return 0.0f;
    }
    const float a2 = alpha * alpha;
    const float denom = ndoth * ndoth * (a2 - 1.0f) + 1.0f;
    return a2 / (PI * denom * denom);
}

static float ggx_g1(float ndotx, float alpha)
{
    if (ndotx <= 0.0f) {
        return 0.0f;
    }
    const float a2 = alpha * alpha;
    const float denom =
        ndotx + sqrtf(a2 + (1.0f - a2) * ndotx * ndotx);
    return (2.0f * ndotx) / denom;
}

static float ggx_vndf_pdf(float ndotv, float ndoth, float alpha)
{
    if (ndotv <= 0.0f || ndoth <= 0.0f) {
        return 0.0f;
    }
    const float d = ggx_distribution(ndoth, alpha);
    const float g1 = ggx_g1(ndotv, alpha);
    return (d * g1) / (4.0f * ndotv);
}

static vec3d sample_ggx_vndf(
    vec3d n,
    vec3d wo,
    float alpha,
    float u1,
    float u2
)
{
    vec3d tangent;
    vec3d bitangent;
    build_basis(n, &tangent, &bitangent);

    const vec3d local_v = {
        vec3d_dot(wo, tangent),
        vec3d_dot(wo, bitangent),
        vec3d_dot(wo, n)
    };

    /* Stretch the view vector by alpha to get the visible normal. */
    vec3d vh = vec3d_normalize((vec3d){
        alpha * local_v.x,
        alpha * local_v.y,
        fmaxf(local_v.z, 1e-6f)
    });

    const float lensq = vh.x * vh.x + vh.y * vh.y;
    vec3d t1;
    if (lensq > 1e-12f) {
        const float inv_len = 1.0f / sqrtf(lensq);
        t1 = (vec3d){-vh.y * inv_len, vh.x * inv_len, 0.0f};
    } else {
        t1 = (vec3d){1.0f, 0.0f, 0.0f};
    }
    const vec3d t2 = vec3d_cross(vh, t1);

    const float r = sqrtf(scalar_clamp(u1, 0.0f, 1.0f));
    const float phi = PI2 * u2;
    const float st1 = r * cosf(phi);
    float st2 = r * sinf(phi);
    const float s = 0.5f * (1.0f + vh.z);
    st2 = (1.0f - s) *
              sqrtf(fmaxf(0.0f, 1.0f - st1 * st1)) +
          s * st2;
    const float st3 = sqrtf(fmaxf(
        0.0f,
        1.0f - st1 * st1 - st2 * st2
    ));

    const vec3d nh = {
        st1 * t1.x + st2 * t2.x + st3 * vh.x,
        st1 * t1.y + st2 * t2.y + st3 * vh.y,
        st1 * t1.z + st2 * t2.z + st3 * vh.z
    };

    const vec3d ne = vec3d_normalize((vec3d){
        alpha * nh.x,
        alpha * nh.y,
        fmaxf(nh.z, 0.0f)
    });

    return vec3d_normalize((vec3d){
        tangent.x * ne.x + bitangent.x * ne.y + n.x * ne.z,
        tangent.y * ne.x + bitangent.y * ne.y + n.y * ne.z,
        tangent.z * ne.x + bitangent.z * ne.y + n.z * ne.z
    });
}

static color conductor_f0(const material *m)
{
    if (!color_is_black(m->specular)) {
        return m->specular;
    }
    return m->albedo;
}

static color diffuse_reflectance(const material *m)
{
    if (color_is_black(m->specular)) {
        return m->albedo;
    }
    /* Keep a little energy for the dielectric coat. */
    const float spec = scalar_clamp(
        color_max_component(m->specular),
        0.0f,
        0.95f
    );
    return color_scale(m->albedo, 1.0f - spec);
}

static float specular_lobe_probability(const material *m)
{
    if (m->type == MATERIAL_METALLIC) {
        return 1.0f;
    }
    if (color_is_black(m->specular)) {
        return 0.0f;
    }

    const float spec_weight = color_luminance(m->specular);
    const float diffuse_weight = color_luminance(diffuse_reflectance(m));
    if (spec_weight <= 0.0f) {
        return 0.0f;
    }
    if (diffuse_weight <= 0.0f) {
        return 1.0f;
    }

    return scalar_clamp(
        spec_weight / (spec_weight + diffuse_weight),
        0.05f,
        0.95f
    );
}

/*
 * Evaluate BRDF * cos(theta_i) and the matching sampling PDF *without*
 * the opacity factor. `n` must be aligned with `wo`.
 */
static void bsdf_eval_core(
    const material *m,
    vec3d wo,
    vec3d wi,
    vec3d n,
    color *f_cos,
    float *pdf
)
{
    *f_cos = (color){0.0f, 0.0f, 0.0f};
    *pdf = 0.0f;

    const float ndotv = vec3d_dot(n, wo);
    const float ndotl = vec3d_dot(n, wi);
    if (ndotv <= 0.0f || ndotl <= 0.0f) {
        return;
    }

    if (m->type == MATERIAL_DIELECTRIC) {
        /* Delta distributed; direct NEE is skipped for dielectrics. */
        return;
    }

    vec3d h = vec3d_add(wo, wi);
    const float h_len_sq = vec3d_length_sq(h);
    if (h_len_sq <= EPSILON * EPSILON) {
        return;
    }
    h = vec3d_scale(h, 1.0f / sqrtf(h_len_sq));
    const float vdoth = vec3d_dot(wo, h);
    const float ndoth = vec3d_dot(n, h);
    if (vdoth <= 0.0f || ndoth <= 0.0f) {
        return;
    }

    if (m->type == MATERIAL_METALLIC) {
        if (m->roughness <= 1e-4f) {
            return;
        }
        const float alpha = ggx_alpha(m->roughness);
        const color f0 = conductor_f0(m);
        const color f = fresnel_schlick(f0, vdoth);
        const float d = ggx_distribution(ndoth, alpha);
        const float g1v = ggx_g1(ndotv, alpha);
        const float g1l = ggx_g1(ndotl, alpha);
        const float common = (d * g1v * g1l) / (4.0f * ndotv);
        *f_cos = color_scale(f, common);
        *pdf = ggx_vndf_pdf(ndotv, ndoth, alpha);
        return;
    }

    const color diffuse = diffuse_reflectance(m);
    const color f_cos_diffuse =
        color_scale(diffuse, ndotl / PI);
    const float pdf_diffuse = ndotl / PI;

    if (color_is_black(m->specular)) {
        *f_cos = f_cos_diffuse;
        *pdf = pdf_diffuse;
        return;
    }

    const float p_spec = specular_lobe_probability(m);
    if (m->roughness <= 1e-4f) {
        /* The specular coat is a delta mirror: only the diffuse part is
         * representable as a density. */
        *f_cos = f_cos_diffuse;
        *pdf = (1.0f - p_spec) * pdf_diffuse;
        return;
    }

    const float alpha = ggx_alpha(m->roughness);
    const color f = fresnel_schlick(m->specular, vdoth);
    const float d = ggx_distribution(ndoth, alpha);
    const float g1v = ggx_g1(ndotv, alpha);
    const float g1l = ggx_g1(ndotl, alpha);
    const float common = (d * g1v * g1l) / (4.0f * ndotv);
    const color f_cos_spec = color_scale(f, common);
    const float pdf_spec = ggx_vndf_pdf(ndotv, ndoth, alpha);

    *f_cos = (color){
        f_cos_diffuse.r + f_cos_spec.r,
        f_cos_diffuse.g + f_cos_spec.g,
        f_cos_diffuse.b + f_cos_spec.b
    };
    *pdf = p_spec * pdf_spec + (1.0f - p_spec) * pdf_diffuse;
}

void material_bsdf_eval(
    const material *m,
    vec3d wo,
    vec3d wi,
    vec3d normal,
    color *f_cos,
    float *pdf
)
{
    if (f_cos == NULL) {
        return;
    }
    float local_pdf = 0.0f;
    *f_cos = (color){0.0f, 0.0f, 0.0f};
    if (pdf == NULL) {
        pdf = &local_pdf;
    }
    *pdf = 0.0f;
    if (m == NULL) {
        return;
    }

    if (vec3d_length_sq(wo) <= EPSILON * EPSILON ||
        vec3d_length_sq(wi) <= EPSILON * EPSILON ||
        vec3d_length_sq(normal) <= EPSILON * EPSILON) {
        return;
    }

    vec3d n = vec3d_normalize(normal);
    wo = vec3d_normalize(wo);
    wi = vec3d_normalize(wi);
    if (vec3d_dot(n, wo) < 0.0f) {
        n = vec3d_neg(n);
    }

    color core_f_cos;
    float core_pdf;
    bsdf_eval_core(m, wo, wi, n, &core_f_cos, &core_pdf);

    const float opacity = material_opacity(m);
    *f_cos = color_scale(core_f_cos, opacity);
    *pdf = core_pdf * opacity;
}

static color sample_smooth_dielectric(
    const material *m,
    vec3d incident,
    vec3d outward_normal,
    vec3d face,
    float fresnel_random,
    vec3d *out_direction
)
{
    const float ior = (m->ior > 1e-4f) ? m->ior : 1.0f;
    const float eta =
        (vec3d_dot(incident, outward_normal) > 0.0f)
            ? ior
            : 1.0f / ior;

    float cos_theta = -vec3d_dot(incident, face);
    cos_theta = scalar_clamp(cos_theta, 0.0f, 1.0f);

    const vec3d refracted = vec3d_refract_norm(incident, face, eta);
    const float reflectance = fresnel_dielectric(cos_theta, ior);

    if (vec3d_length_sq(refracted) <= EPSILON ||
        fresnel_random < reflectance) {
        *out_direction = vec3d_reflect_norm(incident, face);
    } else {
        *out_direction = refracted;
    }
    return m->albedo;
}

static color sample_rough_dielectric(
    const material *m,
    vec3d incident,
    vec3d outward_normal,
    vec3d face,
    vec3d wo,
    vec3d random,
    vec3d *out_direction
)
{
    const float alpha = ggx_alpha(m->roughness);
    const vec3d h = sample_ggx_vndf(face, wo, alpha, random.x, random.y);

    const float ior = (m->ior > 1e-4f) ? m->ior : 1.0f;
    const float vdoth = scalar_clamp(vec3d_dot(wo, h), 0.0f, 1.0f);
    const float reflectance = fresnel_dielectric(vdoth, ior);
    const float eta =
        (vec3d_dot(incident, outward_normal) > 0.0f)
            ? ior
            : 1.0f / ior;

    const vec3d refracted = vec3d_refract_norm(incident, h, eta);
    if (vec3d_length_sq(refracted) <= EPSILON ||
        random.z < reflectance) {
        vec3d reflected = vec3d_normalize(
            vec3d_reflect_norm(incident, h)
        );
        if (vec3d_dot(reflected, face) <= 0.0f) {
            /* Tilted micro-normal reflected below the macro surface:
             * fall back to a macro-surface reflection. */
            reflected = vec3d_normalize(
                vec3d_reflect_norm(incident, face)
            );
        }
        *out_direction = reflected;
    } else {
        *out_direction = vec3d_normalize(refracted);
    }
    return m->albedo;
}

static color sample_metal_lobe(
    const material *m,
    vec3d incident,
    vec3d face,
    vec3d wo,
    vec3d random,
    vec3d *out_direction,
    float *out_pdf,
    int *out_delta
)
{
    if (m->roughness <= 1e-4f) {
        const color f0 = conductor_f0(m);
        *out_direction = vec3d_normalize(
            vec3d_reflect_norm(incident, face)
        );
        *out_pdf = 0.0f;
        *out_delta = 1;
        return f0;
    }

    const float alpha = ggx_alpha(m->roughness);
    const vec3d h = sample_ggx_vndf(face, wo, alpha, random.x, random.y);
    vec3d wi = vec3d_reflect_norm(incident, h);
    if (vec3d_dot(wi, face) <= 0.0f) {
        wi = vec3d_reflect_norm(incident, face);
    }
    wi = vec3d_normalize(wi);

    const float ndotl = vec3d_dot(wi, face);
    const float ndotv = vec3d_dot(wo, face);
    const float vdoth = vec3d_dot(wo, h);
    if (ndotl <= 0.0f || ndotv <= 0.0f) {
        *out_direction = incident;
        *out_pdf = 0.0f;
        *out_delta = 1;
        return (color){0.0f, 0.0f, 0.0f};
    }

    const color f0 = conductor_f0(m);
    const color f = fresnel_schlick(f0, vdoth);
    const float g1l = ggx_g1(ndotl, alpha);
    *out_direction = wi;
    *out_pdf = ggx_vndf_pdf(ndotv, fmaxf(vec3d_dot(face, h), 0.0f), alpha);
    *out_delta = 0;
    return color_scale(f, g1l);
}

material_scatter_result material_bsdf_sample(
    material m,
    vec3d incident,
    vec3d normal,
    vec3d random
)
{
    material_scatter_result result = {
        .direction = incident,
        .attenuation = {0.0f, 0.0f, 0.0f},
        .pdf = 0.0f,
        .delta = 1
    };

    if (vec3d_length_sq(incident) <= EPSILON * EPSILON ||
        vec3d_length_sq(normal) <= EPSILON * EPSILON) {
        return result;
    }

    incident = vec3d_normalize(incident);
    const vec3d outward_normal = vec3d_normalize(normal);
    const vec3d face = (vec3d_dot(incident, outward_normal) > 0.0f)
        ? vec3d_neg(outward_normal)
        : outward_normal;
    const vec3d wo = vec3d_neg(incident);

    const float opacity = material_opacity(&m);
    float random_z = random.z;

    if (opacity < 1.0f) {
        if (random.z < 1.0f - opacity) {
            /* Transparent pass-through (delta). */
            result.direction = incident;
            result.attenuation = color_one();
            result.pdf = 0.0f;
            result.delta = 1;
            return result;
        }
        random_z = scalar_clamp(
            (random.z - (1.0f - opacity)) / opacity,
            0.0f,
            1.0f
        );
    }

    if (m.type == MATERIAL_DIELECTRIC) {
        vec3d direction;
        color attenuation;
        if (m.roughness <= 1e-4f) {
            attenuation = sample_smooth_dielectric(
                &m,
                incident,
                outward_normal,
                face,
                random_z,
                &direction
            );
        } else {
            attenuation = sample_rough_dielectric(
                &m,
                incident,
                outward_normal,
                face,
                wo,
                (vec3d){random.x, random.y, random_z},
                &direction
            );
        }
        result.direction = direction;
        result.attenuation = attenuation;
        result.pdf = 0.0f;
        result.delta = 1;
        return result;
    }

    if (m.type == MATERIAL_METALLIC) {
        vec3d direction;
        float pdf;
        int delta;
        const color attenuation = sample_metal_lobe(
            &m,
            incident,
            face,
            wo,
            random,
            &direction,
            &pdf,
            &delta
        );
        result.direction = direction;
        result.attenuation = attenuation;
        result.pdf = pdf * opacity;
        result.delta = delta;
        return result;
    }

    /* MATERIAL_DIFFUSE */
    const int has_specular = !color_is_black(m.specular);
    const float p_spec = has_specular
        ? specular_lobe_probability(&m)
        : 0.0f;

    if (!has_specular) {
        result.direction = vec3d_random_cosine_hemisphere(face, random);
        result.attenuation = m.albedo;
        result.pdf = opacity *
            (fmaxf(vec3d_dot(result.direction, face), 0.0f) / PI);
        result.delta = 0;
        return result;
    }

    if (m.roughness <= 1e-4f) {
        if (random.x < p_spec) {
            result.direction = vec3d_normalize(
                vec3d_reflect_norm(incident, face)
            );
            result.attenuation = fresnel_schlick(
                m.specular,
                fmaxf(vec3d_dot(wo, face), 0.0f)
            );
            result.pdf = 0.0f;
            result.delta = 1;
            return result;
        }

        const float ux = scalar_clamp(
            (random.x - p_spec) / (1.0f - p_spec),
            0.0f,
            1.0f
        );
        result.direction = sample_cosine_hemisphere(
            face,
            ux,
            random.y
        );
        result.attenuation = color_scale(
            diffuse_reflectance(&m),
            1.0f / (1.0f - p_spec)
        );
        result.pdf = opacity * (1.0f - p_spec) *
            fmaxf(vec3d_dot(result.direction, face), 0.0f) / PI;
        result.delta = 0;
        return result;
    }

    /* Rough specular coat + Lambertian. */
    const float alpha = ggx_alpha(m.roughness);
    vec3d direction;
    if (random.x < p_spec) {
        const float ux = scalar_clamp(
            random.x / p_spec,
            0.0f,
            1.0f
        );
        const vec3d h = sample_ggx_vndf(
            face,
            wo,
            alpha,
            ux,
            random.y
        );
        direction = vec3d_reflect_norm(incident, h);
        if (vec3d_dot(direction, face) <= 0.0f) {
            direction = vec3d_reflect_norm(incident, face);
        }
    } else {
        const float ux = scalar_clamp(
            (random.x - p_spec) / (1.0f - p_spec),
            0.0f,
            1.0f
        );
        direction = sample_cosine_hemisphere(face, ux, random.y);
    }
    direction = vec3d_normalize(direction);

    color f_cos;
    float pdf;
    bsdf_eval_core(&m, wo, direction, face, &f_cos, &pdf);
    if (pdf > 0.0f) {
        result.direction = direction;
        result.attenuation = color_scale(f_cos, 1.0f / pdf);
        result.pdf = pdf * opacity;
    } else {
        result.direction = direction;
        result.attenuation = (color){0.0f, 0.0f, 0.0f};
        result.pdf = 0.0f;
    }
    result.delta = 0;
    return result;
}

color material_direct_light(
    const material *m,
    directional_light light,
    vec3d normal,
    vec3d wo
)
{
    if (m == NULL) {
        return (color){0.0f, 0.0f, 0.0f};
    }

    vec3d n = normal;
    if (vec3d_length_sq(n) <= EPSILON * EPSILON) {
        return (color){0.0f, 0.0f, 0.0f};
    }
    if (vec3d_length_sq(wo) <= EPSILON * EPSILON) {
        wo = n;
    }

    const vec3d wi = vec3d_normalize(vec3d_neg(light.direction));
    color f_cos;
    float pdf;
    material_bsdf_eval(m, wo, wi, n, &f_cos, &pdf);
    (void)pdf;

    return (color){
        f_cos.r * light.c.r,
        f_cos.g * light.c.g,
        f_cos.b * light.c.b
    };
}

vec3d material_scatter(
    material m,
    vec3d incident,
    vec3d normal,
    vec3d random,
    color *attenuation
)
{
    const material_scatter_result result =
        material_bsdf_sample(m, incident, normal, random);
    if (attenuation != NULL) {
        *attenuation = result.attenuation;
    }
    return result.direction;
}

void material_scatter_x8(
    const material *restrict materials,
    const vec3dx8 *restrict incident,
    const vec3dx8 *restrict normals,
    const vec3dx8 *restrict random,
    vec3dx8 *restrict directions,
    colorx8 *restrict attenuation
)
{
    for (int lane = 0; lane < 8; ++lane) {
        const vec3d in = {
            incident->x[lane],
            incident->y[lane],
            incident->z[lane]
        };
        const vec3d n = {
            normals->x[lane],
            normals->y[lane],
            normals->z[lane]
        };
        const vec3d r = {
            random->x[lane],
            random->y[lane],
            random->z[lane]
        };
        color att;
        const vec3d dir = material_scatter(
            materials[lane],
            in,
            n,
            r,
            &att
        );
        directions->x[lane] = dir.x;
        directions->y[lane] = dir.y;
        directions->z[lane] = dir.z;
        attenuation->r[lane] = att.r;
        attenuation->g[lane] = att.g;
        attenuation->b[lane] = att.b;
    }
}

void material_sample_x8(
    const material *restrict materials,
    const vec3dx8 *restrict incident,
    const vec3dx8 *restrict normals,
    const vec3dx8 *restrict random,
    vec3dx8 *restrict directions,
    colorx8 *restrict attenuation,
    float *restrict pdf,
    int *restrict delta
)
{
    for (int lane = 0; lane < 8; ++lane) {
        const material_scatter_result result = material_bsdf_sample(
            materials[lane],
            (vec3d){
                incident->x[lane],
                incident->y[lane],
                incident->z[lane]
            },
            (vec3d){
                normals->x[lane],
                normals->y[lane],
                normals->z[lane]
            },
            (vec3d){
                random->x[lane],
                random->y[lane],
                random->z[lane]
            }
        );
        directions->x[lane] = result.direction.x;
        directions->y[lane] = result.direction.y;
        directions->z[lane] = result.direction.z;
        attenuation->r[lane] = result.attenuation.r;
        attenuation->g[lane] = result.attenuation.g;
        attenuation->b[lane] = result.attenuation.b;
        pdf[lane] = result.pdf;
        delta[lane] = result.delta;
    }
}
