#ifndef SG_PATHS_H
#define SG_PATHS_H

#include <stdbool.h>
#include <stddef.h>

#define SG_DATA_ENV "SCREEMAGE_DATA_DIR"

/* Data root: $SCREEMAGE_DATA_DIR, else the source tree next to the
 * executable, else the installed share directory. */
bool sg_data_root(char *path, size_t capacity);
/* Resolve a relative data path; rejects absolute paths and dot components. */
bool sg_data_path(const char *relative, char *path, size_t capacity);

#endif
