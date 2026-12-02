/* Screens and overlays: the cartoon intro, title, character select, stage
 * cards, ending, initials, pause/options/help/scores. Fills app->hits with
 * clickable rows as it draws. */
#include "sg_app.h"
#include "sg_render.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef SG_VERSION
#define SG_VERSION "dev"
#endif

#define INK 0x1b1124u
#define CREAM 0xfff4d0u
#define GLOW 0x7cff3au
#define GOLD 0xffd23fu
#define PINK 0xff5ec8u

/* ---- shared bits ------------------------------------------------------------- */

static void add_hit(sg_app *app, const sg_view *v, float x, float y, float w, float h, int row)
{
    sg_hit_rect *r;
    if (app->hit_count >= SG_MENU_MAX) return;
    r = &app->hits[app->hit_count++];
    r->x = (int)(v->ox + x * v->k);
    r->y = (int)(v->oy + y * v->k);
    r->w = (int)(w * v->k);
    r->h = (int)(h * v->k);
    r->row = row;
}

static float clamp01(float t) { return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t; }
static float ease_out(float t) { t = clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
static float back_out(float t)
{
    float c = 1.7f;
    t = clamp01(t) - 1.0f;
    return 1.0f + (c + 1.0f) * t * t * t + c * t * t;
}

static void fill(sr_canvas *c, const sg_view *v, uint32_t color, float alpha)
{
    sg_rect(c, v, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, color, alpha);
}

static void speed_lines(sr_canvas *c, const sg_view *v, float cx, float cy, uint32_t color, float alpha, double t)
{
    int i;
    for (i = 0; i < 28; ++i) {
        float a = (float)i * 0.2244f + (float)t * 0.15f, r0 = 70.0f + 30.0f * sinf((float)i * 1.7f + (float)t * 2.0f);
        float xs[3], ys[3];
        xs[0] = v->ox + (cx + cosf(a) * r0) * v->k;
        ys[0] = v->oy + (cy + sinf(a) * r0) * v->k;
        xs[1] = v->ox + (cx + cosf(a - 0.05f) * 420.0f) * v->k;
        ys[1] = v->oy + (cy + sinf(a - 0.05f) * 420.0f) * v->k;
        xs[2] = v->ox + (cx + cosf(a + 0.05f) * 420.0f) * v->k;
        ys[2] = v->oy + (cy + sinf(a + 0.05f) * 420.0f) * v->k;
        sr_fill_polygon_aa(c, xs, ys, 3, color, alpha);
    }
}

/* Classic yellow comic narration box. */
static void caption(sr_canvas *c, const sg_view *v, float x, float y, float w, const char *text, int chars, float size)
{
    char line[96];
    const char *p = text;
    float lh = size * 1.35f, yy;
    int lines = 0, shown = 0;
    /* measure */
    {
        const char *q = text;
        while (*q) {
            const char *e = strchr(q, '\n');
            lines++;
            if (!e) break;
            q = e + 1;
        }
    }
    sg_panel(c, v, x, y, w, lh * (float)lines + 10.0f, 0xffe86au, 0, 1.0f);
    yy = y + 6.0f;
    while (*p && shown < chars) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        size_t room = (size_t)(chars - shown);
        if (n > sizeof(line) - 1) n = sizeof(line) - 1;
        memcpy(line, p, n < room ? n : room);
        line[n < room ? n : room] = 0;
        sg_text(c, v, x + 7.0f, yy, line, size, INK, 0, 1.0f);
        shown += (int)n + 1;
        yy += lh;
        if (!e) break;
        p = e + 1;
    }
}

static void hint(sr_canvas *c, const sg_view *v, const char *s, float alpha)
{
    sg_text_bold(c, v, 240.0f, 255.0f, s, 7.5f, CREAM, 1, alpha);
}

/* Panned full-screen art: cached once at 8% over-size, then only translated. */
static void pan_art(sg_renderer *r, sr_canvas *c, const sg_view *v, unsigned id, float t, float dir, float alpha)
{
    float over = 1.08f, w = (float)SG_VIEW_W * over, h = (float)SG_VIEW_H * over;
    float dx = ((float)SG_VIEW_W - w) * (dir > 0 ? clamp01(t) : 1.0f - clamp01(t));
    float dy = ((float)SG_VIEW_H - h) * 0.5f * (1.0f + 0.6f * sinf(t * 2.0f));
    if (!sg_draw_art(r, c, v, id, dx, dy, w, h, alpha, true, false)) {
        fill(c, v, 0x2a1d3eu, alpha);
        sg_halftone(c, v, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, 9.0f, 0x3a2a54u, alpha, t);
    }
}

static void stars_bg(sr_canvas *c, const sg_view *v, uint32_t base, uint32_t dots, double t)
{
    fill(c, v, base, 1.0f);
    sg_halftone(c, v, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, 10.0f, dots, 0.55f, (float)t);
}

/* "SCREEMAGE NUKEM / DINGIE GERBILS" */
static void logo(sr_canvas *c, const sg_view *v, float y, float scale, double t)
{
    float glow = 0.18f + 0.08f * (float)sin(t * 3.0);
    sr_fill_ellipse(c, v->ox + 240.0f * v->k, v->oy + (y + 34.0f * scale) * v->k, 220.0f * scale * v->k,
                    46.0f * scale * v->k, GLOW, glow);
    sg_text_logo(c, v, 240.0f, y, "SCREEMAGE NUKEM", 21.0f * scale, 0xfff36au, 0xff8a2au, t, 1.5f);
    sg_text_logo(c, v, 240.0f, y + 26.0f * scale, "DINGIE GERBILS", 27.0f * scale, 0xc8ff6au, 0x22b04au, t + 1.0, 2.0f);
}

static void menu_rows(sg_app *app, sr_canvas *c, const sg_view *v, float cx, float y, float w, float pitch,
                      const char *const *rows, int n, int sel, float size, uint32_t accent)
{
    int i;
    for (i = 0; i < n; ++i) {
        float ry = y + (float)i * pitch;
        bool on = i == sel;
        if (on) {
            float wob = (float)sin(app->time * 8.0) * 2.0f;
            sg_rect(c, v, cx - w * 0.5f, ry - 2.0f, w, pitch - 1.0f, accent, 0.25f);
            sg_starburst(c, v, cx - w * 0.5f + 6.0f + wob, ry + pitch * 0.4f, 2.0f, 5.0f, 5, (float)app->time * 3.0f, accent, INK, 1.0f);
            sg_starburst(c, v, cx + w * 0.5f - 6.0f - wob, ry + pitch * 0.4f, 2.0f, 5.0f, 5, -(float)app->time * 3.0f, accent, INK, 1.0f);
        }
        sg_text_bold(c, v, cx, ry, rows[i], size, on ? accent : CREAM, 1, 1.0f);
        add_hit(app, v, cx - w * 0.5f, ry - 2.0f, w, pitch, i);
    }
}

/* ---- intro cartoon --------------------------------------------------------------- */

typedef struct beat {
    int kind;                 /* 0 panel, 1 roll call, 2 villain, 3 chant */
    unsigned art;
    int ticks;
    const char *text;
} beat;

static const beat beats[] = {
    {0, SG_ART_INTRO0 + 0, 330, "ONE NIGHT AT THE PET-O-RAMA,\nFOUR PERFECTLY ORDINARY GERBILS\nWERE SNOOZING IN CAGE NUMBER 9..."},
    {0, SG_ART_INTRO0 + 1, 330, "...WHEN A NUKEM GLOW SODA TRUCK\nTOOK THE CORNER WAY TOO FAST.\nSPLOOSH!"},
    {0, SG_ART_INTRO0 + 2, 330, "ONE GULP OF GLOWING GREEN FIZZ LATER,\nTHEY WERE ANYTHING BUT ORDINARY!"},
    {0, SG_ART_INTRO0 + 3, 360, "DEEP IN A STORM DRAIN UNDER THE STRIP MALL,\nWISE MASTER BLORP (A LAVA LAMP)\nTAUGHT THEM THE WAY OF THE SNACK."},
    {1, 0, 4 * 95, NULL},
    {3, 0, 260, NULL},
    {2, 0, 330, "BUT EMPEROR FLUFFINGTON WANTS\nEVERY CHEESE PUFF IN TOWN FOR HIMSELF!"},
};
#define BEAT_COUNT ((int)(sizeof(beats) / sizeof(beats[0])))

int sg_intro_ticks(void)
{
    int i, t = 0;
    for (i = 0; i < BEAT_COUNT; ++i) t += beats[i].ticks;
    return t;
}

static void roll_call(sg_renderer *r, sr_canvas *c, const sg_view *v, int t, double time)
{
    int hero = t / 95, lt = t % 95;
    const sg_hero_def *h;
    float in, x;
    char buf[64];
    if (hero > 3) hero = 3;
    h = sg_hero_info((unsigned)hero);
    stars_bg(c, v, h->color_dark, h->color, time);
    speed_lines(c, v, 150.0f, 135.0f, 0xffffffu, 0.12f, time);
    in = back_out((float)lt / 22.0f);
    x = -220.0f + in * 250.0f;
    sg_circle(c, v, x + 110.0f, 140.0f, 105.0f, INK, 0.35f);
    sg_draw_art(r, c, v, SG_ART_HERO0 + (unsigned)hero, x, 20.0f, 230.0f, 230.0f, 1.0f, false, false);
    {
        float tx = 290.0f + (1.0f - ease_out((float)(lt - 8) / 18.0f)) * 260.0f;
        sg_text_logo(c, v, tx + 80.0f, 62.0f, h->name, 40.0f, 0xffffffu, h->color, time, 1.5f);
        sg_text_bold(c, v, tx + 80.0f, 112.0f, h->title, 11.0f, GOLD, 1, 1.0f);
        snprintf(buf, sizeof(buf), "WIELDS: %s", h->weapon);
        sg_text_bold(c, v, tx + 80.0f, 134.0f, buf, 8.0f, CREAM, 1, 1.0f);
        snprintf(buf, sizeof(buf), "SPECIAL: %s", h->special);
        sg_text_bold(c, v, tx + 80.0f, 148.0f, buf, 8.0f, GLOW, 1, 1.0f);
        if (lt > 30) {
            snprintf(buf, sizeof(buf), "\"%s\"", h->quote);
            sg_text_bold(c, v, tx + 80.0f, 176.0f, buf, 8.0f, 0xffffffu, 1, clamp01((float)(lt - 30) / 10.0f));
        }
    }
}

static void chant(sg_renderer *r, sr_canvas *c, const sg_view *v, int t, double time)
{
    static const char *const words[4] = {"SCREEMAGE!", "NUKEM!", "DINGIE!", "GERBILS!"};
    int i;
    stars_bg(c, v, 0x1e1036u, 0x3a2266u, time);
    speed_lines(c, v, 240.0f, 150.0f, GLOW, 0.10f, time);
    for (i = 0; i < 4; ++i) {
        float st = (float)(t - i * 26);
        float y = 270.0f - 130.0f * back_out(st / 20.0f);
        if (st < 0.0f) continue;
        sg_draw_art(r, c, v, SG_ART_HERO0 + (unsigned)i, 8.0f + (float)i * 118.0f, y, 112.0f, 112.0f, 1.0f, false, false);
    }
    for (i = 0; i < 4; ++i) {
        float st = (float)(t - 20 - i * 26);
        const sg_hero_def *h = sg_hero_info((unsigned)i);
        float pop;
        if (st < 0.0f) continue;
        pop = back_out(st / 12.0f);
        sg_starburst(c, v, 64.0f + (float)i * 118.0f, 70.0f + (float)(i % 2) * 22.0f, 26.0f * pop, 44.0f * pop, 12,
                     (float)time * 0.5f + (float)i, h->color, INK, 1.0f);
        sg_text_bold(c, v, 64.0f + (float)i * 118.0f, 64.0f + (float)(i % 2) * 22.0f, words[i], 10.0f * pop, 0xffffffu, 1, 1.0f);
    }
    if (t > 150) {
        float a = clamp01((float)(t - 150) / 20.0f);
        fill(c, v, INK, 0.55f * a);
        logo(c, v, 90.0f, 1.0f + 0.1f * (1.0f - a), time);
    }
}

static void villain(sg_renderer *r, sr_canvas *c, const sg_view *v, int t, double time, const char *text)
{
    float in = back_out((float)t / 30.0f);
    stars_bg(c, v, 0x2a0a2eu, 0x5a1a5au, time);
    speed_lines(c, v, 330.0f, 130.0f, 0xffd23fu, 0.08f, time);
    sg_draw_art(r, c, v, SG_ART_BOSS_DOOMBALL, -40.0f + 60.0f * in, 40.0f + 6.0f * (float)sin(time * 2.0), 170.0f, 170.0f, 1.0f, false, false);
    sg_draw_art(r, c, v, SG_ART_BOSS_FLUFFINGTON, 440.0f - 230.0f * in, 6.0f, 260.0f, 260.0f, 1.0f, false, false);
    if (t > 40) caption(c, v, 20.0f, 200.0f, 300.0f, text, (t - 40) * 2, 9.0f);
    if (t > 200) {
        float a = clamp01((float)(t - 200) / 15.0f);
        sg_text_bold(c, v, 170.0f, 18.0f, "ONLY THE GERBILS CAN STOP HIM!", 11.0f, GLOW, 1, a);
    }
}

static void draw_intro(sg_app *app, sg_renderer *r, sr_canvas *c, const sg_view *v)
{
    int t = app->screen_t, i = 0, lt;
    float fade;
    while (i < BEAT_COUNT - 1 && t >= beats[i].ticks) {
        t -= beats[i].ticks;
        ++i;
    }
    lt = t;
    switch (beats[i].kind) {
    case 0:
        pan_art(r, c, v, beats[i].art, (float)lt / (float)beats[i].ticks, (i & 1) ? -1.0f : 1.0f, 1.0f);
        if (lt > 25) caption(c, v, 12.0f, 10.0f, 290.0f, beats[i].text, (lt - 25) * 2, 9.0f);
        if (i == 1 && lt > 200) {
            float pop = back_out((float)(lt - 200) / 14.0f);
            sg_starburst(c, v, 360.0f, 190.0f, 34.0f * pop, 60.0f * pop, 14, 0.2f, GLOW, INK, 1.0f);
            sg_text_bold(c, v, 360.0f, 180.0f, "SPLOOSH!", 14.0f * pop, INK, 1, 1.0f);
        }
        break;
    case 1: roll_call(r, c, v, lt, app->time); break;
    case 3: chant(r, c, v, lt, app->time); break;
    default: villain(r, c, v, lt, app->time, beats[i].text); break;
    }
    fade = 1.0f - clamp01((float)lt / 12.0f);
    if (beats[i].ticks - lt < 12) fade = 1.0f - (float)(beats[i].ticks - lt) / 12.0f;
    if (fade > 0.0f) fill(c, v, 0x000000u, fade);
    if (app->screen_t > 30) sg_text(c, v, 474.0f, 258.0f, "ENTER: SKIP", 7.5f, CREAM, 2, 0.7f);
}

/* ---- title ------------------------------------------------------------------------ */

static void title_bg(sg_renderer *r, sr_canvas *c, const sg_view *v, double t, float dim)
{
    if (!sg_draw_art(r, c, v, SG_ART_TITLE, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, 1.0f, true, false))
        stars_bg(c, v, 0x1c1440u, 0x2c2060u, t);
    /* drain glow pulse */
    sr_fill_ellipse(c, v->ox + 240.0f * v->k, v->oy + 238.0f * v->k, 70.0f * v->k, 18.0f * v->k, GLOW,
                    0.10f + 0.06f * (float)sin(t * 2.5));
    if (dim > 0.0f) fill(c, v, INK, dim);
}

static const char *const title_rows[6] = {"STORY", "HORDE MODE", "OPTIONS", "HOW TO PLAY", "HIGH SCORES", "QUIT"};

static void draw_title(sg_app *app, sg_renderer *r, sr_canvas *c, const sg_view *v)
{
    double t = app->time;
    float in = ease_out((float)app->screen_t / 30.0f);
    char buf[64];
    int i;
    title_bg(r, c, v, t, 0.15f);
    /* heroes flank the menu */
    for (i = 0; i < 4; ++i) {
        float bob = 2.0f * (float)sin(t * 2.0 + i * 1.3);
        float x = i < 2 ? -30.0f + (float)i * 70.0f : 290.0f + (float)(i - 2) * 70.0f;
        float slide = (1.0f - in) * (i < 2 ? -160.0f : 160.0f);
        sg_draw_art(r, c, v, SG_ART_HERO0 + (unsigned)(i < 2 ? i : 5 - i), x + slide, 108.0f + bob + (float)((i == 0 || i == 3) ? 8 : 0),
                    150.0f, 150.0f, 1.0f, false, i >= 2);
    }
    logo(c, v, 12.0f - (1.0f - in) * 60.0f, 1.0f, t);
    sg_panel(c, v, 170.0f, 112.0f, 140.0f, 104.0f, 0x231636u, GLOW, 0.92f);
    menu_rows(app, c, v, 240.0f, 119.0f, 132.0f, 16.0f, title_rows, 6, app->menu_row, 9.0f, GLOW);
    snprintf(buf, sizeof(buf), "HI %06u", app->save.story.entries[0].score);
    sg_text_bold(c, v, 240.0f, 84.0f, buf, 8.0f, GOLD, 1, 1.0f);
    if (app->overlay == SG_OVERLAY_NONE) hint(c, v, "ARROWS/MOUSE: CHOOSE   ENTER: GO   2: TWO PLAYERS   F1: HELP", 0.85f);
    sg_text(c, v, 474.0f, 4.0f, "v" SG_VERSION, 7.0f, CREAM, 2, 0.5f);
}

/* ---- showcase (attract) -------------------------------------------------------------- */

static void score_table(sg_app *app, sr_canvas *c, const sg_view *v, float x, float y, int tab, int highlight)
{
    const sg_score_table *t = tab ? &app->save.horde : &app->save.story;
    char buf[64];
    int i;
    sg_text_bold(c, v, x + 12.0f, y, "RANK", 7.5f, GOLD, 0, 1.0f);
    sg_text_bold(c, v, x + 58.0f, y, "NAME", 7.5f, GOLD, 0, 1.0f);
    sg_text_bold(c, v, x + 196.0f, y, "SCORE", 7.5f, GOLD, 2, 1.0f);
    sg_text_bold(c, v, x + 210.0f, y, "HERO", 7.5f, GOLD, 0, 1.0f);
    sg_text_bold(c, v, x + 300.0f, y, tab ? "WAVE" : "STAGE", 7.5f, GOLD, 0, 1.0f);
    for (i = 0; i < SG_SCORE_ENTRIES; ++i) {
        const sg_score_entry *e = &t->entries[i];
        float ry = y + 14.0f + (float)i * 13.0f;
        bool hl = i == highlight && (int)(app->time * 4.0) % 2 == 0;
        uint32_t col = hl ? GLOW : i == 0 ? 0xffffffu : CREAM;
        if (i % 2 == 0) sg_rect(c, v, x + 4.0f, ry - 2.0f, 352.0f, 13.0f, 0xffffffu, 0.05f);
        if (i == highlight) sg_rect(c, v, x + 4.0f, ry - 2.0f, 352.0f, 13.0f, GLOW, 0.18f);
        snprintf(buf, sizeof(buf), "%2d", i + 1);
        sg_text(c, v, x + 12.0f, ry, buf, 8.0f, col, 0, 1.0f);
        snprintf(buf, sizeof(buf), "%.3s", e->name);
        sg_text(c, v, x + 58.0f, ry, buf, 8.0f, col, 0, 1.0f);
        snprintf(buf, sizeof(buf), "%u", e->score);
        sg_text(c, v, x + 196.0f, ry, buf, 8.0f, col, 2, 1.0f);
        sg_text(c, v, x + 210.0f, ry, sg_hero_info(e->hero % 4u)->name, 8.0f, sg_hero_info(e->hero % 4u)->color, 0, 1.0f);
        snprintf(buf, sizeof(buf), "%u%s", (unsigned)e->stage, e->players > 1 ? " 2P" : "");
        sg_text(c, v, x + 300.0f, ry, buf, 8.0f, col, 0, 1.0f);
    }
}

static void draw_showcase(sg_app *app, sg_renderer *r, sr_canvas *c, const sg_view *v)
{
    int tab = app->screen_t >= 360 ? 1 : 0;
    title_bg(r, c, v, app->time, 0.6f);
    sg_text_logo(c, v, 240.0f, 12.0f, tab ? "HORDE LEGENDS" : "STORY LEGENDS", 22.0f, 0xfff36au, 0xff8a2au, app->time, 1.5f);
    sg_panel(c, v, 60.0f, 48.0f, 360.0f, 160.0f, 0x231636u, GOLD, 0.92f);
    score_table(app, c, v, 60.0f, 56.0f, tab, -1);
    hint(c, v, "PRESS ANY KEY", 0.6f + 0.4f * (float)sin(app->time * 5.0));
}

/* ---- select ------------------------------------------------------------------------------ */

static void stat_pips(sr_canvas *c, const sg_view *v, float x, float y, const char *label, int n, uint32_t col)
{
    int i;
    sg_text(c, v, x, y, label, 7.0f, CREAM, 0, 0.9f);
    for (i = 0; i < 5; ++i) {
        sg_rect(c, v, x + 44.0f + (float)i * 9.0f, y + 1.0f, 7.0f, 5.0f, INK, 1.0f);
        if (i < n) sg_rect(c, v, x + 45.0f + (float)i * 9.0f, y + 2.0f, 5.0f, 3.0f, col, 1.0f);
    }
}

static void draw_select(sg_app *app, sg_renderer *r, sr_canvas *c, const sg_view *v)
{
    double t = app->time;
    int i, p;
    char buf[96];
    const sg_hero_def *focus = sg_hero_info((unsigned)app->cursor[0]);
    stars_bg(c, v, sr_mix(focus->color_dark, 0x140c24u, 0.6f), sr_mix(focus->color, 0x140c24u, 0.5f), t);
    speed_lines(c, v, 240.0f, 300.0f, focus->color, 0.06f, t);
    sg_text_logo(c, v, 240.0f, 6.0f, "PICK YOUR GERBIL", 20.0f, 0xfff36au, 0xff8a2au, t, 1.0f);
    sg_text_bold(c, v, 240.0f, 31.0f, app->mode == SG_MODE_HORDE ? "HORDE MODE" : "STORY MODE", 8.0f, GLOW, 1, 1.0f);
    for (i = 0; i < SG_HERO_COUNT; ++i) {
        const sg_hero_def *h = sg_hero_info((unsigned)i);
        float x = 10.0f + (float)i * 117.0f, y = 46.0f, w = 109.0f, hgt = 172.0f;
        bool on0 = app->cursor[0] == i, on1 = app->p2_joined && app->cursor[1] == i;
        bool lock0 = on0 && app->locked[0], lock1 = on1 && app->locked[1];
        float lift = (on0 || on1) ? -4.0f - 1.5f * (float)sin(t * 4.0) : 0.0f;
        sg_panel(c, v, x, y + lift, w, hgt, sr_mix(h->color_dark, 0x1a1030u, 0.45f), (on0 || on1) ? 0xffffffu : h->color, 1.0f);
        sg_halftone(c, v, x + 3.0f, y + lift + 3.0f, w - 6.0f, 100.0f, 6.0f, h->color, 0.35f, (float)t);
        sg_draw_art(r, c, v, SG_ART_HERO0 + (unsigned)i, x + 2.0f, y + lift + 2.0f, w - 4.0f, 104.0f, 1.0f, false, false);
        sg_text_bold(c, v, x + w * 0.5f, y + lift + 104.0f, h->name, 11.0f, h->color, 1, 1.0f);
        sg_text(c, v, x + w * 0.5f, y + lift + 119.0f, h->title, 7.0f, CREAM, 1, 0.9f);
        stat_pips(c, v, x + 6.0f, y + lift + 131.0f, "POWER", h->stat_power, h->color);
        stat_pips(c, v, x + 6.0f, y + lift + 140.0f, "SPEED", h->stat_speed, h->color);
        stat_pips(c, v, x + 6.0f, y + lift + 149.0f, "REACH", h->stat_reach, h->color);
        stat_pips(c, v, x + 6.0f, y + lift + 158.0f, "GRIP", h->stat_grip, h->color);
        add_hit(app, v, x, y, w, hgt, i);
        for (p = 0; p < 2; ++p) {
            bool on = p == 0 ? on0 : on1, lk = p == 0 ? lock0 : lock1;
            uint32_t pc = p == 0 ? 0xff4a6au : 0x4ab8ffu;
            float tx = p == 0 ? x + 4.0f : x + w - 26.0f;
            if (!on) continue;
            sr_stroke_round_rect(c, v->ox + (x - 2.0f) * v->k, v->oy + (y + lift - 2.0f) * v->k, (w + 4.0f) * v->k,
                                 (hgt + 4.0f) * v->k, 4.0f * v->k, 2.0f * v->k, pc, 1.0f);
            sg_panel(c, v, tx, y + lift - 9.0f, 22.0f, 12.0f, pc, 0, 1.0f);
            sg_text_bold(c, v, tx + 11.0f, y + lift - 8.0f, p == 0 ? "1P" : "2P", 7.5f, 0xffffffu, 1, 1.0f);
            if (lk) {
                float pop = back_out((float)app->screen_t / 10.0f);
                sg_starburst(c, v, x + w * 0.5f, y + lift + 64.0f + (float)p * 20.0f, 18.0f * pop, 30.0f * pop, 10,
                             (float)t, pc, INK, 0.95f);
                sg_text_bold(c, v, x + w * 0.5f, y + lift + 58.0f + (float)p * 20.0f, "READY!", 9.0f * pop, 0xffffffu, 1, 1.0f);
            }
        }
    }
    /* special + quote for whoever is choosing */
    {
        int who = (app->p2_joined && app->locked[0] && !app->locked[1]) ? 1 : 0;
        const sg_hero_def *h = sg_hero_info((unsigned)app->cursor[who]);
        snprintf(buf, sizeof(buf), "SPECIAL: %s   -   \"%s\"", h->special, h->quote);
        sg_text_bold(c, v, 240.0f, 226.0f, buf, 7.5f, h->color, 1, 1.0f);
    }
    if (!app->p2_joined) {
        hint(c, v, "ARROWS: CHOOSE   ENTER/J: READY   ESC: BACK", 0.9f);
        sg_text_bold(c, v, 240.0f, 240.0f, "PLAYER 2: PRESS 2 TO JOIN", 8.0f, 0x4ab8ffu, 1,
                     0.55f + 0.45f * (float)sin(t * 5.0));
    } else {
        hint(c, v, "1P: A/D + F READY, G UNDO      2P: ARROWS + J READY, K UNDO", 0.9f);
        sg_text_bold(c, v, 240.0f, 240.0f, "TWO PLAYER CO-OP!", 8.0f, GLOW, 1, 1.0f);
    }
}

/* ---- stage select and cards ------------------------------------------------------------------ */

static void draw_stagesel(sg_app *app, sg_renderer *r, sr_canvas *c, const sg_view *v)
{
    int i;
    char buf[64];
    stars_bg(c, v, 0x1a1030u, 0x2e2050u, app->time);
    sg_text_logo(c, v, 240.0f, 6.0f, "PICK A STAGE", 20.0f, 0xfff36au, 0xff8a2au, app->time, 1.0f);
    sg_panel(c, v, 60.0f, 36.0f, 360.0f, 150.0f, INK, sg_stage_accent((unsigned)app->stagesel), 1.0f);
    sg_draw_art(r, c, v, SG_ART_BACKDROP0 + (unsigned)app->stagesel, 62.0f, 38.0f, 356.0f, 146.0f, 1.0f, true, false);
    snprintf(buf, sizeof(buf), "STAGE %d", app->stagesel + 1);
    sg_text_bold(c, v, 240.0f, 150.0f, buf, 9.0f, sg_stage_accent((unsigned)app->stagesel), 1, 1.0f);
    sg_text_bold(c, v, 240.0f, 162.0f, sg_stage_name((unsigned)app->stagesel), 12.0f, 0xffffffu, 1, 1.0f);
    for (i = 0; i < 4; ++i) {
        float x = 60.0f + (float)i * 92.0f, y = 196.0f;
        bool open = i < app->save.unlocked, on = i == app->stagesel;
        sg_panel(c, v, x, y, 84.0f, 44.0f, INK, on ? 0xffffffu : 0x5a4a7au, 1.0f);
        if (open) sg_draw_art(r, c, v, SG_ART_BACKDROP0 + (unsigned)i, x + 1.0f, y + 1.0f, 82.0f, 42.0f, on ? 1.0f : 0.55f, true, false);
        else sg_text_bold(c, v, x + 42.0f, y + 14.0f, "LOCKED", 8.0f, 0x7a6a9au, 1, 1.0f);
        snprintf(buf, sizeof(buf), "%d", i + 1);
        sg_text_bold(c, v, x + 6.0f, y + 3.0f, buf, 9.0f, open ? GOLD : 0x7a6a9au, 0, 1.0f);
        if (open) add_hit(app, v, x, y, 84.0f, 44.0f, i);
    }
    hint(c, v, "LEFT/RIGHT: STAGE   ENTER: GO!   ESC: BACK", 0.9f);
}

static void draw_card(sg_app *app, sg_renderer *r, sr_canvas *c, const sg_view *v)
{
    int t = app->screen_t;
    bool horde = app->game.mode == SG_MODE_HORDE;
    unsigned st = horde ? 0u : (unsigned)app->card_stage;
    static const unsigned boss_art[4] = {SG_ART_BOSS_CHAD, SG_ART_BOSS_SCRATCHMO, SG_ART_BOSS_VACUUBOT, SG_ART_BOSS_FLUFFINGTON};
    float in = back_out((float)t / 22.0f), bin = back_out((float)(t - 24) / 22.0f);
    char buf[64];
    if (!sg_draw_art(r, c, v, SG_ART_BACKDROP0 + st, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, 1.0f, true, false))
        stars_bg(c, v, 0x1a1030u, 0x2e2050u, app->time);
    fill(c, v, INK, 0.55f);
    speed_lines(c, v, 120.0f, 135.0f, sg_stage_accent(st), 0.10f, app->time);
    {
        float px[4], py[4];
        px[0] = v->ox + (-20.0f + (1.0f - in) * -300.0f) * v->k; py[0] = v->oy + 70.0f * v->k;
        px[1] = v->ox + (320.0f + (1.0f - in) * -300.0f) * v->k; py[1] = v->oy + 58.0f * v->k;
        px[2] = v->ox + (300.0f + (1.0f - in) * -300.0f) * v->k; py[2] = v->oy + 170.0f * v->k;
        px[3] = v->ox + (-20.0f + (1.0f - in) * -300.0f) * v->k; py[3] = v->oy + 182.0f * v->k;
        sr_fill_polygon_aa(c, px, py, 4, INK, 0.92f);
    }
    if (horde) {
        sg_text_logo(c, v, 150.0f - (1.0f - in) * 300.0f, 78.0f, "HORDE MODE", 30.0f, GLOW, 0x22b04au, app->time, 1.5f);
        sg_text_bold(c, v, 150.0f - (1.0f - in) * 300.0f, 122.0f, "THE FUZZ BRIGADE NEVER STOPS.", 9.0f, 0xffffffu, 1, 1.0f);
        sg_text_bold(c, v, 150.0f - (1.0f - in) * 300.0f, 138.0f, "HOW MANY WAVES CAN YOU LAST?", 9.0f, GOLD, 1, 1.0f);
        sg_draw_art(r, c, v, SG_ART_GRUNT, 480.0f - 200.0f * bin, 40.0f, 210.0f, 210.0f, 1.0f, false, false);
    } else {
        snprintf(buf, sizeof(buf), "STAGE %u", st + 1u);
        sg_text_logo(c, v, 140.0f - (1.0f - in) * 300.0f, 74.0f, buf, 30.0f, 0xfff36au, 0xff8a2au, app->time, 1.5f);
        sg_text_bold(c, v, 140.0f - (1.0f - in) * 300.0f, 116.0f, sg_stage_name(st), 11.0f, sg_stage_accent(st), 1, 1.0f);
        sg_text(c, v, 140.0f - (1.0f - in) * 300.0f, 136.0f, sg_stage_subtitle(st), 7.5f, CREAM, 1, 1.0f);
        if (t > 24) {
            sg_draw_art(r, c, v, boss_art[st % 4u], 480.0f - 200.0f * bin, 30.0f, 220.0f, 220.0f, 1.0f, false, false);
            sg_panel(c, v, 300.0f + (1.0f - bin) * 200.0f, 226.0f, 170.0f, 22.0f, 0x3a0a14u, GOLD, 1.0f);
            snprintf(buf, sizeof(buf), "BOSS: %s", st == 3u ? "EMPEROR FLUFFINGTON" : sg_enemy_info(sg_stage_info(st)->boss)->name);
            sg_text_bold(c, v, 385.0f + (1.0f - bin) * 200.0f, 232.0f, buf, 7.5f, GOLD, 1, 1.0f);
        }
    }
    if (t > 140) fill(c, v, 0x000000u, clamp01((float)(t - 140) / 30.0f));
}

/* ---- ending --------------------------------------------------------------------------------- */

static void draw_ending(sg_app *app, sg_renderer *r, sr_canvas *c, const sg_view *v)
{
    static const char *const lines[5] = {
        "THE DOOM BALL ROLLED AWAY IN A\nPUFF OF SMOKE AND HAMSTER EMBARRASSMENT.",
        "THE CHEESE PUFFS OF THE STRIP MALL\nWERE SAFE ONCE MORE.",
        "MASTER BLORP GLOWED WITH PRIDE.\n(HE ALWAYS GLOWS. BUT THIS TIME, EXTRA.)",
        "AND THE FUZZ BRIGADE? THEY GOT\nPART-TIME JOBS AT THE ROLLER RINK.",
        "SCREEMAGE! NUKEM! DINGIE! GERBILS!\nTHANKS FOR PLAYING!",
    };
    int t = app->screen_t, idx = t / 260;
    char buf[64];
    if (idx > 4) idx = 4;
    pan_art(r, c, v, SG_ART_ENDING, (float)t / 1500.0f, 1.0f, 1.0f);
    caption(c, v, 12.0f, 10.0f, 300.0f, lines[idx], (t - idx * 260) * 2, 9.0f);
    if (idx == 4) {
        unsigned p;
        sg_panel(c, v, 150.0f, 180.0f, 180.0f, 60.0f, INK, GOLD, 0.9f);
        for (p = 0; p < SG_MAX_PLAYERS; ++p) {
            const sg_player *pl = &app->game.players[p];
            if (!pl->joined) continue;
            snprintf(buf, sizeof(buf), "%s  %u", sg_hero_info(pl->hero)->name, pl->score);
            sg_text_bold(c, v, 240.0f, 188.0f + (float)p * 14.0f, buf, 8.0f, sg_hero_info(pl->hero)->color, 1, 1.0f);
        }
        snprintf(buf, sizeof(buf), "%u WINS SO FAR", (unsigned)app->save.wins);
        sg_text(c, v, 240.0f, 222.0f, buf, 7.5f, CREAM, 1, 1.0f);
    }
    if (t < 20) fill(c, v, 0xffffffu, 1.0f - (float)t / 20.0f);
}

/* ---- initials ------------------------------------------------------------------------------- */

static void draw_initials(sg_app *app, sg_renderer *r, sr_canvas *c, const sg_view *v)
{
    const sg_player *pl = &app->game.players[app->initials_player];
    const sg_hero_def *h = sg_hero_info(pl->hero);
    char buf[64];
    int i;
    title_bg(r, c, v, app->time, 0.65f);
    sg_draw_art(r, c, v, SG_ART_HERO0 + pl->hero, 10.0f, 60.0f, 190.0f, 190.0f, 1.0f, false, false);
    sg_text_logo(c, v, 240.0f, 10.0f, "NEW HIGH SCORE!", 24.0f, 0xfff36au, 0xff8a2au, app->time, 2.0f);
    snprintf(buf, sizeof(buf), "PLAYER %d  -  %s  -  %u", app->initials_player + 1, h->name, pl->score);
    sg_text_bold(c, v, 240.0f, 48.0f, buf, 9.0f, h->color, 1, 1.0f);
    sg_text_bold(c, v, 330.0f, 78.0f, "ENTER YOUR INITIALS", 9.0f, CREAM, 1, 1.0f);
    for (i = 0; i < 3; ++i) {
        float x = 276.0f + (float)i * 38.0f, y = 98.0f;
        char ch[2] = {app->initials[i], 0};
        bool on = i == app->initials_pos;
        sg_panel(c, v, x, y, 32.0f, 42.0f, on ? 0x2e4a1eu : 0x231636u, on ? GLOW : 0x5a4a7au, 1.0f);
        sg_text_bold(c, v, x + 16.0f, y + 8.0f, ch, 22.0f, on ? GLOW : 0xffffffu, 1, 1.0f);
        if (on) {
            float b = 2.0f * (float)sin(app->time * 6.0);
            sg_text_bold(c, v, x + 16.0f, y - 12.0f - b, "^", 8.0f, GLOW, 1, 1.0f);
            sg_text_bold(c, v, x + 16.0f, y + 44.0f + b, "v", 8.0f, GLOW, 1, 1.0f);
        }
    }
    hint(c, v, "TYPE LETTERS, OR UP/DOWN + LEFT/RIGHT   ENTER: OK", 0.9f);
}

/* ---- overlays ------------------------------------------------------------------------------- */

static void dim(sr_canvas *c, const sg_view *v) { fill(c, v, 0x0c0618u, 0.62f); }

static void draw_pause(sg_app *app, sr_canvas *c, const sg_view *v)
{
    static const char *const rows[4] = {"RESUME", "OPTIONS", "HOW TO PLAY", "QUIT TO TITLE"};
    dim(c, v);
    sg_panel(c, v, 160.0f, 58.0f, 160.0f, 122.0f, 0x231636u, GLOW, 0.96f);
    sg_text_logo(c, v, 240.0f, 66.0f, "PAUSED", 20.0f, 0xfff36au, 0xff8a2au, app->time, 1.0f);
    menu_rows(app, c, v, 240.0f, 100.0f, 150.0f, 18.0f, rows, 4, app->pause_row, 9.0f, GLOW);
    hint(c, v, "ESC/P: RESUME   ARROWS + ENTER: CHOOSE", 0.9f);
}

static void draw_options(sg_app *app, sr_canvas *c, const sg_view *v)
{
    static const char *const labels[9] = {"DIFFICULTY", "MASTER VOLUME", "MUSIC", "EFFECTS", "SCREEN SHAKE",
                                          "FLASHES", "CONTROL HINTS", "RENDERER", "BACK"};
    static const char *const shake[3] = {"OFF", "LOW", "FULL"};
    static const char *const rend[3] = {"AUTO", "GPU WINDOW", "TERMINAL"};
    const sg_settings *s = &app->settings;
    char val[32];
    int i;
    dim(c, v);
    sg_panel(c, v, 100.0f, 24.0f, 280.0f, 214.0f, 0x231636u, GLOW, 0.97f);
    sg_text_logo(c, v, 240.0f, 30.0f, "OPTIONS", 18.0f, 0xfff36au, 0xff8a2au, app->time, 1.0f);
    for (i = 0; i < 9; ++i) {
        float y = 60.0f + (float)i * 18.0f;
        bool on = i == app->options_row;
        val[0] = 0;
        switch (i) {
        case 0: snprintf(val, sizeof(val), "%s", sg_difficulty_name(s->difficulty)); break;
        case 1: snprintf(val, sizeof(val), "%d", s->master); break;
        case 2: snprintf(val, sizeof(val), "%d", s->music); break;
        case 3: snprintf(val, sizeof(val), "%d", s->sfx); break;
        case 4: snprintf(val, sizeof(val), "%s", shake[s->shake % 3u]); break;
        case 5: snprintf(val, sizeof(val), "%s", s->flash ? "FULL" : "SOFT"); break;
        case 6: snprintf(val, sizeof(val), "%s", s->hints ? "ON" : "OFF"); break;
        case 7: snprintf(val, sizeof(val), "%s", rend[s->renderer % 3u]); break;
        default: break;
        }
        if (on) sg_rect(c, v, 106.0f, y - 3.0f, 268.0f, 16.0f, GLOW, 0.2f);
        if (i == 8) {
            sg_text_bold(c, v, 240.0f, y, labels[i], 9.0f, on ? GLOW : CREAM, 1, 1.0f);
        } else {
            sg_text_bold(c, v, 114.0f, y, labels[i], 8.0f, on ? GLOW : CREAM, 0, 1.0f);
            if (i >= 1 && i <= 3) {
                int k, n = i == 1 ? s->master : i == 2 ? s->music : s->sfx;
                for (k = 0; k < 10; ++k)
                    sg_rect(c, v, 262.0f + (float)k * 9.0f, y + 1.0f, 7.0f, 7.0f, k < n ? (on ? GLOW : GOLD) : 0x3a2a54u, 1.0f);
            } else {
                sg_text_bold(c, v, 307.0f, y, val, 8.0f, on ? GLOW : GOLD, 1, 1.0f);
                if (on) {
                    sg_text_bold(c, v, 258.0f, y, "<", 8.0f, GLOW, 1, 1.0f);
                    sg_text_bold(c, v, 356.0f, y, ">", 8.0f, GLOW, 1, 1.0f);
                }
            }
        }
        add_hit(app, v, 106.0f, y - 3.0f, 268.0f, 17.0f, i);
    }
    {
        const char *note = app->options_row == 7 ? "RENDERER CHANGES APPLY NEXT LAUNCH"
                           : app->options_row == 0 ? "APPLIES TO THE NEXT GAME YOU START"
                           : app->options_row == 4 || app->options_row == 5 ? "TONE DOWN SHAKES AND FLASHES"
                                                                             : "LEFT/RIGHT: CHANGE   ESC: BACK";
        hint(c, v, note, 0.9f);
    }
}

typedef struct help_line {
    const char *key;
    const char *what;
} help_line;

static void help_table(sr_canvas *c, const sg_view *v, float y, const help_line *l, int n, uint32_t accent)
{
    int i;
    for (i = 0; i < n; ++i) {
        float ry = y + (float)i * 12.5f;
        if (!l[i].key[0]) {
            sg_text_bold(c, v, 40.0f, ry + 2.0f, l[i].what, 8.0f, accent, 0, 1.0f);
            continue;
        }
        sg_text(c, v, 40.0f, ry, l[i].key, 7.5f, GOLD, 0, 1.0f);
        sg_text(c, v, 176.0f, ry, l[i].what, 7.5f, CREAM, 0, 1.0f);
    }
}

static void draw_help(sg_app *app, sr_canvas *c, const sg_view *v)
{
    static const help_line keys[] = {
        {"", "ONE PLAYER"},
        {"ARROWS / WASD", "MOVE (DOUBLE-TAP TO RUN)"},
        {"J  Z  F", "ATTACK"},
        {"K  X  G  SPACE", "JUMP"},
        {"L  C  H", "SPECIAL"},
        {"", "TWO PLAYERS ON ONE KEYBOARD (PRESS 2 ON SELECT)"},
        {"PLAYER 1", "WASD   F ATTACK   G JUMP   H SPECIAL"},
        {"PLAYER 2", "ARROWS   J ATTACK   K JUMP   L SPECIAL"},
        {"", "EVERYWHERE"},
        {"ESC / P", "PAUSE      F1: THIS HELP      Q: QUIT"},
        {"MOUSE", "MENUS. IN PLAY: L ATTACK, R JUMP, MIDDLE SPECIAL"},
        {"GAMEPADS", "PAD 1/2 = P1/P2: X ATTACK, A JUMP, B SPECIAL"},
    };
    static const help_line moves[] = {
        {"", "GERBIL MOVES"},
        {"ATTACK x4", "COMBO - THE 4TH HIT KNOCKS DOWN"},
        {"RUN + ATTACK", "DASH ATTACK"},
        {"JUMP, ATTACK", "FLYING KICK"},
        {"ATTACK + JUMP", "BACK ATTACK (HITS BOTH SIDES)"},
        {"WALK INTO A FOE", "GRAB: ATTACK = KNEES, AWAY + ATTACK = THROW"},
        {"SPECIAL", "SIGNATURE MOVE. COSTS 1 GLOW PIP,"},
        {"", "OR A LITTLE HEALTH WHEN THE PIPS ARE EMPTY"},
        {"GLOW PIPS", "FILL BY DEALING AND TAKING HITS"},
        {"WEDGE / MABEL", "GLOW PUCK SHOT / GROUND POUND"},
        {"DOODLE / CRUMBS", "AROUND THE BLOCK SPIN / BELLY BOWL ROLL"},
    };
    static const help_line tips[] = {
        {"", "SNACKS AND STUFF"},
        {"CHEESE PUFFS", "A LITTLE HEALTH. BAGS: A LOT. GOLDEN: ALL OF IT"},
        {"GLOW SODA", "FILLS A GLOW PIP"},
        {"TROPHIES", "BIG POINTS. EXTRA LIFE AT 50K, THEN EVERY 100K/200K"},
        {"", "STREET SMARTS"},
        {"LID GUARDS", "BLOCK FROM THE FRONT: THROW THEM OR HIT FROM BEHIND"},
        {"BRUISERS", "SHRUG OFF JABS WHILE CHARGING. SIDESTEP!"},
        {"BOSSES", "GET DIZZY AFTER ENOUGH HITS - GO TO TOWN"},
        {"RED RINGS", "SOMETHING IS ABOUT TO FALL ON THAT SPOT"},
        {"WHEN YOU'RE OUT", "PRESS ATTACK TO SPEND A CONTINUE"},
    };
    static const char *const titles[3] = {"CONTROLS", "MOVES", "TIPS"};
    float x;
    int i;
    dim(c, v);
    sg_panel(c, v, 24.0f, 14.0f, 432.0f, 232.0f, 0x231636u, GLOW, 0.97f);
    sg_text_logo(c, v, 240.0f, 20.0f, titles[app->help_page], 18.0f, 0xfff36au, 0xff8a2au, app->time, 1.0f);
    switch (app->help_page) {
    case 0: help_table(c, v, 50.0f, keys, (int)(sizeof(keys) / sizeof(keys[0])), GLOW); break;
    case 1: help_table(c, v, 50.0f, moves, (int)(sizeof(moves) / sizeof(moves[0])), GLOW); break;
    default: help_table(c, v, 50.0f, tips, (int)(sizeof(tips) / sizeof(tips[0])), GLOW); break;
    }
    for (i = 0; i < 3; ++i) {
        x = 228.0f + (float)i * 12.0f;
        sg_circle(c, v, x, 210.0f, 3.0f, i == app->help_page ? GLOW : 0x5a4a7au, 1.0f);
    }
    sg_text_bold(c, v, 44.0f, 204.0f, "< PREV", 8.0f, GOLD, 0, 1.0f);
    add_hit(app, v, 36.0f, 200.0f, 70.0f, 18.0f, 101);
    sg_text_bold(c, v, 436.0f, 204.0f, "NEXT >", 8.0f, GOLD, 2, 1.0f);
    add_hit(app, v, 374.0f, 200.0f, 70.0f, 18.0f, 102);
    sg_text_bold(c, v, 240.0f, 224.0f, "CLOSE", 8.0f, CREAM, 1, 1.0f);
    add_hit(app, v, 200.0f, 220.0f, 80.0f, 18.0f, 100);
    hint(c, v, "LEFT/RIGHT: PAGE   ESC: CLOSE", 0.9f);
}

static void draw_scores(sg_app *app, sr_canvas *c, const sg_view *v)
{
    dim(c, v);
    sg_panel(c, v, 54.0f, 18.0f, 372.0f, 214.0f, 0x231636u, GOLD, 0.97f);
    sg_text_logo(c, v, 240.0f, 24.0f, app->scores_tab ? "HORDE SCORES" : "STORY SCORES", 18.0f, 0xfff36au, 0xff8a2au,
                 app->time, 1.0f);
    score_table(app, c, v, 60.0f, 54.0f, app->scores_tab, app->last_rank);
    sg_text_bold(c, v, 64.0f, 204.0f, "< STORY", 8.0f, app->scores_tab ? GOLD : GLOW, 0, 1.0f);
    add_hit(app, v, 58.0f, 200.0f, 80.0f, 18.0f, 101);
    sg_text_bold(c, v, 416.0f, 204.0f, "HORDE >", 8.0f, app->scores_tab ? GLOW : GOLD, 2, 1.0f);
    add_hit(app, v, 342.0f, 200.0f, 80.0f, 18.0f, 102);
    if (app->scores_tab) {
        char buf[48];
        snprintf(buf, sizeof(buf), "BEST WAVE: %u", (unsigned)app->save.best_wave);
        sg_text(c, v, 240.0f, 206.0f, buf, 7.5f, CREAM, 1, 1.0f);
    }
    hint(c, v, "LEFT/RIGHT: TABLE   ENTER/ESC: CLOSE", 0.9f);
}

static void draw_confirm(sg_app *app, sr_canvas *c, const sg_view *v)
{
    dim(c, v);
    sg_panel(c, v, 150.0f, 92.0f, 180.0f, 80.0f, 0x3a0a14u, GOLD, 0.97f);
    sg_text_bold(c, v, 240.0f, 102.0f, "QUIT THE GAME?", 11.0f, GOLD, 1, 1.0f);
    sg_text_bold(c, v, 240.0f, 120.0f, "THE PUFFS NEED YOU...", 7.5f, CREAM, 1, 0.9f);
    {
        int i;
        for (i = 0; i < 2; ++i) {
            float x = 172.0f + (float)i * 72.0f;
            bool on = app->confirm_row == i;
            sg_panel(c, v, x, 140.0f, 64.0f, 20.0f, on ? 0x2e4a1eu : 0x231636u, on ? GLOW : 0x5a4a7au, 1.0f);
            sg_text_bold(c, v, x + 32.0f, 145.0f, i == 0 ? "QUIT" : "STAY", 8.0f, on ? GLOW : CREAM, 1, 1.0f);
            add_hit(app, v, x, 140.0f, 64.0f, 20.0f, i);
        }
    }
}

/* ---- entry ------------------------------------------------------------------------------- */

void sg_app_render(sg_app *app, sg_renderer *r, sr_canvas *c)
{
    sg_view v;
    sg_view_fit(&v, c->w, c->h);
    app->hit_count = 0;
    r->shake_scale = app->settings.shake == 0 ? 0.0f : app->settings.shake == 1 ? 0.4f : 1.0f;
    r->flash_scale = app->settings.flash ? 1.0f : 0.25f;
    r->frame++;
    sr_clear(c, 0x150e22u);
    sr_canvas_set_clip(c, (int)v.ox, (int)v.oy, (int)((float)SG_VIEW_W * v.k) + 1, (int)((float)SG_VIEW_H * v.k) + 1);
    switch (app->screen) {
    case SG_SCREEN_INTRO: draw_intro(app, r, c, &v); break;
    case SG_SCREEN_TITLE: draw_title(app, r, c, &v); break;
    case SG_SCREEN_SHOWCASE: draw_showcase(app, r, c, &v); break;
    case SG_SCREEN_SELECT: draw_select(app, r, c, &v); break;
    case SG_SCREEN_STAGESEL: draw_stagesel(app, r, c, &v); break;
    case SG_SCREEN_CARD: draw_card(app, r, c, &v); break;
    case SG_SCREEN_ENDING: draw_ending(app, r, c, &v); break;
    case SG_SCREEN_INITIALS: draw_initials(app, r, c, &v); break;
    case SG_SCREEN_DEMO:
    case SG_SCREEN_GAME:
        sg_draw_world(r, c, &v, &app->game, app->time);
        sr_canvas_set_clip(c, (int)v.ox, (int)v.oy, (int)((float)SG_VIEW_W * v.k) + 1, (int)((float)SG_VIEW_H * v.k) + 1);
        sg_draw_hud(r, c, &v, &app->game, app->time,
                    app->settings.hints && app->screen == SG_SCREEN_GAME && app->overlay == SG_OVERLAY_NONE);
        if (app->screen == SG_SCREEN_DEMO) {
            sg_rect(c, &v, 0, 228.0f, (float)SG_VIEW_W, 26.0f, INK, 0.6f);
            sg_text_logo(c, &v, 240.0f, 231.0f, "DEMO PLAY", 13.0f, 0xfff36au, 0xff8a2au, app->time, 1.0f);
            hint(c, &v, "PRESS ANY KEY", 0.6f + 0.4f * (float)sin(app->time * 5.0));
        }
        break;
    default: break;
    }
    sr_canvas_set_clip(c, (int)v.ox, (int)v.oy, (int)((float)SG_VIEW_W * v.k) + 1, (int)((float)SG_VIEW_H * v.k) + 1);
    switch (app->overlay) {
    case SG_OVERLAY_PAUSE: draw_pause(app, c, &v); break;
    case SG_OVERLAY_OPTIONS: draw_options(app, c, &v); break;
    case SG_OVERLAY_HELP: draw_help(app, c, &v); break;
    case SG_OVERLAY_SCORES: draw_scores(app, c, &v); break;
    case SG_OVERLAY_CONFIRM_QUIT: draw_confirm(app, c, &v); break;
    default: break;
    }
    sr_canvas_reset_clip(c);
    sg_draw_letterbox(c, &v, app->time);
}
