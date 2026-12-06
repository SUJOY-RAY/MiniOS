#include "format_detector.h"
#include <ctype.h>
#include <string.h>

/*
 * format_detector.c
 * Extension -> application format mapping.
 *
 * .java   -> APP_FORMAT_JAVA_SOURCE
 * .jar    -> APP_FORMAT_JAVA_JAR
 * .js     -> APP_FORMAT_NODE_SOURCE
 * package.json -> APP_FORMAT_NODE_PACKAGE
 * anything else -> APP_FORMAT_UNKNOWN
 */

/* Return pointer to the file extension (including the dot), or NULL. */
static const char *get_extension(const char *filename) {
    const char *dot = strrchr(filename, '.');
    return dot ? dot : NULL;
}

/* Case-insensitive string compare. */
static int str_equal_ci(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
    }
    return *a == *b;
}

app_format_t detect_format(const char *filename) {
    if (!filename || !*filename)
        return APP_FORMAT_UNKNOWN;

    /* Special case: package.json */
    size_t len = strlen(filename);
    if (len >= 12 && str_equal_ci(filename + len - 12, "package.json"))
        return APP_FORMAT_NODE_PACKAGE;

    const char *ext = get_extension(filename);
    if (!ext)
        return APP_FORMAT_UNKNOWN;

    if (str_equal_ci(ext, ".java")) return APP_FORMAT_JAVA_SOURCE;
    if (str_equal_ci(ext, ".jar"))  return APP_FORMAT_JAVA_JAR;
    if (str_equal_ci(ext, ".js"))   return APP_FORMAT_NODE_SOURCE;

    return APP_FORMAT_UNKNOWN;
}

const char *format_name(app_format_t fmt) {
    switch (fmt) {
        case APP_FORMAT_JAVA_SOURCE:  return "Java source (.java)";
        case APP_FORMAT_JAVA_JAR:     return "Java archive (.jar)";
        case APP_FORMAT_NODE_SOURCE:  return "Node.js source (.js)";
        case APP_FORMAT_NODE_PACKAGE: return "Node.js package (package.json)";
        default:                      return "unknown";
    }
}

int is_java_format(app_format_t fmt) {
    return fmt == APP_FORMAT_JAVA_SOURCE || fmt == APP_FORMAT_JAVA_JAR;
}

int is_node_format(app_format_t fmt) {
    return fmt == APP_FORMAT_NODE_SOURCE || fmt == APP_FORMAT_NODE_PACKAGE;
}
