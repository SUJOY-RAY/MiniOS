#ifndef MINIOS_TYPES_H
#define MINIOS_TYPES_H

/*
 * minios_types.h
 * Shared types for the MiniOS hosted runtime manager / launcher.
 *
 * These types are intentionally OS-neutral. When MiniOS is ported to native
 * execution, this header is the contract between runtimes and the kernel ABI.
 */

typedef enum {
    MINIOS_OK            = 0,
    MINIOS_ERR_NOT_FOUND = -1,
    MINIOS_ERR_UNSUPPORTED = -2,
    MINIOS_ERR_LAUNCH_FAILED = -3,
    MINIOS_ERR_INVALID_ARG   = -4
} minios_status_t;

/* Application formats the launcher can recognise. */
typedef enum {
    APP_FORMAT_UNKNOWN     = 0,
    APP_FORMAT_JAVA_SOURCE,   /* .java  -> javac/java source-file mode */
    APP_FORMAT_JAVA_JAR,      /* .jar   -> java -jar */
    APP_FORMAT_NODE_SOURCE,   /* .js    -> node */
    APP_FORMAT_NODE_PACKAGE   /* package.json -> npm start */
} app_format_t;

/* Describes one installed runtime (java, node, ...). */
typedef struct {
    const char *name;          /* "java" | "node" */
    const char *display_name;  /* human readable */
    const char *executable;    /* binary name resolved via PATH */
    const char *install_path;  /* resolved install root (optional) */
    int available;             /* 1 if the executable was located */
} runtime_t;

#define MAX_RUNTIMES 8

#endif /* MINIOS_TYPES_H */
