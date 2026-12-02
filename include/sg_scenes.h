#ifndef SG_SCENES_H
#define SG_SCENES_H

/* Deterministic screenshots of every screen for docs and review. */

#include <stdbool.h>
#include <stdio.h>

unsigned sg_scene_count(void);
const char *sg_scene_name(unsigned index);
const char *sg_scene_description(unsigned index);
/* Renders scene to output (.png or .ppm); w/h 0 = 1600x900. */
bool sg_scene_render(const char *scene, const char *output, int w, int h, FILE *err);

#endif
