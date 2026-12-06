#include "runtime_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#define F_OK 0
#define PATH_SEP ';'
#else
#include <unistd.h>
#define PATH_SEP ':'
#endif

/*
 * runtime_manager.c
 * Detects installed runtimes on the host (Windows for now) and tracks
 * their availability. Native MiniOS will later replace PATH-based detection
 * with a MiniOS-native runtime registry.
 */

static runtime_t g_runtimes[MAX_RUNTIMES];
static int g_runtime_count = 0;

/* Default runtime catalogue. These names match what format_detector expects. */
static const struct {
    const char *name;
    const char *display_name;
    const char *executable;
} k_default_runtimes[] = {
    {"java", "OpenJDK / Java", "java"},
    {"node",  "Node.js",        "node"},
};
#define NUM_DEFAULTS (sizeof(k_default_runtimes) / sizeof(k_default_runtimes[0]))

/* Check if a file exists and is accessible. */
static int file_exists(const char *path) {
#ifdef _WIN32
    return _access(path, 0) == 0;
#else
    return access(path, F_OK) == 0;
#endif
}

/*
 * Search PATH for an executable named `name`.
 * On Windows, also tries appending ".exe" and ".cmd".
 * Returns a freshly allocated path (caller frees), or NULL.
 */
static char *find_in_path(const char *name) {
    if (!name) return NULL;

    /* If it already contains a directory separator, check directly. */
    if (strchr(name, '/') || strchr(name, '\\')) {
        if (file_exists(name)) {
            char *copy = malloc(strlen(name) + 1);
            if (copy) strcpy(copy, name);
            return copy;
        }
        return NULL;
    }

#ifdef _WIN32
    const char *suffixes[] = {".exe", ".cmd", ".bat", NULL};
#else
    const char *suffixes[] = {NULL};
#endif

    const char *path_env = getenv("PATH");
    if (!path_env) return NULL;

    size_t env_len = strlen(path_env);
    char *env_copy = malloc(env_len + 1);
    if (!env_copy) return NULL;
    strcpy(env_copy, path_env);

    char *result = NULL;
    char *dir = strtok(env_copy, ";");

    while (dir && !result) {
        /* Trim whitespace. */
        while (*dir == ' ' || *dir == '\t') dir++;
        size_t dir_len = strlen(dir);
        while (dir_len > 0 && (dir[dir_len - 1] == ' ' || dir[dir_len - 1] == '\t'))
            dir[--dir_len] = '\0';

        for (int s = 0; suffixes[s] && !result; s++) {
            size_t need = dir_len + 1 + strlen(name) + strlen(suffixes[s]) + 1;
            char *candidate = malloc(need);
            if (!candidate) continue;
#ifdef _WIN32
            /* Preserve trailing backslash if present. */
            int has_sep = (dir_len > 0 && dir[dir_len - 1] == '\\');
            snprintf(candidate, need, "%s%s%s%s", dir,
                     has_sep ? "" : "\\", name, suffixes[s]);
#else
            snprintf(candidate, need, "%s/%s%s", dir, name, suffixes[s]);
#endif
            if (file_exists(candidate)) {
                result = candidate;
                break;
            }
            free(candidate);
        }

        dir = strtok(NULL, ";");
    }

    free(env_copy);
    return result;
}

int runtime_init(runtime_t *runtimes, int max_count) {
    if (max_count <= 0)
        return MINIOS_ERR_INVALID_ARG;

    int n = (int)NUM_DEFAULTS < max_count ? (int)NUM_DEFAULTS : max_count;
    for (int i = 0; i < n; i++) {
        /* Populate the static registry used by runtime_find / runtime_is_available. */
        g_runtimes[i].name        = k_default_runtimes[i].name;
        g_runtimes[i].display_name = k_default_runtimes[i].display_name;
        g_runtimes[i].executable  = k_default_runtimes[i].executable;
        g_runtimes[i].install_path = NULL;

        char *found = find_in_path(k_default_runtimes[i].executable);
        g_runtimes[i].available   = (found != NULL);
        if (found) {
            /* install_path stays NULL; the executable name resolves via PATH. */
            free(found);
        }

        /* Mirror into the caller's array if one was provided. */
        if (runtimes)
            runtimes[i] = g_runtimes[i];
    }

    g_runtime_count = n;
    return n;
}

runtime_t *runtime_find(const char *name) {
    if (!name) return NULL;
    for (int i = 0; i < g_runtime_count; i++) {
        if (strcmp(g_runtimes[i].name, name) == 0)
            return &g_runtimes[i];
    }
    return NULL;
}

int runtime_is_available(const char *name) {
    runtime_t *rt = runtime_find(name);
    return rt ? rt->available : 0;
}

const char *runtime_executable(const char *name) {
    runtime_t *rt = runtime_find(name);
    return rt ? rt->executable : NULL;
}

int runtime_detect_all(void) {
    /* Re-initialise the static table in place. */
    return runtime_init(g_runtimes, MAX_RUNTIMES);
}
