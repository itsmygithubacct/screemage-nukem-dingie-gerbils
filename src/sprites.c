#include "sg_sprites.h"
#include "sg_png.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

enum {
    READY,
    BREATH,
    STEP_A,
    STEP_B,
    RUN_A,
    RUN_B,
    TUCK,
    CROUCH,
    WINDUP,
    STRIKE,
    RISE,
    FINISH,
    LIFT,
    RECOIL,
    SPRAWL,
    CHEER,
    SPECIAL_START,
    SPECIAL_FIRST,
    SPECIAL_SECOND,
    SPECIAL_END,
    BOSS_FIRST,
    BOSS_SECOND,
    BOSS_THIRD,
    BOSS_CHARGE,
    FRAME_COUNT
};

typedef struct clip {
    unsigned char ticks, count, frames[4];
    bool loop;
} clip;

static const clip states[SG_ST_COUNT] = {
#include "../assets/art/sprites/animations.def"
};

static unsigned active_pose(unsigned move)
{
    switch (move) {
    case SG_MV_JAB2:
    case SG_MV_KNEE:
        return RISE;
    case SG_MV_JAB3:
        return FINISH;
    case SG_MV_JUMP_ATK:
    case SG_MV_E_FLYKICK:
        return RUN_A;
    case SG_MV_FINISH:
    case SG_MV_B_SCEPTER:
        return STRIKE;
    case SG_MV_THROW_F:
    case SG_MV_THROW_B:
        return LIFT;
    case SG_MV_DASH_ATK:
    case SG_MV_E_CHARGE:
    case SG_MV_E_DIVE:
        return RUN_B;
    case SG_MV_B_SWING:
    case SG_MV_B_WAVES:
    case SG_MV_B_SUCK:
    case SG_MV_B_ROLL:
        return BOSS_FIRST;
    case SG_MV_B_FLOP:
    case SG_MV_B_SPIN_DASH:
    case SG_MV_B_SPIT:
    case SG_MV_B_BOMBS:
        return BOSS_SECOND;
    case SG_MV_B_SHAKE:
    case SG_MV_B_SUMMON:
    case SG_MV_B_SLAM:
    case SG_MV_B_LASER:
        return BOSS_THIRD;
    case SG_MV_B_BLINK:
        return TUCK;
    default:
        return STRIKE;
    }
}

unsigned sg_sprite_frame(const sg_puppet_pose *p)
{
    const clip *seq = &states[p->state < SG_ST_COUNT ? p->state : SG_ST_IDLE];
    unsigned tick = p->t > 0 ? (unsigned)p->t : 0;
    unsigned index = tick / seq->ticks;
    if (p->state == SG_ST_ATTACK && p->move != SG_MV_NONE && p->move < SG_MV_COUNT) {
        sg_actor a = {.kind = (uint8_t)p->kind, .hero = (uint8_t)p->hero};
        sg_move_def m = sg_move_info(&a, p->move);
        if (p->kind == SG_K_HERO && (p->move == SG_MV_SPECIAL || p->move == SG_MV_AIR_SPECIAL)) {
            if (tick < m.startup) return SPECIAL_START;
            if (tick < (unsigned)m.startup + m.active / 2u) return SPECIAL_FIRST;
            if (tick < (unsigned)m.startup + m.active) return SPECIAL_SECOND;
            return SPECIAL_END;
        }
        if (p->kind >= SG_K_CHAD && p->kind <= SG_K_DOOMBALL && tick < m.startup)
            return tick < m.startup / 2u ? WINDUP : BOSS_CHARGE;
        if (tick < m.startup) return p->move == SG_MV_FINISH ? FINISH : WINDUP;
        if (tick < (unsigned)m.startup + m.active) {
            if (p->move == SG_MV_E_MOP_SPIN) {
                static const unsigned spin[] = {RISE, FINISH, TUCK, STRIKE};
                return spin[((tick - m.startup) / 4) % 4];
            }
            return active_pose(p->move);
        }
        return tick < (unsigned)m.startup + m.active + m.recovery / 2u ? CROUCH : READY;
    }
    return seq->frames[seq->loop ? index % seq->count : index < seq->count ? index : seq->count - 1u];
}

/* Source and destination are both premultiplied ARGB. Sample one atlas
 * rectangle directly so animation changes never allocate a scaled canvas. */
static void blit(sr_canvas *dst, const sr_canvas *src, unsigned frame, int x, int y, int w, int h, bool flip,
                 bool flash, unsigned opacity)
{
    int sx = (int)(frame % 4) * SG_CELL, sy = (int)(frame / 4) * SG_CELL;
    int right = x + w < dst->clip_x1 ? x + w : dst->clip_x1;
    int bottom = y + h < dst->clip_y1 ? y + h : dst->clip_y1;
    for (int j = y > dst->clip_y0 ? y : dst->clip_y0; j < bottom; ++j) {
        const uint32_t *row = src->px + (sy + (j - y) * SG_CELL / h) * src->w + sx;
        for (int i = x > dst->clip_x0 ? x : dst->clip_x0; i < right; ++i) {
            int u = (i - x) * SG_CELL / w;
            uint32_t s = row[flip ? SG_CELL - 1 - u : u];
            unsigned a = s >> 24;
            if (!a) continue;
            if (flash) {
                /* Lift the drawing toward white without losing its face or outline. */
                uint32_t half_rgb = (s & 0x00fefefeu) >> 1;
                s = (a << 24) | (half_rgb + ((a + 1) / 2) * 0x010101u);
            }
            uint32_t *d = &dst->px[j * dst->w + i];
            if (a == 255 && opacity == 255) {
                *d = s;
                continue;
            }
            unsigned inv = 255 - a * opacity / 255;
            uint32_t dstpixel = *d, result = 0;
            for (unsigned shift = 0; shift < 32; shift += 8) {
                unsigned ch = (((s >> shift) & 255) * opacity + ((dstpixel >> shift) & 255) * inv) / 255;
                result |= (ch > 255 ? 255 : ch) << shift;
            }
            *d = result;
        }
    }
}

void sg_draw_fighter(const struct sg_art *art, sr_canvas *c, const sg_view *v, float x, float y, float scale,
                     const sg_puppet_pose *p)
{
    unsigned id = SG_ART_FIGHTER0 + (p->kind ? SG_HERO_COUNT + p->kind - 1 : p->hero);
    unsigned frame = sg_sprite_frame(p);
    if (frame >= BOSS_FIRST && p->kind >= SG_K_CHAD && p->kind <= SG_K_DOOMBALL) {
        id = SG_ART_BOSS_MOVES;
        frame = 4 * (p->kind - SG_K_CHAD) + frame - BOSS_FIRST;
    } else if (frame >= SPECIAL_START && frame < BOSS_FIRST && p->kind == SG_K_HERO) {
        id = SG_ART_SPECIALS;
        frame = 4 * p->hero + frame - SPECIAL_START;
    }
    if (!art || id >= SG_ART_COUNT || frame >= 16 || !art->ok[id]) {
        sg_draw_puppet(c, v, x, y, scale, p);
        return;
    }
    sg_actor standing = {.kind = (uint8_t)p->kind, .hero = (uint8_t)p->hero};
    float k = scale * v->k * sg_actor_height(&standing) / (float)SG_STANDING_HEIGHT;
    int size = (int)lroundf(k * (float)SG_CELL);
    bool flip = p->face < 0;
    if (p->state == SG_ST_ATTACK && (p->move == SG_MV_BACK_ATK || p->move == SG_MV_THROW_B) && frame != WINDUP)
        flip = !flip;
    blit(c, &art->img[id], frame,
         (int)lroundf(v->ox + v->shake_x + x * v->k - (flip ? SG_CELL - 1 - SG_FOOT_X : SG_FOOT_X) * k),
         (int)lroundf(v->oy + v->shake_y + y * v->k - (float)SG_FOOT_Y * k), size, size, flip, p->flash, 255);
    if (art->ok[SG_ART_LOOT] && p->kind && p->variant && p->state != SG_ST_DOWN && p->state != SG_ST_DEAD) {
        if (p->variant == 1)
            sg_draw_effect(art, c, v, 28, x, y - 2 * scale, 22 * scale, 9 * scale, flip, 1);
        else if (p->variant == 2)
            sg_draw_effect(art, c, v, 29, x, y - sg_actor_height(&standing) * scale * 0.52f, 7 * scale, 7 * scale,
                           flip, 1);
    }
}

void sg_draw_effect(const struct sg_art *art, sr_canvas *c, const sg_view *v, unsigned frame, float x, float y,
                    float width, float height, bool flip, float alpha)
{
    blit(c, &art->img[frame < 16 ? SG_ART_EFFECTS : SG_ART_LOOT], frame % 16,
         (int)lroundf(v->ox + v->shake_x + (x - width / 2) * v->k),
         (int)lroundf(v->oy + v->shake_y + (y - height / 2) * v->k), (int)lroundf(width * v->k),
         (int)lroundf(height * v->k), flip, false, (unsigned)lroundf(255 * fminf(1, fmaxf(0, alpha))));
}

/* Show one cycle (or one attack), retaining each change of drawing. The
 * lower strip mirrors the sequence so pivots can be checked side by side. */
bool sg_sprite_preview(const char *dir)
{
    static const char *const names[SG_ST_COUNT] = {"Idle",   "Walk", "Run",    "Jump",   "Attack",  "Hurt",
                                                   "Launch", "Down", "Get up", "Grab",   "Grabbed", "Thrown",
                                                   "Block",  "KO",   "Enter",  "Victory"};
    static const char *const moves[SG_MV_COUNT] = {
        "Ready",       "Jab 1",  "Jab 2",         "Jab 3",      "Finisher", "Jump attack", "Dash attack",
        "Back attack", "Knee",   "Throw forward", "Throw back", "Special",  "Air special", "Punch",
        "Dart",        "Charge", "Flying kick",   "Lid bash",   "Mop spin", "Dive",        "Swing",
        "Flop",        "Shake",  "Waves",         "Spin dash",  "Summon",   "Suction",     "Spit",
        "Slam",        "Roll",   "Bombs",         "Laser",      "Scepter",  "Blink"};
    static const unsigned first[] = {SG_MV_JAB1,      SG_MV_E_PUNCH,    SG_MV_E_THROW_DART, SG_MV_E_CHARGE,
                                     SG_MV_E_FLYKICK, SG_MV_E_LID_BASH, SG_MV_E_MOP_SPIN,   SG_MV_E_DIVE,
                                     SG_MV_B_SWING,   SG_MV_B_WAVES,    SG_MV_B_SUCK,       SG_MV_B_ROLL,
                                     SG_MV_B_SCEPTER};
    static const unsigned last[] = {SG_MV_AIR_SPECIAL, SG_MV_E_PUNCH,    SG_MV_E_THROW_DART, SG_MV_E_CHARGE,
                                    SG_MV_E_FLYKICK,   SG_MV_E_LID_BASH, SG_MV_E_MOP_SPIN,   SG_MV_E_DIVE,
                                    SG_MV_B_SHAKE,     SG_MV_B_SUMMON,   SG_MV_B_SLAM,       SG_MV_B_LASER,
                                    SG_MV_B_BLINK};
    struct sg_art art;
    if (mkdir(dir, 0777) && errno != EEXIST) {
        perror(dir);
        return false;
    }
    bool ok = sg_art_load(&art);
    for (unsigned id = SG_ART_FIGHTER0; ok && id < SG_ART_EFFECTS; ++id) {
        unsigned index = id - SG_ART_FIGHTER0;
        sg_puppet_pose p = {.kind = index < SG_HERO_COUNT ? 0 : index - SG_HERO_COUNT + 1,
                            .hero = index < SG_HERO_COUNT ? index : 0};
        int rows = SG_ST_COUNT + (int)(last[p.kind] - first[p.kind] + 1);
        sr_canvas c;
        if (!sr_canvas_init(&c, 900, rows * 124)) {
            ok = false;
            break;
        }
        sr_clear(&c, 0x242638u);
        sg_view v = {.k = 1, .w = c.w, .h = c.h};
        for (int row = 0; row < rows; ++row) {
            p.move = row < SG_ST_COUNT ? SG_MV_NONE : first[p.kind] + (unsigned)row - SG_ST_COUNT;
            p.state = row < SG_ST_COUNT ? (unsigned)row : SG_ST_ATTACK;
            int base = row * 124;
            sr_fill_rect(&c, 0, (float)base, 900, 1, 0x555268, 1);
            sg_text(&c, &v, 8, (float)base + 49, p.move ? moves[p.move] : names[p.state], 8, 0xffda81, 0, 1);
            const clip *seq = &states[p.state];
            sg_actor actor = {.hero = (uint8_t)p.hero, .kind = (uint8_t)p.kind};
            sg_move_def m = sg_move_info(&actor, p.move);
            int length = p.move ? m.startup + m.active + m.recovery : seq->ticks * seq->count;
            unsigned previous = FRAME_COUNT, col = 0;
            float scale = 48.0f / sg_actor_height(&actor);
            for (p.t = 0; p.t < length; ++p.t) {
                unsigned frame = sg_sprite_frame(&p);
                if (frame == previous) continue;
                previous = frame;
                /* One full rotation represents the repeated active part of mop spin. */
                if (p.move == SG_MV_E_MOP_SPIN && p.t >= m.startup + 16 && p.t < m.startup + m.active) continue;
                float x = 132 + (float)col * 88;
                p.face = 1;
                sg_draw_fighter(&art, &c, &v, x, (float)base + 59, scale, &p);
                p.face = -1;
                sg_draw_fighter(&art, &c, &v, x, (float)base + 119, scale, &p);
                ++col;
            }
        }
        const char *filename = strrchr(sg_art_path(id), '/');
        char path[4096];
        int n = snprintf(path, sizeof(path), "%s/%s", dir, filename + 1);
        ok = n > 0 && (size_t)n < sizeof(path) && sg_png_write(&c, path);
        sr_canvas_free(&c);
    }
    sg_art_free(&art);
    return ok;
}
