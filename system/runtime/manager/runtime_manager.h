#ifndef RUNTIME_MANAGER_H
#define RUNTIME_MANAGER_H

#include "minios_types.h"

/*
 * runtime_manager.h
 * Manages installed runtimes: detection, availability, lookup.
 *
 * Responsibility (per architecture): runtime_manager manages installed
 * runtimes. It does NOT detect formats and does NOT launch applications.
 */

/*
 * Initialise the runtime table.
 * Detects which runtimes are installed (java, node) by searching PATH.
 * Returns the number of runtimes registered (<= max_count).
 */
int runtime_init(runtime_t *runtimes, int max_count);

/* Find a runtime by name ("java" or "node"). Returns NULL if not registered. */
runtime_t *runtime_find(const char *name);

/* Return 1 if the named runtime is installed and usable. */
int runtime_is_available(const char *name);

/* Return the executable name for a runtime, or NULL. */
const char *runtime_executable(const char *name);

/* Re-scan PATH and refresh availability for all known runtimes. */
int runtime_detect_all(void);

#endif /* RUNTIME_MANAGER_H */
