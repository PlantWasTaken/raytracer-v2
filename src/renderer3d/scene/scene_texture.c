#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <renderer3d/scene/scene.h>
#include <renderer3d/texture/texture.h>

static char *scene_strdup(const char *text)
{
    if (text == NULL) {
        return NULL;
    }
    const size_t length = strlen(text);
    char *copy = malloc(length + 1U);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, text, length + 1U);
    return copy;
}

int scene_add_texture(scene *s, texture2d *texture)
{
    if (s == NULL || texture == NULL) {
        return 0;
    }

    const size_t index = s->texture_count;

    texture2d **textures = realloc(
        s->textures,
        (index + 1U) * sizeof(*textures)
    );
    if (textures == NULL) {
        return 0;
    }
    s->textures = textures;

    char **paths = realloc(
        s->texture_paths,
        (index + 1U) * sizeof(*paths)
    );
    if (paths == NULL) {
        return 0;
    }
    s->texture_paths = paths;

    s->textures[index] = texture;
    s->texture_paths[index] = NULL;
    s->texture_count++;
    return 1;
}

const texture2d *scene_load_texture(scene *s, const char *path)
{
    if (s == NULL || path == NULL || path[0] == '\0') {
        return NULL;
    }

    for (size_t i = 0U; i < s->texture_count; ++i) {
        if (s->texture_paths[i] != NULL &&
            strcmp(s->texture_paths[i], path) == 0) {
            return s->textures[i];
        }
    }

    texture2d *texture = texture2d_load(path);
    char *key = scene_strdup(path);
    if (key == NULL) {
        texture2d_destroy(texture);
        return NULL;
    }

    const size_t index = s->texture_count;

    texture2d **textures = realloc(
        s->textures,
        (index + 1U) * sizeof(*textures)
    );
    if (textures == NULL) {
        free(key);
        texture2d_destroy(texture);
        return NULL;
    }
    s->textures = textures;

    char **paths = realloc(
        s->texture_paths,
        (index + 1U) * sizeof(*paths)
    );
    if (paths == NULL) {
        free(key);
        texture2d_destroy(texture);
        return NULL;
    }
    s->texture_paths = paths;

    /* Cache failures too so repeated loads do not spam warnings. */
    s->textures[index] = texture;
    s->texture_paths[index] = key;
    s->texture_count++;
    return texture;
}
