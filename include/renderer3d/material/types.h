#ifndef RENDERER3D_MATERIAL_TYPES_H
#define RENDERER3D_MATERIAL_TYPES_H

#include <renderer3d/image/types.h>
#include <renderer3d/texture/types.h>

typedef enum {
    MATERIAL_DIFFUSE = 0,
    MATERIAL_DIELECTRIC = 1,
    MATERIAL_METALLIC = 2
} material_type;

typedef struct {
    color albedo;
    color emission;
    material_type type;
    float ior;

    /* Microfacet / opacity extras. Zero-initialized legacy materials keep
     * their previous look: roughness 0 is a perfect mirror for metals and
     * smooth glass for dielectrics, specular 0 disables the dielectric coat
     * on diffuse materials (metals fall back to albedo as F0), and opacity
     * 0 means opaque. */
    float roughness;       /* 0 = smooth, 1 = fully rough */
    color specular;        /* dielectric coat F0 or conductor F0 */
    float opacity;         /* 1 = opaque, (0,1) = stochastic transparency */

    /* Optional scene-owned textures sampled with surface UV coordinates. */
    const texture2d *albedo_map;
    const texture2d *emission_map;
    const texture2d *specular_map;
    const texture2d *opacity_map;
    /* When set, opacity_map stores transparency (map_Tr) instead of opacity
     * (map_d), so the sampled value is inverted during resolve. */
    int opacity_map_invert;
} material;

#endif
