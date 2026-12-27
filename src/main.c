#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <camera3d/camera.h>
#include <geometry3d/types.h>
#include <mat4/mat4.h>
#include <obj_loader.h>
#include <renderer3d/image/guides.h>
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

#define SAMPLE_COUNT 256U
#define MAX_DEPTH 10U
#define GROUND_Y (-1.0f)

#define HERO_MODEL_PATH "obj/Damselette/damselette.obj"
#define OUTPUT_RAW_PATH "showcase_raw.ppm"
#define OUTPUT_DENOISED_PATH "showcase_denoised.ppm"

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

    /* cross(right, up) == normal, so the front face points at `target`. */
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

static int add_hero_model(
    scene *world,
    const char *path,
    float pos_x,
    float pos_z,
    float target_height,
    float ground_y,
    vec3d face_target
) {
    obj_model model = {0};
    if (obj_load_model(path, &model) != 0) {
        fprintf(stderr, "Warning: could not load %s (continuing with analytic props)\n", path);
        return 0;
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
            if (part_bounds.min.x < bounds.min.x) bounds.min.x = part_bounds.min.x;
            if (part_bounds.min.y < bounds.min.y) bounds.min.y = part_bounds.min.y;
            if (part_bounds.min.z < bounds.min.z) bounds.min.z = part_bounds.min.z;
            if (part_bounds.max.x > bounds.max.x) bounds.max.x = part_bounds.max.x;
            if (part_bounds.max.y > bounds.max.y) bounds.max.y = part_bounds.max.y;
            if (part_bounds.max.z > bounds.max.z) bounds.max.z = part_bounds.max.z;
        }
    }

    mesh_transform transform = mesh_transform_identity();
    if (has_bounds) {
        const float height = bounds.max.y - bounds.min.y;
        const float scale = (height > 1e-6f) ? target_height / height : 1.0f;
        const float center_x = (bounds.min.x + bounds.max.x) * 0.5f;
        const float center_z = (bounds.min.z + bounds.max.z) * 0.5f;

        /* Use mat4 to compute the exact world translation that rotates the
         * model around its own vertical centerline while resting on ground_y. */
        const float yaw = atan2f(face_target.x - pos_x, face_target.z - pos_z);
        const mat4 rs = mat4_model(
            (vec3d){0.0f, 0.0f, 0.0f},
            (vec3d){0.0f, yaw, 0.0f},
            (vec3d){scale, scale, scale}
        );
        const vec3d base_pivot = mat4_transform_point(
            rs,
            (vec3d){center_x, bounds.min.y, center_z}
        );

        transform.scale = (vec3d){scale, scale, scale};
        transform.rotation = (vec3d){0.0f, yaw, 0.0f};
        transform.translation = (vec3d){
            pos_x - base_pivot.x,
            ground_y - base_pivot.y,
            pos_z - base_pivot.z
        };
    }

    const uint32_t part_count = model.part_count;
    const int ok = scene_add_obj_model(world, &model, transform);
    obj_model_free(&model);

    if (ok) {
        printf(
            "Loaded hero mesh: %u parts, %u vertices, %u triangles, %zu textures\n",
            (unsigned)part_count,
            (unsigned)total_vertices,
            (unsigned)total_triangles,
            world->texture_count
        );
    }
    return ok;
}

int main(void) {
    scene world = scene_create();

    /* Architectural materials. */
    const material mat_floor = {
        .albedo = {0.18f, 0.19f, 0.23f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f,
        .roughness = 0.28f,
        .specular = {0.06f, 0.06f, 0.07f}
    };

    const material mat_wall_back = {
        .albedo = {0.14f, 0.15f, 0.19f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f,
        .roughness = 0.65f,
        .specular = {0.03f, 0.03f, 0.03f}
    };

    const material mat_wall_warm = {
        .albedo = {0.58f, 0.50f, 0.42f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f,
        .roughness = 0.72f,
        .specular = {0.02f, 0.02f, 0.02f}
    };

    const material mat_wall_cool = {
        .albedo = {0.26f, 0.34f, 0.46f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f,
        .roughness = 0.72f,
        .specular = {0.02f, 0.02f, 0.02f}
    };

    const material mat_pedestal = {
        .albedo = {0.12f, 0.13f, 0.16f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f,
        .roughness = 0.32f,
        .specular = {0.05f, 0.05f, 0.06f}
    };

    const material mat_terracotta = {
        .albedo = {0.78f, 0.24f, 0.16f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f,
        .roughness = 0.28f,
        .specular = {0.04f, 0.04f, 0.04f}
    };

    const material mat_amber_translucent = {
        .albedo = {0.95f, 0.62f, 0.18f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.5f,
        .roughness = 0.12f,
        .specular = {0.05f, 0.05f, 0.05f},
        .opacity = 0.52f
    };

    /* Dielectric glass materials (clear, emerald, frosted). */
    const material mat_glass_clear = {
        .albedo = {0.96f, 0.99f, 1.0f},
        .type = MATERIAL_DIELECTRIC,
        .ior = 1.52f,
        .roughness = 0.0f
    };

    const material mat_glass_emerald = {
        .albedo = {0.72f, 0.98f, 0.82f},
        .type = MATERIAL_DIELECTRIC,
        .ior = 1.54f,
        .roughness = 0.0f
    };

    const material mat_glass_frosted = {
        .albedo = {0.78f, 0.94f, 0.92f},
        .type = MATERIAL_DIELECTRIC,
        .ior = 1.48f,
        .roughness = 0.24f
    };

    /* Metallic conductors (mirror chrome, brushed gold, rose copper, satin steel). */
    const material mat_chrome = {
        .albedo = {0.94f, 0.95f, 0.97f},
        .type = MATERIAL_METALLIC,
        .ior = 1.0f,
        .roughness = 0.0f,
        .specular = {0.94f, 0.95f, 0.97f}
    };

    const material mat_brushed_gold = {
        .albedo = {0.95f, 0.78f, 0.44f},
        .type = MATERIAL_METALLIC,
        .ior = 1.0f,
        .roughness = 0.18f,
        .specular = {0.98f, 0.82f, 0.46f}
    };

    const material mat_copper = {
        .albedo = {0.95f, 0.62f, 0.50f},
        .type = MATERIAL_METALLIC,
        .ior = 1.0f,
        .roughness = 0.26f,
        .specular = {0.95f, 0.62f, 0.50f}
    };

    const material mat_satin_steel = {
        .albedo = {0.72f, 0.76f, 0.82f},
        .type = MATERIAL_METALLIC,
        .ior = 1.0f,
        .roughness = 0.30f,
        .specular = {0.72f, 0.76f, 0.82f}
    };

    /* Emissive studio lights. */
    const material mat_key_warm = {
        .emission = {6.2f, 5.1f, 4.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_fill_cool = {
        .emission = {2.1f, 3.0f, 4.8f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_overhead_soft = {
        .emission = {1.9f, 2.0f, 2.4f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_rim_magenta = {
        .emission = {6.8f, 2.2f, 4.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_rim_cyan = {
        .emission = {2.0f, 5.5f, 7.6f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_halo = {
        .emission = {4.2f, 3.6f, 2.8f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_back_glow = {
        .emission = {2.6f, 2.2f, 3.4f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_orb_amber = {
        .emission = {18.0f, 12.0f, 5.5f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_orb_violet = {
        .emission = {12.0f, 6.0f, 18.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    const material mat_orb_ice = {
        .emission = {14.0f, 15.0f, 19.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };

    const vec3d world_up = {0.0f, 1.0f, 0.0f};

    /* ------------------------------------------------------------------ */
    /* Gallery floor and architectural backdrop                           */
    /* ------------------------------------------------------------------ */
    scene_add_plane(
        &world,
        (plane3d){
            .point = {0.0f, GROUND_Y, 0.0f},
            .normal = world_up
        },
        mat_floor
    );

    /* Back wall and warm/cool side accent panels give glass and chrome
     * grounded, colorful studio reflections. */
    scene_add_rectangle(
        &world,
        (rectangle3d){
            .center = {0.0f, 3.5f, 5.6f},
            .u_axis = {8.0f, 0.0f, 0.0f},
            .v_axis = {0.0f, 4.5f, 0.0f}
        },
        mat_wall_back
    );
    scene_add_rectangle(
        &world,
        (rectangle3d){
            .center = {-6.8f, 3.0f, 1.2f},
            .u_axis = {0.0f, 0.0f, 5.5f},
            .v_axis = {0.0f, 4.0f, 0.0f}
        },
        mat_wall_warm
    );
    scene_add_rectangle(
        &world,
        (rectangle3d){
            .center = {6.8f, 3.0f, 1.2f},
            .u_axis = {0.0f, 0.0f, 5.5f},
            .v_axis = {0.0f, 4.0f, 0.0f}
        },
        mat_wall_cool
    );

    /* Soft illuminated backdrop strip behind the centerpiece. */
    add_facing_quad(
        &world,
        (vec3d){0.0f, 1.6f, 5.45f},
        (vec3d){0.0f, 0.6f, 0.0f},
        4.2f,
        2.6f,
        world_up,
        mat_back_glow
    );

    /* ------------------------------------------------------------------ */
    /* Centerpiece: BVH-accelerated textured hero mesh + glass torus      */
    /* ------------------------------------------------------------------ */
    (void)add_hero_model(
        &world,
        HERO_MODEL_PATH,
        0.0f,
        2.15f,
        2.65f,
        GROUND_Y,
        (vec3d){0.0f, 0.0f, -7.8f}
    );

    /* Rotate torus axis cleanly with the new mat4 library. */
    const mat4 torus_rot = mat4_mul(
        mat4_rotate_y(12.0f * DEG_TO_RAD),
        mat4_rotate_x(-16.0f * DEG_TO_RAD)
    );
    const vec3d torus_axis = vec3d_normalize(
        mat4_transform_direction(torus_rot, (vec3d){0.0f, 0.0f, -1.0f})
    );
    scene_add_torus(
        &world,
        (torus3d){
            .center = {0.0f, 0.06f, -0.35f},
            .axis = torus_axis,
            .radius = 0.85f,
            .minor_radius = 0.18f
        },
        mat_glass_clear
    );
    scene_add_annulus(
        &world,
        (annulus3d){
            .center = {0.0f, GROUND_Y + 0.002f, -0.35f},
            .normal = world_up,
            .inner_radius = 0.72f,
            .outer_radius = 1.25f
        },
        mat_brushed_gold
    );

    /* ------------------------------------------------------------------ */
    /* Left wing: frosted glass, terracotta cone, translucent amber orb   */
    /* ------------------------------------------------------------------ */
    scene_add_disk(
        &world,
        (disk3d){
            .center = {-2.35f, GROUND_Y + 0.002f, 0.25f},
            .normal = world_up,
            .radius = 0.72f
        },
        mat_satin_steel
    );
    scene_add_cylinder(
        &world,
        (cylinder3d){
            .center = {-2.35f, GROUND_Y + 0.40f, 0.25f},
            .axis = world_up,
            .radius = 0.56f,
            .height = 0.80f
        },
        mat_pedestal
    );
    scene_add_sphere(
        &world,
        (sphere3d){
            .center = {-2.35f, GROUND_Y + 0.80f + 0.54f, 0.25f},
            .radius = 0.54f
        },
        mat_glass_frosted
    );

    scene_add_cone(
        &world,
        (cone3d){
            .center = {-3.65f, GROUND_Y, 1.25f},
            .axis = world_up,
            .radius = 0.52f,
            .height = 1.65f
        },
        mat_terracotta
    );

    scene_add_aabb(
        &world,
        (aabb3d){
            .min = {-2.95f, GROUND_Y, -1.65f},
            .max = {-1.95f, GROUND_Y + 0.35f, -0.65f}
        },
        mat_pedestal
    );
    scene_add_sphere(
        &world,
        (sphere3d){
            .center = {-2.45f, GROUND_Y + 0.35f + 0.38f, -1.15f},
            .radius = 0.38f
        },
        mat_amber_translucent
    );

    /* ------------------------------------------------------------------ */
    /* Right wing: mirror chrome, copper, emerald glass & gold capsule    */
    /* ------------------------------------------------------------------ */
    scene_add_disk(
        &world,
        (disk3d){
            .center = {2.35f, GROUND_Y + 0.002f, 0.25f},
            .normal = world_up,
            .radius = 0.72f
        },
        mat_satin_steel
    );
    scene_add_cylinder(
        &world,
        (cylinder3d){
            .center = {2.35f, GROUND_Y + 0.40f, 0.25f},
            .axis = world_up,
            .radius = 0.56f,
            .height = 0.80f
        },
        mat_pedestal
    );
    scene_add_sphere(
        &world,
        (sphere3d){
            .center = {2.35f, GROUND_Y + 0.80f + 0.56f, 0.25f},
            .radius = 0.56f
        },
        mat_chrome
    );

    scene_add_sphere(
        &world,
        (sphere3d){
            .center = {2.40f, GROUND_Y + 0.42f, -1.15f},
            .radius = 0.42f
        },
        mat_copper
    );

    scene_add_aabb(
        &world,
        (aabb3d){
            .min = {1.15f, GROUND_Y, -1.85f},
            .max = {1.85f, GROUND_Y + 0.30f, -1.15f}
        },
        mat_pedestal
    );
    scene_add_sphere(
        &world,
        (sphere3d){
            .center = {1.50f, GROUND_Y + 0.30f + 0.32f, -1.50f},
            .radius = 0.32f
        },
        mat_glass_emerald
    );

    /* Angled brushed-gold capsule positioned via mat4 so its lower cap
     * rests exactly on GROUND_Y. */
    const float cap_radius = 0.26f;
    const float cap_half_len = 0.55f;
    const mat4 cap_rot = mat4_mul(
        mat4_rotate_z(-22.0f * DEG_TO_RAD),
        mat4_rotate_x(10.0f * DEG_TO_RAD)
    );
    const vec3d cap_dir = vec3d_normalize(
        mat4_transform_direction(cap_rot, world_up)
    );
    const vec3d cap_center = {
        3.55f,
        GROUND_Y + cap_radius + fabsf(cap_dir.y) * cap_half_len,
        1.05f
    };
    scene_add_capsule(
        &world,
        (capsule3d){
            .a = vec3d_sub(cap_center, vec3d_scale(cap_dir, cap_half_len)),
            .b = vec3d_add(cap_center, vec3d_scale(cap_dir, cap_half_len)),
            .radius = cap_radius
        },
        mat_brushed_gold
    );

    /* ------------------------------------------------------------------ */
    /* Complex multi-source studio lighting (NEE + MIS)                   */
    /* ------------------------------------------------------------------ */
    add_facing_quad(
        &world,
        (vec3d){-5.0f, 4.2f, -4.4f},
        (vec3d){0.0f, 0.0f, 0.4f},
        4.4f,
        2.8f,
        world_up,
        mat_key_warm
    );
    add_facing_quad(
        &world,
        (vec3d){5.4f, 2.5f, -3.8f},
        (vec3d){0.0f, 0.0f, 0.4f},
        4.0f,
        3.0f,
        world_up,
        mat_fill_cool
    );
    add_facing_quad(
        &world,
        (vec3d){0.0f, 5.8f, 0.4f},
        (vec3d){0.0f, 0.0f, 0.4f},
        6.5f,
        4.5f,
        (vec3d){0.0f, 0.0f, 1.0f},
        mat_overhead_soft
    );
    add_facing_quad(
        &world,
        (vec3d){-4.2f, 2.9f, 4.6f},
        (vec3d){-1.0f, 0.2f, 0.2f},
        3.0f,
        2.4f,
        world_up,
        mat_rim_magenta
    );
    add_facing_quad(
        &world,
        (vec3d){4.2f, 2.9f, 4.6f},
        (vec3d){1.0f, 0.2f, 0.2f},
        3.0f,
        2.4f,
        world_up,
        mat_rim_cyan
    );

    /* Overhead halo ring for crisp circular reflections in chrome & glass. */
    scene_add_annulus(
        &world,
        (annulus3d){
            .center = {0.0f, 3.6f, 0.3f},
            .normal = {0.0f, -1.0f, 0.0f},
            .inner_radius = 1.45f,
            .outer_radius = 1.72f
        },
        mat_halo
    );

    /* Compact specular glint orbs. */
    scene_add_sphere(
        &world,
        (sphere3d){.center = {-1.5f, 1.6f, -1.9f}, .radius = 0.13f},
        mat_orb_amber
    );
    scene_add_sphere(
        &world,
        (sphere3d){.center = {1.6f, 1.5f, -1.7f}, .radius = 0.12f},
        mat_orb_violet
    );
    scene_add_sphere(
        &world,
        (sphere3d){.center = {0.0f, 2.3f, 4.0f}, .radius = 0.20f},
        mat_orb_ice
    );

    /* Subtle cool directional rim light. */
    scene_add_directional_light(
        &world,
        (directional_light){
            .direction = vec3d_normalize((vec3d){0.18f, -0.62f, -0.76f}),
            .c = {0.20f, 0.24f, 0.36f}
        }
    );

    /* ------------------------------------------------------------------ */
    /* Camera, guided path trace, raw + denoised output                   */
    /* ------------------------------------------------------------------ */
    const camera3d camera = camera3d_look_at(
        (vec3d){0.0f, 0.95f, -7.8f},
        (vec3d){0.0f, 0.10f, 0.6f},
        world_up,
        0.64f,
        ASPECT_RATIO
    );

    image output = image_create(WIDTH, HEIGHT);
    image_guides guides = image_guides_create(WIDTH, HEIGHT);
    if (output.pixels == NULL || !image_guides_is_valid(&guides)) {
        puts("Failed to allocate image or guide buffers.");
        image_guides_destroy(&guides);
        image_destroy(&output);
        scene_destroy(&world);
        return 1;
    }

    const color background = {0.015f, 0.018f, 0.028f};

    puts("Rendering Gallery of Ray Tracing (1280x720, 256 spp, guided)...");
    renderer3d_render_path_guided(
        &world,
        &camera,
        &output,
        &guides,
        background,
        SAMPLE_COUNT,
        MAX_DEPTH
    );

    if (!image_write_ppm(&output, OUTPUT_RAW_PATH)) {
        puts("Failed to write " OUTPUT_RAW_PATH);
        image_guides_destroy(&guides);
        image_destroy(&output);
        scene_destroy(&world);
        return 1;
    }
    puts("Saved " OUTPUT_RAW_PATH);

    if (!image_denoise_atrous_guided(&output, &guides, 0.35f)) {
        puts("Guided denoiser failed.");
        image_guides_destroy(&guides);
        image_destroy(&output);
        scene_destroy(&world);
        return 1;
    }

    if (!image_write_ppm(&output, OUTPUT_DENOISED_PATH)) {
        puts("Failed to write " OUTPUT_DENOISED_PATH);
        image_guides_destroy(&guides);
        image_destroy(&output);
        scene_destroy(&world);
        return 1;
    }
    puts("Saved " OUTPUT_DENOISED_PATH);

    image_guides_destroy(&guides);
    image_destroy(&output);
    scene_destroy(&world);
    return 0;
}
