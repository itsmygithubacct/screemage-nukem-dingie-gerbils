#ifndef SG_SPRITES_H
#define SG_SPRITES_H

#include "sg_render.h"

/* Packed frame rectangles form a four-column grid. Actor feet share an
 * anchor across every atlas. Effect frames fill their cell. */
enum { SG_CELL = 160, SG_ATLAS_SIDE = 4 * SG_CELL, SG_FOOT_X = 80, SG_FOOT_Y = 144,
       SG_STANDING_HEIGHT = 96 };
unsigned sg_sprite_frame(const sg_puppet_pose *p);
void sg_draw_fighter(const struct sg_art *art, sr_canvas *c, const sg_view *v, float x, float y,
                     float scale, const sg_puppet_pose *p);
void sg_draw_effect(const struct sg_art *art, sr_canvas *c, const sg_view *v, unsigned frame,
                    float x, float y, float width, float height, bool flip, float alpha);
bool sg_sprite_preview(const char *dir);
#endif
