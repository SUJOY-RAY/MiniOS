#include "application_launcher.h"
#include "format_detector.h"
#include "runtime_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <process.h>   /* _spawnvp, _P_WAIT */
#define SPAWN_WAIT _P_WAIT
#else
#include <spawn.h>
#include <sys/wait.h>
#endif

/*
 * application_launcher.c
 * Identifies the file format, resolves the runtime, builds the argument
 * vector, spawns the process, waits, and reports the exit status.
 */

/*
 * Build an argv array:
 *   argv[0] = executable
 *   argv[1..n] = runtime_args (may be NULL/empty)
 *   argv[n+1..] = filename, then the application's own args
 *   last entry = NULL
 *
 * Returns a malloc'd array (caller frees), or NULL on allocation failure.
 * `runtime_argc`/`runtime_argv` describe extra flags to insert before the
 * filename (e.g. {"-jar", NULL} for java).
 */
static char **build_argv(const char *executable,
                         char *runtime_args[], int runtime_argc,
                         const char *filename,
                         char *args[], int arg_count,
                         int *out_argc) {
    int total = 1 /* executable */ + runtime_argc + 1 /* filename */ + arg_count + 1 /* NULL */;
    char **argv = malloc((size_t)total * sizeof(char *));
    if (!argv) return NULL;

    int i = 0;
    argv[i++] = (char *)executable;
    for (int j = 0; j < runtime_argc; j++)
        argv[i++] = runtime_args[j];
    argv[i++] = (char *)filename;
    for (int j = 0; j < arg_count; j++)
        argv[i++] = args[j];
    argv[i] = NULL;

    if (out_argc) *out_argc = i;
    return argv;
}

/* Spawn and wait for the child. Returns its exit status, or negative error. */
static int spawn_and_wait(const char *executable, char **argv) {
#ifdef _WIN32
    int rc = _spawnvp(SPAWN_WAIT, executable, (const char *const *)argv);
    if (rc == -1) {
        perror("launcher: spawn failed");
        return MINIOS_ERR_LAUNCH_FAILED;
    }
    return rc; /* exit status of the child */
#else
    pid_t pid;
    int status;
    if (posix_spawnp(&pid, executable, NULL, NULL, (char *const *)argv, environ) != 0) {
        perror("launcher: spawn failed");
        return MINIOS_ERR_LAUNCH_FAILED;
    }
    if (waitpid(pid, &status, 0) == -1) {
        perror("launcher: wait failed");
        return MINIOS_ERR_LAUNCH_FAILED;
    }
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return -WTERMSIG(status);
    return MINIOS_ERR_LAUNCH_FAILED;
#endif
}

int launch_java(const char *filename, char *args[], int arg_count,
                const runtime_t *rt) {
    app_format_t fmt = detect_format(filename);

    char *runtime_args[2];
    int runtime_argc = 0;
    if (fmt == APP_FORMAT_JAVA_JAR) {
        runtime_args[runtime_argc++] = "-jar";
    }
    /* For .java source files, modern JDKs support source-file mode:
       java Hello.java  (no extra flags) */

    int argv_count;
    char **argv = build_argv(rt->executable, runtime_args, runtime_argc,
                             filename, args, arg_count, &argv_count);
    if (!argv) return MINIOS_ERR_LAUNCH_FAILED;

    int rc = spawn_and_wait(rt->executable, argv);
    free(argv);
    return rc;
}

int launch_node(const char *filename, char *args[], int arg_count,
                       const runtime_t *rt) {
    /* node <file> [args...] */
    char *runtime_args[1];
    runtime_args[0] = NULL;
    int runtime_argc = 0;

    int argv_count;
    char **argv = build_argv(rt->executable, runtime_args, runtime_argc,
                             filename, args, arg_count, &argv_count);
    if (!argv) return MINIOS_ERR_LAUNCH_FAILED;

    int rc = spawn_and_wait(rt->executable, argv);
    free(argv);
    return rc;
}

int launch_application(const char *filename, char *args[], int arg_count) {
    if (!filename || !*filename)
        return MINIOS_ERR_INVALID_ARG;

    /* 1. Identify format. */
    app_format_t fmt = detect_format(filename);
    if (fmt == APP_FORMAT_UNKNOWN) {
        fprintf(stderr, "launcher: unknown file format: %s\n", filename);
        return MINIOS_ERR_UNSUPPORTED;
    }

    /* 2. Determine required runtime. */
    const char *runtime_name = is_java_format(fmt) ? "java" : "node";

    /* 3. Find the runtime installation. */
    runtime_t *rt = runtime_find(runtime_name);
    if (!rt) {
        fprintf(stderr, "launcher: runtime '%s' is not registered\n", runtime_name);
        return MINIOS_ERR_NOT_FOUND;
    }
    if (!rt->available) {
        fprintf(stderr, "launcher: runtime '%s' is not installed (missing %s)\n",
                runtime_name, rt->executable);
        return MINIOS_ERR_NOT_FOUND;
    }

    /* 4. Launch. */
    if (is_java_format(fmt))
        return launch_java(filename, args, arg_count, rt);
    return launch_node(filename, args, arg_count, rt);
}
