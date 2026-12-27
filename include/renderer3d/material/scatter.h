#ifndef RENDERER3D_MATERIAL_SCATTER_H
#define RENDERER3D_MATERIAL_SCATTER_H

#include <renderer3d/light/types.h>
#include <renderer3d/material/types.h>
#include <renderer3d/image/types.h>
#include <vec2d/types.h>
#include <vec3d/types.h>

int material_is_dielectric(material m);

int material_is_metallic(material m);

/*
 * Bake texture maps into a material copy for the given UV. Clears the
 * texture pointers on the returned material. Legacy zero opacity becomes 1.
 */
material material_resolve(material m, vec2d uv);

/* Effective opacity in [0,1]; 0 in the struct means the default, opaque. */
float material_opacity(const material *m);

/* True when the material needs a stochastic pass-through (opacity < 1). */
int material_needs_alpha(const material *m);

typedef struct {
    vec3d direction;
    color attenuation;
    float pdf;   /* sampling density; 0 for delta (specular) lobes */
    int delta;   /* non-zero when the sample is a delta distribution */
} material_scatter_result;

/*
 * Sample the BSDF for an outgoing direction. `incident` is the ray
 * direction travelling into the surface; `normal` is the outward surface
 * normal (not necessarily flipped). `random` supplies unit-interval
 * variates in x, y (and z for dielectric Fresnel choice).
 */
material_scatter_result material_bsdf_sample(
    material m,
    vec3d incident,
    vec3d normal,
    vec3d random
);

/*
 * Evaluate BRDF * cos(theta_i) for wo (outgoing, away from the surface)
 * and wi (incoming direction toward the light), plus the BSDF sampling pdf
 * used for MIS. Delta lobes contribute zero density.
 */
void material_bsdf_eval(
    const material *m,
    vec3d wo,
    vec3d wi,
    vec3d normal,
    color *f_cos,
    float *pdf
);

/* Direct radiance contribution from a directional light (no shadowing). */
color material_direct_light(
    const material *m,
    directional_light light,
    vec3d normal,
    vec3d wo
);

/* Legacy sampling entry points (direction + attenuation only). */
vec3d material_scatter(
    material m,
    vec3d incident,
    vec3d normal,
    vec3d random,
    color *attenuation
);

void material_scatter_x8(
    const material *restrict materials,
    const vec3dx8 *restrict incident,
    const vec3dx8 *restrict normals,
    const vec3dx8 *restrict random,
    vec3dx8 *restrict directions,
    colorx8 *restrict attenuation
);

/* Full x8 sampling entry point (adds per-lane pdf and delta flags). */
void material_sample_x8(
    const material *restrict materials,
    const vec3dx8 *restrict incident,
    const vec3dx8 *restrict normals,
    const vec3dx8 *restrict random,
    vec3dx8 *restrict directions,
    colorx8 *restrict attenuation,
    float *restrict pdf,
    int *restrict delta
);

#endif
