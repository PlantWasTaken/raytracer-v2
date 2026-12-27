#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include <geometry3d/intersect/aabb.h>
#include <geometry3d/intersect/triangle.h>
#include <ray3d/arithmetic.h>
#include <renderer3d/mesh/bvh.h>
#include <renderer3d/mesh/mesh.h>
#include <rt2constants.h>
#include <vec3d/vec3d.h>

#define MESH_BVH_LEAF_SIZE 4U
#define MESH_BVH_MAX_STACK 64U
#define MESH_BVH_BOUNDS_PAD 1e-5f

typedef struct {
    aabb3d bounds;
    vec3d centroid;
    uint32_t index;
} bvh_build_item;

typedef struct {
    bvh_build_item *items;
    mesh_bvh_node *nodes;
    uint32_t next_node;
} bvh_builder;

typedef int (*bvh_compare_fn)(const void *, const void *);

static aabb3d triangle_bounds(vec3d a, vec3d b, vec3d c)
{
    aabb3d box = {
        .min = {
            fminf(a.x, fminf(b.x, c.x)),
            fminf(a.y, fminf(b.y, c.y)),
            fminf(a.z, fminf(b.z, c.z))
        },
        .max = {
            fmaxf(a.x, fmaxf(b.x, c.x)),
            fmaxf(a.y, fmaxf(b.y, c.y)),
            fmaxf(a.z, fmaxf(b.z, c.z))
        }
    };
    return box;
}

static aabb3d pad_bounds(aabb3d box)
{
    box.min.x -= MESH_BVH_BOUNDS_PAD;
    box.min.y -= MESH_BVH_BOUNDS_PAD;
    box.min.z -= MESH_BVH_BOUNDS_PAD;
    box.max.x += MESH_BVH_BOUNDS_PAD;
    box.max.y += MESH_BVH_BOUNDS_PAD;
    box.max.z += MESH_BVH_BOUNDS_PAD;
    return box;
}

static void bounds_expand(aabb3d *target, aabb3d other)
{
    if (other.min.x < target->min.x) target->min.x = other.min.x;
    if (other.min.y < target->min.y) target->min.y = other.min.y;
    if (other.min.z < target->min.z) target->min.z = other.min.z;
    if (other.max.x > target->max.x) target->max.x = other.max.x;
    if (other.max.y > target->max.y) target->max.y = other.max.y;
    if (other.max.z > target->max.z) target->max.z = other.max.z;
}

static int compare_item_x(const void *lhs, const void *rhs)
{
    const bvh_build_item *a = lhs;
    const bvh_build_item *b = rhs;
    if (a->centroid.x < b->centroid.x) return -1;
    if (a->centroid.x > b->centroid.x) return 1;
    if (a->index < b->index) return -1;
    if (a->index > b->index) return 1;
    return 0;
}

static int compare_item_y(const void *lhs, const void *rhs)
{
    const bvh_build_item *a = lhs;
    const bvh_build_item *b = rhs;
    if (a->centroid.y < b->centroid.y) return -1;
    if (a->centroid.y > b->centroid.y) return 1;
    if (a->index < b->index) return -1;
    if (a->index > b->index) return 1;
    return 0;
}

static int compare_item_z(const void *lhs, const void *rhs)
{
    const bvh_build_item *a = lhs;
    const bvh_build_item *b = rhs;
    if (a->centroid.z < b->centroid.z) return -1;
    if (a->centroid.z > b->centroid.z) return 1;
    if (a->index < b->index) return -1;
    if (a->index > b->index) return 1;
    return 0;
}

static bvh_compare_fn compare_for_axis(int axis)
{
    if (axis == 0) return compare_item_x;
    if (axis == 1) return compare_item_y;
    return compare_item_z;
}

static uint32_t bvh_build_subtree(
    bvh_builder *builder,
    uint32_t start,
    uint32_t count
)
{
    const uint32_t node_index = builder->next_node;
    builder->next_node++;

    mesh_bvh_node *node = &builder->nodes[node_index];
    aabb3d bounds = builder->items[start].bounds;
    for (uint32_t i = 1U; i < count; ++i) {
        bounds_expand(&bounds, builder->items[start + i].bounds);
    }
    node->bounds = pad_bounds(bounds);

    if (count <= MESH_BVH_LEAF_SIZE) {
        node->left = UINT32_MAX;
        node->right = UINT32_MAX;
        node->start = start;
        node->count = count;
        return node_index;
    }

    vec3d centroid_min = builder->items[start].centroid;
    vec3d centroid_max = centroid_min;
    for (uint32_t i = 1U; i < count; ++i) {
        const vec3d c = builder->items[start + i].centroid;
        if (c.x < centroid_min.x) centroid_min.x = c.x;
        if (c.y < centroid_min.y) centroid_min.y = c.y;
        if (c.z < centroid_min.z) centroid_min.z = c.z;
        if (c.x > centroid_max.x) centroid_max.x = c.x;
        if (c.y > centroid_max.y) centroid_max.y = c.y;
        if (c.z > centroid_max.z) centroid_max.z = c.z;
    }

    const float extent_x = centroid_max.x - centroid_min.x;
    const float extent_y = centroid_max.y - centroid_min.y;
    const float extent_z = centroid_max.z - centroid_min.z;
    int axis = 0;
    float extent = extent_x;
    if (extent_y > extent) {
        axis = 1;
        extent = extent_y;
    }
    if (extent_z > extent) {
        axis = 2;
        extent = extent_z;
    }

    if (extent <= 0.0f) {
        node->left = UINT32_MAX;
        node->right = UINT32_MAX;
        node->start = start;
        node->count = count;
        return node_index;
    }

    qsort(
        builder->items + start,
        (size_t)count,
        sizeof(*builder->items),
        compare_for_axis(axis)
    );

    const uint32_t mid = start + count / 2U;
    const uint32_t left = bvh_build_subtree(builder, start, mid - start);
    const uint32_t right = bvh_build_subtree(
        builder,
        mid,
        start + count - mid
    );

    node->left = left;
    node->right = right;
    node->start = 0U;
    node->count = 0U;
    return node_index;
}

void mesh_bvh_destroy(triangle_mesh *mesh)
{
    if (mesh == NULL) {
        return;
    }
    free(mesh->bvh_nodes);
    free(mesh->bvh_triangles);
    mesh->bvh_nodes = NULL;
    mesh->bvh_triangles = NULL;
    mesh->bvh_node_count = 0U;
}

int mesh_bvh_build(triangle_mesh *mesh)
{
    if (mesh == NULL || mesh->vertices == NULL || mesh->indices == NULL ||
        mesh->triangle_count == 0U) {
        return 0;
    }

    mesh_bvh_destroy(mesh);

    bvh_build_item *items = malloc(
        (size_t)mesh->triangle_count * sizeof(*items)
    );
    if (items == NULL) {
        return 0;
    }

    uint32_t valid_count = 0U;
    for (uint32_t t = 0U; t < mesh->triangle_count; ++t) {
        const uint32_t i0 = mesh->indices[t * 3U + 0U];
        const uint32_t i1 = mesh->indices[t * 3U + 1U];
        const uint32_t i2 = mesh->indices[t * 3U + 2U];
        if (i0 >= mesh->vertex_count || i1 >= mesh->vertex_count ||
            i2 >= mesh->vertex_count) {
            continue;
        }
        const vec3d a = mesh->vertices[i0];
        const vec3d b = mesh->vertices[i1];
        const vec3d c = mesh->vertices[i2];
        bvh_build_item *item = &items[valid_count];
        item->bounds = triangle_bounds(a, b, c);
        item->centroid = (vec3d){
            (a.x + b.x + c.x) * (1.0f / 3.0f),
            (a.y + b.y + c.y) * (1.0f / 3.0f),
            (a.z + b.z + c.z) * (1.0f / 3.0f)
        };
        item->index = t;
        valid_count++;
    }

    if (valid_count <= MESH_BVH_LEAF_SIZE) {
        free(items);
        return 0;
    }

    const size_t node_capacity = (size_t)valid_count * 2U;
    mesh_bvh_node *nodes = calloc(node_capacity, sizeof(*nodes));
    uint32_t *triangles = malloc(
        (size_t)valid_count * sizeof(*triangles)
    );
    if (nodes == NULL || triangles == NULL) {
        free(items);
        free(nodes);
        free(triangles);
        return 0;
    }

    bvh_builder builder = {
        .items = items,
        .nodes = nodes,
        .next_node = 0U
    };
    (void)bvh_build_subtree(&builder, 0U, valid_count);

    for (uint32_t i = 0U; i < valid_count; ++i) {
        triangles[i] = items[i].index;
    }
    free(items);

    mesh->bvh_nodes = nodes;
    mesh->bvh_triangles = triangles;
    mesh->bvh_node_count = builder.next_node;
    return 1;
}

static int intersect_mesh_triangle(
    const triangle_mesh *mesh,
    uint32_t triangle_index,
    ray3d ray,
    float *best_t,
    mesh_ray_hit *best_hit
)
{
    const uint32_t i0 = mesh->indices[triangle_index * 3U + 0U];
    const uint32_t i1 = mesh->indices[triangle_index * 3U + 1U];
    const uint32_t i2 = mesh->indices[triangle_index * 3U + 2U];

    if (i0 >= mesh->vertex_count || i1 >= mesh->vertex_count ||
        i2 >= mesh->vertex_count) {
        return 0;
    }

    const triangle3d tri = {
        .a = mesh->vertices[i0],
        .b = mesh->vertices[i1],
        .c = mesh->vertices[i2]
    };

    float hit_t = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    if (!triangle3d_intersect_ray_barycentric(
            tri,
            ray,
            &hit_t,
            &u,
            &v
        ) || !(hit_t < *best_t)) {
        return 0;
    }

    const vec3d point = ray3d_at(ray, hit_t);
    const vec3d edge1 = vec3d_sub(tri.b, tri.a);
    const vec3d edge2 = vec3d_sub(tri.c, tri.a);
    vec3d geometric_normal = vec3d_cross(edge1, edge2);
    if (vec3d_length_sq(geometric_normal) > EPSILON) {
        geometric_normal = vec3d_normalize(geometric_normal);
    }

    const vec3d normal = mesh_triangle_normal(
        mesh,
        i0,
        i1,
        i2,
        u,
        v,
        geometric_normal
    );
    const vec2d uv = mesh_triangle_uv(mesh, i0, i1, i2, u, v);

    best_hit->t = hit_t;
    best_hit->point = point;
    best_hit->normal = normal;
    best_hit->uv = uv;
    *best_t = hit_t;
    return 1;
}

static int bvh_slab_axis(
    float origin,
    float dir,
    float min_v,
    float max_v,
    float *tmin,
    float *tmax
)
{
    if (fabsf(dir) <= EPSILON) {
        return origin >= min_v && origin <= max_v;
    }
    const float inv = 1.0f / dir;
    float t0 = (min_v - origin) * inv;
    float t1 = (max_v - origin) * inv;
    if (t0 > t1) {
        const float tmp = t0;
        t0 = t1;
        t1 = tmp;
    }
    if (t0 > *tmin) {
        *tmin = t0;
    }
    if (t1 < *tmax) {
        *tmax = t1;
    }
    return *tmin <= *tmax;
}

/*
 * Ray/bounds overlap test bounded by `limit`. Unlike aabb3d_intersect_ray,
 * the entry distance is clamped to zero so rays starting inside the box are
 * still tested for hits closer than `limit`.
 */
static int bvh_box_hit(
    aabb3d box,
    ray3d ray,
    float limit,
    float *entry_t
)
{
    if (!(limit > EPSILON)) {
        return 0;
    }
    float tmin = 0.0f;
    float tmax = limit;
    if (!bvh_slab_axis(ray.origin.x, ray.direction.x, box.min.x, box.max.x,
            &tmin, &tmax) ||
        !bvh_slab_axis(ray.origin.y, ray.direction.y, box.min.y, box.max.y,
            &tmin, &tmax) ||
        !bvh_slab_axis(ray.origin.z, ray.direction.z, box.min.z, box.max.z,
            &tmin, &tmax)) {
        return 0;
    }
    if (!(tmax > EPSILON)) {
        return 0;
    }
    if (entry_t != NULL) {
        *entry_t = tmin;
    }
    return 1;
}

int mesh_intersect_ray(
    const triangle_mesh *mesh,
    ray3d ray,
    float max_t,
    mesh_ray_hit *hit
)
{
    if (mesh == NULL || hit == NULL || mesh->vertices == NULL ||
        mesh->indices == NULL || mesh->triangle_count == 0U) {
        return 0;
    }

    if (!bvh_box_hit(mesh->bounds, ray, max_t, NULL)) {
        return 0;
    }

    float best_t = max_t;
    int found = 0;

    if (mesh->bvh_nodes != NULL && mesh->bvh_triangles != NULL &&
        mesh->bvh_node_count > 0U) {
        uint32_t stack[MESH_BVH_MAX_STACK];
        uint32_t top = 0U;
        stack[top++] = 0U;

        while (top > 0U) {
            const uint32_t node_index = stack[--top];
            const mesh_bvh_node *node = &mesh->bvh_nodes[node_index];

            if (node->count > 0U) {
                for (uint32_t k = 0U; k < node->count; ++k) {
                    const uint32_t tri_index =
                        mesh->bvh_triangles[node->start + k];
                    if (intersect_mesh_triangle(
                            mesh,
                            tri_index,
                            ray,
                            &best_t,
                            hit
                        )) {
                        found = 1;
                    }
                }
                continue;
            }

            const uint32_t left = node->left;
            const uint32_t right = node->right;
            float left_t = 0.0f;
            float right_t = 0.0f;
            const int hit_left =
                bvh_box_hit(
                    mesh->bvh_nodes[left].bounds,
                    ray,
                    best_t,
                    &left_t
                ) && left_t < best_t;
            const int hit_right =
                bvh_box_hit(
                    mesh->bvh_nodes[right].bounds,
                    ray,
                    best_t,
                    &right_t
                ) && right_t < best_t;

            if (hit_left && hit_right) {
                if (top + 2U <= MESH_BVH_MAX_STACK) {
                    if (left_t < right_t) {
                        stack[top++] = right;
                        stack[top++] = left;
                    } else {
                        stack[top++] = left;
                        stack[top++] = right;
                    }
                }
            } else if (hit_left && top < MESH_BVH_MAX_STACK) {
                stack[top++] = left;
            } else if (hit_right && top < MESH_BVH_MAX_STACK) {
                stack[top++] = right;
            }
        }
    } else {
        for (uint32_t t = 0U; t < mesh->triangle_count; ++t) {
            if (intersect_mesh_triangle(mesh, t, ray, &best_t, hit)) {
                found = 1;
            }
        }
    }

    return found;
}
