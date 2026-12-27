#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <camera3d/camera.h>
#include <geometry3d/types.h>
#include <obj_loader.h>
#include <renderer3d/image/image.h>
#include <renderer3d/mesh/mesh.h>
#include <renderer3d/render/render.h>
#include <renderer3d/scene/scene.h>
#include <rt2constants.h>
#include <vec3d/types.h>
#include <vec3d/vec3d.h>

#define WIDTH 1280U
#define HEIGHT 720U
#define ASPECT_RATIO ((float)WIDTH / (float)HEIGHT)

#define SAMPLE_COUNT 128U
#define MAX_DEPTH 10U
#define GROUND_Y (-1.0f)

#define OUTPUT_PATH "showcase.ppm"

typedef struct {
    const char *label;
    const char *path;
    float pos_x;
    float pos_z;
    float target_height;
    /* Blender exported illum 3 on all textured parts of Knave and Signora.
     * Converting those parts to diffuse with dielectric F0 preserves their
     * albedo maps instead of rendering them as untextured gray chrome. */
    int fix_blender_illum3;
} character_spec;

static void add_facing_quad(
    scene *world,
    vec3d center,
    vec3d target,
    float width,
    float height,
    vec3d up_hint,
    material mat
) {
    vec3d normal = vec3d_sub(target, center);
    if (vec3d_length_sq(normal) <= EPSILON * EPSILON) {
        return;
    }
    normal = vec3d_normalize(normal);

    vec3d right = vec3d_cross(up_hint, normal);
    if (vec3d_length_sq(right) <= EPSILON * EPSILON) {
        const vec3d fallback = {0.0f, 0.0f, 1.0f};
        right = vec3d_cross(fallback, normal);
    }
    right = vec3d_normalize(right);
    const vec3d up = vec3d_cross(normal, right);

    /* cross(right, up) == normal, so the emissive face points at `target`. */
    const vec3d u_axis = vec3d_scale(right, width);
    const vec3d v_axis = vec3d_scale(up, height);
    const vec3d corner = vec3d_sub(
        vec3d_sub(center, vec3d_scale(u_axis, 0.5f)),
        vec3d_scale(v_axis, 0.5f)
    );

    scene_add_quad(
        world,
        (quad3d){
            .corner = corner,
            .u_axis = u_axis,
            .v_axis = v_axis
        },
        mat
    );
}

static int add_character_model(
    scene *world,
    const character_spec *spec,
    float ground_y,
    vec3d face_target
) {
    obj_model model = {0};
    if (obj_load_model(spec->path, &model) != 0) {
        fprintf(stderr, "Failed to parse %s (%s)\n", spec->label, spec->path);
        return 0;
    }

    aabb3d bounds = {0};
    int has_bounds = 0;
    uint32_t total_vertices = 0U;
    uint32_t total_triangles = 0U;

    for (uint32_t i = 0U; i < model.part_count; ++i) {
        obj_mesh_part *part = &model.parts[i];
        total_vertices += part->vertex_count;
        total_triangles += part->triangle_count;

        if (spec->fix_blender_illum3 &&
            part->mat.type == MATERIAL_METALLIC &&
            part->albedo_map_path != NULL) {
            part->mat.type = MATERIAL_DIFFUSE;
            part->mat.specular = (color){0.04f, 0.04f, 0.04f};
        }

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
            if (part_bounds.min.x < bounds.min.x) {
                bounds.min.x = part_bounds.min.x;
            }
            if (part_bounds.min.y < bounds.min.y) {
                bounds.min.y = part_bounds.min.y;
            }
            if (part_bounds.min.z < bounds.min.z) {
                bounds.min.z = part_bounds.min.z;
            }
            if (part_bounds.max.x > bounds.max.x) {
                bounds.max.x = part_bounds.max.x;
            }
            if (part_bounds.max.y > bounds.max.y) {
                bounds.max.y = part_bounds.max.y;
            }
            if (part_bounds.max.z > bounds.max.z) {
                bounds.max.z = part_bounds.max.z;
            }
        }
    }

    mesh_transform transform = mesh_transform_identity();
    if (has_bounds) {
        const float height = bounds.max.y - bounds.min.y;
        const float scale = (height > 1e-6f)
            ? spec->target_height / height
            : 1.0f;
        const float center_x = (bounds.min.x + bounds.max.x) * 0.5f;
        const float center_z = (bounds.min.z + bounds.max.z) * 0.5f;

        /* Model forward is +Z; turn around its own vertical center. */
        const float dx = face_target.x - spec->pos_x;
        const float dz = face_target.z - spec->pos_z;
        const float yaw = atan2f(dx, dz);

        const float scaled_cx = center_x * scale;
        const float scaled_cz = center_z * scale;
        const float cos_yaw = cosf(yaw);
        const float sin_yaw = sinf(yaw);
        const float rotated_cx = scaled_cx * cos_yaw + scaled_cz * sin_yaw;
        const float rotated_cz = -scaled_cx * sin_yaw + scaled_cz * cos_yaw;

        transform.scale = (vec3d){scale, scale, scale};
        transform.rotation = (vec3d){0.0f, yaw, 0.0f};
        transform.translation = (vec3d){
            spec->pos_x - rotated_cx,
            ground_y - bounds.min.y * scale,
            spec->pos_z - rotated_cz
        };
    }

    const uint32_t part_count = model.part_count;
    const int ok = scene_add_obj_model(world, &model, transform);
    obj_model_free(&model);

    if (!ok) {
        fprintf(stderr, "Failed to add %s to scene\n", spec->label);
        return 0;
    }

    printf(
        "Loaded %-10s: %u parts, %u vertices, %u triangles at (%.2f, %.2f)\n",
        spec->label,
        (unsigned)part_count,
        (unsigned)total_vertices,
        (unsigned)total_triangles,
        (double)spec->pos_x,
        (double)spec->pos_z
    );
    return 1;
}

int main(void) {
    scene world = scene_create();

    /* Ground and centerpiece materials. */
    const material mat_ground = {
        .albedo = {0.22f, 0.23f, 0.27f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f,
        .roughness = 0.35f,
        .specular = {0.06f, 0.06f, 0.07f}
    };

    const material mat_glass = {
        .albedo = {0.96f, 0.985f, 1.0f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIELECTRIC,
        .ior = 1.52f,
        .roughness = 0.0f
    };

    const material mat_brushed_gold = {
        .albedo = {0.92f, 0.78f, 0.48f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_METALLIC,
        .ior = 1.0f,
        .roughness = 0.22f,
        .specular = {0.95f, 0.82f, 0.52f}
    };

    /* Multi-layered warm/cool studio light materials. */
    const material mat_key_warm = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {5.8f, 4.8f, 3.8f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material mat_fill_cool = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {2.0f, 2.8f, 4.6f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material mat_overhead_soft = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {1.8f, 1.9f, 2.3f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material mat_rim_magenta = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {6.5f, 2.2f, 3.8f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material mat_rim_cyan = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {2.0f, 5.2f, 7.2f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material mat_halo = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {3.6f, 3.2f, 2.6f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material mat_orb_amber = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {18.0f, 12.0f, 6.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material mat_orb_violet = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {11.0f, 6.0f, 18.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const material mat_orb_ice = {
        .albedo = {0.0f, 0.0f, 0.0f},
        .emission = {14.0f, 15.0f, 18.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    /* Satin dark slate floor. */
    scene_add_plane(
        &world,
        (plane3d){
            .point = {0.0f, GROUND_Y, 0.0f},
            .normal = {0.0f, 1.0f, 0.0f}
        },
        mat_ground
    );

    /* Centerpiece tilted glass torus with a low brushed-gold ring beneath. */
    const vec3d torus_center = {0.0f, 0.22f, -0.35f};
    const vec3d torus_axis = vec3d_normalize(
        (vec3d){0.18f, 0.25f, -0.95f}
    );

    scene_add_torus(
        &world,
        (torus3d){
            .center = torus_center,
            .axis = torus_axis,
            .radius = 0.95f,
            .minor_radius = 0.21f
        },
        mat_glass
    );

    scene_add_annulus(
        &world,
        (annulus3d){
            .center = {torus_center.x, GROUND_Y + 0.002f, torus_center.z},
            .normal = {0.0f, 1.0f, 0.0f},
            .inner_radius = 0.85f,
            .outer_radius = 1.35f
        },
        mat_brushed_gold
    );

    /* Five characters arranged in a semicircle around the glass torus. */
    const character_spec characters[] = {
        {
            .label = "Damselette",
            .path = "obj/Damselette/damselette.obj",
            .pos_x = 0.0f,
            .pos_z = 2.65f,
            .target_height = 2.45f,
            .fix_blender_illum3 = 0
        },
        {
            .label = "Asmoday",
            .path = "obj/Asmoday/asmoday.obj",
            .pos_x = -2.25f,
            .pos_z = 1.55f,
            .target_height = 2.55f,
            .fix_blender_illum3 = 0
        },
        {
            .label = "Knave",
            .path = "obj/Knave/knave.obj",
            .pos_x = 2.25f,
            .pos_z = 1.55f,
            .target_height = 2.55f,
            .fix_blender_illum3 = 1
        },
        {
            .label = "Signora",
            .path = "obj/Signora/signora.obj",
            .pos_x = -3.95f,
            .pos_z = -0.20f,
            .target_height = 2.65f,
            .fix_blender_illum3 = 1
        },
        {
            .label = "Yae Miko",
            .path = "obj/Yae miko/yae_miko.obj",
            .pos_x = 3.95f,
            .pos_z = -0.20f,
            .target_height = 2.50f,
            .fix_blender_illum3 = 0
        }
    };

    const vec3d face_target = {0.0f, 0.0f, -6.5f};
    const size_t character_count =
        sizeof(characters) / sizeof(characters[0]);

    for (size_t i = 0U; i < character_count; ++i) {
        if (!add_character_model(
                &world,
                &characters[i],
                GROUND_Y,
                face_target
            )) {
            scene_destroy(&world);
            return 1;
        }
    }

    printf(
        "Scene total: %zu mesh parts, %zu cached textures\n",
        world.mesh_count,
        world.texture_count
    );

    /* Complex multi-source lighting rig: warm key, cool fill, soft overhead,
     * opposing magenta/cyan rim softboxes, an overhead halo ring for crisp
     * curved torus reflections, compact specular orbs, and a subtle cool
     * directional backlight. */
    const vec3d world_up = {0.0f, 1.0f, 0.0f};

    /* Warm golden key light (front-left high). */
    add_facing_quad(
        &world,
        (vec3d){-5.2f, 4.4f, -4.8f},
        (vec3d){0.0f, 0.2f, 0.8f},
        4.6f,
        3.0f,
        world_up,
        mat_key_warm
    );

    /* Cool sky-blue fill light (front-right mid). */
    add_facing_quad(
        &world,
        (vec3d){6.0f, 2.6f, -4.2f},
        (vec3d){0.0f, 0.2f, 0.8f},
        4.2f,
        3.2f,
        world_up,
        mat_fill_cool
    );

    /* Overhead soft skylight. */
    add_facing_quad(
        &world,
        (vec3d){0.0f, 6.2f, 0.6f},
        (vec3d){0.0f, 0.0f, 0.6f},
        7.5f,
        5.5f,
        (vec3d){0.0f, 0.0f, 1.0f},
        mat_overhead_soft
    );

    /* Opposing magenta & ice-cyan rim softboxes behind the semicircle. */
    add_facing_quad(
        &world,
        (vec3d){-4.8f, 3.2f, 5.8f},
        (vec3d){-1.0f, 0.4f, 0.5f},
        3.4f,
        2.8f,
        world_up,
        mat_rim_magenta
    );
    add_facing_quad(
        &world,
        (vec3d){4.8f, 3.2f, 5.8f},
        (vec3d){1.0f, 0.4f, 0.5f},
        3.4f,
        2.8f,
        world_up,
        mat_rim_cyan
    );

    /* Glowing overhead halo ring reflected in the curved glass torus. */
    scene_add_annulus(
        &world,
        (annulus3d){
            .center = {0.0f, 3.8f, 0.5f},
            .normal = {0.0f, -1.0f, 0.0f},
            .inner_radius = 1.65f,
            .outer_radius = 1.95f
        },
        mat_halo
    );

    /* Compact specular accent orbs for crisp refracted highlights. */
    scene_add_sphere(
        &world,
        (sphere3d){
            .center = {-1.6f, 1.6f, -1.8f},
            .radius = 0.14f
        },
        mat_orb_amber
    );
    scene_add_sphere(
        &world,
        (sphere3d){
            .center = {1.7f, 1.5f, -1.6f},
            .radius = 0.13f
        },
        mat_orb_violet
    );
    scene_add_sphere(
        &world,
        (sphere3d){
            .center = {0.0f, 2.3f, 4.6f},
            .radius = 0.22f
        },
        mat_orb_ice
    );

    /* Subtle cool directional rim light for silhouette separation. */
    scene_add_directional_light(
        &world,
        (directional_light){
            .direction = vec3d_normalize((vec3d){0.15f, -0.65f, -0.74f}),
            .c = {0.22f, 0.26f, 0.38f}
        }
    );

    /* Wide cinematic hero framing showing all five characters and the torus. */
    const camera3d camera = camera3d_look_at(
        (vec3d){0.0f, 1.05f, -9.6f},
        (vec3d){0.0f, 0.22f, 0.6f},
        world_up,
        0.60f,
        ASPECT_RATIO
    );

    image output = image_create(WIDTH, HEIGHT);
    if (output.pixels == NULL) {
        puts("Failed to create image.");
        scene_destroy(&world);
        return 1;
    }

    const color background = {0.015f, 0.018f, 0.028f};

    puts("Rendering 5-character glass torus showcase...");
    renderer3d_render_path(
        &world,
        &camera,
        &output,
        background,
        SAMPLE_COUNT,
        MAX_DEPTH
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
