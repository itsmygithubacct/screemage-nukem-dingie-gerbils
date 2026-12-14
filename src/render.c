/* Artwork, view mapping, text, stage backgrounds, world objects, effects and HUD. */
#include "sg_render.h"
#include "sg_paths.h"
#include "sg_sprites.h"

#include "kilix_assets.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define INK 0x1b1124u

static float sg_signf_r(float v) { return v < 0.0f ? -1.0f : 1.0f; }

/* ---- artwork ---------------------------------------------------------------- */

static const char *const art_paths[SG_ART_COUNT] = {
    "assets/art/hero_wedge.png",      "assets/art/hero_mabel.png",        "assets/art/hero_doodle.png",
    "assets/art/hero_crumbs.png",     "assets/art/boss_chad.png",         "assets/art/boss_scratchmo.png",
    "assets/art/boss_vacuubot.png",   "assets/art/boss_doomball.png",     "assets/art/boss_fluffington.png",
    "assets/art/mentor_blorp.png",    "assets/art/enemy_grunt.png",       "assets/art/title_bg.png",
    "assets/art/bg_stage1.png",       "assets/art/bg_stage2.png",         "assets/art/bg_stage3.png",
    "assets/art/bg_stage4.png",       "assets/art/intro_1.png",           "assets/art/intro_2.png",
    "assets/art/intro_3.png",         "assets/art/intro_4.png",           "assets/art/ending.png",
    "assets/art/sprites/wedge.png",
    "assets/art/sprites/mabel.png",
    "assets/art/sprites/doodle.png",
    "assets/art/sprites/crumbs.png",
    "assets/art/sprites/grunt.png",
    "assets/art/sprites/slinger.png",
    "assets/art/sprites/bruiser.png",
    "assets/art/sprites/hopper.png",
    "assets/art/sprites/shield.png",
    "assets/art/sprites/mopbot.png",
    "assets/art/sprites/pigeon.png",
    "assets/art/sprites/chad.png",
    "assets/art/sprites/scratchmo.png",
    "assets/art/sprites/vacuubot.png",
    "assets/art/sprites/doomball.png",
    "assets/art/sprites/fluffington.png",
    "assets/art/sprites/effects.png", "assets/art/sprites/loot.png", "assets/art/sprites/specials.png",
    "assets/art/sprites/boss_moves.png",
};

const char *sg_art_path(unsigned id)
{
    return id < SG_ART_COUNT ? art_paths[id] : NULL;
}

static bool load_canvas(sr_canvas *canvas, const char *relative)
{
    kilix_asset_image image;
    kilix_asset_limits limits;
    char path[4096];
    uint32_t x, y;
    memset(&image, 0, sizeof(image));
    kilix_asset_limits_init(&limits);
    if (!sg_data_path(relative, path, sizeof(path))) return false;
    if (kilix_asset_image_load_png(&image, path, &limits) != KILIX_ASSET_OK) return false;
    if (!sr_canvas_init(canvas, (int)image.width, (int)image.height)) {
        kilix_asset_image_clear(&image);
        return false;
    }
    for (y = 0; y < image.height; ++y) {
        const uint8_t *row = image.pixels + (size_t)y * image.stride;
        for (x = 0; x < image.width; ++x) {
            uint32_t r = row[4 * x], g = row[4 * x + 1], b = row[4 * x + 2], a = row[4 * x + 3];
            r = (r * a + 127u) / 255u;
            g = (g * a + 127u) / 255u;
            b = (b * a + 127u) / 255u;
            canvas->px[(size_t)y * image.width + x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
    kilix_asset_image_clear(&image);
    return true;
}

bool sg_art_load(struct sg_art *art)
{
    unsigned i;
    memset(art, 0, sizeof(*art));
    for (i = 0; i < SG_ART_COUNT; ++i) {
        art->ok[i] = load_canvas(&art->img[i], art_paths[i]);
        if (art->ok[i] && i >= SG_ART_FIGHTER0 &&
            (art->img[i].w != SG_ATLAS_SIDE || art->img[i].h != SG_ATLAS_SIDE))
            art->ok[i] = false;
        if (art->ok[i]) ++art->loaded;
        else ++art->missing;
    }
    return art->missing == 0;
}

void sg_art_free(struct sg_art *art)
{
    unsigned i;
    for (i = 0; i < SG_ART_COUNT; ++i) sr_canvas_free(&art->img[i]);
    memset(art, 0, sizeof(*art));
}

/* ---- cache and resampling ---------------------------------------------------------- */

void sg_renderer_init(struct sg_renderer *r, const struct sg_art *art)
{
    memset(r, 0, sizeof(*r));
    r->art = art;
    r->shake_scale = 1.0f;
    r->flash_scale = 1.0f;
}

void sg_renderer_free(struct sg_renderer *r)
{
    unsigned i;
    for (i = 0; i < SG_CACHE_SLOTS; ++i) sr_canvas_free(&r->cache[i].img);
    memset(r, 0, sizeof(*r));
}

/* Area-averaging (downscale) or bilinear (upscale) resample of premultiplied pixels. */
static void resample(const sr_canvas *src, sr_canvas *dst, bool flip)
{
    int dw = dst->w, dh = dst->h, sw = src->w, sh = src->h, x, y;
    float fx = (float)sw / (float)dw, fy = (float)sh / (float)dh;
    for (y = 0; y < dh; ++y) {
        for (x = 0; x < dw; ++x) {
            uint32_t a = 0, rr = 0, gg = 0, bb = 0, n = 0, out;
            int dx = flip ? dw - 1 - x : x;
            if (fx >= 1.0f || fy >= 1.0f) {
                int x0 = (int)((float)x * fx), x1 = (int)((float)(x + 1) * fx), y0 = (int)((float)y * fy),
                    y1 = (int)((float)(y + 1) * fy), sx, sy, step;
                if (x1 <= x0) x1 = x0 + 1;
                if (y1 <= y0) y1 = y0 + 1;
                if (x1 > sw) x1 = sw;
                if (y1 > sh) y1 = sh;
                step = (x1 - x0) * (y1 - y0) > 64 ? 2 : 1;
                for (sy = y0; sy < y1; sy += step)
                    for (sx = x0; sx < x1; sx += step) {
                        uint32_t p = src->px[(size_t)sy * (size_t)sw + (size_t)sx];
                        a += p >> 24;
                        rr += (p >> 16) & 255u;
                        gg += (p >> 8) & 255u;
                        bb += p & 255u;
                        ++n;
                    }
                if (!n) n = 1;
                out = ((a / n) << 24) | ((rr / n) << 16) | ((gg / n) << 8) | (bb / n);
            } else {
                float sxf = ((float)x + 0.5f) * fx - 0.5f, syf = ((float)y + 0.5f) * fy - 0.5f;
                int x0 = (int)floorf(sxf), y0 = (int)floorf(syf), x1, y1, ch;
                float tx = sxf - (float)x0, ty = syf - (float)y0;
                uint32_t q[4];
                float acc[4] = {0, 0, 0, 0};
                if (x0 < 0) { x0 = 0; tx = 0.0f; }
                if (y0 < 0) { y0 = 0; ty = 0.0f; }
                x1 = x0 + 1 < sw ? x0 + 1 : x0;
                y1 = y0 + 1 < sh ? y0 + 1 : y0;
                q[0] = src->px[(size_t)y0 * (size_t)sw + (size_t)x0];
                q[1] = src->px[(size_t)y0 * (size_t)sw + (size_t)x1];
                q[2] = src->px[(size_t)y1 * (size_t)sw + (size_t)x0];
                q[3] = src->px[(size_t)y1 * (size_t)sw + (size_t)x1];
                for (ch = 0; ch < 4; ++ch) {
                    int sft = 24 - ch * 8;
                    float a0 = (float)((q[0] >> sft) & 255u), a1 = (float)((q[1] >> sft) & 255u);
                    float a2 = (float)((q[2] >> sft) & 255u), a3 = (float)((q[3] >> sft) & 255u);
                    acc[ch] = (a0 * (1 - tx) + a1 * tx) * (1 - ty) + (a2 * (1 - tx) + a3 * tx) * ty;
                }
                out = ((uint32_t)(acc[0] + 0.5f) << 24) | ((uint32_t)(acc[1] + 0.5f) << 16) |
                      ((uint32_t)(acc[2] + 0.5f) << 8) | (uint32_t)(acc[3] + 0.5f);
            }
            dst->px[(size_t)y * (size_t)dw + (size_t)dx] = out;
        }
    }
}

const sr_canvas *sg_art_scaled(struct sg_renderer *r, unsigned id, int w, int h, bool flip)
{
    const sr_canvas *src;
    unsigned i, best = 0, oldest = 0xffffffffu;
    if (!r->art || id >= SG_ART_COUNT || !r->art->ok[id] || w < 1 || h < 1 || w > 8192 || h > 8192) return NULL;
    src = &r->art->img[id];
    for (i = 0; i < SG_CACHE_SLOTS; ++i) {
        sg_cache_slot *s = &r->cache[i];
        if (s->src == src && s->w == w && s->h == h && s->flip == (flip ? 1 : 0) && s->img.px) {
            s->used_frame = r->frame;
            return &s->img;
        }
        if (!s->img.px) {
            best = i;
            oldest = 0;
        } else if (oldest && s->used_frame < oldest) {
            oldest = s->used_frame;
            best = i;
        }
    }
    {
        sg_cache_slot *s = &r->cache[best];
        sr_canvas_free(&s->img);
        if (!sr_canvas_init(&s->img, w, h)) {
            s->src = NULL;
            return NULL;
        }
        resample(src, &s->img, flip);
        s->src = src;
        s->w = w;
        s->h = h;
        s->flip = flip ? 1 : 0;
        s->used_frame = r->frame;
        return &s->img;
    }
}

/* ---- view ---------------------------------------------------------------------------- */

void sg_view_fit(sg_view *v, int w, int h)
{
    float kx = (float)w / (float)SG_VIEW_W, ky = (float)h / (float)SG_VIEW_H;
    memset(v, 0, sizeof(*v));
    v->k = kx < ky ? kx : ky;
    v->w = w;
    v->h = h;
    v->ox = ((float)w - (float)SG_VIEW_W * v->k) * 0.5f;
    v->oy = ((float)h - (float)SG_VIEW_H * v->k) * 0.5f;
}

static float PX(const sg_view *v, float x) { return v->ox + v->shake_x + x * v->k; }
static float PY(const sg_view *v, float y) { return v->oy + v->shake_y + y * v->k; }

bool sg_draw_art(struct sg_renderer *r, sr_canvas *c, const sg_view *v, unsigned id, float x, float y, float w, float h,
                 float alpha, bool cover, bool flip)
{
    const sr_canvas *src, *img;
    float bw = w * v->k, bh = h * v->k, sw, sh, k;
    int iw, ih, px0, py0;
    if (!r->art || id >= SG_ART_COUNT || !r->art->ok[id]) return false;
    src = &r->art->img[id];
    sw = (float)src->w;
    sh = (float)src->h;
    k = cover ? fmaxf(bw / sw, bh / sh) : fminf(bw / sw, bh / sh);
    iw = (int)(sw * k + 0.5f);
    ih = (int)(sh * k + 0.5f);
    img = sg_art_scaled(r, id, iw, ih, flip);
    if (!img) return false;
    px0 = (int)(PX(v, x) + (bw - (float)iw) * 0.5f);
    py0 = (int)(PY(v, y) + (bh - (float)ih) * 0.5f);
    if (cover) sr_canvas_set_clip(c, (int)PX(v, x), (int)PY(v, y), (int)bw + 1, (int)bh + 1);
    sr_blit_alpha(c, img, px0, py0, alpha);
    if (cover) sr_canvas_reset_clip(c);
    return true;
}

/* ---- text and primitives ---------------------------------------------------------------- */

int sg_text_scale(const sg_view *v, float size)
{
    int s = (int)(size * v->k / 16.0f + 0.62f);
    return s < 1 ? 1 : s;
}

float sg_text_width(const sg_view *v, const char *s, float size)
{
    return (float)sr_text_width(s, sg_text_scale(v, size)) / v->k;
}

static float align_x(const sg_view *v, float x, const char *s, int scale, int align)
{
    float w = (float)sr_text_width(s, scale);
    float p = PX(v, x);
    return align == 1 ? p - w * 0.5f : align == 2 ? p - w : p;
}

void sg_text(sr_canvas *c, const sg_view *v, float x, float y, const char *s, float size, uint32_t color, int align,
             float alpha)
{
    int sc = sg_text_scale(v, size);
    sr_text(c, align_x(v, x, s, sc, align), PY(v, y), s, color, alpha, sc);
}

void sg_text_bold(sr_canvas *c, const sg_view *v, float x, float y, const char *s, float size, uint32_t color, int align,
                  float alpha)
{
    int sc = sg_text_scale(v, size), dx, dy;
    float X = align_x(v, x, s, sc, align), Y = PY(v, y), o = (float)(sc > 1 ? sc / 2 + 1 : 1);
    sr_text(c, X + o * 1.6f, Y + o * 1.6f, s, INK, alpha * 0.6f, sc);
    for (dy = -1; dy <= 1; ++dy)
        for (dx = -1; dx <= 1; ++dx)
            if (dx || dy) sr_text(c, X + (float)dx * o, Y + (float)dy * o, s, INK, alpha, sc);
    sr_text(c, X, Y, s, color, alpha, sc);
}

void sg_text_logo(sr_canvas *c, const sg_view *v, float cx, float y, const char *s, float size, uint32_t top,
                  uint32_t bottom, double time, float wobble)
{
    size_t n = strlen(s), i;
    float cell = size / 16.0f * v->k, adv = cell * 8.0f, total = adv * (float)n;
    float x0 = PX(v, cx) - total * 0.5f, y0 = PY(v, y), depth = cell * 1.6f;
    int pass;
    for (pass = 0; pass < 4; ++pass) {
        for (i = 0; i < n; ++i) {
            const uint8_t *gl = sr_font_glyph_in(SR_FONT_FIXED_8X16, (unsigned char)s[i]);
            float lx = x0 + adv * (float)i;
            float ly = y0 + (float)sin(time * 3.0 + (double)i * 0.55) * wobble * v->k;
            int row, col;
            if (!gl || s[i] == ' ') continue;
            for (row = 0; row < 16; ++row) {
                for (col = 0; col < 8; ++col) {
                    float px, py, t;
                    if (!(gl[row] & (0x80u >> col))) continue;
                    px = lx + (float)col * cell;
                    py = ly + (float)row * cell;
                    t = (float)row / 15.0f;
                    switch (pass) {
                    case 0: sr_fill_rect(c, px + depth - cell * 0.3f, py + depth - cell * 0.3f, cell * 1.6f, cell * 1.6f, INK, 1.0f); break;
                    case 1: sr_fill_rect(c, px + depth * 0.5f, py + depth * 0.5f, cell, cell, sr_mix(bottom, INK, 0.55f), 1.0f); break;
                    case 2: sr_fill_rect(c, px - cell * 0.3f, py - cell * 0.3f, cell * 1.6f, cell * 1.6f, INK, 1.0f); break;
                    default:
                        sr_fill_rect(c, px, py, cell + 0.5f, cell + 0.5f, sr_mix(top, bottom, t), 1.0f);
                        if (row < 5) sr_fill_rect(c, px, py, cell * 0.5f, cell * 0.5f, 0xffffffu, 0.35f);
                        break;
                    }
                }
            }
        }
    }
}

void sg_rect(sr_canvas *c, const sg_view *v, float x, float y, float w, float h, uint32_t color, float alpha)
{
    sr_fill_rect(c, PX(v, x), PY(v, y), w * v->k, h * v->k, color, alpha);
}

void sg_panel(sr_canvas *c, const sg_view *v, float x, float y, float w, float h, uint32_t fill, uint32_t edge,
              float alpha)
{
    float k = v->k, r = 3.0f * k;
    sr_fill_round_rect(c, PX(v, x) + 2.5f * k, PY(v, y) + 2.5f * k, w * k, h * k, r, INK, alpha * 0.55f);
    sr_fill_round_rect(c, PX(v, x) - 1.2f * k, PY(v, y) - 1.2f * k, w * k + 2.4f * k, h * k + 2.4f * k, r + k, INK, alpha);
    sr_fill_round_rect(c, PX(v, x), PY(v, y), w * k, h * k, r, fill, alpha);
    if (edge) sr_stroke_round_rect(c, PX(v, x) + 1.2f * k, PY(v, y) + 1.2f * k, w * k - 2.4f * k, h * k - 2.4f * k, r * 0.6f,
                                   0.8f * k, edge, alpha * 0.8f);
}

void sg_circle(sr_canvas *c, const sg_view *v, float x, float y, float r, uint32_t color, float alpha)
{
    sr_fill_circle(c, PX(v, x), PY(v, y), r * v->k, color, alpha);
}

void sg_line(sr_canvas *c, const sg_view *v, float x0, float y0, float x1, float y1, float w, uint32_t color, float alpha)
{
    float W = w * v->k;
    sr_line(c, PX(v, x0), PY(v, y0), PX(v, x1), PY(v, y1), W < 1.0f ? 1.0f : W, color, alpha, 0, 0);
}

void sg_starburst(sr_canvas *c, const sg_view *v, float x, float y, float r0, float r1, int points, float spin,
                  uint32_t fill, uint32_t edge, float alpha)
{
    float xs[48], ys[48], ox[48], oy[48];
    int i, n = points * 2;
    if (n > 48) n = 48;
    for (i = 0; i < n; ++i) {
        float a = spin + (float)i * 3.14159265f / (float)points, rr = (i & 1) ? r0 : r1;
        xs[i] = PX(v, x) + cosf(a) * rr * v->k;
        ys[i] = PY(v, y) + sinf(a) * rr * v->k * 0.8f;
        ox[i] = PX(v, x) + cosf(a) * (rr + 1.6f) * v->k;
        oy[i] = PY(v, y) + sinf(a) * (rr + 1.6f) * v->k * 0.8f;
    }
    if (edge) sr_fill_polygon_aa(c, ox, oy, (size_t)n, edge, alpha);
    sr_fill_polygon_aa(c, xs, ys, (size_t)n, fill, alpha);
}

void sg_halftone(sr_canvas *c, const sg_view *v, float x, float y, float w, float h, float spacing, uint32_t color,
                 float alpha, float time)
{
    float yy, xx;
    int row = 0;
    for (yy = y; yy < y + h; yy += spacing, ++row) {
        float t = (yy - y) / h;
        for (xx = x + ((row & 1) ? spacing * 0.5f : 0.0f); xx < x + w; xx += spacing) {
            float r = spacing * 0.42f * (1.0f - t) * (0.75f + 0.25f * sinf(time * 1.5f + xx * 0.05f));
            if (r * v->k < 0.6f) continue;
            sr_fill_circle(c, PX(v, xx), PY(v, yy), r * v->k, color, alpha);
        }
    }
}

uint32_t sg_stage_accent(unsigned stage)
{
    static const uint32_t a[4] = {0xffd23fu, 0xff5ec8u, 0x7cff3au, 0xffb03au};
    return a[stage % 4u];
}

/* ---- backgrounds ----------------------------------------------------------------------------- */

void sg_draw_letterbox(sr_canvas *c, const sg_view *v, double time)
{
    float gx0 = v->ox, gx1 = v->ox + (float)SG_VIEW_W * v->k, gy0 = v->oy, gy1 = v->oy + (float)SG_VIEW_H * v->k;
    float s, x, y;
    (void)time;
    if (gx0 < 1.0f && gy0 < 1.0f) return;
    s = 14.0f * v->k;
    if (gx0 >= 1.0f) {
        sr_fill_rect(c, 0, 0, gx0, (float)v->h, 0x150e22u, 1.0f);
        sr_fill_rect(c, gx1, 0, (float)v->w - gx1, (float)v->h, 0x150e22u, 1.0f);
        for (y = s * 0.5f; y < (float)v->h; y += s)
            for (x = s * 0.5f; x < gx0; x += s) {
                sr_fill_circle(c, x, y, s * 0.12f, 0x2c1d44u, 1.0f);
                sr_fill_circle(c, (float)v->w - x, y, s * 0.12f, 0x2c1d44u, 1.0f);
            }
        sr_fill_rect(c, gx0 - 3.0f * v->k, 0, 3.0f * v->k, (float)v->h, 0x7cff3au, 0.25f);
        sr_fill_rect(c, gx1, 0, 3.0f * v->k, (float)v->h, 0x7cff3au, 0.25f);
    }
    if (gy0 >= 1.0f) {
        sr_fill_rect(c, 0, 0, (float)v->w, gy0, 0x150e22u, 1.0f);
        sr_fill_rect(c, 0, gy1, (float)v->w, (float)v->h - gy1, 0x150e22u, 1.0f);
        sr_fill_rect(c, 0, gy0 - 3.0f * v->k, (float)v->w, 3.0f * v->k, 0x7cff3au, 0.25f);
        sr_fill_rect(c, 0, gy1, (float)v->w, 3.0f * v->k, 0x7cff3au, 0.25f);
    }
}

static void sky_fallback(sr_canvas *c, const sg_view *v, unsigned stage)
{
    static const uint32_t top[4] = {0x1c1440u, 0x2a0f3cu, 0x142a30u, 0x2a1630u};
    static const uint32_t bot[4] = {0x4a2c6au, 0x5a1c5au, 0x2c4a4au, 0x5a3420u};
    int i;
    for (i = 0; i < 20; ++i) {
        float t = (float)i / 19.0f;
        sg_rect(c, v, 0, (float)i * 9.0f, (float)SG_CAM_W, 9.5f, sr_mix(top[stage % 4u], bot[stage % 4u], t), 1.0f);
    }
}

static void draw_floor(sr_canvas *c, const sg_view *v, unsigned stage, float cam, double time, const sg_game *g)
{
    float y0 = SG_FLOOR_Y - 8.0f, y1 = (float)SG_CAM_H, x;
    float slant = 0.45f;
    int i;
    switch (stage % 4u) {
    case 0: {
        /* sidewalk, curb, then parking lot asphalt with bay stripes */
        sg_rect(c, v, 0, y0, (float)SG_CAM_W, 16.0f, 0x6c6880u, 1.0f);
        sg_rect(c, v, 0, y0 + 16.0f, (float)SG_CAM_W, 3.0f, 0x9a94aeu, 1.0f);
        sg_rect(c, v, 0, y0 + 19.0f, (float)SG_CAM_W, y1 - y0 - 19.0f, 0x353248u, 1.0f);
        for (i = 0; i < 6; ++i) sg_rect(c, v, 0, y0 + 19.0f + (float)i * 14.0f, (float)SG_CAM_W, 7.0f, 0x393650u, 1.0f);
        for (x = -fmodf(cam, 40.0f); x < (float)SG_CAM_W + 40.0f; x += 40.0f)
            sg_line(c, v, x, y0, x, y0 + 16.0f, 0.6f, 0x58546cu, 1.0f);
        for (x = -fmodf(cam, 130.0f); x < (float)SG_CAM_W + 160.0f; x += 130.0f)
            sg_line(c, v, x + 10.0f, y0 + 22.0f, x + 10.0f - slant * 60.0f, y0 + 82.0f, 1.6f, 0xe8d050u, 0.7f);
        /* oil stains and cracks */
        for (x = -fmodf(cam, 210.0f); x < (float)SG_CAM_W + 210.0f; x += 210.0f) {
            sr_fill_ellipse(c, PX(v, x + 70.0f), PY(v, y0 + 60.0f), 18.0f * v->k, 3.6f * v->k, 0x5a5a90u, 0.35f);
            sr_fill_ellipse(c, PX(v, x + 64.0f), PY(v, y0 + 59.0f), 7.0f * v->k, 1.2f * v->k, 0xff86c8u, 0.35f);
            sr_fill_ellipse(c, PX(v, x + 77.0f), PY(v, y0 + 61.0f), 5.0f * v->k, 1.0f * v->k, 0x9fe8ffu, 0.35f);
            sg_line(c, v, x + 150.0f, y0 + 40.0f, x + 165.0f, y0 + 48.0f, 0.5f, 0x22202eu, 0.9f);
        }
        break;
    }
    case 1: {
        /* rink: polished planks with disco spots */
        sg_rect(c, v, 0, y0, (float)SG_CAM_W, 7.0f, 0x2a1a3au, 1.0f);
        sg_rect(c, v, 0, y0 + 2.0f, (float)SG_CAM_W, 2.0f, 0xff5ec8u, 0.7f);
        for (i = 0; i < 12; ++i) {
            float yy = y0 + 7.0f + (float)i * 8.6f;
            sg_rect(c, v, 0, yy, (float)SG_CAM_W, 8.7f, (i & 1) ? 0x9a5a34u : 0xa86640u, 1.0f);
            for (x = -fmodf(cam + (float)i * 37.0f, 90.0f); x < (float)SG_CAM_W; x += 90.0f)
                sg_line(c, v, x, yy, x, yy + 8.6f, 0.5f, 0x6a3a22u, 1.0f);
            sg_line(c, v, 0, yy, (float)SG_CAM_W, yy, 0.4f, 0x6a3a22u, 0.8f);
        }
        for (i = 0; i < 5; ++i) {
            static const uint32_t cols[5] = {0xff5ec8u, 0x5ee8ffu, 0xffe85eu, 0x9b6bffu, 0x7cff3au};
            float sx = fmodf((float)i * 113.0f - cam * 0.3f + (float)sin(time * (0.6 + i * 0.13)) * 140.0f, 560.0f) - 40.0f;
            float sy = y0 + 30.0f + (float)sin(time * 0.8 + i) * 25.0f;
            sr_fill_ellipse(c, PX(v, sx), PY(v, sy), 30.0f * v->k, 9.0f * v->k, cols[i], 0.16f);
        }
        sg_rect(c, v, 0, y0 + 7.0f, (float)SG_CAM_W, 3.0f, 0xffffffu, 0.08f);
        break;
    }
    case 2: {
        const sg_stage_def *st = sg_stage_info(2);
        sg_rect(c, v, 0, y0, (float)SG_CAM_W, y1 - y0, 0x4a5660u, 1.0f);
        /* hazard stripe at the back edge */
        for (x = -fmodf(cam, 16.0f); x < (float)SG_CAM_W + 16.0f; x += 16.0f) {
            float px[4] = {PX(v, x), PX(v, x + 8.0f), PX(v, x + 4.0f), PX(v, x - 4.0f)};
            float py[4] = {PY(v, y0), PY(v, y0), PY(v, y0 + 7.0f), PY(v, y0 + 7.0f)};
            sr_fill_rect(c, PX(v, x - 4.0f), PY(v, y0), 16.0f * v->k, 7.0f * v->k, 0x22262cu, 1.0f);
            sr_fill_polygon_aa(c, px, py, 4, 0xf2c230u, 1.0f);
        }
        for (i = 0; i < 4; ++i) sg_line(c, v, 0, y0 + 7.0f + (float)i * 22.0f, (float)SG_CAM_W, y0 + 7.0f + (float)i * 22.0f, 0.6f, 0x2e363eu, 1.0f);
        for (x = -fmodf(cam, 64.0f); x < (float)SG_CAM_W + 64.0f; x += 64.0f) {
            sg_line(c, v, x, y0 + 7.0f, x - slant * 88.0f, y1, 0.6f, 0x2e363eu, 1.0f);
            for (i = 0; i < 4; ++i) {
                float ry = y0 + 10.0f + (float)i * 22.0f;
                sg_circle(c, v, x + 5.0f - slant * (ry - y0), ry, 0.9f, 0x8a98a6u, 1.0f);
            }
        }
        /* conveyor belt */
        if (st->conveyor_speed != 0.0f) {
            float bx0 = st->conveyor_x0 - cam, bx1 = st->conveyor_x1 - cam;
            if (bx1 > 0.0f && bx0 < (float)SG_CAM_W) {
                float off = fmodf((float)time * -st->conveyor_speed, 24.0f);
                sg_rect(c, v, bx0, y0 + 8.0f, bx1 - bx0, y1 - y0 - 12.0f, 0x23262cu, 1.0f);
                sr_canvas_set_clip(c, (int)PX(v, bx0), 0, (int)((bx1 - bx0) * v->k), c->h);
                for (x = bx0 - 24.0f - off; x < bx1 + 24.0f; x += 24.0f) {
                    float yy;
                    for (yy = y0 + 14.0f; yy < y1 - 8.0f; yy += 18.0f) {
                        sg_line(c, v, x + 6.0f, yy, x, yy + 5.0f, 1.2f, 0x5a6470u, 1.0f);
                        sg_line(c, v, x, yy + 5.0f, x + 6.0f, yy + 10.0f, 1.2f, 0x5a6470u, 1.0f);
                    }
                }
                sr_canvas_reset_clip(c);
                sg_rect(c, v, bx0 - 3.0f, y0 + 8.0f, 3.0f, y1 - y0 - 12.0f, 0xf2c230u, 1.0f);
                sg_rect(c, v, bx1, y0 + 8.0f, 3.0f, y1 - y0 - 12.0f, 0xf2c230u, 1.0f);
            }
        }
        /* steam vents in the steam segment */
        if (st->segment_count >= 4) {
            float lock = st->segments[3].lock_x;
            int k;
            for (k = 0; k < 3; ++k) {
                float vx = lock + 60.0f + 100.0f * (float)k - cam, vy = SG_FLOOR_Y + SG_DEPTH * SG_DEPTH_SQUASH * (0.3f + 0.2f * (float)k);
                if (vx < -40.0f || vx > (float)SG_CAM_W + 40.0f) continue;
                sr_fill_ellipse(c, PX(v, vx), PY(v, vy), 16.0f * v->k, 5.0f * v->k, 0x1a1c22u, 1.0f);
                for (i = -2; i <= 2; ++i) sg_line(c, v, vx + (float)i * 5.0f, vy - 3.5f, vx + (float)i * 5.0f, vy + 3.5f, 1.0f, 0x6a7480u, 1.0f);
            }
        }
        break;
    }
    default: {
        /* doom ball deck: riveted purple plates with glowing seams */
        float glow = 0.5f + 0.3f * (float)sin(time * 2.0);
        sg_rect(c, v, 0, y0, (float)SG_CAM_W, y1 - y0, 0x3a2650u, 1.0f);
        sg_rect(c, v, 0, y0, (float)SG_CAM_W, 6.0f, 0x8a6420u, 1.0f);
        for (i = 0; i < 4; ++i) sg_line(c, v, 0, y0 + 6.0f + (float)i * 24.0f, (float)SG_CAM_W, y0 + 6.0f + (float)i * 24.0f, 0.8f, 0x7cff3au, glow * 0.6f);
        for (x = -fmodf(cam, 80.0f); x < (float)SG_CAM_W + 80.0f; x += 80.0f)
            sg_line(c, v, x, y0 + 6.0f, x - slant * 100.0f, y1, 0.8f, 0x7cff3au, glow * 0.5f);
        for (x = -fmodf(cam, 40.0f); x < (float)SG_CAM_W + 40.0f; x += 40.0f) sg_circle(c, v, x, y0 + 3.0f, 1.0f, 0xf8e08au, 1.0f);
        break;
    }
    }
    (void)g;
    /* soft vignette toward the front edge */
    sg_rect(c, v, 0, (float)SG_CAM_H - 10.0f, (float)SG_CAM_W, 10.0f, 0x000000u, 0.25f);
}

static void draw_midground(sr_canvas *c, const sg_view *v, unsigned stage, float cam, double time)
{
    float x, par = cam * 0.85f;
    switch (stage % 4u) {
    case 0:
        for (x = -fmodf(par, 260.0f) - 40.0f; x < (float)SG_CAM_W + 60.0f; x += 260.0f) {
            float bx = x + 60.0f;
            sg_line(c, v, bx, SG_FLOOR_Y - 8.0f, bx, 70.0f, 3.0f, INK, 1.0f);
            sg_line(c, v, bx, SG_FLOOR_Y - 8.0f, bx, 70.0f, 1.8f, 0x5a5670u, 1.0f);
            sg_line(c, v, bx, 70.0f, bx + 16.0f, 66.0f, 1.8f, 0x5a5670u, 1.0f);
            sr_fill_ellipse(c, PX(v, bx + 18.0f), PY(v, 67.0f), 5.0f * v->k, 2.4f * v->k, 0xfff0a0u, 1.0f);
            {
                float px[3] = {PX(v, bx + 13.0f), PX(v, bx + 23.0f), PX(v, bx + 42.0f)};
                float py[3] = {PY(v, 68.0f), PY(v, 68.0f), PY(v, SG_FLOOR_Y + 30.0f)};
                float qx[3] = {PX(v, bx + 13.0f), PX(v, bx + 23.0f), PX(v, bx - 6.0f)};
                sr_fill_polygon_aa(c, px, py, 3, 0xfff0a0u, 0.06f);
                sr_fill_polygon_aa(c, qx, py, 3, 0xfff0a0u, 0.06f);
            }
        }
        break;
    case 1: {
        float bx = (float)SG_CAM_W * 0.5f - fmodf(cam * 0.4f, 900.0f) + 300.0f;
        int k;
        sg_line(c, v, bx, 0.0f, bx, 34.0f, 1.0f, 0x9a9aa6u, 1.0f);
        sg_circle(c, v, bx, 46.0f, 13.0f, INK, 1.0f);
        sg_circle(c, v, bx, 46.0f, 12.0f, 0xc8d0e0u, 1.0f);
        for (k = 0; k < 14; ++k) {
            float a = (float)k * 0.9f + (float)time;
            sg_rect(c, v, bx + cosf(a) * 8.0f - 1.5f, 40.0f + (float)(k % 4) * 4.0f, 3.0f, 3.0f,
                    (k + (int)(time * 6.0)) % 3 == 0 ? 0xffffffu : 0x8a92a8u, 1.0f);
        }
        for (k = 0; k < 4; ++k) {
            float a = (float)time * 0.7f + (float)k * 1.57f;
            float tx = bx + cosf(a) * 220.0f, ty = SG_FLOOR_Y + 20.0f + sinf(a * 1.3f) * 20.0f;
            float px[3] = {PX(v, bx), PX(v, tx - 14.0f), PX(v, tx + 14.0f)}, py[3] = {PY(v, 46.0f), PY(v, ty), PY(v, ty)};
            static const uint32_t cols[4] = {0xff5ec8u, 0x5ee8ffu, 0xffe85eu, 0x9b6bffu};
            sr_fill_polygon_aa(c, px, py, 3, cols[k], 0.07f);
        }
        break;
    }
    case 2:
        sg_rect(c, v, 0, 34.0f, (float)SG_CAM_W, 7.0f, INK, 0.9f);
        sg_rect(c, v, 0, 35.0f, (float)SG_CAM_W, 5.0f, 0x6a8090u, 1.0f);
        sg_rect(c, v, 0, 36.0f, (float)SG_CAM_W, 1.5f, 0xa8bccau, 0.6f);
        for (x = -fmodf(par, 220.0f); x < (float)SG_CAM_W + 40.0f; x += 220.0f) {
            sg_rect(c, v, x + 20.0f, 40.0f, 7.0f, SG_FLOOR_Y - 48.0f, INK, 0.9f);
            sg_rect(c, v, x + 21.0f, 40.0f, 5.0f, SG_FLOOR_Y - 48.0f, 0x5a6e7cu, 1.0f);
            sg_circle(c, v, x + 23.5f, 60.0f, 3.0f, ((int)(time * 2.0) & 1) ? 0xffb03au : 0x6a4a20u, 1.0f);
        }
        break;
    default:
        for (x = -fmodf(par, 300.0f); x < (float)SG_CAM_W + 60.0f; x += 300.0f) {
            sg_rect(c, v, x + 30.0f, 20.0f, 14.0f, SG_FLOOR_Y - 26.0f, INK, 1.0f);
            sg_rect(c, v, x + 31.5f, 20.0f, 11.0f, SG_FLOOR_Y - 26.0f, 0x8a5a2eu, 1.0f);
            sg_rect(c, v, x + 33.0f, 20.0f, 3.0f, SG_FLOOR_Y - 26.0f, 0xc88a44u, 0.7f);
            sg_circle(c, v, x + 37.0f, 50.0f, 4.0f, 0x7cff3au, 0.6f + 0.3f * (float)sin(time * 3.0));
        }
        break;
    }
}

static void draw_elevator_shaft(sr_canvas *c, const sg_view *v, float elevator_y, double time)
{
    float y;
    sg_rect(c, v, 0, 0, (float)SG_CAM_W, SG_FLOOR_Y, 0x241a32u, 1.0f);
    for (y = fmodf(elevator_y * 3.0f, 60.0f) - 60.0f; y < SG_FLOOR_Y; y += 60.0f) {
        sg_rect(c, v, 0, y, (float)SG_CAM_W, 3.0f, 0x3e2e56u, 1.0f);
        sg_rect(c, v, 30.0f, y + 12.0f, 20.0f, 30.0f, 0x2e2240u, 1.0f);
        sg_rect(c, v, (float)SG_CAM_W - 50.0f, y + 12.0f, 20.0f, 30.0f, 0x2e2240u, 1.0f);
        sg_circle(c, v, (float)SG_CAM_W * 0.5f, y + 30.0f, 3.0f, 0x7cff3au, 0.4f + 0.3f * (float)sin(time * 4.0 + y));
    }
    sg_rect(c, v, 70.0f, 0, 6.0f, SG_FLOOR_Y, 0x8a6420u, 1.0f);
    sg_rect(c, v, (float)SG_CAM_W - 76.0f, 0, 6.0f, SG_FLOOR_Y, 0x8a6420u, 1.0f);
    for (y = fmodf(elevator_y * 6.0f, 18.0f) - 18.0f; y < SG_FLOOR_Y; y += 18.0f) {
        sg_rect(c, v, 70.0f, y, 6.0f, 3.0f, 0x5a4010u, 1.0f);
        sg_rect(c, v, (float)SG_CAM_W - 76.0f, y, 6.0f, 3.0f, 0x5a4010u, 1.0f);
    }
}

static void world_view(sg_view *vw, const sg_view *v)
{
    *vw = *v;
    vw->k = v->k * SG_WORLD_ZOOM;
}

static void backdrop_world(struct sg_renderer *r, sr_canvas *c, const sg_view *v, unsigned stage, float cam_x,
                           double time, float elevator_y);

void sg_draw_stage_backdrop(struct sg_renderer *r, sr_canvas *c, const sg_view *v, unsigned stage, float cam_x,
                            double time, float elevator_y)
{
    sg_view vw;
    world_view(&vw, v);
    backdrop_world(r, c, &vw, stage, cam_x, time, elevator_y);
}

static void backdrop_world(struct sg_renderer *r, sr_canvas *c, const sg_view *v, unsigned stage, float cam_x,
                           double time, float elevator_y)
{
    unsigned id = SG_ART_BACKDROP0 + stage % 4u;
    float h = 124.0f, top = -6.0f;
    sr_canvas_set_clip(c, (int)PX(v, 0), (int)PY(v, 0), (int)((float)SG_CAM_W * v->k) + 1, (int)((float)SG_CAM_H * v->k) + 1);
    if (elevator_y > 0.0f) {
        draw_elevator_shaft(c, v, elevator_y, time);
    } else if (r->art && r->art->ok[id]) {
        const sr_canvas *src = &r->art->img[id];
        float w = h * (float)src->w / (float)src->h;
        int iw = (int)(w * v->k + 0.5f), ih = (int)(h * v->k + 0.5f);
        const sr_canvas *a = sg_art_scaled(r, id, iw, ih, false), *b = sg_art_scaled(r, id, iw, ih, true);
        float off = fmodf(cam_x * 0.3f, 2.0f * w), x;
        int tile = 0;
        if (a && b) {
            for (x = -off; x < (float)SG_CAM_W; x += w, ++tile)
                sr_blit_alpha(c, (tile & 1) ? b : a, (int)PX(v, x), (int)PY(v, top), 1.0f);
        }
    } else {
        sky_fallback(c, v, stage);
    }
    if (elevator_y > 0.0f || !r->art || !r->art->ok[id]) draw_midground(c, v, stage, cam_x, time);
    draw_floor(c, v, stage, cam_x, time, NULL);
    sr_canvas_reset_clip(c);
}

/* ---- world objects ------------------------------------------------------------------------------ */

static float sx_of(const sg_game *g, float x) { return x - g->cam_x; }
static float sy_of(float depth, float z) { return SG_FLOOR_Y + depth * SG_DEPTH_SQUASH - z; }

static void shadow(sr_canvas *c, const sg_view *v, float x, float depth, float z, float w)
{
    float s = 1.0f - z / 260.0f;
    if (s < 0.35f) s = 0.35f;
    sr_fill_ellipse(c, PX(v, x), PY(v, sy_of(depth, 0)), w * s * v->k, w * 0.32f * s * v->k, 0x000000u, 0.32f);
}

static void draw_prop(sr_canvas *c, const sg_view *v, const sg_game *g, const sg_prop *p, double time)
{
    float x = sx_of(g, p->x), y = sy_of(p->y, 0);
    uint32_t wht = p->flash > 0 ? 0xffffffu : 0;
    (void)time;
    if (x < -60.0f || x > (float)SG_CAM_W + 60.0f) return;
    if (p->broken) {
        int k;
        for (k = 0; k < 4; ++k)
            sg_rect(c, v, x - 12.0f + (float)k * 6.0f, y - 3.0f - (float)(k % 2) * 2.0f, 5.0f, 3.0f,
                    p->kind == SG_PROP_CRATE ? 0x8a5a2eu : 0x6a6e7au, 1.0f);
        return;
    }
    switch (p->kind) {
    case SG_PROP_VENDING:
        sg_rect(c, v, x - 21.0f, y - 62.0f, 42.0f, 62.0f, INK, 1.0f);
        sg_rect(c, v, x - 19.5f, y - 60.5f, 39.0f, 59.0f, wht ? wht : 0xc8303au, 1.0f);
        sg_rect(c, v, x - 16.0f, y - 56.0f, 22.0f, 40.0f, 0x2a3a4au, 1.0f);
        {
            int r2, k;
            static const uint32_t snacks[4] = {0xffc23au, 0x7cff3au, 0xff5ec8u, 0x5ee8ffu};
            for (r2 = 0; r2 < 4; ++r2)
                for (k = 0; k < 3; ++k) sg_rect(c, v, x - 14.0f + (float)k * 7.0f, y - 53.0f + (float)r2 * 10.0f, 5.0f, 6.0f, snacks[(r2 + k) % 4], 1.0f);
        }
        sg_rect(c, v, x - 16.0f, y - 56.0f, 22.0f, 40.0f, 0xbfe8ffu, 0.15f);
        sg_rect(c, v, x + 9.0f, y - 50.0f, 7.0f, 14.0f, 0x30303au, 1.0f);
        sg_rect(c, v, x - 16.0f, y - 12.0f, 32.0f, 7.0f, 0x30303au, 1.0f);
        break;
    case SG_PROP_CRATE:
        sg_rect(c, v, x - 15.0f, y - 28.0f, 30.0f, 28.0f, INK, 1.0f);
        sg_rect(c, v, x - 13.5f, y - 26.5f, 27.0f, 25.0f, wht ? wht : 0xb07a3eu, 1.0f);
        sg_line(c, v, x - 13.0f, y - 26.0f, x + 13.0f, y - 2.0f, 2.0f, 0x7a4e22u, 1.0f);
        sg_line(c, v, x - 13.0f, y - 2.0f, x + 13.0f, y - 26.0f, 2.0f, 0x7a4e22u, 1.0f);
        sg_rect(c, v, x - 13.5f, y - 26.5f, 27.0f, 3.0f, 0xd09a5au, 1.0f);
        break;
    case SG_PROP_SPEAKER:
        sg_rect(c, v, x - 14.0f, y - 40.0f, 28.0f, 40.0f, INK, 1.0f);
        sg_rect(c, v, x - 12.5f, y - 38.5f, 25.0f, 37.0f, wht ? wht : 0x2a2a34u, 1.0f);
        sg_circle(c, v, x, y - 27.0f, 7.0f, 0x16161cu, 1.0f);
        sg_circle(c, v, x, y - 27.0f, 3.0f + (float)(sin(time * 18.0) * 0.6), 0x55556au, 1.0f);
        sg_circle(c, v, x, y - 10.0f, 4.0f, 0x16161cu, 1.0f);
        break;
    case SG_PROP_BARREL:
        sr_fill_ellipse(c, PX(v, x), PY(v, y - 15.0f), 14.0f * v->k, 17.0f * v->k, INK, 1.0f);
        sr_fill_ellipse(c, PX(v, x), PY(v, y - 15.0f), 12.5f * v->k, 15.5f * v->k, wht ? wht : 0x3a8a3au, 1.0f);
        sg_rect(c, v, x - 12.0f, y - 22.0f, 24.0f, 2.0f, 0x1e5a1eu, 1.0f);
        sg_rect(c, v, x - 12.0f, y - 10.0f, 24.0f, 2.0f, 0x1e5a1eu, 1.0f);
        sg_circle(c, v, x, y - 16.0f, 4.0f, 0x7cff3au, 0.8f);
        break;
    default:
        sr_fill_round_rect(c, PX(v, x - 12.0f), PY(v, y - 30.0f), 24.0f * v->k, 30.0f * v->k, 3.0f * v->k, INK, 1.0f);
        sr_fill_round_rect(c, PX(v, x - 10.5f), PY(v, y - 28.5f), 21.0f * v->k, 27.0f * v->k, 2.0f * v->k, wht ? wht : 0x8a92a0u, 1.0f);
        sg_line(c, v, x - 6.0f, y - 26.0f, x - 6.0f, y - 3.0f, 1.0f, 0x5a6270u, 1.0f);
        sg_line(c, v, x + 2.0f, y - 26.0f, x + 2.0f, y - 3.0f, 1.0f, 0x5a6270u, 1.0f);
        sr_fill_ellipse(c, PX(v, x), PY(v, y - 31.0f), 14.0f * v->k, 3.5f * v->k, INK, 1.0f);
        sr_fill_ellipse(c, PX(v, x), PY(v, y - 31.0f), 12.5f * v->k, 2.6f * v->k, 0xa8b0bcu, 1.0f);
        break;
    }
}

static void draw_item(const struct sg_art *art, sr_canvas *c, const sg_view *v, const sg_game *g, const sg_item *it, double time)
{
    float x = sx_of(g, it->x), bob = it->z > 0.0f ? 0.0f : sinf((float)time * 5.0f + it->x) * 1.5f + 2.0f;
    float y = sy_of(it->y, it->z) - bob;
    if (it->t > 720 && (it->t / 6) % 2 == 0 && it->kind != SG_ITEM_PLUSH) return;
    sg_circle(c, v, x, y - 6.0f, 11.0f, 0xfff8c0u, 0.12f + 0.06f * sinf((float)time * 6.0f));
    if (art && art->ok[SG_ART_LOOT]) {
        static const float widths[] = {13, 17, 18, 10, 15, 23};
        static const float heights[] = {10, 21, 15, 18, 20, 23};
        sg_draw_effect(art, c, v, 16u + it->kind, x, y - heights[it->kind] / 2, widths[it->kind],
                       heights[it->kind], false, 1);
        return;
    }
    switch (it->kind) {
    case SG_ITEM_PUFF:
    case SG_ITEM_GOLDEN: {
        uint32_t col = it->kind == SG_ITEM_GOLDEN ? 0xffe04au : 0xff9a2au;
        int k;
        for (k = 0; k < 4; ++k) {
            float px = x - 6.0f + (float)k * 4.0f, py = y - 6.0f + sinf((float)k * 1.7f) * 2.0f;
            sg_circle(c, v, px, py, 3.6f, INK, 1.0f);
        }
        for (k = 0; k < 4; ++k) {
            float px = x - 6.0f + (float)k * 4.0f, py = y - 6.0f + sinf((float)k * 1.7f) * 2.0f;
            sg_circle(c, v, px, py, 2.8f, col, 1.0f);
            sg_circle(c, v, px - 0.8f, py - 0.8f, 0.9f, 0xffe8b0u, 1.0f);
        }
        if (it->kind == SG_ITEM_GOLDEN) sg_starburst(c, v, x, y - 6.0f, 6.0f, 14.0f, 8, (float)time, 0xfff7a0u, 0, 0.25f);
        break;
    }
    case SG_ITEM_BAG:
        sr_fill_round_rect(c, PX(v, x - 8.0f), PY(v, y - 20.0f), 16.0f * v->k, 18.0f * v->k, 2.0f * v->k, INK, 1.0f);
        sr_fill_round_rect(c, PX(v, x - 6.8f), PY(v, y - 18.8f), 13.6f * v->k, 15.6f * v->k, 1.5f * v->k, 0xe8452au, 1.0f);
        sg_circle(c, v, x, y - 11.0f, 4.0f, 0xff9a2au, 1.0f);
        sg_rect(c, v, x - 6.8f, y - 18.8f, 13.6f, 2.5f, 0xffd23fu, 1.0f);
        break;
    case SG_ITEM_SODA:
        sg_rect(c, v, x - 5.0f, y - 17.0f, 10.0f, 16.0f, INK, 1.0f);
        sg_rect(c, v, x - 4.0f, y - 16.0f, 8.0f, 14.0f, 0x2a9a3au, 1.0f);
        sg_rect(c, v, x - 4.0f, y - 12.0f, 8.0f, 4.0f, 0x7cff3au, 1.0f);
        sg_rect(c, v, x - 4.0f, y - 16.0f, 8.0f, 1.5f, 0xc8d0d8u, 1.0f);
        sg_circle(c, v, x, y - 9.0f, 9.0f, 0x7cff3au, 0.15f);
        break;
    case SG_ITEM_TROPHY:
        sg_rect(c, v, x - 6.0f, y - 4.0f, 12.0f, 4.0f, INK, 1.0f);
        sg_rect(c, v, x - 1.5f, y - 10.0f, 3.0f, 7.0f, 0xffd23fu, 1.0f);
        sg_circle(c, v, x, y - 15.0f, 6.0f, INK, 1.0f);
        sg_circle(c, v, x, y - 15.0f, 5.0f, 0xffd23fu, 1.0f);
        sg_circle(c, v, x - 1.5f, y - 16.5f, 1.5f, 0xfff8c0u, 1.0f);
        break;
    default: {
        sg_puppet_pose p;
        memset(&p, 0, sizeof(p));
        p.kind = SG_K_HERO;
        p.hero = (unsigned)(it->t / 60) % 4u;
        p.face = 1;
        p.anim = (float)time;
        p.hp = 1;
        p.state = SG_ST_TAUNT;
        sg_draw_fighter(art, c, v, x, y, 0.45f, &p);
        break;
    }
    }
}

static void draw_shot(const struct sg_art *art, sr_canvas *c, const sg_view *v, const sg_game *g, const sg_shot *s, double time)
{
    float x = sx_of(g, s->x), y = sy_of(s->y, s->z), gy = sy_of(s->y, 0);
    int k;
    (void)time;
    if (art && art->ok[SG_ART_EFFECTS] && s->warn <= 0) {
        static const float widths[] = {16, 24, 35, 12, 40, 20, 12, 16, 65, 12, 48, 28, 34, 29, 100};
        static const float heights[] = {7, 13, 16, 16, 10, 30, 12, 20, 54, 90, 38, 28, 90, 29, 23};
        float w = widths[s->kind], h = heights[s->kind], cy = y;
        float alpha = 1.0f, progress = (float)s->t / (float)s->life;
        switch (s->kind) {
        case SG_SHOT_BOMB:
        case SG_SHOT_BALL:
            sr_ring(c, PX(v, x), PY(v, gy), (s->kind == SG_SHOT_BOMB ? 16.0f : 22.0f) * v->k, v->k, 0xff6030u,
                    0.65f);
            cy -= h / 2;
            break;
        case SG_SHOT_LASER:
            h = fmaxf(1, gy - 30);
            cy = gy - h / 2;
            w = s->t <= 26 ? 2 : 10;
            break;
        case SG_SHOT_STEAM:
            if (s->t >= 110) return;
            if (s->t < 50) {
                h = 8;
                w = 9;
            }
            cy = gy - h / 2;
            alpha = 0.75f;
            break;
        case SG_SHOT_PUDDLE:
            w = 2 * s->w;
            cy = gy;
            break;
        case SG_SHOT_SHOCK:
            w = 40 + 80 * progress;
            h = w / 4;
            cy = gy;
            alpha = 1 - progress;
            break;
        case SG_SHOT_BLAST:
            w += 20 * progress;
            cy = gy - 14;
            alpha -= progress / 2;
            break;
        case SG_SHOT_WAVE:
        case SG_SHOT_RING:
        case SG_SHOT_CART:
        case SG_SHOT_BARREL:
            cy -= h / 2;
            break;
        default:
            break;
        }
        sg_draw_effect(art, c, v, s->kind, x, cy, w, h, s->vx < 0, alpha);
        return;
    }
    switch (s->kind) {
    case SG_SHOT_DART:
        sg_line(c, v, x - 6.0f, y, x + 6.0f, y, 2.4f, INK, 1.0f);
        sg_line(c, v, x - 5.0f, y, x + 5.0f, y, 1.2f, 0xf04a4au, 1.0f);
        sg_circle(c, v, x + (s->vx > 0 ? 5.0f : -5.0f), y, 1.6f, 0xffd23fu, 1.0f);
        break;
    case SG_SHOT_PUCK:
        for (k = 1; k < 5; ++k)
            sg_circle(c, v, x - sg_signf_r(s->vx) * (float)k * 7.0f, y, 7.0f - (float)k, 0x7cff3au, 0.25f);
        sr_fill_ellipse(c, PX(v, x), PY(v, y), 8.0f * v->k, 4.5f * v->k, INK, 1.0f);
        sr_fill_ellipse(c, PX(v, x), PY(v, y), 7.0f * v->k, 3.5f * v->k, 0x22262eu, 1.0f);
        sg_circle(c, v, x, y, 11.0f, 0x7cff3au, 0.18f);
        break;
    case SG_SHOT_WAVE:
        for (k = 0; k < 3; ++k)
            sr_ring(c, PX(v, x), PY(v, gy - 2.0f), (8.0f + (float)k * 5.0f) * v->k, 1.5f * v->k, 0xff86c8u,
                    0.6f - (float)k * 0.15f);
        sg_starburst(c, v, x, gy - 8.0f, 4.0f, 10.0f, 5, (float)s->t * 0.3f, 0xffffffu, 0, 0.5f);
        break;
    case SG_SHOT_SHAKE:
        sg_rect(c, v, x - 4.0f, y - 6.0f, 8.0f, 11.0f, INK, 1.0f);
        sg_rect(c, v, x - 3.0f, y - 5.0f, 6.0f, 9.0f, 0xff86c8u, 1.0f);
        sg_rect(c, v, x - 3.0f, y - 6.0f, 6.0f, 2.0f, 0xffffffu, 1.0f);
        shadow(c, v, x, s->y, s->z, 5.0f);
        break;
    case SG_SHOT_PUDDLE: {
        float a = s->t > s->life - 40 ? (float)(s->life - s->t) / 40.0f : 1.0f;
        sr_fill_ellipse(c, PX(v, x), PY(v, gy), s->w * v->k, 6.0f * v->k, 0xe85aa8u, 0.75f * a);
        sr_fill_ellipse(c, PX(v, x - 6.0f), PY(v, gy - 1.5f), 8.0f * v->k, 2.0f * v->k, 0xffc8e8u, 0.6f * a);
        break;
    }
    case SG_SHOT_RING: {
        float pulse = 1.0f + 0.15f * sinf((float)s->t * 0.8f);
        shadow(c, v, x, s->y, 0, 10.0f);
        sr_fill_ellipse(c, PX(v, x), PY(v, gy - 18.0f), 8.0f * v->k, 13.0f * pulse * v->k, 0xb07aff, 0.35f);
        sr_ring(c, PX(v, x), PY(v, gy - 18.0f), 7.0f * pulse * v->k, 2.2f * v->k, INK, 1.0f);
        sr_ring(c, PX(v, x), PY(v, gy - 18.0f), 6.0f * pulse * v->k, 1.4f * v->k, 0xe8d8ffu, 1.0f);
        sg_circle(c, v, x - 2.0f, gy - 38.0f, 2.6f, INK, 1.0f);
        sg_circle(c, v, x - 2.0f, gy - 38.0f, 1.8f, 0xffe85eu, 1.0f);
        sg_line(c, v, x + 0.4f, gy - 38.0f, x + 0.4f, gy - 46.0f, 1.2f, 0xffe85eu, 1.0f);
        break;
    }
    case SG_SHOT_DEBRIS:
        shadow(c, v, x, s->y, s->z, 5.0f);
        sg_circle(c, v, x, y, 5.0f, INK, 1.0f);
        sg_circle(c, v, x, y, 4.0f, 0x8a6a4au, 1.0f);
        sg_circle(c, v, x + 1.0f, y - 1.0f, 1.5f, 0xb8a080u, 1.0f);
        break;
    case SG_SHOT_BOMB: {
        float warn = 1.0f - s->z / 240.0f;
        sr_ring(c, PX(v, x), PY(v, gy), (16.0f - 8.0f * warn) * v->k, 1.2f * v->k, 0xff3030u, 0.5f + 0.4f * warn);
        sr_fill_ellipse(c, PX(v, x), PY(v, gy), 10.0f * v->k, 3.0f * v->k, 0xff3030u, 0.2f * warn);
        sg_circle(c, v, x, y - 6.0f, 6.5f, INK, 1.0f);
        sg_circle(c, v, x, y - 6.0f, 5.5f, 0x30303au, 1.0f);
        sg_circle(c, v, x - 1.5f, y - 7.5f, 1.6f, 0x8a8aa0u, 1.0f);
        sg_circle(c, v, x + 3.0f, y - 13.0f, 2.0f + (float)(s->t % 4), 0xffd23fu, 0.9f);
        break;
    }
    case SG_SHOT_BLAST: {
        float t = (float)s->t / (float)s->life;
        sg_starburst(c, v, x, gy - 14.0f, 14.0f + t * 12.0f, 30.0f + t * 10.0f, 9, (float)s->t * 0.2f, 0xffb03au, INK, 1.0f - t * 0.6f);
        sg_starburst(c, v, x, gy - 14.0f, 8.0f + t * 8.0f, 18.0f + t * 6.0f, 7, -(float)s->t * 0.2f, 0xfff0a0u, 0, 1.0f - t * 0.5f);
        break;
    }
    case SG_SHOT_LASER: {
        bool live = s->t > 26;
        float w = live ? 7.0f + 2.0f * sinf((float)s->t * 1.3f) : 1.0f;
        sr_fill_ellipse(c, PX(v, x), PY(v, gy), 14.0f * v->k, 4.0f * v->k, 0xff3030u, live ? 0.6f : 0.3f);
        sg_line(c, v, x, 30.0f, x, gy, w + 3.0f, 0xff3030u, live ? 0.45f : 0.6f);
        if (live) sg_line(c, v, x, 30.0f, x, gy, w * 0.4f, 0xffe0e0u, 1.0f);
        if (live && (s->t % 3) == 0) sg_starburst(c, v, x, gy - 3.0f, 3.0f, 9.0f, 6, (float)s->t, 0xffe08au, 0, 0.8f);
        break;
    }
    case SG_SHOT_CART: {
        if (s->warn > 0) {
            float ex = s->vx < 0 ? (float)SG_CAM_W - 14.0f : 14.0f;
            if ((s->warn / 6) % 2 == 0) {
                sg_starburst(c, v, ex, gy - 14.0f, 9.0f, 14.0f, 8, 0.0f, 0xffd23fu, INK, 1.0f);
                sg_text_bold(c, v, ex, gy - 22.0f, "!", 12.0f, 0xe0303au, 1, 1.0f);
            }
            sr_fill_ellipse(c, PX(v, (float)SG_CAM_W * 0.5f), PY(v, gy), (float)SG_CAM_W * 0.5f * v->k, 5.0f * v->k, 0xff3030u, 0.08f);
            break;
        }
        shadow(c, v, x, s->y, 0, 20.0f);
        sg_circle(c, v, x - 12.0f, gy - 3.0f, 3.5f, INK, 1.0f);
        sg_circle(c, v, x + 12.0f, gy - 3.0f, 3.5f, INK, 1.0f);
        {
            float px[4] = {PX(v, x - 20.0f), PX(v, x + 20.0f), PX(v, x + 15.0f), PX(v, x - 15.0f)};
            float py[4] = {PY(v, gy - 34.0f), PY(v, gy - 34.0f), PY(v, gy - 9.0f), PY(v, gy - 9.0f)};
            sr_fill_polygon_aa(c, px, py, 4, INK, 1.0f);
        }
        for (k = 0; k < 5; ++k) sg_line(c, v, x - 17.0f + (float)k * 8.5f, gy - 32.0f, x - 13.0f + (float)k * 6.5f, gy - 11.0f, 1.0f, 0xc8d0dau, 1.0f);
        for (k = 0; k < 3; ++k) sg_line(c, v, x - 18.0f + (float)k * 1.6f, gy - 32.0f + (float)k * 9.0f, x + 18.0f - (float)k * 1.6f, gy - 32.0f + (float)k * 9.0f, 1.0f, 0xc8d0dau, 1.0f);
        sg_line(c, v, x + 20.0f * -sg_signf_r(s->vx), gy - 34.0f, x + 26.0f * -sg_signf_r(s->vx), gy - 40.0f, 2.0f, 0xe0303au, 1.0f);
        for (k = 0; k < 3; ++k) sg_line(c, v, x - sg_signf_r(s->vx) * (26.0f + (float)k * 8.0f), gy - 30.0f + (float)k * 9.0f, x - sg_signf_r(s->vx) * (40.0f + (float)k * 8.0f), gy - 30.0f + (float)k * 9.0f, 1.2f, 0xffffffu, 0.5f);
        break;
    }
    case SG_SHOT_BARREL: {
        if (s->warn > 0) {
            if ((s->warn / 6) % 2 == 0) {
                sg_starburst(c, v, (float)SG_CAM_W - 14.0f, gy - 14.0f, 9.0f, 14.0f, 8, 0.0f, 0x7cff3au, INK, 1.0f);
                sg_text_bold(c, v, (float)SG_CAM_W - 14.0f, gy - 22.0f, "!", 12.0f, 0x1b1124u, 1, 1.0f);
            }
            break;
        }
        shadow(c, v, x, s->y, s->z, 14.0f);
        sg_circle(c, v, x, y - 13.0f, 14.0f, INK, 1.0f);
        sg_circle(c, v, x, y - 13.0f, 12.5f, 0x3a8a3au, 1.0f);
        for (k = 0; k < 3; ++k) {
            float a = s->spin + (float)k * 2.09f;
            sg_line(c, v, x, y - 13.0f, x + cosf(a) * 12.0f, y - 13.0f + sinf(a) * 12.0f, 2.0f, 0x1e5a1eu, 1.0f);
        }
        sg_circle(c, v, x, y - 13.0f, 4.0f, 0x7cff3au, 1.0f);
        break;
    }
    case SG_SHOT_STEAM: {
        if (s->t < 50) {
            if ((s->t / 5) % 2 == 0) sg_circle(c, v, x + sinf((float)s->t) * 4.0f, gy - 6.0f - (float)(s->t % 10), 3.0f, 0xe8f0f8u, 0.6f);
        } else if (s->t < 110) {
            float a = 0.55f + 0.15f * sinf((float)s->t * 0.7f);
            sr_fill_rect(c, PX(v, x - 12.0f), PY(v, gy - 90.0f), 24.0f * v->k, 90.0f * v->k, 0xe8f0f8u, a * 0.5f);
            sr_fill_ellipse(c, PX(v, x), PY(v, gy - 90.0f), 18.0f * v->k, 10.0f * v->k, 0xe8f0f8u, a * 0.6f);
        }
        break;
    }
    case SG_SHOT_BALL: {
        float warn = 1.0f - s->z / 250.0f;
        sr_fill_ellipse(c, PX(v, x), PY(v, gy), (10.0f + 14.0f * warn) * v->k, (3.0f + 4.0f * warn) * v->k, 0x000000u, 0.25f + 0.3f * warn);
        sr_ring(c, PX(v, x), PY(v, gy), 22.0f * v->k, 1.0f * v->k, 0xffffffu, 0.4f * warn);
        sg_line(c, v, x, y - 60.0f, x, 0.0f, 1.0f, 0x9a9aa6u, 1.0f);
        sg_circle(c, v, x, y - 14.0f, 14.0f, INK, 1.0f);
        sg_circle(c, v, x, y - 14.0f, 13.0f, 0xc8d0e0u, 1.0f);
        for (k = 0; k < 12; ++k)
            sg_rect(c, v, x - 9.0f + (float)(k % 4) * 5.0f, y - 22.0f + (float)(k / 4) * 6.0f, 3.5f, 3.5f, (k + s->t / 4) % 3 == 0 ? 0xffffffu : 0x8a92a8u, 1.0f);
        break;
    }
    case SG_SHOT_SHOCK: {
        float t = (float)s->t / (float)s->life;
        sr_ring(c, PX(v, x), PY(v, gy), (20.0f + 40.0f * t) * v->k, 3.0f * v->k, 0xffffffu, 1.0f - t);
        sr_ring(c, PX(v, x), PY(v, gy), (14.0f + 30.0f * t) * v->k, 2.0f * v->k, 0xffd23fu, 1.0f - t);
        break;
    }
    default:
        sg_circle(c, v, x, y, 4.0f, 0xffffffu, 1.0f);
        break;
    }
}

static void draw_fx(const struct sg_art *art, sr_canvas *c, const sg_view *v, const sg_game *g, const sg_fx *f)
{
    float x = sx_of(g, f->x), y = sy_of(f->y, f->z), t = (float)f->t / (float)f->life;
    float a = 1.0f - t;
    if (art && art->ok[SG_ART_LOOT]) {
        static const int cells[SG_FX_KIND_COUNT] = {
            -1,-1,6,8,-1,10,7,9,11,-1,-1
        };
        int cell = cells[f->kind];
        if (cell >= 0) {
            float size = f->size * (f->kind == SG_FX_RING ? 0.6f + 2 * t : 1.5f + t);
            sg_draw_effect(art, c, v, 16u + (unsigned)cell, x, y, size, size, false, a);
            return;
        }
    }
    switch (f->kind) {
    case SG_FX_SPARK:
        if (art && art->ok[SG_ART_EFFECTS]) {
            float size = f->size * (1.4f + t);
            sg_draw_effect(art, c, v, 15, x, y, size, size, false, a);
            break;
        }
        sg_starburst(c, v, x, y, f->size * 0.35f * (1.0f - t * 0.5f), f->size * (0.7f + t * 0.5f), 7, f->spin, f->color, 0, a);
        sg_circle(c, v, x, y, f->size * 0.3f * a, 0xffffffu, a);
        break;
    case SG_FX_BUBBLE: {
        float pop = f->t < 6 ? 0.6f + (float)f->t / 6.0f * 0.6f : f->t < 10 ? 1.2f - (float)(f->t - 6) * 0.05f : 1.0f;
        const char *w = sg_bubble_word(f->text);
        float tw = sg_text_width(v, w, 10.0f * pop);
        float fade = f->t > f->life - 8 ? (float)(f->life - f->t) / 8.0f : 1.0f;
        sg_starburst(c, v, x, y, tw * 0.5f + 3.0f, tw * 0.5f + 9.0f, 11, f->spin, f->color, INK, fade);
        sg_text_bold(c, v, x, y - 5.0f * pop, w, 10.0f * pop, 0xe0303au, 1, fade);
        break;
    }
    case SG_FX_DUST:
        sg_circle(c, v, x, y - f->size * 0.5f, f->size * (0.5f + t), 0xc8b8a8u, 0.45f * a);
        break;
    case SG_FX_SMOKE:
        sg_circle(c, v, x, y, f->size * (0.6f + t), f->color ? f->color : 0x8a8a96u, 0.4f * a);
        break;
    case SG_FX_STAR:
        sg_starburst(c, v, x, y, f->size * 0.35f, f->size, 4, f->spin, f->color, 0, a);
        break;
    case SG_FX_DEBRIS:
        sg_rect(c, v, x - f->size * 0.5f, y - f->size * 0.5f, f->size, f->size * 0.7f, f->color ? f->color : 0x8a6a4au, a + 0.3f > 1.0f ? 1.0f : a + 0.3f);
        break;
    case SG_FX_RING:
        sr_ring(c, PX(v, x), PY(v, y), f->size * (0.3f + t) * v->k, 2.0f * v->k * a + 0.5f, f->color, a);
        break;
    case SG_FX_GLOW: {
        int k;
        for (k = 0; k < 5; ++k) {
            float ang = (float)k * 1.26f + f->spin + t * 3.0f;
            sg_circle(c, v, x + cosf(ang) * f->size * 2.0f * (0.5f + t), y - t * 20.0f + sinf(ang) * f->size, 1.4f, f->color, a);
        }
        break;
    }
    case SG_FX_SCORE:
    case SG_FX_TEXT: {
        char buf[24];
        const char *s = buf;
        if (f->value >= 0) snprintf(buf, sizeof(buf), "%d", f->value);
        else s = f->value == -1 ? "!" : f->value == -2 ? "1UP!" : f->value == -3 ? "YUM!" : f->value == -4 ? "GOLDEN!" : "GLOW UP!";
        sg_text_bold(c, v, x, y, s, f->value == -1 ? 16.0f : 8.0f, f->color, 1, a < 0.3f ? a / 0.3f : 1.0f);
        break;
    }
    default:
        break;
    }
}

/* ---- world composition ----------------------------------------------------------------------- */

typedef struct drawable {
    float depth;
    uint8_t type;   /* 0 actor, 1 prop, 2 item, 3 shot */
    uint8_t index;
} drawable;

static void sort_drawables(drawable *d, int n)
{
    int i, j;
    for (i = 1; i < n; ++i) {
        drawable t = d[i];
        for (j = i - 1; j >= 0 && d[j].depth > t.depth; --j) d[j + 1] = d[j];
        d[j + 1] = t;
    }
}

static void draw_actor(const struct sg_art *art, sr_canvas *c, const sg_view *v, const sg_game *g, const sg_actor *a, double time)
{
    sg_puppet_pose p;
    float x = sx_of(g, a->x), y = sy_of(a->y, a->z);
    if (x < -90.0f || x > (float)SG_CAM_W + 90.0f) return;
    if (a->state == SG_ST_DEAD && (a->t / 4) % 2 == 1) return;
    if (a->kind == SG_K_HERO && a->invuln > 0 && a->state != SG_ST_ATTACK && (a->invuln / 4) % 2 == 1 && a->invuln < 140) return;
    sg_pose_from_actor(&p, a);
    if (a->kind == SG_K_HERO && a->hp > 0 && (g->phase == SG_PHASE_CLEAR || g->phase == SG_PHASE_VICTORY)) {
        p.state = SG_ST_TAUNT;
        p.t = g->phase_t;
    }
    sg_draw_fighter(art, c, v, x, y, 1.0f, &p);
    if (a->dizzy > 0 || (a->state == SG_ST_DOWN && a->hp > 0 && a->kind != SG_K_HERO && a->t > 10)) {
        int k;
        float hy = y - (a->state == SG_ST_DOWN ? 18.0f : sg_actor_height(a) + 6.0f);
        for (k = 0; k < 3; ++k) {
            float ang = (float)time * 5.0f + (float)k * 2.09f;
            float ax = x + cosf(ang) * 10.0f, ay = hy + sinf(ang) * 3.0f;
            if (art && art->ok[SG_ART_LOOT])
                sg_draw_effect(art, c, v, 24, ax, ay, 6, 6, false, 1);
            else
                sg_starburst(c, v, ax, ay, 1.2f, 3.2f, 4, ang, 0xffe85eu, INK, 1.0f);
        }
    }
    /* player tags */
    if (a->kind == SG_K_HERO && a->player >= 0 && (g->players[0].joined && g->players[1].joined)) {
        const char *tag = a->player == 0 ? "1P" : "2P";
        float ty = y - sg_actor_height(a) - 16.0f;
        float px[3] = {PX(v, x - 3.0f), PX(v, x + 3.0f), PX(v, x)}, py[3] = {PY(v, ty + 9.0f), PY(v, ty + 9.0f), PY(v, ty + 13.0f)};
        sr_fill_polygon_aa(c, px, py, 3, sg_hero_info(a->hero)->color, 0.9f);
        sg_text_bold(c, v, x, ty - 1.0f, tag, 7.5f, sg_hero_info(a->hero)->color, 1, 0.9f);
    }
}

void sg_draw_world(struct sg_renderer *r, sr_canvas *c, const sg_view *v0, const sg_game *g, double time)
{
    sg_view vv;
    const sg_view *v = &vv;
    drawable d[SG_MAX_ACTORS + SG_MAX_PROPS + SG_MAX_ITEMS + SG_MAX_SHOTS];
    int n = 0, i;
    world_view(&vv, v0);
    if (g->shake * r->shake_scale > 0.3f) {
        vv.shake_x = sinf((float)g->tick * 2.7f) * g->shake * r->shake_scale * vv.k * 0.6f;
        vv.shake_y = cosf((float)g->tick * 3.3f) * g->shake * r->shake_scale * vv.k * 0.5f;
    }
    r->frame++;
    backdrop_world(r, c, v, g->stage, g->cam_x, time, g->elevator > 0 && g->locked ? g->elevator_y + 1.0f : 0.0f);
    sr_canvas_set_clip(c, (int)v0->ox, (int)v0->oy, (int)((float)SG_VIEW_W * v0->k) + 1, (int)((float)SG_VIEW_H * v0->k) + 1);
    /* shadows */
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        const sg_actor *a = &g->actors[i];
        if (!a->used || a->kind == SG_K_DOOMBALL) continue;
        if (a->state == SG_ST_DEAD && (a->t / 4) % 2 == 1) continue;
        shadow(c, v, sx_of(g, a->x), a->y, a->z, sg_actor_width(a) * (a->state == SG_ST_DOWN ? 2.0f : 1.4f));
    }
    for (i = 0; i < SG_MAX_ACTORS; ++i)
        if (g->actors[i].used && g->actors[i].kind == SG_K_DOOMBALL) shadow(c, v, sx_of(g, g->actors[i].x), g->actors[i].y, 0, 40.0f);
    for (i = 0; i < SG_MAX_ITEMS; ++i)
        if (g->items[i].used) shadow(c, v, sx_of(g, g->items[i].x), g->items[i].y, g->items[i].z, 8.0f);
    for (i = 0; i < SG_MAX_SHOTS; ++i) {
        const sg_shot *s = &g->shots[i];
        if (s->used && (s->kind == SG_SHOT_PUDDLE || s->kind == SG_SHOT_STEAM)) draw_shot(r->art, c, v, g, s, time);
    }
    for (i = 0; i < SG_MAX_ACTORS; ++i)
        if (g->actors[i].used) d[n++] = (drawable){g->actors[i].y + (g->actors[i].state == SG_ST_GRABBED ? 0.6f : 0.0f), 0, (uint8_t)i};
    for (i = 0; i < SG_MAX_PROPS; ++i)
        if (g->props[i].used) d[n++] = (drawable){g->props[i].y - 0.5f, 1, (uint8_t)i};
    for (i = 0; i < SG_MAX_ITEMS; ++i)
        if (g->items[i].used) d[n++] = (drawable){g->items[i].y - 0.2f, 2, (uint8_t)i};
    for (i = 0; i < SG_MAX_SHOTS; ++i) {
        const sg_shot *s = &g->shots[i];
        if (s->used && s->kind != SG_SHOT_PUDDLE && s->kind != SG_SHOT_STEAM) d[n++] = (drawable){s->y + 0.3f, 3, (uint8_t)i};
    }
    sort_drawables(d, n);
    for (i = 0; i < n; ++i) {
        switch (d[i].type) {
        case 0: draw_actor(r->art, c, v, g, &g->actors[d[i].index], time); break;
        case 1: draw_prop(c, v, g, &g->props[d[i].index], time); break;
        case 2: draw_item(r->art, c, v, g, &g->items[d[i].index], time); break;
        default: draw_shot(r->art, c, v, g, &g->shots[d[i].index], time); break;
        }
    }
    for (i = 0; i < SG_MAX_FX; ++i)
        if (g->fx[i].used) draw_fx(r->art, c, v, g, &g->fx[i]);
    if (g->flash > 0.0f) sg_rect(c, v0, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, g->flash_color, g->flash * 0.6f * r->flash_scale);
    sr_canvas_reset_clip(c);
}

/* ---- HUD ---------------------------------------------------------------------------------------- */

static void bar(sr_canvas *c, const sg_view *v, float x, float y, float w, float h, float frac, uint32_t col, bool right)
{
    float f = frac < 0.0f ? 0.0f : frac > 1.0f ? 1.0f : frac;
    sg_rect(c, v, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, INK, 1.0f);
    sg_rect(c, v, x, y, w, h, 0x3a2a44u, 1.0f);
    if (right) sg_rect(c, v, x + w * (1.0f - f), y, w * f, h, col, 1.0f);
    else sg_rect(c, v, x, y, w * f, h, col, 1.0f);
    sg_rect(c, v, x, y, w, h * 0.35f, 0xffffffu, 0.18f);
}

static uint32_t hp_color(float f)
{
    return f > 0.5f ? 0x5ee85au : f > 0.25f ? 0xffd23fu : 0xff4a4au;
}

static void player_panel(struct sg_renderer *r, sr_canvas *c, const sg_view *v, const sg_game *g, unsigned pi, double time)
{
    const sg_player *p = &g->players[pi];
    const sg_hero_def *h = sg_hero_info(p->hero);
    const sg_actor *a = p->actor >= 0 ? &g->actors[p->actor] : NULL;
    bool right = pi == 1;
    float W = 150.0f, H = 31.0f;
    float x = right ? (float)SG_VIEW_W - W - 4.0f : 4.0f, y = 4.0f;
    float hp = a && a->used ? (float)a->hp / (float)(a->max_hp > 0 ? a->max_hp : 1) : 0.0f;
    float px0 = right ? x + W - 27.0f : x + 3.0f;      /* portrait box */
    float ix0 = right ? x + 4.0f : x + 29.0f;          /* info column */
    float iw = W - 33.0f;
    char buf[48];
    int k;
    if (!p->joined) return;
    sg_panel(c, v, x, y, W, H, 0x2a1d3eu, h->color, 0.94f);
    sg_rect(c, v, px0, y + 3.0f, 24.0f, 25.0f, h->color_dark, 1.0f);
    sg_draw_art(r, c, v, SG_ART_HERO0 + p->hero, px0, y + 3.0f, 24.0f, 25.0f, 1.0f, true, right);
    sg_text_bold(c, v, right ? ix0 + iw : ix0, y + 3.0f, h->name, 8.0f, h->color, right ? 2 : 0, 1.0f);
    snprintf(buf, sizeof(buf), "%07u", p->score);
    sg_text(c, v, right ? ix0 : ix0 + iw, y + 3.0f, buf, 8.0f, 0xfff4d0u, right ? 0 : 2, 1.0f);
    bar(c, v, ix0, y + 14.5f, iw, 5.0f, hp, hp_color(hp), right);
    if (hp > 0.0f && hp <= 0.25f && (int)(time * 4.0) % 2 == 0)
        sg_rect(c, v, ix0, y + 14.5f, iw, 5.0f, 0xffffffu, 0.25f);
    for (k = 0; k < 3; ++k) {
        float fill = p->meter - (float)k;
        float mx = right ? ix0 + iw - 4.0f - (float)k * 9.0f : ix0 + 4.0f + (float)k * 9.0f, my = y + 25.5f;
        sg_circle(c, v, mx, my, 3.6f, INK, 1.0f);
        sg_circle(c, v, mx, my, 2.8f, 0x23402au, 1.0f);
        if (fill > 0.0f) {
            float f = fill > 1.0f ? 1.0f : fill;
            sg_circle(c, v, mx, my, 2.8f * f, 0x7cff3au, 1.0f);
            if (f >= 1.0f) sg_circle(c, v, mx, my, 5.0f, 0x7cff3au, 0.2f + 0.15f * (float)sin(time * 6.0 + k));
        }
    }
    if (p->out) snprintf(buf, sizeof(buf), "%s", g->phase == SG_PHASE_PLAY && g->mode == SG_MODE_STORY ? "ATTACK=JOIN" : "OUT");
    else snprintf(buf, sizeof(buf), "x%d", p->lives);
    sg_text(c, v, right ? ix0 + iw - 32.0f : ix0 + 32.0f, y + 21.0f, buf, 8.0f, p->out ? 0xff8a8au : 0xffffffu,
            right ? 2 : 0, 1.0f);
    if (p->combo >= 3 && p->combo_t > 0) {
        snprintf(buf, sizeof(buf), "%d HITS!", p->combo);
        sg_text_bold(c, v, right ? x + W - 4.0f : x + 4.0f, y + H + 19.0f, buf, 10.0f + (p->combo_t > 70 ? 2.0f : 0.0f),
                     p->combo >= 10 ? 0xff5ec8u : 0xffd23fu, right ? 2 : 0, p->combo_t < 20 ? (float)p->combo_t / 20.0f : 1.0f);
    }
    /* last enemy hit */
    if (p->foe_t > 0 && p->foe >= 0 && p->foe < SG_MAX_ACTORS && g->actors[p->foe].used &&
        !sg_enemy_info(g->actors[p->foe].kind)->boss) {
        const sg_actor *e = &g->actors[p->foe];
        float fa = (float)p->foe_t / 30.0f > 1.0f ? 1.0f : (float)p->foe_t / 30.0f;
        float ex = right ? x + W - 74.0f : x + 4.0f;
        sg_text_bold(c, v, right ? ex + 70.0f : ex, y + H + 3.0f, sg_enemy_info(e->kind)->name, 7.5f, 0xffffffu, right ? 2 : 0, fa);
        bar(c, v, ex, y + H + 12.0f, 70.0f, 3.0f, (float)e->hp / (float)(e->max_hp > 0 ? e->max_hp : 1), 0xff8a3au, right);
    }
}

static void banners(sr_canvas *c, const sg_view *v, const sg_game *g, double time)
{
    unsigned i;
    for (i = 0; i < SG_MAX_BANNERS; ++i) {
        const sg_banner *b = &g->banners[i];
        float in, out, a, slide;
        if (b->life == 0) continue;
        if (b->style == 3 && g->phase == SG_PHASE_CLEAR) continue;   /* the tally panel says it */
        in = b->t < 12 ? (float)b->t / 12.0f : 1.0f;
        out = b->t > b->life - 15 ? (float)(b->life - b->t) / 15.0f : 1.0f;
        a = in < out ? in : out;
        slide = (1.0f - in) * 300.0f;
        switch (b->style) {
        case 0:
            sg_rect(c, v, 0, 92.0f, (float)SG_VIEW_W, 52.0f, INK, 0.75f * a);
            sg_rect(c, v, 0, 92.0f, (float)SG_VIEW_W, 2.0f, sg_stage_accent(g->stage), a);
            sg_rect(c, v, 0, 142.0f, (float)SG_VIEW_W, 2.0f, sg_stage_accent(g->stage), a);
            sg_text_bold(c, v, 240.0f - slide, 98.0f, b->top, 14.0f, sg_stage_accent(g->stage), 1, a);
            sg_text_bold(c, v, 240.0f + slide, 120.0f, b->bottom, 12.0f, 0xffffffu, 1, a);
            break;
        case 1:
            sg_rect(c, v, 0, 88.0f, (float)SG_VIEW_W, 60.0f, 0x3a0a14u, 0.85f * a);
            sg_halftone(c, v, 0, 88.0f, (float)SG_VIEW_W, 60.0f, 6.0f, 0xe0303au, 0.4f * a, (float)time);
            sg_rect(c, v, 0, 88.0f, (float)SG_VIEW_W, 3.0f, 0xffd23fu, a);
            sg_rect(c, v, 0, 145.0f, (float)SG_VIEW_W, 3.0f, 0xffd23fu, a);
            sg_text_bold(c, v, 240.0f - slide, 94.0f, b->top, 16.0f, 0xffd23fu, 1, a);
            sg_text_bold(c, v, 240.0f + slide, 122.0f, b->bottom, 8.0f, 0xffffffu, 1, a);
            break;
        case 2:
            sg_text_bold(c, v, 240.0f, 70.0f, b->top, 24.0f + 4.0f * (float)sin(time * 8.0), 0x7cff3au, 1, a);
            if (b->bottom[0]) sg_text_bold(c, v, 240.0f, 100.0f, b->bottom, 9.0f, 0xffffffu, 1, a);
            break;
        default:
            sg_text_bold(c, v, 240.0f, 34.0f, b->top, 12.0f, 0xffd23fu, 1, a);
            if (b->bottom[0]) sg_text_bold(c, v, 240.0f, 52.0f, b->bottom, 8.0f, 0xffffffu, 1, a);
            break;
        }
    }
}

static void clear_panel(struct sg_renderer *r, sr_canvas *c, const sg_view *v, const sg_game *g, double time)
{
    float in = g->phase_t < 24 ? (float)g->phase_t / 24.0f : 1.0f, out = g->phase_t > 300 ? (float)(330 - g->phase_t) / 30.0f : 1.0f;
    float a = in < out ? in : out, slide = (1.0f - in) * 260.0f;
    bool last = g->mode == SG_MODE_STORY && g->stage + 1u >= sg_stage_count();
    unsigned p, n = 0;
    char buf[64];
    if (a <= 0.0f) return;
    sg_rect(c, v, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, INK, 0.35f * a);
    sg_starburst(c, v, 240.0f, 84.0f, 70.0f, 120.0f, 18, (float)time * 0.2f, sg_stage_accent(g->stage), 0, 0.18f * a);
    sg_text_logo(c, v, 240.0f - slide, 52.0f, last ? "FLUFFINGTON IS TOAST!" : "STAGE CLEAR!", last ? 24.0f : 32.0f, 0xfff36au,
                 0xff8a2au, time, 2.0f);
    for (p = 0; p < SG_MAX_PLAYERS; ++p) n += g->players[p].joined ? 1u : 0u;
    for (p = 0; p < SG_MAX_PLAYERS; ++p) {
        const sg_player *pl = &g->players[p];
        const sg_hero_def *h = sg_hero_info(pl->hero);
        float x = n > 1 ? 34.0f + (float)p * 214.0f : 140.0f, y = 112.0f;
        float pa = g->phase_t > 30 + (int)p * 15 ? a : 0.0f;
        if (!pl->joined || pa <= 0.0f) continue;
        sg_panel(c, v, x, y, 198.0f, 78.0f, 0x231636u, h->color, 0.95f * pa);
        sg_rect(c, v, x + 4.0f, y + 4.0f, 56.0f, 70.0f, h->color_dark, pa);
        sg_draw_art(r, c, v, SG_ART_HERO0 + pl->hero, x + 4.0f, y + 4.0f, 56.0f, 70.0f, pa, true, false);
        sg_text_bold(c, v, x + 66.0f, y + 5.0f, h->name, 10.0f, h->color, 0, pa);
        snprintf(buf, sizeof(buf), "SCORE %u", pl->score);
        sg_text(c, v, x + 66.0f, y + 22.0f, buf, 8.0f, 0xfff4d0u, 0, pa);
        snprintf(buf, sizeof(buf), "KOS %u   BEST COMBO %d", pl->kos, pl->best_combo);
        sg_text(c, v, x + 66.0f, y + 36.0f, buf, 7.5f, 0xc8b8e0u, 0, pa);
        sg_text(c, v, x + 66.0f, y + 50.0f, "STAGE BONUS +3000", 7.5f, 0x7cff3au, 0, pa);
        sg_text(c, v, x + 66.0f, y + 62.0f, "HEALTH BONUS: 50/HP", 7.5f, 0x7cff3au, 0, pa);
    }
}

void sg_draw_hud(struct sg_renderer *r, sr_canvas *c, const sg_view *v, const sg_game *g, double time, bool hints)
{
    unsigned p;
    char buf[64];
    sr_canvas_set_clip(c, (int)v->ox, (int)v->oy, (int)((float)SG_VIEW_W * v->k) + 1, (int)((float)SG_VIEW_H * v->k) + 1);
    for (p = 0; p < SG_MAX_PLAYERS; ++p) player_panel(r, c, v, g, p, time);
    if (g->mode == SG_MODE_HORDE) snprintf(buf, sizeof(buf), "WAVE %d", g->horde_wave);
    else snprintf(buf, sizeof(buf), "STAGE %u", (unsigned)g->stage + 1u);
    sg_text_bold(c, v, 240.0f, 6.0f, buf, 8.0f, sg_stage_accent(g->stage), 1, 1.0f);
    if (g->mode == SG_MODE_STORY)
        sg_text(c, v, 240.0f, 17.0f, sg_difficulty_name(g->difficulty), 7.5f, 0xc8b8e0u, 1, 0.9f);
    /* boss bar */
    if (g->boss >= 0 && g->boss < SG_MAX_ACTORS && g->actors[g->boss].used && g->actors[g->boss].team == 1) {
        const sg_actor *b = &g->actors[g->boss];
        float f = (float)b->hp / (float)(b->max_hp > 0 ? b->max_hp : 1);
        sg_panel(c, v, 90.0f, 248.0f, 300.0f, 18.0f, 0x2a0a14u, 0xffd23fu, 0.92f);
        sg_text_bold(c, v, 96.0f, 251.0f, sg_enemy_info(b->kind)->name, 7.0f, 0xffd23fu, 0, 1.0f);
        bar(c, v, 222.0f, 252.0f, 162.0f, 8.0f, f, f > 0.5f ? 0xff6a3au : 0xff2a4au, false);
    }
    if (g->go_t > 0 && !g->locked && (g->go_t / 15) % 2 == 0) {
        float bx = 420.0f + (float)sin(time * 10.0) * 4.0f;
        float px[7] = {PX(v, bx - 20.0f), PX(v, bx), PX(v, bx), PX(v, bx + 22.0f), PX(v, bx), PX(v, bx), PX(v, bx - 20.0f)};
        float py[7] = {PY(v, 112.0f), PY(v, 112.0f), PY(v, 102.0f), PY(v, 120.0f), PY(v, 138.0f), PY(v, 128.0f), PY(v, 128.0f)};
        float ox[7], oy[7];
        int k;
        for (k = 0; k < 7; ++k) {
            ox[k] = px[k] + 2.0f * v->k;
            oy[k] = py[k] + 2.0f * v->k;
        }
        sr_fill_polygon_aa(c, ox, oy, 7, INK, 1.0f);
        sr_fill_polygon_aa(c, px, py, 7, 0x7cff3au, 1.0f);
        sg_text_bold(c, v, bx - 8.0f, 84.0f, "GO", 14.0f, 0x7cff3au, 1, 1.0f);
    }
    banners(c, v, g, time);
    if (g->phase == SG_PHASE_CLEAR) clear_panel(r, c, v, g, time);
    if (g->phase == SG_PHASE_CONTINUE) {
        int secs = 9 - g->phase_t / 60 + 1;
        if (secs < 0) secs = 0;
        sg_rect(c, v, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, INK, 0.55f);
        sg_text_logo(c, v, 240.0f, 70.0f, "CONTINUE?", 30.0f, 0xffd23fu, 0xff6a3au, time, 2.0f);
        snprintf(buf, sizeof(buf), "%d", secs);
        sg_text_bold(c, v, 240.0f, 112.0f, buf, 48.0f, 0xffffffu, 1, 1.0f);
        sg_text_bold(c, v, 240.0f, 186.0f, "PRESS ATTACK TO GET BACK IN THERE", 9.0f, 0x7cff3au, 1, 0.6f + 0.4f * (float)sin(time * 6.0));
    }
    if (g->phase == SG_PHASE_GAMEOVER) {
        float a = g->phase_t < 30 ? (float)g->phase_t / 30.0f : 1.0f;
        sg_rect(c, v, 0, 0, (float)SG_VIEW_W, (float)SG_VIEW_H, INK, 0.6f * a);
        sg_text_logo(c, v, 240.0f, 90.0f, "GAME OVER", 40.0f, 0xff6a6au, 0x8a1a2au, time, 2.0f);
        sg_text_bold(c, v, 240.0f, 150.0f, "THE CHEESE PUFFS ARE LOST... FOR NOW.", 9.0f, 0xffffffu, 1, a);
    }
    if (hints && g->phase == SG_PHASE_PLAY && g->stage == 0 && g->segment == 0 && !g->demo && g->mode == SG_MODE_STORY) {
        const char *h1 = g->players[1].joined ? "P1: WASD + F ATTACK  G JUMP  H SPECIAL     P2: ARROWS + J  K  L"
                                              : "MOVE: ARROWS/WASD   ATTACK: J/Z   JUMP: K/X   SPECIAL: L/C";
        sg_rect(c, v, 0, 257.0f, (float)SG_VIEW_W, 13.0f, INK, 0.6f);
        sg_text(c, v, 240.0f, 259.0f, h1, 7.5f, 0xfff4d0u, 1, 1.0f);
    }
    sr_canvas_reset_clip(c);
}
