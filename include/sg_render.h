#ifndef SG_RENDER_H
#define SG_RENDER_H

/* Drawing: artwork, the scaled view, animated sprite characters, stage
 * backgrounds, effects and the HUD. Everything draws in logical units
 * (SG_VIEW_W x SG_VIEW_H) mapped onto the canvas by an sg_view. */

#include "sg_game.h"
#include "soft_raster.h"

#include <stdbool.h>

enum {
    SG_ART_HERO0 = 0,         /* four hero portraits */
    SG_ART_BOSS_CHAD = 4,
    SG_ART_BOSS_SCRATCHMO,
    SG_ART_BOSS_VACUUBOT,
    SG_ART_BOSS_DOOMBALL,
    SG_ART_BOSS_FLUFFINGTON,
    SG_ART_MENTOR,
    SG_ART_GRUNT,
    SG_ART_TITLE,
    SG_ART_BACKDROP0,         /* four stage backdrops */
    SG_ART_INTRO0 = SG_ART_BACKDROP0 + 4,   /* four intro panels */
    SG_ART_ENDING = SG_ART_INTRO0 + 4,
    SG_ART_FIGHTER0,
    SG_ART_EFFECTS = SG_ART_FIGHTER0 + SG_HERO_COUNT + SG_K_COUNT - 1,
    SG_ART_LOOT, SG_ART_SPECIALS, SG_ART_BOSS_MOVES,
    SG_ART_COUNT
};

struct sg_art {
    sr_canvas img[SG_ART_COUNT];
    bool ok[SG_ART_COUNT];
    unsigned loaded, missing;
};

const char *sg_art_path(unsigned id);
bool sg_art_load(struct sg_art *art);
void sg_art_free(struct sg_art *art);

#define SG_CACHE_SLOTS 24

typedef struct sg_cache_slot {
    const sr_canvas *src;
    int w, h;
    uint8_t flip;
    sr_canvas img;
    unsigned used_frame;
} sg_cache_slot;

struct sg_renderer {
    const struct sg_art *art;
    sg_cache_slot cache[SG_CACHE_SLOTS];
    unsigned frame;
    float shake_scale;        /* screen shake setting, 0..1 */
    float flash_scale;        /* full-screen flash setting, 0..1 */
};

typedef struct sg_view {
    float k;                  /* pixels per unit */
    float ox, oy;             /* canvas pixel of logical (0,0) */
    int w, h;                 /* canvas size */
    float shake_x, shake_y;
} sg_view;

void sg_renderer_init(struct sg_renderer *r, const struct sg_art *art);
void sg_renderer_free(struct sg_renderer *r);
void sg_view_fit(sg_view *v, int w, int h);

/* Image of art id scaled to w x h pixels (cached); NULL if missing. */
const sr_canvas *sg_art_scaled(struct sg_renderer *r, unsigned id, int w, int h, bool flip);
/* Draws art id into the logical box (x,y,w,h), keeping aspect ("cover" crops). */
bool sg_draw_art(struct sg_renderer *r, sr_canvas *c, const sg_view *v, unsigned id, float x, float y, float w,
                 float h, float alpha, bool cover, bool flip);

/* Text in logical units; size is the cap height-ish in units. align: 0 left, 1 centre, 2 right. */
int sg_text_scale(const sg_view *v, float size);
float sg_text_width(const sg_view *v, const char *s, float size);
void sg_text(sr_canvas *c, const sg_view *v, float x, float y, const char *s, float size, uint32_t color, int align,
             float alpha);
/* Comic style: black outline and a drop shadow. */
void sg_text_bold(sr_canvas *c, const sg_view *v, float x, float y, const char *s, float size, uint32_t color, int align,
                  float alpha);
/* Big blocky logo letters with extrusion; wobble animates. */
void sg_text_logo(sr_canvas *c, const sg_view *v, float cx, float y, const char *s, float size, uint32_t top,
                  uint32_t bottom, double time, float wobble);

/* Logical-unit primitives. */
void sg_rect(sr_canvas *c, const sg_view *v, float x, float y, float w, float h, uint32_t color, float alpha);
void sg_panel(sr_canvas *c, const sg_view *v, float x, float y, float w, float h, uint32_t fill, uint32_t edge,
              float alpha);
void sg_circle(sr_canvas *c, const sg_view *v, float x, float y, float r, uint32_t color, float alpha);
void sg_line(sr_canvas *c, const sg_view *v, float x0, float y0, float x1, float y1, float w, uint32_t color,
             float alpha);
void sg_starburst(sr_canvas *c, const sg_view *v, float x, float y, float r0, float r1, int points, float spin,
                  uint32_t fill, uint32_t edge, float alpha);
void sg_halftone(sr_canvas *c, const sg_view *v, float x, float y, float w, float h, float spacing, uint32_t color,
                 float alpha, float time);

/* Puppet characters (src/puppet.c). Draws actor-like figure with feet at
 * logical (x, y) on screen; scale 1 = in-game size. */
typedef struct sg_puppet_pose {
    unsigned kind, hero, variant, state, move;
    int t, face;
    float anim, walk_phase, z;
    bool flash, dizzy;
    int hp;
} sg_puppet_pose;
void sg_draw_puppet(sr_canvas *c, const sg_view *v, float x, float y, float scale, const sg_puppet_pose *p);
void sg_pose_from_actor(sg_puppet_pose *p, const sg_actor *a);

/* World and HUD (src/render.c). */
void sg_draw_world(struct sg_renderer *r, sr_canvas *c, const sg_view *v, const sg_game *g, double time);
void sg_draw_hud(struct sg_renderer *r, sr_canvas *c, const sg_view *v, const sg_game *g, double time, bool hints);
void sg_draw_letterbox(sr_canvas *c, const sg_view *v, double time);
void sg_draw_stage_backdrop(struct sg_renderer *r, sr_canvas *c, const sg_view *v, unsigned stage, float cam_x,
                            double time, float elevator_y);
uint32_t sg_stage_accent(unsigned stage);

#endif
