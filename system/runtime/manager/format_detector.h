#ifndef FORMAT_DETECTOR_H
#define FORMAT_DETECTOR_H

#include "minios_types.h"

/*
 * format_detector.h
 * Identifies the application format from a filename.
 *
 * Responsibility (per architecture): format_detector identifies application
 * formats. It does NOT launch anything.
 */

/* Detect format from filename extension (case-insensitive). */
app_format_t detect_format(const char *filename);

/* Human readable name for a format. */
const char *format_name(app_format_t fmt);

/* Convenience predicates. */
int is_java_format(app_format_t fmt);
int is_node_format(app_format_t fmt);

#endif /* FORMAT_DETECTOR_H */
