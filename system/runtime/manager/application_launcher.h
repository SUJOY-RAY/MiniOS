#ifndef APPLICATION_LAUNCHER_H
#define APPLICATION_LAUNCHER_H

#include "minios_types.h"

/*
 * application_launcher.h
 * Launch an application using the appropriate runtime.
 *
 * Responsibility (per architecture): application_launcher launches
 * applications. It delegates format detection to format_detector and
 * runtime resolution to runtime_manager.
 */

/*
 * Launch an application.
 *   filename   - path to the application (.java, .jar, .js, package.json)
 *   args       - array of arguments to pass to the application (not the runtime)
 *   arg_count  - number of entries in args
 *
 * Returns the child process exit code on success, or a negative
 * minios_status_t error code on failure.
 */
int launch_application(const char *filename, char *args[], int arg_count);

/* Launch a Java application. */
int launch_java(const char *filename, char *args[], int arg_count,
                const runtime_t *rt);

/* Launch a Node.js application. */
int launch_node(const char *filename, char *args[], int arg_count,
                const runtime_t *rt);

#endif /* APPLICATION_LAUNCHER_H */
