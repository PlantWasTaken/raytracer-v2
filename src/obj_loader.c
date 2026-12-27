#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <obj_loader.h>
#include <rt2constants.h>

/* ------------------------------------------------------------------ */
/* Small utilities                                                     */
/* ------------------------------------------------------------------ */

static char *dup_range(const char *start, size_t length)
{
    char *copy = malloc(length + 1U);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, start, length);
    copy[length] = '\0';
    return copy;
}

static char *dup_string(const char *text)
{
    if (text == NULL) {
        return NULL;
    }
    return dup_range(text, strlen(text));
}

static char *trim_left(char *text)
{
    while (*text != '\0' && isspace((unsigned char)*text) != 0) {
        text++;
    }
    return text;
}

static void trim_right(char *text)
{
    size_t length = strlen(text);
    while (length > 0U &&
           isspace((unsigned char)text[length - 1U]) != 0) {
        text[length - 1U] = '\0';
        length--;
    }
}

static void strip_comment(char *line)
{
    char *hash = strchr(line, '#');
    if (hash != NULL) {
        *hash = '\0';
    }
}

static int read_line(FILE *fp, char **buffer, size_t *capacity)
{
    if (*buffer == NULL) {
        *capacity = 256U;
        *buffer = malloc(*capacity);
        if (*buffer == NULL) {
            return -1;
        }
    }

    size_t length = 0U;
    for (;;) {
        const int c = fgetc(fp);
        if (c == EOF) {
            if (length == 0U) {
                return 0;
            }
            break;
        }
        if (c == '\n') {
            size_t check = length;
            if (check > 0U && (*buffer)[check - 1U] == '\r') {
                check--;
            }
            if (check > 0U && (*buffer)[check - 1U] == '\\') {
                /* OBJ/MTL line continuation: drop backslash (and CR) and
                 * keep appending the next physical line. */
                length = check - 1U;
                continue;
            }
            break;
        }
        if (length + 2U > *capacity) {
            const size_t new_capacity = *capacity * 2U;
            char *grown = realloc(*buffer, new_capacity);
            if (grown == NULL) {
                return -1;
            }
            *buffer = grown;
            *capacity = new_capacity;
        }
        (*buffer)[length] = (char)c;
        length++;
    }

    (*buffer)[length] = '\0';
    return 1;
}

static int path_is_absolute(const char *path)
{
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    if (path[0] == '/' || path[0] == '\\') {
        return 1;
    }
    return isalpha((unsigned char)path[0]) != 0 &&
        path[1] == ':' ? 1 : 0;
}

static char *path_dirname(const char *path)
{
    if (path == NULL) {
        return dup_string("");
    }
    const char *last_slash = NULL;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') {
            last_slash = p;
        }
    }
    if (last_slash == NULL) {
        return dup_string("");
    }
    return dup_range(path, (size_t)(last_slash - path));
}

static char *path_join(const char *directory, const char *file)
{
    if (file == NULL) {
        return NULL;
    }
    if (directory == NULL || directory[0] == '\0' ||
        path_is_absolute(file)) {
        return dup_string(file);
    }

    const size_t dir_len = strlen(directory);
    const size_t file_len = strlen(file);
    const int need_separator =
        directory[dir_len - 1U] != '/' &&
        directory[dir_len - 1U] != '\\';
    const size_t total =
        dir_len + (need_separator ? 1U : 0U) + file_len + 1U;
    char *joined = malloc(total);
    if (joined == NULL) {
        return NULL;
    }
    memcpy(joined, directory, dir_len);
    size_t offset = dir_len;
    if (need_separator) {
        joined[offset++] = '/';
    }
    memcpy(joined + offset, file, file_len + 1U);
    return joined;
}

static float clamp_float(float value, float low, float high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

/* ------------------------------------------------------------------ */
/* Basic vertex arrays                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
    vec3d *items;
    size_t count;
    size_t capacity;
} vec3d_array;

typedef struct {
    vec2d *items;
    size_t count;
    size_t capacity;
} vec2d_array;

static int vec3d_array_push(vec3d_array *array, vec3d value)
{
    if (array->count == array->capacity) {
        const size_t new_capacity =
            (array->capacity == 0U) ? 128U : array->capacity * 2U;
        vec3d *grown = realloc(
            array->items,
            new_capacity * sizeof(*grown)
        );
        if (grown == NULL) {
            return 0;
        }
        array->items = grown;
        array->capacity = new_capacity;
    }
    array->items[array->count++] = value;
    return 1;
}

static int vec2d_array_push(vec2d_array *array, vec2d value)
{
    if (array->count == array->capacity) {
        const size_t new_capacity =
            (array->capacity == 0U) ? 128U : array->capacity * 2U;
        vec2d *grown = realloc(
            array->items,
            new_capacity * sizeof(*grown)
        );
        if (grown == NULL) {
            return 0;
        }
        array->items = grown;
        array->capacity = new_capacity;
    }
    array->items[array->count++] = value;
    return 1;
}

/* ------------------------------------------------------------------ */
/* MTL parsing                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
    char *name;
    material mat;
    char *albedo_map;
    char *emission_map;
    char *specular_map;
    char *opacity_map;
    int opacity_map_invert;
} mtl_entry;

typedef struct {
    mtl_entry *entries;
    size_t count;
    size_t capacity;
} mtl_library;

static material default_material(void)
{
    material mat = {
        .albedo = {1.0f, 1.0f, 1.0f},
        .emission = {0.0f, 0.0f, 0.0f},
        .type = MATERIAL_DIFFUSE,
        .ior = 1.0f
    };
    return mat;
}

static void mtl_entry_free(mtl_entry *entry)
{
    if (entry == NULL) {
        return;
    }
    free(entry->name);
    free(entry->albedo_map);
    free(entry->emission_map);
    free(entry->specular_map);
    free(entry->opacity_map);
    *entry = (mtl_entry){0};
}

static void mtl_library_free(mtl_library *library)
{
    if (library == NULL) {
        return;
    }
    for (size_t i = 0U; i < library->count; ++i) {
        mtl_entry_free(&library->entries[i]);
    }
    free(library->entries);
    *library = (mtl_library){0};
}

static mtl_entry *mtl_library_add(mtl_library *library, const char *name)
{
    if (library->count == library->capacity) {
        const size_t new_capacity =
            (library->capacity == 0U) ? 8U : library->capacity * 2U;
        mtl_entry *grown = realloc(
            library->entries,
            new_capacity * sizeof(*grown)
        );
        if (grown == NULL) {
            return NULL;
        }
        library->entries = grown;
        library->capacity = new_capacity;
    }

    mtl_entry *entry = &library->entries[library->count];
    *entry = (mtl_entry){0};
    entry->name = dup_string(name);
    if (entry->name == NULL) {
        return NULL;
    }
    entry->mat = default_material();
    library->count++;
    return entry;
}

static const mtl_entry *mtl_library_find(
    const mtl_library *library,
    const char *name
)
{
    if (library == NULL || name == NULL) {
        return NULL;
    }
    for (size_t i = library->count; i > 0U; --i) {
        const mtl_entry *entry = &library->entries[i - 1U];
        if (strcmp(entry->name, name) == 0) {
            return entry;
        }
    }
    return NULL;
}

static int parse_float_values(
    const char *text,
    float *values,
    int max_count
)
{
    const char *cursor = text;
    int count = 0;
    while (count < max_count) {
        while (*cursor != '\0' &&
               isspace((unsigned char)*cursor) != 0) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }
        char *end = NULL;
        const float value = strtof(cursor, &end);
        if (end == cursor) {
            break;
        }
        values[count] = value;
        count++;
        cursor = end;
    }
    return count;
}

static int parse_single_float(const char *text, float *value)
{
    float parsed = 0.0f;
    if (parse_float_values(text, &parsed, 1) < 1) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int parse_rgb(const char *text, color *out)
{
    float values[3] = {0.0f, 0.0f, 0.0f};
    const int count = parse_float_values(text, values, 3);
    if (count >= 3) {
        *out = (color){values[0], values[1], values[2]};
        return 1;
    }
    if (count == 1) {
        *out = (color){values[0], values[0], values[0]};
        return 1;
    }
    return 0;
}

static int is_map_option(const char *token)
{
    static const char *const options[] = {
        "-blendu", "-blendv", "-boost", "-mm", "-o", "-s", "-t",
        "-texres", "-clamp", "-bm", "-imfchan", "-type"
    };
    for (size_t i = 0U; i < sizeof(options) / sizeof(options[0]); ++i) {
        if (strcmp(token, options[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static int token_is_number(const char *token)
{
    if (token == NULL || token[0] == '\0') {
        return 0;
    }
    char *end = NULL;
    (void)strtof(token, &end);
    return end != token && *end == '\0';
}

static void append_text(char **buffer, const char *text)
{
    if (text == NULL) {
        return;
    }
    if (*buffer == NULL) {
        *buffer = dup_string(text);
        return;
    }
    const size_t old_len = strlen(*buffer);
    const size_t add_len = strlen(text);
    char *grown = realloc(*buffer, old_len + add_len + 2U);
    if (grown == NULL) {
        return;
    }
    grown[old_len] = ' ';
    memcpy(grown + old_len + 1U, text, add_len + 1U);
    *buffer = grown;
}

typedef struct {
    char **items;
    size_t count;
    size_t capacity;
} token_list;

static void token_list_free(token_list *list)
{
    free(list->items);
    *list = (token_list){0};
}

static int token_list_push(token_list *list, char *token)
{
    if (list->count == list->capacity) {
        const size_t new_capacity =
            (list->capacity == 0U) ? 16U : list->capacity * 2U;
        char **grown = realloc(
            list->items,
            new_capacity * sizeof(*grown)
        );
        if (grown == NULL) {
            return 0;
        }
        list->items = grown;
        list->capacity = new_capacity;
    }
    list->items[list->count++] = token;
    return 1;
}

static int tokenize_line(char *text, token_list *tokens)
{
    char *cursor = text;
    while (*cursor != '\0') {
        while (*cursor != '\0' &&
               isspace((unsigned char)*cursor) != 0) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }

        char *token;
        if (*cursor == '"') {
            cursor++;
            token = cursor;
            while (*cursor != '\0' && *cursor != '"') {
                cursor++;
            }
            if (*cursor == '"') {
                *cursor = '\0';
                cursor++;
            }
        } else {
            token = cursor;
            while (*cursor != '\0' &&
                   isspace((unsigned char)*cursor) == 0) {
                cursor++;
            }
            if (*cursor != '\0') {
                *cursor = '\0';
                cursor++;
            }
        }
        if (*token == '\0') {
            continue;
        }
        if (!token_list_push(tokens, token)) {
            return 0;
        }
    }
    return 1;
}

static char *parse_map_path(const char *rest, const char *base_dir)
{
    char *work = dup_string(rest);
    if (work == NULL) {
        return NULL;
    }

    token_list tokens = {0};
    if (!tokenize_line(work, &tokens)) {
        token_list_free(&tokens);
        free(work);
        return NULL;
    }

    char *path = NULL;
    size_t i = 0U;
    while (i < tokens.count) {
        const char *token = tokens.items[i];
        if (!is_map_option(token)) {
            append_text(&path, token);
            i++;
            continue;
        }

        const int numeric_option =
            strcmp(token, "-o") == 0 ||
            strcmp(token, "-s") == 0 ||
            strcmp(token, "-t") == 0 ||
            strcmp(token, "-mm") == 0;
        int max_arguments = 1;
        if (strcmp(token, "-o") == 0 ||
            strcmp(token, "-s") == 0 ||
            strcmp(token, "-t") == 0) {
            max_arguments = 3;
        } else if (strcmp(token, "-mm") == 0) {
            max_arguments = 2;
        }
        i++;

        if (numeric_option) {
            int arguments = 0;
            while (arguments < max_arguments &&
                   i < tokens.count &&
                   token_is_number(tokens.items[i])) {
                i++;
                arguments++;
            }
        } else if (i < tokens.count) {
            i++;
        }
    }

    token_list_free(&tokens);
    free(work);
    if (path == NULL) {
        return NULL;
    }
    char *resolved = path_join(base_dir, path);
    free(path);
    return resolved;
}

static void finalize_blender_mtl_entry(mtl_entry *entry)
{
    if (entry == NULL || entry->mat.type != MATERIAL_DIFFUSE) {
        return;
    }

    float f0 = 0.04f;
    if (entry->mat.ior > 1.0f) {
        const float ratio =
            (entry->mat.ior - 1.0f) / (entry->mat.ior + 1.0f);
        f0 = ratio * ratio;
    }

    /* Blender exports Principled BSDF "Specular IOR Level" (default 0.5)
     * into Ks rather than physical dielectric F0. Scale so 0.5 maps to
     * the IOR's dielectric F0 (0.04 at Ni = 1.5). */
    const float scale = 2.0f * f0;
    entry->mat.specular = (color){
        clamp_float(entry->mat.specular.r * scale, 0.0f, 1.0f),
        clamp_float(entry->mat.specular.g * scale, 0.0f, 1.0f),
        clamp_float(entry->mat.specular.b * scale, 0.0f, 1.0f)
    };
}

static int parse_mtl_file(const char *path, mtl_library *library)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        return -1;
    }

    char *mtl_dir = path_dirname(path);
    if (mtl_dir == NULL) {
        fclose(fp);
        return -1;
    }

    char *line = NULL;
    size_t capacity = 0U;
    const size_t start_count = library->count;
    size_t current_index = 0U;
    int has_current = 0;
    int is_blender_mtl = 0;
    int failed = 0;

    int status;
    while (!failed && (status = read_line(fp, &line, &capacity)) > 0) {
        if (!is_blender_mtl) {
            const char *raw = trim_left(line);
            if (strncmp(raw, "# Blender", 9U) == 0) {
                is_blender_mtl = 1;
            }
        }
        strip_comment(line);
        trim_right(line);
        char *content = trim_left(line);
        if (*content == '\0') {
            continue;
        }

        char *rest = content;
        while (*rest != '\0' &&
               isspace((unsigned char)*rest) == 0) {
            rest++;
        }
        if (*rest != '\0') {
            *rest = '\0';
            rest++;
            while (*rest != '\0' &&
                   isspace((unsigned char)*rest) != 0) {
                rest++;
            }
        }
        trim_right(rest);

        if (strcmp(content, "newmtl") == 0) {
            if (*rest == '\0') {
                has_current = 0;
                continue;
            }
            mtl_entry *entry = mtl_library_add(library, rest);
            if (entry == NULL) {
                failed = 1;
                break;
            }
            current_index = library->count - 1U;
            has_current = 1;
            continue;
        }

        if (!has_current || current_index >= library->count) {
            continue;
        }
        mtl_entry *entry = &library->entries[current_index];

        if (strcmp(content, "Kd") == 0) {
            color value;
            if (parse_rgb(rest, &value)) {
                entry->mat.albedo = value;
            }
        } else if (strcmp(content, "Ks") == 0) {
            color value;
            if (parse_rgb(rest, &value)) {
                entry->mat.specular = value;
                if (value.r + value.g + value.b > 1.5f &&
                    entry->mat.type != MATERIAL_DIELECTRIC) {
                    entry->mat.type = MATERIAL_METALLIC;
                }
            }
        } else if (strcmp(content, "Ke") == 0) {
            color value;
            if (parse_rgb(rest, &value)) {
                entry->mat.emission = value;
            }
        } else if (strcmp(content, "Ns") == 0) {
            float value = 0.0f;
            if (parse_single_float(rest, &value) && value >= 0.0f) {
                float raw;
                if (is_blender_mtl) {
                    /* Blender exports Ns = (1 - roughness)^2 * 1000. */
                    const float clamped = clamp_float(value, 0.0f, 1000.0f);
                    raw = 1.0f - sqrtf(clamped / 1000.0f);
                } else {
                    raw = (value > 0.0f) ? sqrtf(2.0f / (value + 2.0f)) : 1.0f;
                }
                entry->mat.roughness = clamp_float(raw, 0.0f, 1.0f);
            }
        } else if (strcmp(content, "Ni") == 0) {
            float value = 0.0f;
            if (parse_single_float(rest, &value) && value > 0.0f) {
                /* Ni is just the index of refraction. Exporters such as
                 * Blender write Ni 1.5 for every material by default, so it
                 * must not turn a surface into glass on its own; `illum`
                 * and opacity decide the shading model. */
                entry->mat.ior = value;
            }
        } else if (strcmp(content, "d") == 0) {
            float value = 1.0f;
            if (parse_single_float(rest, &value)) {
                entry->mat.opacity =
                    clamp_float(value, 1e-4f, 1.0f);
            }
        } else if (strcmp(content, "Tr") == 0) {
            float value = 0.0f;
            if (parse_single_float(rest, &value)) {
                entry->mat.opacity =
                    clamp_float(1.0f - value, 1e-4f, 1.0f);
            }
        } else if (strcmp(content, "illum") == 0) {
            float value = 0.0f;
            if (parse_single_float(rest, &value)) {
                const int illum = (int)value;
                if (illum >= 4 && illum <= 9) {
                    if (entry->mat.type != MATERIAL_METALLIC ||
                        entry->mat.ior > 1.0f) {
                        entry->mat.type = MATERIAL_DIELECTRIC;
                    }
                } else if (illum == 3 &&
                           entry->mat.type != MATERIAL_DIELECTRIC) {
                    entry->mat.type = MATERIAL_METALLIC;
                }
            }
        } else if (strcmp(content, "map_Kd") == 0 ||
                   strcmp(content, "map_Ka") == 0) {
            char *resolved = parse_map_path(rest, mtl_dir);
            if (resolved != NULL) {
                free(entry->albedo_map);
                entry->albedo_map = resolved;
            }
        } else if (strcmp(content, "map_Ke") == 0) {
            char *resolved = parse_map_path(rest, mtl_dir);
            if (resolved != NULL) {
                free(entry->emission_map);
                entry->emission_map = resolved;
            }
        } else if (strcmp(content, "map_Ks") == 0) {
            char *resolved = parse_map_path(rest, mtl_dir);
            if (resolved != NULL) {
                free(entry->specular_map);
                entry->specular_map = resolved;
            }
        } else if (strcmp(content, "map_d") == 0) {
            char *resolved = parse_map_path(rest, mtl_dir);
            if (resolved != NULL) {
                free(entry->opacity_map);
                entry->opacity_map = resolved;
                entry->opacity_map_invert = 0;
            }
        } else if (strcmp(content, "map_Tr") == 0) {
            char *resolved = parse_map_path(rest, mtl_dir);
            if (resolved != NULL) {
                free(entry->opacity_map);
                entry->opacity_map = resolved;
                entry->opacity_map_invert = 1;
            }
        }
    }

    if (status < 0) {
        failed = 1;
    }

    if (!failed && is_blender_mtl) {
        for (size_t i = start_count; i < library->count; ++i) {
            finalize_blender_mtl_entry(&library->entries[i]);
        }
    }

    free(line);
    free(mtl_dir);
    fclose(fp);
    return failed ? -1 : 0;
}

/* ------------------------------------------------------------------ */
/* Corner de-duplication hash map                                      */
/* ------------------------------------------------------------------ */

typedef struct {
    int32_t v;
    int32_t vt;
    int32_t vn;
    uint32_t value;
    int used;
} corner_slot;

typedef struct {
    corner_slot *slots;
    size_t capacity;
    size_t count;
} corner_map;

static uint32_t corner_hash(int32_t v, int32_t vt, int32_t vn)
{
    uint32_t hash = 2166136261u;
    hash = (hash ^ (uint32_t)v) * 16777619u;
    hash = (hash ^ (uint32_t)vt) * 16777619u;
    hash = (hash ^ (uint32_t)vn) * 16777619u;
    return hash;
}

static void corner_map_free(corner_map *map)
{
    free(map->slots);
    *map = (corner_map){0};
}

static int corner_map_rehash(corner_map *map, size_t new_capacity)
{
    corner_slot *slots = calloc(new_capacity, sizeof(*slots));
    if (slots == NULL) {
        return 0;
    }
    const size_t mask = new_capacity - 1U;
    for (size_t i = 0U; i < map->capacity; ++i) {
        const corner_slot *old = &map->slots[i];
        if (!old->used) {
            continue;
        }
        size_t index = (size_t)corner_hash(old->v, old->vt, old->vn) & mask;
        while (slots[index].used) {
            index = (index + 1U) & mask;
        }
        slots[index] = *old;
    }
    free(map->slots);
    map->slots = slots;
    map->capacity = new_capacity;
    return 1;
}

static int corner_map_get(
    const corner_map *map,
    int32_t v,
    int32_t vt,
    int32_t vn,
    uint32_t *value
)
{
    if (map->capacity == 0U || map->slots == NULL) {
        return 0;
    }
    const size_t mask = map->capacity - 1U;
    size_t index = (size_t)corner_hash(v, vt, vn) & mask;
    while (map->slots[index].used) {
        const corner_slot *slot = &map->slots[index];
        if (slot->v == v && slot->vt == vt && slot->vn == vn) {
            *value = slot->value;
            return 1;
        }
        index = (index + 1U) & mask;
    }
    return 0;
}

static int corner_map_put(
    corner_map *map,
    int32_t v,
    int32_t vt,
    int32_t vn,
    uint32_t value
)
{
    if (map->capacity == 0U) {
        if (!corner_map_rehash(map, 64U)) {
            return 0;
        }
    } else if ((map->count + 1U) * 10U >= map->capacity * 7U) {
        if (!corner_map_rehash(map, map->capacity * 2U)) {
            return 0;
        }
    }

    const size_t mask = map->capacity - 1U;
    size_t index = (size_t)corner_hash(v, vt, vn) & mask;
    while (map->slots[index].used) {
        const corner_slot *slot = &map->slots[index];
        if (slot->v == v && slot->vt == vt && slot->vn == vn) {
            map->slots[index].value = value;
            return 1;
        }
        index = (index + 1U) & mask;
    }
    map->slots[index] = (corner_slot){
        .v = v,
        .vt = vt,
        .vn = vn,
        .value = value,
        .used = 1
    };
    map->count++;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Part building                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
    char *name;
    char *material_name;

    vec3d *vertices;
    vec3d *vertex_normals;
    vec2d *uvs;
    uint32_t vertex_count;
    size_t vertex_capacity;

    uint32_t *indices;
    size_t index_count;
    size_t index_capacity;

    int has_normals;
    int has_uvs;

    corner_map map;
} part_build;

typedef struct {
    part_build *items;
    size_t count;
    size_t capacity;
} part_build_array;

static void part_build_free(part_build *part)
{
    if (part == NULL) {
        return;
    }
    free(part->name);
    free(part->material_name);
    free(part->vertices);
    free(part->vertex_normals);
    free(part->uvs);
    free(part->indices);
    corner_map_free(&part->map);
    *part = (part_build){0};
}

static void part_build_array_free(part_build_array *array)
{
    for (size_t i = 0U; i < array->count; ++i) {
        part_build_free(&array->items[i]);
    }
    free(array->items);
    *array = (part_build_array){0};
}

static int part_build_reserve_vertices(part_build *part, size_t needed)
{
    if (needed <= part->vertex_capacity) {
        return 1;
    }
    size_t new_capacity =
        (part->vertex_capacity == 0U) ? 64U : part->vertex_capacity;
    while (new_capacity < needed) {
        new_capacity *= 2U;
    }

    vec3d *vertices = realloc(
        part->vertices,
        new_capacity * sizeof(*vertices)
    );
    if (vertices == NULL) {
        return 0;
    }
    part->vertices = vertices;

    vec3d *normals = realloc(
        part->vertex_normals,
        new_capacity * sizeof(*normals)
    );
    if (normals == NULL) {
        return 0;
    }
    part->vertex_normals = normals;

    vec2d *uvs = realloc(part->uvs, new_capacity * sizeof(*uvs));
    if (uvs == NULL) {
        return 0;
    }
    part->uvs = uvs;

    part->vertex_capacity = new_capacity;
    return 1;
}

static int part_build_reserve_indices(part_build *part, size_t needed)
{
    if (needed <= part->index_capacity) {
        return 1;
    }
    size_t new_capacity =
        (part->index_capacity == 0U) ? 192U : part->index_capacity;
    while (new_capacity < needed) {
        new_capacity *= 2U;
    }
    uint32_t *indices = realloc(
        part->indices,
        new_capacity * sizeof(*indices)
    );
    if (indices == NULL) {
        return 0;
    }
    part->indices = indices;
    part->index_capacity = new_capacity;
    return 1;
}

static int part_build_append_index(part_build *part, uint32_t index)
{
    if (!part_build_reserve_indices(part, part->index_count + 1U)) {
        return 0;
    }
    part->indices[part->index_count++] = index;
    return 1;
}

static part_build *parts_add(
    part_build_array *array,
    const char *group,
    const char *material_name
)
{
    if (array->count == array->capacity) {
        const size_t new_capacity =
            (array->capacity == 0U) ? 4U : array->capacity * 2U;
        part_build *grown = realloc(
            array->items,
            new_capacity * sizeof(*grown)
        );
        if (grown == NULL) {
            return NULL;
        }
        array->items = grown;
        array->capacity = new_capacity;
    }

    part_build *part = &array->items[array->count];
    *part = (part_build){0};
    if (group != NULL && group[0] != '\0') {
        part->name = dup_string(group);
        if (part->name == NULL) {
            return NULL;
        }
    }
    if (material_name != NULL && material_name[0] != '\0') {
        part->material_name = dup_string(material_name);
        if (part->material_name == NULL) {
            free(part->name);
            *part = (part_build){0};
            return NULL;
        }
    }
    array->count++;
    return part;
}

static int strings_match_optional(
    const char *left,
    const char *right
)
{
    if (left == NULL || left[0] == '\0') {
        return right == NULL || right[0] == '\0';
    }
    if (right == NULL) {
        return 0;
    }
    return strcmp(left, right) == 0;
}

static part_build *parts_select(
    part_build_array *array,
    const char *group,
    const char *material_name
)
{
    if (array->count > 0U) {
        part_build *last = &array->items[array->count - 1U];
        if (strings_match_optional(last->name, group) &&
            strings_match_optional(last->material_name, material_name)) {
            return last;
        }
    }
    return parts_add(array, group, material_name);
}

/* ------------------------------------------------------------------ */
/* Face corner index parsing                                           */
/* ------------------------------------------------------------------ */

static int parse_face_corner(
    const char *token,
    long *vertex_index,
    long *uv_index,
    long *normal_index,
    int *has_uv,
    int *has_normal
)
{
    char *end = NULL;
    const long v = strtol(token, &end, 10);
    if (end == token) {
        return 0;
    }
    *vertex_index = v;
    *uv_index = 0;
    *normal_index = 0;
    *has_uv = 0;
    *has_normal = 0;

    const char *cursor = end;
    if (*cursor == '/') {
        cursor++;
        if (*cursor != '/' && *cursor != '\0') {
            const long t = strtol(cursor, &end, 10);
            if (end == cursor) {
                return 0;
            }
            *uv_index = t;
            *has_uv = 1;
            cursor = end;
        }
        if (*cursor == '/') {
            cursor++;
            if (*cursor != '\0') {
                const long n = strtol(cursor, &end, 10);
                if (end == cursor) {
                    return 0;
                }
                *normal_index = n;
                *has_normal = 1;
                cursor = end;
            }
        }
    }
    return *cursor == '\0' ? 1 : 0;
}

static int resolve_obj_index(long index, size_t count, int32_t *resolved)
{
    long value;
    if (index > 0L) {
        value = index - 1L;
    } else if (index < 0L) {
        value = (long)count + index;
    } else {
        return 0;
    }
    if (value < 0L || (size_t)value >= count) {
        return 0;
    }
    *resolved = (int32_t)value;
    return 1;
}

typedef struct {
    int32_t *v;
    int32_t *vt;
    int32_t *vn;
    size_t count;
    size_t capacity;
} face_corners;

static int face_corners_reserve(face_corners *corners, size_t needed)
{
    if (needed <= corners->capacity) {
        return 1;
    }
    size_t new_capacity =
        (corners->capacity == 0U) ? 8U : corners->capacity;
    while (new_capacity < needed) {
        new_capacity *= 2U;
    }
    int32_t *v = realloc(corners->v, new_capacity * sizeof(*v));
    if (v == NULL) {
        return 0;
    }
    corners->v = v;
    int32_t *vt = realloc(corners->vt, new_capacity * sizeof(*vt));
    if (vt == NULL) {
        return 0;
    }
    corners->vt = vt;
    int32_t *vn = realloc(corners->vn, new_capacity * sizeof(*vn));
    if (vn == NULL) {
        return 0;
    }
    corners->vn = vn;
    corners->capacity = new_capacity;
    return 1;
}

static void face_corners_free(face_corners *corners)
{
    free(corners->v);
    free(corners->vt);
    free(corners->vn);
    *corners = (face_corners){0};
}

/* ------------------------------------------------------------------ */
/* Polygon triangulation                                               */
/* ------------------------------------------------------------------ */

typedef struct {
    float x;
    float y;
} point2d;

static float polygon_signed_area(const point2d *points, size_t count)
{
    float area = 0.0f;
    for (size_t i = 0U; i < count; ++i) {
        const point2d a = points[i];
        const point2d b = points[(i + 1U) % count];
        area += a.x * b.y - b.x * a.y;
    }
    return 0.5f * area;
}

static int point_strictly_in_triangle(
    point2d p,
    point2d a,
    point2d b,
    point2d c
)
{
    const float d1 =
        (p.x - b.x) * (a.y - b.y) - (a.x - b.x) * (p.y - b.y);
    const float d2 =
        (p.x - c.x) * (b.y - c.y) - (b.x - c.x) * (p.y - c.y);
    const float d3 =
        (p.x - a.x) * (c.y - a.y) - (c.x - a.x) * (p.y - a.y);
    const float tolerance = 1e-7f;
    const int positive =
        d1 > tolerance && d2 > tolerance && d3 > tolerance;
    const int negative =
        d1 < -tolerance && d2 < -tolerance && d3 < -tolerance;
    return positive || negative;
}

/*
 * Triangulate an arbitrary planar (or nearly planar) polygon with ear
 * clipping so concave n-gons keep their actual shape. Writes 3 * (count - 2)
 * local vertex indices into `out_indices`. Returns 1 on success and 0 when
 * the input is degenerate or memory runs out (caller falls back to a fan).
 */
static int triangulate_polygon(
    const vec3d *positions,
    size_t count,
    uint32_t *out_indices
)
{
    if (count < 3U) {
        return 0;
    }
    if (count == 3U) {
        out_indices[0] = 0U;
        out_indices[1] = 1U;
        out_indices[2] = 2U;
        return 1;
    }

    /* Newell's method for the polygon normal. */
    float nx = 0.0f;
    float ny = 0.0f;
    float nz = 0.0f;
    for (size_t i = 0U; i < count; ++i) {
        const vec3d a = positions[i];
        const vec3d b = positions[(i + 1U) % count];
        nx += (a.y - b.y) * (a.z + b.z);
        ny += (a.z - b.z) * (a.x + b.x);
        nz += (a.x - b.x) * (a.y + b.y);
    }
    const float ax = fabsf(nx);
    const float ay = fabsf(ny);
    const float az = fabsf(nz);
    if (ax <= 1e-8f && ay <= 1e-8f && az <= 1e-8f) {
        return 0;
    }

    point2d *projected = malloc(count * sizeof(*projected));
    size_t *remaining = malloc(count * sizeof(*remaining));
    if (projected == NULL || remaining == NULL) {
        free(projected);
        free(remaining);
        return 0;
    }

    for (size_t i = 0U; i < count; ++i) {
        const vec3d p = positions[i];
        if (ax >= ay && ax >= az) {
            projected[i] = (point2d){p.y, p.z};
        } else if (ay >= az) {
            projected[i] = (point2d){p.z, p.x};
        } else {
            projected[i] = (point2d){p.x, p.y};
        }
        remaining[i] = i;
    }

    const float area = polygon_signed_area(projected, count);
    if (fabsf(area) <= 1e-8f) {
        free(projected);
        free(remaining);
        return 0;
    }
    const float orientation = (area > 0.0f) ? 1.0f : -1.0f;

    size_t remaining_count = count;
    size_t triangle_count = 0U;
    while (remaining_count > 3U) {
        int clipped = 0;
        for (size_t i = 0U; i < remaining_count; ++i) {
            const size_t prev =
                (i + remaining_count - 1U) % remaining_count;
            const size_t next = (i + 1U) % remaining_count;
            const point2d a = projected[remaining[prev]];
            const point2d b = projected[remaining[i]];
            const point2d c = projected[remaining[next]];
            const float cross =
                (b.x - a.x) * (c.y - a.y) -
                (b.y - a.y) * (c.x - a.x);
            if (cross * orientation <= 1e-8f) {
                continue; /* reflex or collinear corner */
            }

            int contains_point = 0;
            for (size_t j = 0U; j < remaining_count; ++j) {
                if (j == prev || j == i || j == next) {
                    continue;
                }
                if (point_strictly_in_triangle(
                        projected[remaining[j]], a, b, c)) {
                    contains_point = 1;
                    break;
                }
            }
            if (contains_point) {
                continue;
            }

            out_indices[triangle_count * 3U + 0U] =
                (uint32_t)remaining[prev];
            out_indices[triangle_count * 3U + 1U] =
                (uint32_t)remaining[i];
            out_indices[triangle_count * 3U + 2U] =
                (uint32_t)remaining[next];
            triangle_count++;

            for (size_t j = i; j + 1U < remaining_count; ++j) {
                remaining[j] = remaining[j + 1U];
            }
            remaining_count--;
            clipped = 1;
            break;
        }
        if (!clipped) {
            /* Degenerate remainder (overlapping/collinear points): keep the
             * polygon closed with a fan so triangulation still completes. */
            break;
        }
    }

    for (size_t i = 1U; i + 1U < remaining_count; ++i) {
        out_indices[triangle_count * 3U + 0U] = (uint32_t)remaining[0];
        out_indices[triangle_count * 3U + 1U] = (uint32_t)remaining[i];
        out_indices[triangle_count * 3U + 2U] =
            (uint32_t)remaining[i + 1U];
        triangle_count++;
    }

    free(projected);
    free(remaining);
    return (triangle_count == count - 2U) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* OBJ parsing                                                         */
/* ------------------------------------------------------------------ */

static int parse_obj_face(
    const char *rest,
    const vec3d_array *positions,
    const vec2d_array *uvs,
    const vec3d_array *normals,
    part_build_array *parts,
    const char *current_group,
    const char *current_material,
    face_corners *corners
)
{
    corners->count = 0U;
    int has_uv_any = 0;
    int has_normal_any = 0;

    char *work = dup_string(rest);
    if (work == NULL) {
        return 0;
    }

    char *cursor = work;
    int valid = 1;
    while (*cursor != '\0') {
        while (*cursor != '\0' &&
               isspace((unsigned char)*cursor) != 0) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }
        char *token = cursor;
        while (*cursor != '\0' &&
               isspace((unsigned char)*cursor) == 0) {
            cursor++;
        }
        if (*cursor != '\0') {
            *cursor = '\0';
            cursor++;
        }

        long vi = 0;
        long ti = 0;
        long ni = 0;
        int has_t = 0;
        int has_n = 0;
        if (!parse_face_corner(token, &vi, &ti, &ni, &has_t, &has_n)) {
            valid = 0;
            break;
        }

        int32_t rv = 0;
        int32_t rt = -1;
        int32_t rn = -1;
        if (!resolve_obj_index(vi, positions->count, &rv)) {
            valid = 0;
            break;
        }
        if (has_t) {
            if (!resolve_obj_index(ti, uvs->count, &rt)) {
                valid = 0;
                break;
            }
        }
        if (has_n) {
            if (!resolve_obj_index(ni, normals->count, &rn)) {
                valid = 0;
                break;
            }
        }

        if (!face_corners_reserve(corners, corners->count + 1U)) {
            valid = 0;
            break;
        }
        corners->v[corners->count] = rv;
        corners->vt[corners->count] = rt;
        corners->vn[corners->count] = rn;
        corners->count++;
        if (rt >= 0) {
            has_uv_any = 1;
        }
        if (rn >= 0) {
            has_normal_any = 1;
        }
    }
    free(work);

    if (!valid || corners->count < 3U) {
        return 1;
    }

    part_build *part = parts_select(
        parts,
        current_group,
        current_material
    );
    if (part == NULL) {
        return 0;
    }

    uint32_t *face_vertices = malloc(corners->count * sizeof(*face_vertices));
    if (face_vertices == NULL) {
        return 0;
    }

    for (size_t i = 0U; i < corners->count; ++i) {
        const int32_t rv = corners->v[i];
        const int32_t rt = corners->vt[i];
        const int32_t rn = corners->vn[i];

        uint32_t output_index = 0U;
        if (!corner_map_get(&part->map, rv, rt, rn, &output_index)) {
            if (!part_build_reserve_vertices(
                    part,
                    (size_t)part->vertex_count + 1U)) {
                free(face_vertices);
                return 0;
            }
            output_index = part->vertex_count;
            part->vertices[output_index] = positions->items[rv];
            part->vertex_normals[output_index] =
                (rn >= 0) ? normals->items[rn]
                          : (vec3d){0.0f, 0.0f, 0.0f};
            part->uvs[output_index] =
                (rt >= 0) ? uvs->items[rt] : (vec2d){0.0f, 0.0f};
            part->vertex_count++;

            if (!corner_map_put(&part->map, rv, rt, rn, output_index)) {
                free(face_vertices);
                return 0;
            }
        }
        if (rt >= 0) {
            part->has_uvs = 1;
        }
        if (rn >= 0) {
            part->has_normals = 1;
        }
        face_vertices[i] = output_index;
    }

    int ok = 1;
    if (corners->count == 3U) {
        ok = part_build_append_index(part, face_vertices[0]) &&
             part_build_append_index(part, face_vertices[1]) &&
             part_build_append_index(part, face_vertices[2]);
    } else {
        vec3d *face_positions = malloc(
            corners->count * sizeof(*face_positions)
        );
        uint32_t *local_indices = malloc(
            (corners->count - 2U) * 3U * sizeof(*local_indices)
        );
        int clipped = 0;
        if (face_positions != NULL && local_indices != NULL) {
            for (size_t i = 0U; i < corners->count; ++i) {
                face_positions[i] = part->vertices[face_vertices[i]];
            }
            clipped = triangulate_polygon(
                face_positions,
                corners->count,
                local_indices
            );
            if (clipped) {
                const size_t index_total = (corners->count - 2U) * 3U;
                for (size_t i = 0U; i < index_total; ++i) {
                    if (!part_build_append_index(
                            part,
                            face_vertices[local_indices[i]])) {
                        ok = 0;
                        break;
                    }
                }
            }
        }
        if (!clipped && ok) {
            /* Fallback to a fan when the polygon is degenerate or the
             * triangulation buffers could not be allocated. */
            for (size_t i = 1U; i + 1U < corners->count; ++i) {
                if (!part_build_append_index(part, face_vertices[0]) ||
                    !part_build_append_index(part, face_vertices[i]) ||
                    !part_build_append_index(
                        part,
                        face_vertices[i + 1U])) {
                    ok = 0;
                    break;
                }
            }
        }
        free(face_positions);
        free(local_indices);
    }
    free(face_vertices);
    (void)has_uv_any;
    (void)has_normal_any;
    return ok;
}

static int parse_obj_mtllib(
    const char *rest,
    const char *obj_dir,
    mtl_library *library
)
{
    char *work = dup_string(rest);
    if (work == NULL) {
        return 0;
    }
    char *cursor = work;
    int ok = 1;
    while (*cursor != '\0') {
        while (*cursor != '\0' &&
               isspace((unsigned char)*cursor) != 0) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }
        char *token = cursor;
        if (*cursor == '"') {
            cursor++;
            token = cursor;
            while (*cursor != '\0' && *cursor != '"') {
                cursor++;
            }
            if (*cursor == '"') {
                *cursor = '\0';
                cursor++;
            }
        } else {
            while (*cursor != '\0' &&
                   isspace((unsigned char)*cursor) == 0) {
                cursor++;
            }
            if (*cursor != '\0') {
                *cursor = '\0';
                cursor++;
            }
        }
        if (*token == '\0') {
            continue;
        }
        char *mtl_path = path_join(obj_dir, token);
        if (mtl_path == NULL) {
            ok = 0;
            break;
        }
        (void)parse_mtl_file(mtl_path, library);
        free(mtl_path);
    }
    free(work);
    return ok;
}

int obj_load_model(const char *path, obj_model *model)
{
    if (path == NULL || model == NULL) {
        return -1;
    }
    *model = (obj_model){0};

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        return -1;
    }

    char *obj_dir = path_dirname(path);
    if (obj_dir == NULL) {
        fclose(fp);
        return -1;
    }

    vec3d_array positions = {0};
    vec2d_array uvs = {0};
    vec3d_array normals = {0};
    part_build_array parts = {0};
    mtl_library library = {0};
    face_corners corners = {0};

    char *current_group = dup_string("");
    char *current_material = dup_string("");
    char *line = NULL;
    size_t line_capacity = 0U;

    int failed = (current_group == NULL || current_material == NULL);
    int status = 0;
    while (!failed && (status = read_line(fp, &line, &line_capacity)) > 0) {
        strip_comment(line);
        trim_right(line);
        char *content = trim_left(line);
        if (*content == '\0') {
            continue;
        }

        char *rest = content;
        while (*rest != '\0' &&
               isspace((unsigned char)*rest) == 0) {
            rest++;
        }
        if (*rest != '\0') {
            *rest = '\0';
            rest++;
            while (*rest != '\0' &&
                   isspace((unsigned char)*rest) != 0) {
                rest++;
            }
        }
        trim_right(rest);

        if (strcmp(content, "v") == 0) {
            float values[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            if (parse_float_values(rest, values, 4) >= 3) {
                if (!vec3d_array_push(
                        &positions,
                        (vec3d){values[0], values[1], values[2]})) {
                    failed = 1;
                }
            }
        } else if (strcmp(content, "vt") == 0) {
            float values[3] = {0.0f, 0.0f, 0.0f};
            const int count = parse_float_values(rest, values, 3);
            if (count >= 1) {
                const float u = values[0];
                const float v = (count >= 2) ? values[1] : 0.0f;
                if (!vec2d_array_push(&uvs, (vec2d){u, v})) {
                    failed = 1;
                }
            }
        } else if (strcmp(content, "vn") == 0) {
            float values[3] = {0.0f, 0.0f, 0.0f};
            if (parse_float_values(rest, values, 3) >= 3) {
                if (!vec3d_array_push(
                        &normals,
                        (vec3d){values[0], values[1], values[2]})) {
                    failed = 1;
                }
            }
        } else if (strcmp(content, "f") == 0) {
            if (!parse_obj_face(
                    rest,
                    &positions,
                    &uvs,
                    &normals,
                    &parts,
                    current_group,
                    current_material,
                    &corners)) {
                failed = 1;
            }
        } else if (strcmp(content, "g") == 0 ||
                   strcmp(content, "o") == 0) {
            char *group = dup_string(rest);
            if (group == NULL) {
                failed = 1;
            } else {
                free(current_group);
                current_group = group;
            }
        } else if (strcmp(content, "usemtl") == 0) {
            char *material_name = dup_string(rest);
            if (material_name == NULL) {
                failed = 1;
            } else {
                free(current_material);
                current_material = material_name;
            }
        } else if (strcmp(content, "mtllib") == 0) {
            if (!parse_obj_mtllib(rest, obj_dir, &library)) {
                failed = 1;
            }
        }
    }

    if (status < 0) {
        failed = 1;
    }

    free(line);
    face_corners_free(&corners);

    if (!failed && parts.count > 0U) {
        obj_mesh_part *result = calloc(
            parts.count,
            sizeof(*result)
        );
        if (result == NULL) {
            failed = 1;
        } else {
            for (size_t i = 0U; i < parts.count; ++i) {
                part_build *source = &parts.items[i];
                obj_mesh_part *destination = &result[i];

                destination->name = source->name;
                destination->material_name = source->material_name;
                source->name = NULL;
                source->material_name = NULL;

                destination->vertices = source->vertices;
                destination->vertex_count = source->vertex_count;
                source->vertices = NULL;

                destination->indices = source->indices;
                destination->triangle_count =
                    (uint32_t)(source->index_count / 3U);
                source->indices = NULL;

                if (source->has_normals) {
                    destination->vertex_normals = source->vertex_normals;
                    source->vertex_normals = NULL;
                }
                if (source->has_uvs) {
                    destination->uvs = source->uvs;
                    source->uvs = NULL;
                }

                const mtl_entry *entry = mtl_library_find(
                    &library,
                    destination->material_name
                );
                if (entry != NULL) {
                    destination->mat = entry->mat;
                    destination->mat.albedo_map = NULL;
                    destination->mat.emission_map = NULL;
                    destination->mat.specular_map = NULL;
                    destination->mat.opacity_map = NULL;
                    if (entry->albedo_map != NULL) {
                        destination->albedo_map_path =
                            dup_string(entry->albedo_map);
                    }
                    if (entry->emission_map != NULL) {
                        destination->emission_map_path =
                            dup_string(entry->emission_map);
                    }
                    if (entry->specular_map != NULL) {
                        destination->specular_map_path =
                            dup_string(entry->specular_map);
                    }
                    if (entry->opacity_map != NULL) {
                        destination->opacity_map_path =
                            dup_string(entry->opacity_map);
                    }
                    destination->opacity_map_invert =
                        entry->opacity_map_invert;
                } else {
                    destination->mat = default_material();
                }

                if (destination->triangle_count == 0U) {
                    free(destination->name);
                    free(destination->material_name);
                    free(destination->vertices);
                    free(destination->vertex_normals);
                    free(destination->uvs);
                    free(destination->indices);
                    free(destination->albedo_map_path);
                    free(destination->emission_map_path);
                    free(destination->specular_map_path);
                    free(destination->opacity_map_path);
                    result[i] = (obj_mesh_part){0};
                }
            }

            /* Compact away anything that produced no triangles. */
            size_t write_index = 0U;
            for (size_t i = 0U; i < parts.count; ++i) {
                if (result[i].triangle_count == 0U) {
                    continue;
                }
                if (write_index != i) {
                    result[write_index] = result[i];
                    result[i] = (obj_mesh_part){0};
                }
                write_index++;
            }
            model->parts = result;
            model->part_count = (uint32_t)write_index;
        }
    } else if (!failed) {
        failed = 1;
    }

    part_build_array_free(&parts);
    mtl_library_free(&library);
    free(positions.items);
    free(uvs.items);
    free(normals.items);
    free(current_group);
    free(current_material);
    free(obj_dir);
    fclose(fp);

    if (failed) {
        obj_model_free(model);
        return -1;
    }
    return 0;
}

void obj_model_free(obj_model *model)
{
    if (model == NULL) {
        return;
    }
    for (uint32_t i = 0U; i < model->part_count; ++i) {
        obj_mesh_part *part = &model->parts[i];
        free(part->name);
        free(part->material_name);
        free(part->vertices);
        free(part->vertex_normals);
        free(part->uvs);
        free(part->indices);
        free(part->albedo_map_path);
        free(part->emission_map_path);
        free(part->specular_map_path);
        free(part->opacity_map_path);
    }
    free(model->parts);
    model->parts = NULL;
    model->part_count = 0U;
}

/* ------------------------------------------------------------------ */
/* Legacy API                                                          */
/* ------------------------------------------------------------------ */

int obj_load(
    const char *path,
    vec3d **pvertices, uint32_t *pvertex_count,
    vec3d **pnormals, uint32_t *pnormal_count,
    uint32_t **pindices, uint32_t *pindex_count,
    uint32_t *ptriangle_count,
    vec3d **pvertex_normals
)
{
    if (path == NULL || pvertices == NULL || pvertex_count == NULL ||
        pnormals == NULL || pnormal_count == NULL ||
        pindices == NULL || pindex_count == NULL ||
        ptriangle_count == NULL || pvertex_normals == NULL) {
        return -1;
    }

    obj_model model = {0};
    if (obj_load_model(path, &model) != 0) {
        return -1;
    }

    size_t total_vertices = 0U;
    size_t total_triangles = 0U;
    int has_normals = 0;
    for (uint32_t i = 0U; i < model.part_count; ++i) {
        total_vertices += model.parts[i].vertex_count;
        total_triangles += model.parts[i].triangle_count;
        if (model.parts[i].vertex_normals != NULL) {
            has_normals = 1;
        }
    }
    if (total_vertices == 0U || total_triangles == 0U) {
        obj_model_free(&model);
        return -1;
    }

    vec3d *vertices = malloc(total_vertices * sizeof(*vertices));
    uint32_t *indices = malloc(
        total_triangles * 3U * sizeof(*indices)
    );
    vec3d *vertex_normals = has_normals
        ? calloc(total_vertices, sizeof(*vertex_normals))
        : NULL;
    if (vertices == NULL || indices == NULL ||
        (has_normals && vertex_normals == NULL)) {
        free(vertices);
        free(indices);
        free(vertex_normals);
        obj_model_free(&model);
        return -1;
    }

    size_t vertex_offset = 0U;
    size_t index_offset = 0U;
    for (uint32_t i = 0U; i < model.part_count; ++i) {
        const obj_mesh_part *part = &model.parts[i];
        for (uint32_t v = 0U; v < part->vertex_count; ++v) {
            vertices[vertex_offset + v] = part->vertices[v];
            if (vertex_normals != NULL) {
                vertex_normals[vertex_offset + v] =
                    (part->vertex_normals != NULL)
                        ? part->vertex_normals[v]
                        : (vec3d){0.0f, 0.0f, 0.0f};
            }
        }
        const size_t index_count =
            (size_t)part->triangle_count * 3U;
        for (size_t k = 0U; k < index_count; ++k) {
            indices[index_offset + k] =
                part->indices[k] + (uint32_t)vertex_offset;
        }
        vertex_offset += part->vertex_count;
        index_offset += index_count;
    }

    vec3d *normals = NULL;
    uint32_t normal_count = 0U;
    if (vertex_normals != NULL) {
        normals = malloc(total_vertices * sizeof(*normals));
        if (normals == NULL) {
            free(vertices);
            free(indices);
            free(vertex_normals);
            obj_model_free(&model);
            return -1;
        }
        memcpy(normals, vertex_normals, total_vertices * sizeof(*normals));
        normal_count = (uint32_t)total_vertices;
    }

    *pvertices = vertices;
    *pvertex_count = (uint32_t)total_vertices;
    *pnormals = normals;
    *pnormal_count = normal_count;
    *pindices = indices;
    *pindex_count = (uint32_t)(total_triangles * 3U);
    *ptriangle_count = (uint32_t)total_triangles;
    *pvertex_normals = vertex_normals;

    obj_model_free(&model);
    return 0;
}

void obj_free(
    vec3d *vertices,
    vec3d *normals,
    uint32_t *indices,
    vec3d *vertex_normals
)
{
    free(vertices);
    free(normals);
    free(indices);
    free(vertex_normals);
}

int obj_load_mtl(
    const char *path,
    material *materials,
    uint32_t *pmaterial_count
)
{
    if (path == NULL || materials == NULL || pmaterial_count == NULL) {
        return -1;
    }

    mtl_library library = {0};
    if (parse_mtl_file(path, &library) != 0) {
        mtl_library_free(&library);
        return -1;
    }

    const uint32_t capacity = *pmaterial_count;
    uint32_t stored = 0U;
    for (size_t i = 0U; i < library.count && stored < capacity; ++i) {
        materials[stored] = library.entries[i].mat;
        materials[stored].albedo_map = NULL;
        materials[stored].emission_map = NULL;
        materials[stored].specular_map = NULL;
        materials[stored].opacity_map = NULL;
        materials[stored].opacity_map_invert = 0;
        stored++;
    }
    *pmaterial_count = stored;

    mtl_library_free(&library);
    return 0;
}
