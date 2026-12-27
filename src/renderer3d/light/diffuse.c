#include <renderer3d/light/diffuse.h>
#include <renderer3d/material/scatter.h>
#include <vec3d/types.h>

color light_diffuse(
    material m,
    directional_light light,
    vec3d normal
) {
    return material_direct_light(&m, light, normal, normal);
}

void light_diffuse_x8(
    const material *restrict materials,
    const directional_lightx8 *restrict light,
    const vec3dx8 *restrict normal,
    colorx8 *restrict output
) {
    for (int lane = 0; lane < 8; lane++) {
        const directional_light lane_light = {
            .direction = {
                light->direction.x[lane],
                light->direction.y[lane],
                light->direction.z[lane]
            },
            .c = {
                light->c.r[lane],
                light->c.g[lane],
                light->c.b[lane]
            }
        };
        const vec3d lane_normal = {
            normal->x[lane],
            normal->y[lane],
            normal->z[lane]
        };
        const color result = material_direct_light(
            &materials[lane],
            lane_light,
            lane_normal,
            lane_normal
        );
        output->r[lane] = result.r;
        output->g[lane] = result.g;
        output->b[lane] = result.b;
    }
}
