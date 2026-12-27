#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <vec3d/types.h>
#include <geometry3d/types.h>
#include <renderer3d/mesh/mesh.h>
#include <renderer3d/render/render.h>
#include <renderer3d/image/image.h>
#include <renderer3d/scene/scene.h>
#include <camera3d/camera.h>
#include <rt2constants.h>

#include <obj_loader.h>

#define WIDTH 800U
#define HEIGHT 450U
#define ASPECT_RATIO ((float)WIDTH / (float)HEIGHT)

#define MODEL_PATH "obj/sandbina/sandbina.obj"
#define OUTPUT_PATH "sandbina.ppm"

int main(void) {
    scene world = scene_create();

    const material MAT_GROUND = {
        .albedo = {0.42f, 0.43f, 0.46f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material MAT_KEY = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {5.5f, 5.0f, 4.5f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material MAT_FILL = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {1.6f, 1.8f, 2.2f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material MAT_RIM = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {3.0f, 2.8f, 3.2f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material MAT_GLASS = {
        .albedo = {0.92f, 0.97f, 1.0f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIELECTRIC,
        .ior = 1.5f
    };

    /* Ground plane */
    const float GROUND_Y = -1.0f;

    scene_add_plane(
        &world,
        (plane3d) {
            .point = {0.0f, GROUND_Y, 0.0f},
            .normal = {0.0f, 1.0f, 0.0f}
        },
        MAT_GROUND
    );

    /* Load Columbina */
    obj_model model = {0};

    if (obj_load_model(MODEL_PATH, &model) != 0) {
        puts("Failed to parse " MODEL_PATH);
        scene_destroy(&world);
        return 1;
    }

    aabb3d bounds = {0};
    int has_bounds = 0;

    uint32_t total_vertices = 0U;
    uint32_t total_triangles = 0U;

    for (uint32_t i = 0U; i < model.part_count; ++i) {
        const obj_mesh_part *part = &model.parts[i];

        total_vertices += part->vertex_count;
        total_triangles += part->triangle_count;

        if (part->vertices == NULL || part->vertex_count == 0U) {
            continue;
        }

        const aabb3d part_bounds = mesh_bounds_compute(
            part->vertices,
            part->vertex_count
        );

        if (!has_bounds) {
            bounds = part_bounds;
            has_bounds = 1;
        } else {
            if (part_bounds.min.x < bounds.min.x)
                bounds.min.x = part_bounds.min.x;

            if (part_bounds.min.y < bounds.min.y)
                bounds.min.y = part_bounds.min.y;

            if (part_bounds.min.z < bounds.min.z)
                bounds.min.z = part_bounds.min.z;

            if (part_bounds.max.x > bounds.max.x)
                bounds.max.x = part_bounds.max.x;

            if (part_bounds.max.y > bounds.max.y)
                bounds.max.y = part_bounds.max.y;

            if (part_bounds.max.z > bounds.max.z)
                bounds.max.z = part_bounds.max.z;
        }
    }

    printf(
        "Loaded %u parts, %u vertices, %u triangles\n",
        (unsigned)model.part_count,
        (unsigned)total_vertices,
        (unsigned)total_triangles
    );

    /* Fit and position Columbina */
    mesh_transform transform = has_bounds
        ? mesh_transform_fit_bounds(bounds, GROUND_Y, 2.5f)
        : mesh_transform_identity();

    transform.rotation.y = 165.0f * DEG_TO_RAD;

    if (!scene_add_obj_model(&world, &model, transform)) {
        puts("Failed to add model to scene");
        obj_model_free(&model);
        scene_destroy(&world);
        return 1;
    }

    printf(
        "Scene has %zu mesh parts and %zu textures\n",
        world.mesh_count,
        world.texture_count
    );

    obj_model_free(&model);

    /* Studio lighting */
    scene_add_quad(
        &world,
        (quad3d) {
            .corner = {-2.2f, 3.2f, -2.6f},
            .u_axis = {4.4f, 0.0f, 0.0f},
            .v_axis = {0.0f, 0.0f, 4.0f}
        },
        MAT_KEY
    );

    scene_add_quad(
        &world,
        (quad3d) {
            .corner = {2.0f, 1.8f, -3.0f},
            .u_axis = {0.0f, 0.0f, 3.0f},
            .v_axis = {0.0f, 2.4f, 0.0f}
        },
        MAT_FILL
    );

    scene_add_quad(
        &world,
        (quad3d) {
            .corner = {1.8f, 3.0f, 2.4f},
            .u_axis = {-3.6f, 0.0f, 0.0f},
            .v_axis = {0.0f, 0.0f, -3.0f}
        },
        MAT_RIM
    );

    /* Glass sphere showcase */
    scene_add_sphere(
        &world,
        (sphere3d) {
            .center = {1.15f, -0.35f, 0.0f},
            .radius = 0.65f
        },
        MAT_GLASS
    );

    /* Camera */
    const camera3d camera = camera3d_look_at(
        (vec3d){0.0f, 0.30f, -4.8f},
        (vec3d){0.0f, 0.25f, 0.0f},
        (vec3d){0.0f, 1.0f, 0.0f},
        0.82f,
        ASPECT_RATIO
    );

    /* Render */
    image output = image_create(WIDTH, HEIGHT);

    if (output.pixels == NULL) {
        puts("Failed to create image.");
        scene_destroy(&world);
        return 1;
    }

    const color background = {0.02f, 0.022f, 0.03f};

    puts("Rendering Columbina with glass sphere...");

    renderer3d_render_path(
        &world,
        &camera,
        &output,
        background,
        64U,
        10U
    );

    if (!image_write_ppm(&output, OUTPUT_PATH)) {
        puts("Failed to write " OUTPUT_PATH);
        image_destroy(&output);
        scene_destroy(&world);
        return 1;
    }

    puts("Saved " OUTPUT_PATH);

    image_destroy(&output);
    scene_destroy(&world);

    return 0;
}
