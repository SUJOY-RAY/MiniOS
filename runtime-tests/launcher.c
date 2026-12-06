/*
 * launcher.c
 * Hosted test driver for the MiniOS universal application launcher.
 *
 * Usage:
 *   launcher <file> [app args...]
 *
 * Example:
 *   launcher runtime-tests/java/Hello.java
 *   launcher runtime-tests/node/hello.js
 */

#include "application_launcher.h"
#include "format_detector.h"
#include "runtime_manager.h"
#include <stdio.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file> [app args...]\n", argv[0]);
        return MINIOS_ERR_INVALID_ARG;
    }

    const char *filename = argv[1];

    /* Collect application arguments (everything after the filename). */
    char **app_args = &argv[2];
    int app_arg_count = argc - 2;

    app_format_t fmt = detect_format(filename);
    printf("MiniOS Launcher\n");
    printf("  file:     %s\n", filename);
    printf("  format:   %s\n", format_name(fmt));
    fflush(stdout);

    /* Detect runtimes first so the user sees what's available. */
    runtime_t runtimes[MAX_RUNTIMES];
    int count = runtime_init(runtimes, MAX_RUNTIMES);
    printf("  runtimes: %d registered\n", count);
    for (int i = 0; i < count; i++) {
        printf("     - %-8s %s [%s]\n", runtimes[i].name,
               runtimes[i].available ? "available" : "NOT FOUND",
               runtimes[i].executable);
    }
    printf("\n");

    int rc = launch_application(filename, app_args, app_arg_count);

    if (rc < 0) {
        fprintf(stderr, "launcher: failed with status %d\n", rc);
        return 1;
    }

    printf("\nlauncher: application exited with code %d\n", rc);
    return 0;
}
