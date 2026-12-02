#include "sg_paths.h"

#include "kilix_game_audio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef SG_DATA_DIR
#define SG_DATA_DIR "/usr/local/share/screemage-nukem-dingie-gerbils"
#endif

bool sg_data_root(char *path, size_t capacity)
{
    const char *env = getenv(SG_DATA_ENV);
    int n;
    if (path == NULL || capacity == 0u) return false;
    if (env != NULL && env[0] != '\0') {
        n = snprintf(path, capacity, "%s", env);
        return n > 0 && (size_t)n < capacity;
    }
    /* <exe>/.. holds assets/ in a build tree; installs use the share dir. */
    if (kilix_game_data_root_from_executable(NULL, "..", "../share/screemage-nukem-dingie-gerbils", path, capacity)) {
        char probe[4096];
        n = snprintf(probe, sizeof(probe), "%s/assets/art/PROVENANCE.md", path);
        if (n > 0 && (size_t)n < sizeof(probe)) {
            FILE *f = fopen(probe, "rb");
            if (f) { fclose(f); return true; }
        }
    }
    n = snprintf(path, capacity, "%s", SG_DATA_DIR);
    return n > 0 && (size_t)n < capacity;
}

bool sg_data_path(const char *relative, char *path, size_t capacity)
{
    char root[4096];
    int n;
    if (!kilix_game_data_path_is_safe(relative) || !sg_data_root(root, sizeof(root))) return false;
    n = snprintf(path, capacity, "%s/%s", root, relative);
    return n > 0 && (size_t)n < capacity;
}
