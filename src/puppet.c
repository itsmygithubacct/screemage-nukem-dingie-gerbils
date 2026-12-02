/* Cel-shaded puppet characters: one parametric rig for every critter (the
 * gerbils, the Fuzz Brigade weasels, Chad, Scratchmo, the Emperor) plus
 * hand-built machines (mop-bot, pigeon drone, Vacuubot, Doom Ball). Poses come
 * from the actor's state and frame data, so animation always matches the
 * hitboxes, at any resolution. */
#include "sg_render.h"

#include <math.h>
#include <string.h>

#define OUTLINE 0x1b1124u
#define PI_F 3.14159265f

static float sg_absf_puppet(float v) { return v < 0.0f ? -v : v; }

typedef struct rig {
    float scale;
    float hip_h, torso_len, torso_w, belly;
    float head_r, snout, ear_r;
    float limb_w, arm_len, leg_len;
    uint8_t species;          /* 0 gerbil, 1 weasel, 2 possum, 3 hamster */
    uint8_t outfit;           /* see draw_torso */
    uint8_t hat;
    uint8_t weapon;
    uint8_t tail;             /* 0 gerbil glow tuft, 1 weasel, 2 possum, 3 stub */
    uint32_t fur, fur_dark, face, outfit_c, outfit_dark, trim, shoe;
    bool skates, shades, chain, monocle;
} rig;

enum { OUT_JERSEY = 0, OUT_OVERALLS, OUT_HOODIE, OUT_APRON, OUT_TRACK, OUT_TANK, OUT_JACKET, OUT_CAPE };
enum { HAT_NONE = 0, HAT_HOCKEY, HAT_HARD, HAT_BEANIE, HAT_TOQUE, HAT_CAP, HAT_MOHAWK, HAT_SWEATBAND, HAT_PHONES,
       HAT_CROWN, HAT_FLATTOP };
enum { WPN_NONE = 0, WPN_STICK, WPN_HAMMER, WPN_YOYO, WPN_PAN, WPN_DART, WPN_LID, WPN_BARBELL, WPN_SCEPTER,
       WPN_RECORD };

typedef struct pz {
    float lean, bob, roll, head;
    float sh_f, el_f, sh_b, el_b;
    float hp_f, kn_f, hp_b, kn_b;
    float weapon;
    int eyes;                 /* 0 open, 1 closed, 2 squint/hurt, 3 x, 4 angry, 5 happy */
    int mouth;                /* 0 smile, 1 open, 2 grit, 3 ouch, 4 smirk */
    float smear, sm0, sm1;
    float yoyo_ext;
    bool ball, orbit, phones_scratch;
    float spin;
    float alpha;
} pz;

/* ---- transform and colour ---------------------------------------------------- */

typedef struct xf {
    float sx, sy, u, f;
    float cr, sr, px, py, drop;
    float white;
    float dark;
    float alpha;
} xf;

static float g_ol;

static uint32_t col(const xf *x, uint32_t c)
{
    if (x->dark > 0.0f) c = sr_mix(c, 0x201028u, x->dark);
    if (x->white > 0.0f) c = sr_mix(c, 0xffffffu, x->white);
    return c;
}

static void pt(const xf *x, float lx, float ly, float *X, float *Y)
{
    float dx = lx - x->px, dy = ly - x->py;
    float rx = dx * x->cr - dy * x->sr, ry = dx * x->sr + dy * x->cr;
    lx = x->px + rx;
    ly = x->py + ry - x->drop;
    *X = x->sx + x->f * lx * x->u;
    *Y = x->sy - ly * x->u;
}

static void dirv(float a, float *dx, float *dy)
{
    *dx = sinf(a);
    *dy = -cosf(a);
}

static void limb(sr_canvas *c, const xf *x, float x0, float y0, float x1, float y1, float w, uint32_t color)
{
    float X0, Y0, X1, Y1;
    pt(x, x0, y0, &X0, &Y0);
    pt(x, x1, y1, &X1, &Y1);
    sr_line(c, X0, Y0, X1, Y1, w * x->u + 2.0f * g_ol, OUTLINE, x->alpha, 0, 0);
    sr_line(c, X0, Y0, X1, Y1, w * x->u, col(x, color), x->alpha, 0, 0);
}

static void blob(sr_canvas *c, const xf *x, float lx, float ly, float r, uint32_t color, uint32_t shade)
{
    float X, Y, R = r * x->u;
    pt(x, lx, ly, &X, &Y);
    sr_fill_circle(c, X, Y, R + g_ol, OUTLINE, x->alpha);
    if (shade) {
        sr_fill_circle(c, X, Y, R, col(x, shade), x->alpha);
        sr_fill_circle(c, X - R * 0.16f * x->f, Y - R * 0.18f, R * 0.8f, col(x, color), x->alpha);
    } else {
        sr_fill_circle(c, X, Y, R, col(x, color), x->alpha);
    }
}

static void dot(sr_canvas *c, const xf *x, float lx, float ly, float r, uint32_t color, float alpha)
{
    float X, Y;
    pt(x, lx, ly, &X, &Y);
    sr_fill_circle(c, X, Y, r * x->u, col(x, color), alpha * x->alpha);
}

/* Rotated ellipse as an AA polygon, outlined. */
static void oval(sr_canvas *c, const xf *x, float lx, float ly, float rx, float ry, float ang, uint32_t color,
                 uint32_t shade, bool outline)
{
    float xs[24], ys[24], ca = cosf(ang), sa = sinf(ang);
    int i;
    if (outline) {
        for (i = 0; i < 24; ++i) {
            float t = (float)i / 24.0f * 2.0f * PI_F, ex = cosf(t) * (rx + g_ol / x->u), ey = sinf(t) * (ry + g_ol / x->u);
            pt(x, lx + ex * ca - ey * sa, ly + ex * sa + ey * ca, &xs[i], &ys[i]);
        }
        sr_fill_polygon_aa(c, xs, ys, 24, OUTLINE, x->alpha);
    }
    for (i = 0; i < 24; ++i) {
        float t = (float)i / 24.0f * 2.0f * PI_F, ex = cosf(t) * rx, ey = sinf(t) * ry;
        pt(x, lx + ex * ca - ey * sa, ly + ex * sa + ey * ca, &xs[i], &ys[i]);
    }
    sr_fill_polygon_aa(c, xs, ys, 24, col(x, shade ? shade : color), x->alpha);
    if (shade) {
        for (i = 0; i < 24; ++i) {
            float t = (float)i / 24.0f * 2.0f * PI_F, ex = cosf(t) * rx * 0.82f, ey = sinf(t) * ry * 0.8f;
            pt(x, lx - rx * 0.1f + ex * ca - ey * sa, ly + ry * 0.14f + ex * sa + ey * ca, &xs[i], &ys[i]);
        }
        sr_fill_polygon_aa(c, xs, ys, 24, col(x, color), x->alpha);
    }
}

static void poly(sr_canvas *c, const xf *x, const float *lx, const float *ly, int n, uint32_t color, bool outline)
{
    float xs[16], ys[16];
    int i;
    if (n > 16) n = 16;
    for (i = 0; i < n; ++i) pt(x, lx[i], ly[i], &xs[i], &ys[i]);
    if (outline) {
        for (i = 0; i < n; ++i) {
            int j = (i + 1) % n;
            sr_line(c, xs[i], ys[i], xs[j], ys[j], 2.0f * g_ol, OUTLINE, x->alpha, 0, 0);
        }
    }
    sr_fill_polygon_aa(c, xs, ys, (size_t)n, col(x, color), x->alpha);
}

static void stroke(sr_canvas *c, const xf *x, float x0, float y0, float x1, float y1, float w, uint32_t color,
                   float alpha)
{
    float X0, Y0, X1, Y1;
    pt(x, x0, y0, &X0, &Y0);
    pt(x, x1, y1, &X1, &Y1);
    sr_line(c, X0, Y0, X1, Y1, w * x->u > 1.0f ? w * x->u : 1.0f, col(x, color), alpha * x->alpha, 0, 0);
}

/* ---- rigs ------------------------------------------------------------------- */

static void rig_for(rig *r, const sg_puppet_pose *p)
{
    memset(r, 0, sizeof(*r));
    r->scale = 1.0f;
    r->hip_h = 17.0f;
    r->torso_len = 17.0f;
    r->torso_w = 15.0f;
    r->head_r = 9.5f;
    r->snout = 1.0f;
    r->ear_r = 5.5f;
    r->limb_w = 4.6f;
    r->arm_len = 8.5f;
    r->leg_len = 9.0f;
    r->shoe = 0xf4f4f4u;
    r->face = 0xfff2e2u;
    if (p->kind == SG_K_HERO) {
        const sg_hero_def *h = sg_hero_info(p->hero);
        r->species = 0;
        r->fur = h->fur;
        r->fur_dark = h->fur_dark;
        r->outfit_c = h->color;
        r->outfit_dark = h->color_dark;
        r->trim = 0xffffffu;
        r->tail = 0;
        switch (p->hero) {
        case SG_HERO_WEDGE:
            r->outfit = OUT_JERSEY; r->hat = HAT_HOCKEY; r->weapon = WPN_STICK; r->shoe = 0x1f3b44u;
            break;
        case SG_HERO_MABEL:
            r->outfit = OUT_OVERALLS; r->hat = HAT_HARD; r->weapon = WPN_HAMMER; r->shoe = 0x6b3b22u;
            r->face = 0xf2f2f6u;
            break;
        case SG_HERO_DOODLE:
            r->outfit = OUT_HOODIE; r->hat = HAT_BEANIE; r->weapon = WPN_YOYO; r->scale = 0.9f; r->shoe = 0xe23a3au;
            r->head_r = 10.0f;
            break;
        default:
            r->outfit = OUT_APRON; r->hat = HAT_TOQUE; r->weapon = WPN_PAN; r->torso_w = 21.0f; r->belly = 3.0f;
            r->shoe = 0x6b4a22u; r->head_r = 10.0f;
            break;
        }
        return;
    }
    {
        const sg_enemy_def *d = sg_enemy_info(p->kind);
        r->species = 1;
        r->fur = 0x9a6a44u;
        r->fur_dark = 0x6a4428u;
        r->face = 0xe8d2b4u;
        r->outfit = OUT_TRACK;
        r->outfit_c = d->color;
        r->outfit_dark = d->color_dark;
        r->trim = 0xffffffu;
        r->tail = 1;
        r->head_r = 8.0f;
        r->snout = 1.35f;
        r->ear_r = 3.6f;
        r->torso_len = 19.0f;
        r->torso_w = 13.0f;
        r->hip_h = 18.0f;
        r->limb_w = 4.0f;
        r->arm_len = 9.0f;
        r->leg_len = 9.5f;
        if (p->variant == 1) r->skates = true;
        if (p->variant == 2) {
            r->shades = true;
            r->chain = true;
            r->outfit_c = sr_mix(d->color, 0x101018u, 0.45f);
            r->outfit_dark = sr_mix(d->color_dark, 0x101018u, 0.5f);
            r->trim = 0xffd23fu;
        }
        switch (p->kind) {
        case SG_K_SLINGER: r->hat = HAT_CAP; r->weapon = WPN_DART; break;
        case SG_K_BRUISER: r->scale = 1.22f; r->torso_w = 19.0f; r->hat = HAT_FLATTOP; r->limb_w = 5.6f; break;
        case SG_K_HOPPER: r->hat = HAT_MOHAWK; break;
        case SG_K_SHIELD: r->weapon = WPN_LID; break;
        case SG_K_CHAD:
            r->scale = 1.5f; r->torso_w = 22.0f; r->belly = 2.0f; r->hat = HAT_SWEATBAND; r->weapon = WPN_BARBELL;
            r->outfit = OUT_TANK; r->limb_w = 6.4f; r->fur = 0x8f5a34u; r->fur_dark = 0x5c3820u;
            break;
        case SG_K_SCRATCHMO:
            r->species = 2; r->scale = 1.22f; r->outfit = OUT_JACKET; r->hat = HAT_PHONES; r->weapon = WPN_RECORD;
            r->fur = 0x9a9aa6u; r->fur_dark = 0x66667au; r->face = 0xf4f4f8u; r->shades = true; r->chain = true;
            r->skates = true; r->tail = 2; r->ear_r = 5.0f; r->snout = 1.45f; r->trim = 0xffd23fu;
            r->outfit_c = 0xa050d0u; r->outfit_dark = 0x6a2c90u;
            break;
        case SG_K_FLUFFINGTON:
            r->species = 3; r->scale = 0.95f; r->outfit = OUT_CAPE; r->hat = HAT_CROWN; r->weapon = WPN_SCEPTER;
            r->fur = 0xe7a94bu; r->fur_dark = 0xb07424u; r->face = 0xfbe8c8u; r->tail = 3; r->monocle = true;
            r->torso_w = 19.0f; r->belly = 3.0f; r->head_r = 10.5f; r->snout = 0.7f; r->ear_r = 3.6f;
            r->outfit_c = 0x7a2fb0u; r->outfit_dark = 0x4c1a72u;
            break;
        default: break;
        }
    }
}

/* ---- poses ------------------------------------------------------------------- */

static float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float ease_out(float t) { t = clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t); }
static float ease_in(float t) { t = clamp01(t); return t * t; }

typedef struct swing {
    float wind, strike, el_w, el_s, lean_w, lean_s;
} swing;

static void apply_swing(pz *z, const sg_puppet_pose *p, const sg_move_def *m, swing s, float rest_sh, float rest_el)
{
    int t = p->t;
    float sh, el, ln;
    if (t < m->startup) {
        float w = ease_out((float)t / (float)m->startup);
        sh = lerpf(rest_sh, s.wind, w);
        el = lerpf(rest_el, s.el_w, w);
        ln = lerpf(0.0f, s.lean_w, w);
    } else if (t < m->startup + m->active) {
        float a = ease_out((float)(t - m->startup + 1) / (float)m->active * 1.6f);
        sh = lerpf(s.wind, s.strike, a);
        el = lerpf(s.el_w, s.el_s, a);
        ln = lerpf(s.lean_w, s.lean_s, a);
        z->smear = 1.0f - (float)(t - m->startup) / (float)(m->active + 2);
        z->sm0 = s.wind;
        z->sm1 = sh;
    } else {
        float r = ease_in((float)(t - m->startup - m->active) / (float)(m->recovery > 0 ? m->recovery : 1));
        sh = lerpf(s.strike, rest_sh, r);
        el = lerpf(s.el_s, rest_el, r);
        ln = lerpf(s.lean_s, 0.0f, r);
    }
    z->sh_f = sh;
    z->el_f = el;
    z->lean += ln;
}

static void walk_cycle(pz *z, float phase, float amp, bool run)
{
    float s = sinf(phase * 2.0f * PI_F), cpos = cosf(phase * 2.0f * PI_F);
    z->hp_f = s * amp;
    z->hp_b = -s * amp;
    z->kn_f = -(cpos > 0.0f ? cpos : 0.0f) * amp * 1.3f - 0.1f;
    z->kn_b = -(cpos < 0.0f ? -cpos : 0.0f) * amp * 1.3f - 0.1f;
    z->sh_b = s * amp * 0.8f;
    z->el_b = 0.6f;
    z->bob = sg_absf_puppet(s) * (run ? 2.0f : 1.2f);
    if (run) z->lean += 0.28f;
}

static void make_pose(pz *z, const sg_puppet_pose *p, const rig *r)
{
    sg_actor fake;
    sg_move_def m;
    float breath = sinf(p->anim * 3.2f);
    memset(z, 0, sizeof(*z));
    z->alpha = 1.0f;
    /* rest stance: weapon at the ready */
    z->sh_f = 0.55f;
    z->el_f = 0.9f;
    z->sh_b = -0.25f;
    z->el_b = 0.7f;
    z->hp_f = 0.18f;
    z->kn_f = -0.15f;
    z->hp_b = -0.18f;
    z->kn_b = -0.1f;
    z->bob = breath * 0.6f;
    z->yoyo_ext = 7.0f;
    /* rest: weapon carried up on the shoulder */
    if (r->weapon == WPN_STICK || r->weapon == WPN_HAMMER || r->weapon == WPN_SCEPTER) {
        z->sh_f = 0.35f;
        z->el_f = 1.5f;
        z->weapon = 1.75f;
    } else if (r->weapon == WPN_BARBELL) {
        z->sh_f = 0.7f;
        z->el_f = 2.1f;
    } else if (r->weapon == WPN_PAN) {
        z->sh_f = 0.45f;
        z->el_f = 1.4f;
        z->weapon = 0.8f;
    }
    if (fmodf(p->anim + (float)p->variant * 0.7f, 3.7f) < 0.12f) z->eyes = 1;
    if (r->species == 1 && p->kind != SG_K_SCRATCHMO) z->mouth = 4;
    if (p->dizzy) z->eyes = 2;

    memset(&fake, 0, sizeof(fake));
    fake.kind = (uint8_t)p->kind;
    fake.hero = (uint8_t)p->hero;
    m = sg_move_info(&fake, p->move);

    switch (p->state) {
    case SG_ST_WALK:
    case SG_ST_ENTER:
        walk_cycle(z, p->walk_phase, 0.55f, false);
        if (r->skates) {
            z->hp_f = 0.35f + 0.25f * sinf(p->walk_phase * PI_F);
            z->hp_b = -0.35f - 0.25f * sinf(p->walk_phase * PI_F);
            z->kn_f = -0.2f;
            z->kn_b = -0.2f;
            z->lean += 0.2f;
        }
        break;
    case SG_ST_RUN:
        walk_cycle(z, p->walk_phase, 0.85f, true);
        z->sh_f = 0.9f + sinf(p->walk_phase * 2.0f * PI_F) * 0.3f;
        break;
    case SG_ST_JUMP:
        z->hp_f = 0.9f;
        z->kn_f = -1.5f;
        z->hp_b = 0.2f;
        z->kn_b = -1.2f;
        z->sh_f = 1.6f;
        z->sh_b = -1.4f;
        z->el_b = 0.3f;
        z->mouth = 1;
        break;
    case SG_ST_HURT:
    case SG_ST_GRABBED: {
        float j = p->state == SG_ST_GRABBED ? sinf(p->anim * 30.0f) * 0.15f : 0.0f;
        z->lean = -0.35f + j;
        z->head = -0.25f;
        z->sh_f = -0.9f;
        z->el_f = 1.3f;
        z->sh_b = 1.6f + j;
        z->el_b = 0.6f;
        z->eyes = 2;
        z->mouth = 3;
        break;
    }
    case SG_ST_LAUNCH:
    case SG_ST_THROWN:
        z->roll = p->state == SG_ST_THROWN ? (float)p->t * 0.32f : -clamp01((float)p->t * 0.08f) * 1.4f;
        z->sh_f = 2.4f;
        z->el_f = 0.4f;
        z->sh_b = -2.2f;
        z->hp_f = 0.6f;
        z->kn_f = -0.4f;
        z->hp_b = -0.5f;
        z->eyes = p->hp <= 0 ? 3 : 2;
        z->mouth = 3;
        break;
    case SG_ST_DOWN:
    case SG_ST_DEAD:
        z->roll = -1.5708f;
        z->sh_f = 2.6f;
        z->el_f = 0.3f;
        z->sh_b = 2.9f;
        z->hp_f = 0.4f;
        z->hp_b = 0.1f;
        z->kn_f = -0.6f;
        z->eyes = p->hp <= 0 ? 3 : (p->t % 50 < 30 ? 1 : 2);
        z->mouth = 3;
        z->bob = 0.0f;
        break;
    case SG_ST_GETUP:
        z->roll = -1.5708f * (1.0f - clamp01((float)p->t / 14.0f));
        z->hp_f = 1.2f * (1.0f - clamp01((float)p->t / 14.0f));
        z->kn_f = -1.6f * (1.0f - clamp01((float)p->t / 14.0f));
        z->eyes = 2;
        break;
    case SG_ST_GRAB:
        z->sh_f = 1.45f;
        z->el_f = 0.25f;
        z->sh_b = 1.3f;
        z->el_b = 0.3f;
        z->lean = 0.1f;
        z->mouth = 2;
        break;
    case SG_ST_BLOCK:
        z->sh_f = 1.3f;
        z->el_f = 0.8f;
        z->lean = -0.15f;
        z->eyes = 4;
        z->mouth = 2;
        break;
    case SG_ST_TAUNT:
        if (p->kind == SG_K_HERO || p->kind == SG_K_FLUFFINGTON) {
            float hop = sg_absf_puppet(sinf(p->anim * 7.0f));
            z->sh_f = 2.9f;
            z->el_f = 0.3f;
            z->sh_b = -2.4f;
            z->el_b = 0.6f;
            z->bob = hop * 5.0f;
            z->mouth = 1;
            z->eyes = 5;
        } else {
            z->sh_f = -0.7f;
            z->el_f = 1.9f;
            z->sh_b = -0.7f;
            z->el_b = 1.9f;
            z->lean = -0.15f;
            z->head = -0.25f + sinf(p->anim * 14.0f) * 0.08f;
            z->mouth = 1;
            z->eyes = 1;
        }
        break;
    case SG_ST_ATTACK:
        switch (p->move) {
        case SG_MV_JAB1: { swing s = {-1.0f, 1.75f, 1.3f, 0.2f, -0.1f, 0.25f}; apply_swing(z, p, &m, s, 0.55f, 0.9f); break; }
        case SG_MV_JAB2: { swing s = {2.7f, 0.9f, 0.5f, 0.3f, -0.15f, 0.2f}; apply_swing(z, p, &m, s, 0.55f, 0.9f); break; }
        case SG_MV_JAB3: { swing s = {0.4f, 1.6f, 2.0f, 0.0f, -0.05f, 0.35f}; apply_swing(z, p, &m, s, 0.55f, 0.9f); break; }
        case SG_MV_FINISH: {
            swing s = {-2.9f, 2.0f, 0.4f, 0.1f, -0.3f, 0.5f};
            apply_swing(z, p, &m, s, 0.55f, 0.9f);
            z->hp_f = 0.6f; z->kn_f = -0.4f; z->hp_b = -0.6f;
            z->mouth = 1;
            break;
        }
        case SG_MV_DASH_ATK: {
            swing s = {0.8f, 1.65f, 1.0f, 0.0f, 0.4f, 0.6f};
            apply_swing(z, p, &m, s, 0.55f, 0.9f);
            z->hp_f = 0.9f; z->kn_f = -0.3f; z->hp_b = -0.8f; z->kn_b = -0.4f;
            z->mouth = 1;
            break;
        }
        case SG_MV_JUMP_ATK:
        case SG_MV_E_FLYKICK: {
            swing s = {-2.2f, 1.5f, 0.6f, 0.1f, 0.0f, 0.2f};
            apply_swing(z, p, &m, s, 1.2f, 0.6f);
            if (p->t >= m.startup) { z->hp_f = 1.35f; z->kn_f = -0.1f; }
            else { z->hp_f = 0.9f; z->kn_f = -1.5f; }
            z->hp_b = -0.2f; z->kn_b = -1.4f; z->sh_b = -1.2f;
            z->mouth = 1;
            if (p->move == SG_MV_E_FLYKICK) { z->sh_f = 1.7f; z->el_f = 0.8f; z->smear = 0.0f; }
            break;
        }
        case SG_MV_BACK_ATK: {
            swing s = {1.4f, -2.2f, 0.3f, 0.1f, 0.15f, -0.25f};
            apply_swing(z, p, &m, s, 0.55f, 0.9f);
            z->hp_b = -0.7f;
            z->mouth = 1;
            break;
        }
        case SG_MV_KNEE:
            z->sh_f = 1.4f; z->el_f = 0.3f; z->sh_b = 1.3f; z->el_b = 0.3f;
            z->hp_f = p->t < m.startup + m.active ? 1.6f : 0.6f;
            z->kn_f = -2.0f;
            z->mouth = 2;
            break;
        case SG_MV_THROW_F: {
            float k = clamp01((float)p->t / (float)m.startup);
            z->sh_f = lerpf(1.4f, 3.0f, k);
            z->sh_b = lerpf(1.3f, 2.9f, k);
            z->el_f = z->el_b = 0.3f;
            z->lean = lerpf(-0.3f, 0.5f, k);
            z->mouth = 2;
            break;
        }
        case SG_MV_THROW_B: {
            float k = clamp01((float)p->t / (float)m.startup);
            z->sh_f = lerpf(1.4f, -2.6f, k);
            z->sh_b = lerpf(1.3f, -2.4f, k);
            z->lean = lerpf(0.0f, -0.6f, k);
            z->mouth = 2;
            break;
        }
        case SG_MV_SPECIAL:
        case SG_MV_AIR_SPECIAL:
            z->mouth = 1;
            z->eyes = 4;
            if (p->move == SG_MV_AIR_SPECIAL) {
                swing s = {-1.0f, 2.4f, 0.8f, 0.0f, 0.3f, 0.9f};
                apply_swing(z, p, &m, s, 0.55f, 0.9f);
                z->hp_f = -0.4f; z->hp_b = -0.9f; z->kn_b = -0.4f;
                break;
            }
            switch (p->hero) {
            case SG_HERO_WEDGE: { swing s = {-2.7f, 1.35f, 0.2f, 0.0f, -0.25f, 0.35f}; apply_swing(z, p, &m, s, 0.55f, 0.9f);
                                  z->hp_f = 0.5f; z->hp_b = -0.6f; break; }
            case SG_HERO_MABEL: { swing s = {-3.1f, 2.35f, 0.2f, 0.0f, -0.35f, 0.55f}; apply_swing(z, p, &m, s, 0.55f, 0.9f);
                                  if (p->t < m.startup) z->bob = 6.0f * (float)p->t / (float)m.startup;
                                  z->hp_f = 0.6f; z->hp_b = -0.6f; break; }
            case SG_HERO_DOODLE: z->orbit = p->t >= m.startup && p->t < m.startup + m.active;
                                 z->sh_f = 1.57f; z->el_f = 0.0f; z->sh_b = -1.57f; z->el_b = 0.0f;
                                 z->spin = p->anim * 14.0f; break;
            default: z->ball = p->t >= m.startup / 2 && p->t < m.startup + m.active;
                     z->spin = (float)p->t * 0.45f;
                     if (!z->ball) { z->lean = 0.6f; z->sh_f = 2.0f; z->hp_f = 1.0f; z->kn_f = -1.4f; }
                     break;
            }
            break;
        case SG_MV_E_PUNCH:
        case SG_MV_B_SCEPTER: {
            swing s = {-0.6f, 1.57f, 2.2f, 0.0f, -0.15f, 0.3f};
            apply_swing(z, p, &m, s, 0.4f, 1.2f);
            z->sh_b = 0.9f; z->el_b = 1.8f;
            z->eyes = 4; z->mouth = 2;
            if (p->move == SG_MV_E_PUNCH) z->smear = 0.0f;
            break;
        }
        case SG_MV_E_THROW_DART:
        case SG_MV_B_SHAKE: {
            swing s = {-2.6f, 1.3f, 0.8f, 0.2f, -0.25f, 0.3f};
            apply_swing(z, p, &m, s, 0.4f, 1.0f);
            z->smear = 0.0f;
            break;
        }
        case SG_MV_E_CHARGE:
            if (p->t < m.startup) {
                float j = sinf((float)p->t * 2.1f) * 0.08f;
                z->lean = 0.25f + j; z->sh_f = -1.0f; z->sh_b = -1.1f; z->hp_f = 0.5f; z->kn_f = -0.9f;
                z->eyes = 4; z->mouth = 2;
            } else {
                walk_cycle(z, (float)p->t * 0.12f, 0.95f, true);
                z->lean = 0.75f; z->sh_f = -0.5f; z->sh_b = -0.8f; z->mouth = 1; z->eyes = 4;
            }
            break;
        case SG_MV_E_LID_BASH: { swing s = {0.5f, 1.65f, 1.6f, 0.1f, -0.1f, 0.3f}; apply_swing(z, p, &m, s, 1.3f, 0.8f);
                                 z->smear = 0.0f; break; }
        case SG_MV_B_SWING: { swing s = {-2.2f, 1.9f, 0.3f, 0.0f, -0.3f, 0.45f}; apply_swing(z, p, &m, s, 0.8f, 0.5f);
                              z->sh_b = z->sh_f; z->el_b = z->el_f; z->mouth = 1; break; }
        case SG_MV_B_FLOP:
            z->sh_f = 2.8f; z->sh_b = 2.7f; z->hp_f = 0.9f; z->kn_f = -1.2f; z->hp_b = 0.7f; z->kn_b = -1.2f;
            z->mouth = 1; z->eyes = 4;
            if (p->t < m.startup) { z->bob = -3.0f; z->kn_f = -0.6f; }
            break;
        case SG_MV_B_WAVES:
            z->phones_scratch = true;
            z->sh_f = 1.2f + sinf((float)p->t * 0.6f) * 0.35f; z->el_f = 1.0f;
            z->sh_b = -0.4f; z->el_b = 2.2f; z->head = sinf((float)p->t * 0.4f) * 0.15f; z->mouth = 1;
            break;
        case SG_MV_B_SPIN_DASH:
            z->lean = 0.35f; z->sh_f = 1.57f; z->sh_b = -1.57f; z->el_f = z->el_b = 0.0f;
            z->hp_f = 0.4f; z->hp_b = -0.4f; z->mouth = 1;
            break;
        case SG_MV_B_SUMMON:
        case SG_MV_B_BOMBS:
            z->sh_f = 2.8f; z->sh_b = 2.6f; z->el_f = z->el_b = 0.4f; z->mouth = 1; z->head = -0.2f;
            break;
        case SG_MV_B_BLINK:
            z->alpha = p->t < m.startup ? 1.0f - (float)p->t / (float)m.startup * 0.8f : 0.4f + 0.6f * clamp01((float)(p->t - m.startup) / 10.0f);
            z->sh_f = 2.2f;
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
    if (p->dizzy) z->eyes = 2;
}

/* ---- parts ------------------------------------------------------------------ */

static float hip_y(const rig *r, const pz *z) { return r->hip_h + z->bob; }

static void torso_points(const rig *r, const pz *z, float *tx, float *ty, float *bx, float *by)
{
    *bx = 0.0f;
    *by = hip_y(r, z);
    *tx = sinf(z->lean) * r->torso_len;
    *ty = *by + cosf(z->lean) * r->torso_len;
}

static void draw_tail(sr_canvas *c, const xf *x, const rig *r, const pz *z, float anim)
{
    float bx = -sinf(z->lean) * 2.0f - r->torso_w * 0.38f, by = hip_y(r, z) + 1.0f;
    float px[7], py[7], X[7], Y[7], w0, w1;
    float len = r->tail == 1 ? 19.0f : r->tail == 2 ? 15.0f : 15.0f;
    int i;
    if (r->tail == 3) return;
    for (i = 0; i < 7; ++i) {
        float t = (float)i / 6.0f, sw = sinf(anim * 2.6f + t * 2.4f) * 2.2f * t;
        /* droops, then curls up toward the tip */
        px[i] = bx - t * len;
        py[i] = by - 5.0f * sinf(t * 2.2f) + t * t * (r->tail == 0 ? 17.0f : 9.0f) + sw;
        pt(x, px[i], py[i], &X[i], &Y[i]);
    }
    w0 = (r->tail == 1 ? 6.0f : r->tail == 2 ? 2.8f : 2.3f) * x->u;
    w1 = (r->tail == 1 ? 3.0f : 1.6f) * x->u;
    sr_polyline(c, X, Y, 7, w0 + 2.0f * g_ol, OUTLINE, x->alpha, 0, 0, 0.0f, SR_CAP_ROUND);
    sr_polyline(c, X, Y, 4, w0, col(x, r->tail == 2 ? 0xf0b0b8u : r->fur), x->alpha, 0, 0, 0.0f, SR_CAP_ROUND);
    sr_polyline(c, X + 3, Y + 3, 4, w1 + (w0 - w1) * 0.4f,
                col(x, r->tail == 1 ? 0x3a2414u : r->tail == 2 ? 0xf0b0b8u : r->fur), x->alpha, 0, 0, 0.0f, SR_CAP_ROUND);
    if (r->tail == 0) {
        float pulse = 0.6f + 0.4f * sinf(anim * 5.0f);
        dot(c, x, px[6], py[6], 8.0f, 0x7cff3au, 0.16f * pulse);
        blob(c, x, px[6], py[6], 3.6f, 0xb6ff5cu, 0x5fd420u);
        dot(c, x, px[6] - 0.8f, py[6] + 1.0f, 1.5f, 0xf0ffd0u, 0.9f);
    }
}

static void draw_leg(sr_canvas *c, const xf *x, const rig *r, const pz *z, bool front)
{
    float hx = front ? 1.5f : -1.5f, hy = hip_y(r, z), dx, dy, kx, ky, fx, fy;
    float hp = front ? z->hp_f : z->hp_b, kn = front ? z->kn_f : z->kn_b;
    uint32_t pants = r->outfit == OUT_TRACK || r->outfit == OUT_HOODIE ? r->outfit_dark
                   : r->outfit == OUT_OVERALLS ? r->outfit_c
                   : r->outfit == OUT_JERSEY ? r->outfit_dark
                   : r->outfit == OUT_JACKET ? 0x3a3a52u : r->fur;
    uint32_t lower = r->outfit == OUT_TRACK || r->outfit == OUT_JACKET ? pants : r->fur;
    xf xx = *x;
    if (!front) xx.dark += 0.18f;
    dirv(hp, &dx, &dy);
    kx = hx + dx * r->leg_len;
    ky = hy + dy * r->leg_len;
    dirv(hp + kn, &dx, &dy);
    fx = kx + dx * r->leg_len;
    fy = ky + dy * r->leg_len;
    limb(c, &xx, hx, hy, kx, ky, r->limb_w + 1.0f, pants);
    limb(c, &xx, kx, ky, fx, fy, r->limb_w, lower);
    if (r->outfit == OUT_TRACK) stroke(c, &xx, hx, hy, fx, fy, 0.8f, r->trim, 0.9f);
    oval(c, &xx, fx + 2.2f, fy + 0.8f, 4.4f, 2.4f, 0.0f, r->shoe, 0, true);
    if (r->skates) {
        dot(c, &xx, fx - 0.5f, fy - 2.0f, 1.6f, 0x202020u, 1.0f);
        dot(c, &xx, fx + 4.5f, fy - 2.0f, 1.6f, 0x202020u, 1.0f);
        dot(c, &xx, fx - 0.5f, fy - 2.0f, 0.8f, 0xffd23fu, 1.0f);
        dot(c, &xx, fx + 4.5f, fy - 2.0f, 0.8f, 0xffd23fu, 1.0f);
    }
}

static void arm_points(const rig *r, const pz *z, bool front, float *sx, float *sy, float *ex, float *ey, float *hx,
                       float *hy)
{
    float tx, ty, bx, by, dx, dy;
    float sh = front ? z->sh_f : z->sh_b, el = front ? z->el_f : z->el_b;
    torso_points(r, z, &tx, &ty, &bx, &by);
    *sx = tx * 0.9f + (front ? 1.5f : -2.5f);
    *sy = by + (ty - by) * 0.86f;
    dirv(sh, &dx, &dy);
    *ex = *sx + dx * r->arm_len;
    *ey = *sy + dy * r->arm_len;
    dirv(sh + el, &dx, &dy);
    *hx = *ex + dx * r->arm_len;
    *hy = *ey + dy * r->arm_len;
}

static void draw_arm(sr_canvas *c, const xf *x, const rig *r, const pz *z, bool front)
{
    float sx, sy, ex, ey, hx, hy;
    uint32_t sleeve = r->outfit == OUT_JERSEY || r->outfit == OUT_HOODIE || r->outfit == OUT_TRACK ||
                              r->outfit == OUT_JACKET
                          ? r->outfit_c
                      : r->outfit == OUT_OVERALLS ? 0xf6f6f6u
                                                  : r->fur;
    uint32_t fore = r->outfit == OUT_HOODIE || r->outfit == OUT_TRACK || r->outfit == OUT_JACKET ? r->outfit_c : r->fur;
    xf xx = *x;
    if (!front) xx.dark += 0.18f;
    arm_points(r, z, front, &sx, &sy, &ex, &ey, &hx, &hy);
    limb(c, &xx, sx, sy, ex, ey, r->limb_w + 0.6f, sleeve);
    limb(c, &xx, ex, ey, hx, hy, r->limb_w, fore);
    if (r->outfit == OUT_TRACK) stroke(c, &xx, sx, sy, hx, hy, 0.7f, r->trim, 0.9f);
    if (r->outfit == OUT_JERSEY) stroke(c, &xx, sx + (ex - sx) * 0.7f, sy + (ey - sy) * 0.7f, ex, ey, r->limb_w, 0xffffffu, 0.95f);
    blob(c, &xx, hx, hy, r->limb_w * 0.62f, r->fur, 0);
}

static void weapon_tip(const rig *r, const pz *z, float sh_override, float *tx, float *ty)
{
    float sx, sy, ex, ey, hx, hy, dx, dy, len;
    pz zz = *z;
    zz.sh_f = sh_override;
    arm_points(r, &zz, true, &sx, &sy, &ex, &ey, &hx, &hy);
    len = r->weapon == WPN_STICK ? 30.0f : r->weapon == WPN_HAMMER ? 26.0f : r->weapon == WPN_PAN ? 18.0f : 10.0f;
    dirv(zz.sh_f + zz.el_f + zz.weapon, &dx, &dy);
    *tx = hx + dx * len;
    *ty = hy + dy * len;
}

static void draw_weapon(sr_canvas *c, const xf *x, const rig *r, const pz *z)
{
    float sx, sy, ex, ey, hx, hy, dx, dy, a = z->sh_f + z->el_f + z->weapon;
    arm_points(r, z, true, &sx, &sy, &ex, &ey, &hx, &hy);
    dirv(a, &dx, &dy);
    switch (r->weapon) {
    case WPN_STICK: {
        float ex2 = hx + dx * 30.0f, ey2 = hy + dy * 30.0f, nx, ny;
        dirv(a + 1.57f, &nx, &ny);
        limb(c, x, hx - dx * 4.0f, hy - dy * 4.0f, ex2, ey2, 2.2f, 0xc48a4au);
        limb(c, x, ex2, ey2, ex2 + nx * 8.0f + dx * 1.5f, ey2 + ny * 8.0f + dy * 1.5f, 3.4f, 0xc48a4au);
        stroke(c, x, ex2 + nx * 1.0f, ey2 + ny * 1.0f, ex2 + nx * 7.0f, ey2 + ny * 7.0f, 2.2f, 0x22c7b8u, 1.0f);
        stroke(c, x, hx + dx * 8.0f, hy + dy * 8.0f, hx + dx * 12.0f, hy + dy * 12.0f, 2.6f, 0x22c7b8u, 1.0f);
        break;
    }
    case WPN_HAMMER: {
        float ex2 = hx + dx * 24.0f, ey2 = hy + dy * 24.0f, nx, ny, xs[4], ys[4];
        dirv(a + 1.57f, &nx, &ny);
        limb(c, x, hx - dx * 3.0f, hy - dy * 3.0f, ex2, ey2, 2.6f, 0x8a5a30u);
        xs[0] = ex2 - nx * 9.0f - dx * 4.0f; ys[0] = ey2 - ny * 9.0f - dy * 4.0f;
        xs[1] = ex2 + nx * 9.0f - dx * 4.0f; ys[1] = ey2 + ny * 9.0f - dy * 4.0f;
        xs[2] = ex2 + nx * 9.0f + dx * 7.0f; ys[2] = ey2 + ny * 9.0f + dy * 7.0f;
        xs[3] = ex2 - nx * 9.0f + dx * 7.0f; ys[3] = ey2 - ny * 9.0f + dy * 7.0f;
        poly(c, x, xs, ys, 4, 0x9aa0aau, true);
        stroke(c, x, xs[0] + dx * 2.0f + nx, ys[0] + dy * 2.0f + ny, xs[1] + dx * 2.0f - nx, ys[1] + dy * 2.0f - ny, 1.6f,
               0xd8dde6u, 0.9f);
        break;
    }
    case WPN_YOYO: {
        float yx, yy;
        if (z->orbit) {
            int k;
            for (k = 0; k < 2; ++k) {
                float ang = z->spin + (float)k * PI_F;
                yx = sinf(ang) * 34.0f;
                yy = r->hip_h + 14.0f + cosf(ang) * 12.0f;
                stroke(c, x, hx, hy, yx, yy, 0.6f, 0xffffffu, 0.8f);
                blob(c, x, yx, yy, 4.2f, k ? 0x2a5adbu : 0xe2323au, 0);
                dot(c, x, yx, yy, 1.6f, 0xffd23fu, 1.0f);
                dot(c, x, yx, yy, 8.0f, 0x9be22du, 0.15f);
            }
            break;
        }
        if (z->smear > 0.0f) {
            float ex2, ey2;
            weapon_tip(r, z, z->sh_f, &ex2, &ey2);
            yx = hx + dx * 26.0f;
            yy = hy + dy * 26.0f;
        } else {
            yx = hx + 1.0f;
            yy = hy - z->yoyo_ext + sinf(z->spin + z->bob) * 0.5f;
        }
        stroke(c, x, hx, hy, yx, yy, 0.6f, 0xffffffu, 0.9f);
        blob(c, x, yx, yy, 4.0f, 0xe2323au, 0);
        dot(c, x, yx, yy, 1.5f, 0xffd23fu, 1.0f);
        break;
    }
    case WPN_PAN: {
        float px2 = hx + dx * 9.0f, py2 = hy + dy * 9.0f, cx2 = hx + dx * 17.0f, cy2 = hy + dy * 17.0f;
        limb(c, x, hx - dx * 2.0f, hy - dy * 2.0f, px2, py2, 2.2f, 0x2a2a2au);
        oval(c, x, cx2, cy2, 9.0f, 6.0f, -a + 1.57f, 0x3a3a3eu, 0, true);
        oval(c, x, cx2, cy2, 6.6f, 4.0f, -a + 1.57f, 0x17171au, 0, false);
        dot(c, x, cx2 - 2.0f, cy2 + 1.5f, 1.4f, 0xbfc6d0u, 0.8f);
        break;
    }
    case WPN_DART:
        limb(c, x, hx, hy, hx + dx * 7.0f, hy + dy * 7.0f, 1.2f, 0xf04a4au);
        dot(c, x, hx + dx * 7.0f, hy + dy * 7.0f, 1.5f, 0xffd23fu, 1.0f);
        break;
    case WPN_LID: {
        float lx2 = hx + dx * 3.0f, ly2 = hy + dy * 3.0f;
        oval(c, x, lx2 + 3.0f, ly2, 4.0f, 12.0f, 0.0f, 0xa8b0bcu, 0x7d8592u, true);
        stroke(c, x, lx2 + 4.5f, ly2 - 8.0f, lx2 + 4.5f, ly2 + 8.0f, 0.7f, 0xdfe6ee, 0.8f);
        dot(c, x, lx2 + 5.0f, ly2, 1.4f, 0x5d6470u, 1.0f);
        break;
    }
    case WPN_BARBELL: {
        float nx, ny, bx0, by0, bx1, by1;
        dirv(a + 1.57f, &nx, &ny);
        bx0 = hx - nx * 22.0f; by0 = hy - ny * 22.0f;
        bx1 = hx + nx * 22.0f; by1 = hy + ny * 22.0f;
        limb(c, x, bx0, by0, bx1, by1, 2.0f, 0xb8bec8u);
        blob(c, x, bx0, by0, 8.0f, 0x2a2a30u, 0x18181cu);
        blob(c, x, bx1, by1, 8.0f, 0x2a2a30u, 0x18181cu);
        dot(c, x, bx0, by0, 3.0f, 0x55555eu, 1.0f);
        dot(c, x, bx1, by1, 3.0f, 0x55555eu, 1.0f);
        break;
    }
    case WPN_SCEPTER: {
        float ex2 = hx + dx * 16.0f, ey2 = hy + dy * 16.0f;
        limb(c, x, hx - dx * 4.0f, hy - dy * 4.0f, ex2, ey2, 1.6f, 0xffd23fu);
        oval(c, x, ex2 + dx * 2.0f, ey2 + dy * 2.0f, 2.6f, 4.0f, -a, 0xf2f2e0u, 0, true);
        dot(c, x, ex2, ey2, 6.0f, 0xfff08au, 0.25f);
        break;
    }
    case WPN_RECORD:
        blob(c, x, hx + dx * 6.0f, hy + dy * 6.0f, 7.0f, 0x141418u, 0);
        dot(c, x, hx + dx * 6.0f, hy + dy * 6.0f, 2.4f, 0xe04a8au, 1.0f);
        break;
    default:
        break;
    }
}

static void draw_torso(sr_canvas *c, const xf *x, const rig *r, const pz *z, float anim)
{
    float tx, ty, bx, by, mx, my, ang;
    torso_points(r, z, &tx, &ty, &bx, &by);
    mx = (tx + bx) * 0.5f;
    my = (ty + by) * 0.5f;
    ang = -z->lean;
    if (r->outfit == OUT_CAPE) {
        float cx[5] = {tx - 3.0f, tx + 2.0f, bx - 2.0f, bx - 14.0f - sinf(anim * 4.0f) * 2.0f, bx - 12.0f};
        float cy[5] = {ty + 1.0f, ty - 1.0f, by - 14.0f, by - 16.0f, by + 2.0f};
        poly(c, x, cx, cy, 5, r->outfit_c, true);
        stroke(c, x, cx[2], cy[2], cx[3], cy[3], 2.4f, 0xffffffu, 1.0f);
    }
    switch (r->outfit) {
    case OUT_APRON:
    case OUT_TANK:
    case OUT_CAPE:
        oval(c, x, mx, my - r->belly * 0.3f, r->torso_w * 0.5f + r->belly, r->torso_len * 0.62f, ang, r->fur, r->fur_dark,
             true);
        break;
    case OUT_OVERALLS:
        oval(c, x, mx, my, r->torso_w * 0.5f, r->torso_len * 0.62f, ang, 0xf6f6f6u, 0xd8d8e0u, true);
        break;
    default:
        oval(c, x, mx, my, r->torso_w * 0.5f + r->belly, r->torso_len * 0.62f, ang, r->outfit_c, r->outfit_dark, true);
        break;
    }
    switch (r->outfit) {
    case OUT_JERSEY:
        stroke(c, x, mx - r->torso_w * 0.42f, my, mx + r->torso_w * 0.42f, my + sinf(z->lean) * 2.0f, 3.0f, 0xffffffu, 1.0f);
        break;
    case OUT_OVERALLS: {
        float px[4] = {mx - 6.0f, mx + 6.0f, bx + 7.0f, bx - 7.0f};
        float py[4] = {my + 2.0f, my + 2.0f, by - 3.0f, by - 3.0f};
        poly(c, x, px, py, 4, r->outfit_c, true);
        stroke(c, x, mx - 5.0f, my + 2.0f, tx - 4.0f, ty - 1.0f, 1.6f, r->outfit_c, 1.0f);
        stroke(c, x, mx + 5.0f, my + 2.0f, tx + 4.0f, ty - 1.0f, 1.6f, r->outfit_c, 1.0f);
        dot(c, x, mx - 4.5f, my + 1.0f, 1.2f, 0xffd23fu, 1.0f);
        dot(c, x, mx + 4.5f, my + 1.0f, 1.2f, 0xffd23fu, 1.0f);
        break;
    }
    case OUT_HOODIE:
        stroke(c, x, mx - 5.0f, my - 3.0f, mx + 5.0f, my - 3.0f, 1.0f, r->outfit_dark, 1.0f);
        stroke(c, x, tx + 1.0f, ty - 1.0f, tx + 1.5f, ty - 6.0f, 0.6f, 0xffffffu, 0.9f);
        break;
    case OUT_APRON: {
        float px[4] = {tx - 5.0f, tx + 6.0f, bx + 10.0f, bx - 6.0f};
        float py[4] = {ty - 2.0f, ty - 2.0f, by - 4.0f, by - 4.0f};
        poly(c, x, px, py, 4, r->outfit_c, true);
        stroke(c, x, bx - 4.0f, my - 2.0f, bx + 8.0f, my - 2.0f, 0.8f, r->outfit_dark, 1.0f);
        break;
    }
    case OUT_TRACK:
        stroke(c, x, tx + 1.0f, ty - 1.0f, bx + 1.0f, by + 2.0f, 0.9f, r->trim, 0.95f);
        break;
    case OUT_TANK:
        oval(c, x, mx + 1.0f, my - 1.0f, r->torso_w * 0.42f, r->torso_len * 0.52f, ang, r->outfit_c, r->outfit_dark, true);
        break;
    case OUT_JACKET:
        stroke(c, x, tx + 2.0f, ty - 2.0f, bx + 2.0f, by + 2.0f, 2.2f, 0xf4f4f8u, 0.9f);
        dot(c, x, mx - 2.0f, my + 3.0f, 2.0f, 0xffffffu, 0.35f);
        break;
    default:
        break;
    }
    if (r->chain) {
        stroke(c, x, tx - 4.0f, ty - 2.0f, mx + 2.0f, my + 3.0f, 1.0f, 0xffd23fu, 1.0f);
        stroke(c, x, mx + 2.0f, my + 3.0f, tx + 5.0f, ty - 2.0f, 1.0f, 0xffd23fu, 1.0f);
        dot(c, x, mx + 2.0f, my + 3.0f, 1.6f, 0xffd23fu, 1.0f);
    }
}

static void draw_ear(sr_canvas *c, const xf *x, const rig *r, float hx, float hy, float off, bool front)
{
    xf xx = *x;
    float er = r->ear_r;
    float ex = hx + off, ey = hy + r->head_r * 0.85f;
    if (!front) xx.dark += 0.15f;
    if (r->species == 1) ey = hy + r->head_r * 0.8f;
    blob(c, &xx, ex, ey, er, r->fur, r->fur_dark);
    dot(c, &xx, ex + 0.4f, ey - 0.2f, er * 0.55f, r->species == 2 ? 0x2a2a30u : 0xf2a0a8u, 1.0f);
}

static void draw_hat(sr_canvas *c, const xf *x, const rig *r, float hx, float hy, float anim)
{
    float hr = r->head_r;
    switch (r->hat) {
    case HAT_HOCKEY: {
        float px[7], py[7];
        int i;
        for (i = 0; i < 7; ++i) {
            float t = PI_F * (float)i / 6.0f;
            px[i] = hx - cosf(t) * (hr + 1.2f) - 0.5f;
            py[i] = hy + 1.0f + sinf(t) * (hr + 1.5f);
        }
        poly(c, x, px, py, 7, 0x22c7b8u, true);
        stroke(c, x, hx - hr, hy + 1.6f, hx + hr * 0.9f, hy + 1.6f, 1.6f, 0x12857au, 1.0f);
        dot(c, x, hx - 3.0f, hy + hr * 0.7f, 1.8f, 0xbff6f0u, 0.7f);
        /* cage pushed up */
        stroke(c, x, hx + hr * 0.2f, hy + hr + 1.0f, hx + hr + 4.0f, hy + hr - 2.0f, 0.8f, 0xc8ced6u, 1.0f);
        stroke(c, x, hx + hr * 0.6f, hy + hr + 2.0f, hx + hr + 3.0f, hy + hr * 0.4f, 0.7f, 0xc8ced6u, 1.0f);
        break;
    }
    case HAT_HARD: {
        float px[7], py[7];
        int i;
        for (i = 0; i < 7; ++i) {
            float t = PI_F * (float)i / 6.0f;
            px[i] = hx - cosf(t) * (hr + 1.0f);
            py[i] = hy + 2.0f + sinf(t) * (hr + 1.6f);
        }
        poly(c, x, px, py, 7, 0xe8459cu, true);
        limb(c, x, hx - hr - 2.0f, hy + 2.0f, hx + hr + 4.0f, hy + 2.0f, 2.0f, 0xc23580u);
        blob(c, x, hx + hr * 0.75f, hy + hr * 0.55f, 2.6f, 0xfff08au, 0);
        dot(c, x, hx + hr * 0.75f + 5.0f, hy + hr * 0.55f, 6.0f, 0xfff08au, 0.18f + 0.06f * sinf(anim * 6.0f));
        break;
    }
    case HAT_BEANIE: {
        float px[7], py[7], prop = sinf(anim * 22.0f);
        int i;
        for (i = 0; i < 7; ++i) {
            float t = PI_F * (float)i / 6.0f;
            px[i] = hx - cosf(t) * (hr + 0.8f);
            py[i] = hy + 3.0f + sinf(t) * (hr * 0.95f);
        }
        poly(c, x, px, py, 7, 0x9be22du, true);
        stroke(c, x, hx - hr, hy + 3.0f, hx + hr, hy + 3.0f, 1.6f, 0x5f9a14u, 1.0f);
        limb(c, x, hx, hy + hr + 3.0f, hx, hy + hr + 6.0f, 0.9f, 0xffd23fu);
        oval(c, x, hx + prop * 4.0f, hy + hr + 6.5f, sg_absf_puppet(prop) * 6.0f + 0.8f, 1.2f, 0.0f, 0x9be22du, 0, true);
        oval(c, x, hx - prop * 4.0f, hy + hr + 6.5f, sg_absf_puppet(prop) * 6.0f + 0.8f, 1.2f, 0.0f, 0xe2323au, 0, true);
        break;
    }
    case HAT_TOQUE:
        limb(c, x, hx - hr * 0.8f, hy + hr * 0.75f, hx + hr * 0.8f, hy + hr * 0.75f, 4.0f, 0xffc23au);
        blob(c, x, hx - 4.0f, hy + hr + 5.0f, 5.5f, 0xffd36au, 0xe0a420u);
        blob(c, x, hx + 4.0f, hy + hr + 6.0f, 5.5f, 0xffd36au, 0xe0a420u);
        blob(c, x, hx, hy + hr + 9.0f, 6.0f, 0xffd36au, 0xe0a420u);
        limb(c, x, hx - hr * 0.8f, hy + hr * 0.95f, hx + hr * 0.8f, hy + hr * 0.95f, 3.6f, 0xffc23au);
        break;
    case HAT_CAP: {
        float px[7], py[7];
        int i;
        for (i = 0; i < 7; ++i) {
            float t = PI_F * (float)i / 6.0f;
            px[i] = hx - cosf(t) * (hr + 0.5f);
            py[i] = hy + 2.0f + sinf(t) * (hr * 0.9f);
        }
        poly(c, x, px, py, 7, 0xf08a24u, true);
        limb(c, x, hx - hr, hy + 2.5f, hx - hr - 6.0f, hy + 1.5f, 2.0f, 0xb05e10u);
        break;
    }
    case HAT_MOHAWK: {
        int i;
        for (i = 0; i < 4; ++i) {
            float bx = hx - 4.0f + (float)i * 2.6f;
            float px[3] = {bx - 1.6f, bx + 1.6f, bx - 1.0f};
            float py[3] = {hy + hr - 1.0f, hy + hr - 1.0f, hy + hr + 6.0f - (float)i * 0.6f};
            poly(c, x, px, py, 3, 0xd04ae0u, true);
        }
        break;
    }
    case HAT_FLATTOP:
        limb(c, x, hx - hr * 0.8f, hy + hr + 1.0f, hx + hr * 0.6f, hy + hr + 1.0f, 3.6f, 0x2a1810u);
        break;
    case HAT_SWEATBAND:
        limb(c, x, hx - hr * 0.95f, hy + hr * 0.45f, hx + hr * 0.95f, hy + hr * 0.45f, 2.6f, 0xe0303au);
        limb(c, x, hx - hr * 0.95f, hy + hr * 0.45f, hx - hr - 4.0f, hy + hr * 0.2f - sinf(anim * 6.0f), 1.6f, 0xe0303au);
        break;
    case HAT_PHONES:
        stroke(c, x, hx - hr * 0.7f, hy + hr * 0.2f, hx - 1.0f, hy + hr + 2.0f, 1.8f, 0x2a2a34u, 1.0f);
        stroke(c, x, hx - 1.0f, hy + hr + 2.0f, hx + hr * 0.6f, hy + hr * 0.3f, 1.8f, 0x2a2a34u, 1.0f);
        blob(c, x, hx - hr * 0.6f, hy + 0.5f, 4.2f, 0x3ad0e0u, 0x1e8a9au);
        break;
    case HAT_CROWN: {
        float px[7] = {hx - 6.0f, hx - 6.0f, hx - 3.0f, hx, hx + 3.0f, hx + 6.0f, hx + 6.0f};
        float py[7] = {hy + hr - 1.0f, hy + hr + 6.0f, hy + hr + 3.0f, hy + hr + 7.0f, hy + hr + 3.0f, hy + hr + 6.0f,
                       hy + hr - 1.0f};
        poly(c, x, px, py, 7, 0xffd23fu, true);
        dot(c, x, hx, hy + hr + 2.0f, 1.3f, 0xe0303au, 1.0f);
        break;
    }
    default:
        break;
    }
}

static void draw_head(sr_canvas *c, const xf *x, const rig *r, const pz *z, float anim)
{
    float tx, ty, bx, by, hx, hy, hr = r->head_r, a = z->lean + z->head;
    float snx, sny, ex, ey;
    torso_points(r, z, &tx, &ty, &bx, &by);
    hx = tx + sinf(a) * hr * 0.5f + 1.0f;
    hy = ty + cosf(a) * hr * 0.55f + 2.0f;
    if (r->outfit == OUT_HOODIE) blob(c, x, hx - 4.0f, hy - 2.0f, hr * 0.85f, r->outfit_c, r->outfit_dark);
    draw_ear(c, x, r, hx, hy, r->species == 1 ? -4.0f : -5.5f, false);
    /* head and snout */
    if (r->species == 1 || r->species == 2) {
        oval(c, x, hx + 1.0f, hy, hr * 1.05f, hr * 0.85f, -z->head * 0.5f, r->fur, r->fur_dark, true);
        snx = hx + hr * 0.9f * r->snout;
        sny = hy - hr * 0.25f;
        oval(c, x, snx, sny, hr * 0.55f * r->snout, hr * 0.42f, -0.15f, r->face, 0, true);
    } else {
        blob(c, x, hx, hy, hr, r->fur, r->fur_dark);
        snx = hx + hr * 0.78f;
        sny = hy - hr * 0.22f;
        oval(c, x, snx, sny, hr * 0.5f * (r->snout > 0.9f ? 1.0f : 0.85f), hr * 0.42f, 0.0f, r->face, 0, true);
        if (r->species == 3 || r->hat == HAT_TOQUE) {
            blob(c, x, hx + hr * 0.25f, hy - hr * 0.45f, hr * 0.42f, r->face, 0);   /* cheek */
            dot(c, x, hx + hr * 0.25f, hy - hr * 0.45f, hr * 0.18f, 0xff9a9au, 0.5f);
        }
    }
    /* nose, whiskers, mouth */
    {
        float nx = snx + hr * 0.5f * (r->species == 1 ? r->snout : 1.0f), ny = sny + hr * 0.12f;
        blob(c, x, nx, ny, r->species == 2 ? 1.9f : 1.5f, r->species == 1 ? 0x2a1a14u : 0xff7a94u, 0);
        stroke(c, x, nx - 1.5f, ny - 1.0f, nx + 4.0f, ny + 0.5f, 0.35f, 0x30202au, 0.8f);
        stroke(c, x, nx - 1.5f, ny - 1.6f, nx + 4.0f, ny - 2.4f, 0.35f, 0x30202au, 0.8f);
        switch (z->mouth) {
        case 1:
        case 3:
            oval(c, x, snx + hr * 0.1f, sny - hr * 0.42f, hr * 0.26f, hr * (z->mouth == 1 ? 0.26f : 0.16f), 0.0f,
                 0x5a1a26u, 0, true);
            dot(c, x, snx + hr * 0.1f, sny - hr * 0.5f, hr * 0.12f, 0xff7a8au, 1.0f);
            break;
        case 2:
            stroke(c, x, snx - hr * 0.2f, sny - hr * 0.38f, snx + hr * 0.35f, sny - hr * 0.38f, 0.8f, 0x30202au, 1.0f);
            stroke(c, x, snx - hr * 0.05f, sny - hr * 0.33f, snx - hr * 0.05f, sny - hr * 0.45f, 0.5f, 0xffffffu, 1.0f);
            break;
        case 4:
            stroke(c, x, snx - hr * 0.25f, sny - hr * 0.4f, snx + hr * 0.3f, sny - hr * 0.3f, 0.7f, 0x30202au, 1.0f);
            break;
        default:
            stroke(c, x, snx - hr * 0.25f, sny - hr * 0.36f, snx + hr * 0.05f, sny - hr * 0.46f, 0.7f, 0x30202au, 1.0f);
            stroke(c, x, snx + hr * 0.05f, sny - hr * 0.46f, snx + hr * 0.32f, sny - hr * 0.34f, 0.7f, 0x30202au, 1.0f);
            /* buck teeth */
            if (r->species == 0) {
                float tx2 = snx + hr * 0.05f, ty2 = sny - hr * 0.5f;
                float px[4] = {tx2 - 1.2f, tx2 + 1.2f, tx2 + 1.2f, tx2 - 1.2f};
                float py[4] = {ty2 + 0.4f, ty2 + 0.4f, ty2 - 1.8f, ty2 - 1.8f};
                poly(c, x, px, py, 4, 0xffffffu, true);
            }
            break;
        }
    }
    /* eye */
    ex = hx + hr * 0.35f;
    ey = hy + hr * 0.18f;
    if (r->shades) {
        float px[5] = {ex - 4.0f, ex + 4.5f, ex + 4.0f, ex + 1.0f, ex - 3.5f};
        float py[5] = {ey + 2.0f, ey + 2.0f, ey - 1.5f, ey - 2.4f, ey - 1.8f};
        poly(c, x, px, py, 5, 0x141420u, true);
        stroke(c, x, ex - 2.5f, ey + 1.0f, ex + 0.5f, ey + 1.0f, 0.6f, 0x9fb4ffu, 0.8f);
    } else {
        float eh = r->species == 1 ? 2.2f : 3.4f, ew = r->species == 1 ? 2.6f : 2.6f;
        switch (z->eyes) {
        case 1:
            stroke(c, x, ex - ew, ey, ex + ew, ey, 0.9f, 0x1b1124u, 1.0f);
            break;
        case 2:
            stroke(c, x, ex - ew, ey + 1.2f, ex + ew, ey - 0.2f, 0.9f, 0x1b1124u, 1.0f);
            stroke(c, x, ex - ew, ey - 1.2f, ex + ew, ey - 0.2f, 0.9f, 0x1b1124u, 1.0f);
            break;
        case 3:
            stroke(c, x, ex - 2.0f, ey - 2.0f, ex + 2.0f, ey + 2.0f, 0.9f, 0x1b1124u, 1.0f);
            stroke(c, x, ex - 2.0f, ey + 2.0f, ex + 2.0f, ey - 2.0f, 0.9f, 0x1b1124u, 1.0f);
            break;
        case 5:
            stroke(c, x, ex - ew, ey - 0.5f, ex, ey + 1.5f, 0.9f, 0x1b1124u, 1.0f);
            stroke(c, x, ex, ey + 1.5f, ex + ew, ey - 0.5f, 0.9f, 0x1b1124u, 1.0f);
            break;
        default:
            oval(c, x, ex, ey, ew, eh, 0.0f, 0xffffffu, 0, true);
            dot(c, x, ex + 0.9f, ey - 0.2f, r->species == 1 ? 1.2f : 1.7f, 0x1b1124u, 1.0f);
            dot(c, x, ex + 1.4f, ey + 0.7f, 0.6f, 0xffffffu, 1.0f);
            if (z->eyes == 4 || r->species == 1)
                stroke(c, x, ex - ew - 0.5f, ey + eh + 0.8f, ex + ew, ey + eh - 0.6f, 0.9f, 0x1b1124u, 1.0f);
            break;
        }
        if (r->monocle) {
            float X, Y;
            pt(x, ex, ey, &X, &Y);
            sr_ring(c, X, Y, 3.6f * x->u, 0.8f * x->u, 0xffd23fu, x->alpha);
        }
    }
    draw_ear(c, x, r, hx, hy, r->species == 1 ? -1.0f : -1.5f, true);
    draw_hat(c, x, r, hx, hy, anim);
}

/* ---- machines ----------------------------------------------------------------- */

static void draw_mopbot(sr_canvas *c, xf *x, const sg_puppet_pose *p)
{
    float spin = p->state == SG_ST_ATTACK && p->move == SG_MV_E_MOP_SPIN && p->t > 22 ? p->anim * 26.0f : p->anim * 2.0f;
    float bob = sinf(p->anim * 9.0f) * 0.6f;
    int k;
    if (p->state == SG_ST_DOWN || p->state == SG_ST_DEAD || p->state == SG_ST_LAUNCH) {
        x->cr = cosf(0.6f);
        x->sr = sinf(0.6f);
    }
    blob(c, x, -7.0f, 4.0f, 4.0f, 0x2a2a30u, 0);
    blob(c, x, 7.0f, 4.0f, 4.0f, 0x2a2a30u, 0);
    oval(c, x, 0.0f, 16.0f + bob, 14.0f, 11.0f, 0.0f, 0xd8dde6u, 0x9aa4b2u, true);
    for (k = 0; k < 2; ++k) {
        float a = spin + (float)k * PI_F, ax = sinf(a) * 20.0f, ay = 14.0f + cosf(a) * 4.0f;
        limb(c, x, 0.0f, 16.0f, ax, ay, 1.6f, 0x8a8f9cu);
        blob(c, x, ax, ay, 4.6f, 0x7ee0f0u, 0x46a8c0u);
    }
    oval(c, x, 2.0f, 27.0f + bob, 8.0f, 5.0f, 0.0f, 0x23262eu, 0, true);
    dot(c, x, 0.0f, 27.0f + bob, 1.4f, 0xff3a3au, 1.0f);
    dot(c, x, 5.0f, 27.0f + bob, 1.4f, 0xff3a3au, 1.0f);
    stroke(c, x, -1.0f, 24.0f + bob, 6.0f, 25.0f + bob, 0.6f, 0xff3a3au, 1.0f);
}

static void draw_pigeon(sr_canvas *c, xf *x, const sg_puppet_pose *p)
{
    float flap = sinf(p->anim * 18.0f);
    bool diving = p->state == SG_ST_ATTACK;
    float tilt = diving ? 0.5f : 0.0f;
    float px[3] = {-12.0f, -4.0f, -4.0f}, py[3] = {8.0f, 11.0f, 6.0f};
    poly(c, x, px, py, 3, 0x5c6078u, true);
    oval(c, x, 0.0f, 8.0f, 10.0f, 6.5f, tilt, 0x8a90aau, 0x5c6078u, true);
    {
        float wx[3] = {-3.0f, 4.0f, -2.0f}, wy[3] = {10.0f, 10.0f, 10.0f + 9.0f * flap};
        poly(c, x, wx, wy, 3, 0x6e7490u, true);
    }
    blob(c, x, 8.0f, 13.0f - tilt * 6.0f, 4.6f, 0x7a7f99u, 0);
    dot(c, x, 10.0f, 14.0f - tilt * 6.0f, 1.3f, 0xff3030u, 1.0f);
    {
        float bx[3] = {12.0f, 16.0f, 12.0f}, by[3] = {13.6f - tilt * 6.0f, 12.6f - tilt * 6.0f, 11.6f - tilt * 6.0f};
        poly(c, x, bx, by, 3, 0xffb03au, true);
    }
    stroke(c, x, 6.0f, 9.0f, 9.0f, 10.0f, 1.4f, 0x5ac0a0u, 0.9f);
    /* rotor */
    limb(c, x, 0.0f, 14.0f, 0.0f, 18.0f, 0.8f, 0x30303au);
    oval(c, x, 0.0f, 18.5f, 9.0f * sg_absf_puppet(sinf(p->anim * 30.0f)) + 1.0f, 1.0f, 0.0f, 0xc8ced6u, 0, true);
}

static void draw_vacuubot(sr_canvas *c, xf *x, const sg_puppet_pose *p)
{
    bool hot = p->dizzy;
    float suck = p->state == SG_ST_ATTACK && p->move == SG_MV_B_SUCK ? 1.0f : 0.0f;
    float hose_a = 1.4f, rumble = sinf(p->anim * 30.0f) * (suck > 0.0f ? 0.6f : 0.15f);
    float hx, hy;
    int k;
    if (p->state == SG_ST_ATTACK && p->move == SG_MV_B_SLAM) {
        sg_move_def m;
        sg_actor fake;
        memset(&fake, 0, sizeof(fake));
        fake.kind = SG_K_VACUUBOT;
        m = sg_move_info(&fake, SG_MV_B_SLAM);
        hose_a = p->t < m.startup ? lerpf(1.4f, 3.0f, (float)p->t / (float)m.startup)
                                  : lerpf(3.0f, 1.62f, clamp01((float)(p->t - m.startup) / 4.0f));
    }
    if (p->state == SG_ST_DEAD) {
        x->cr = cosf(-0.3f);
        x->sr = sinf(-0.3f);
    }
    /* treads */
    oval(c, x, 0.0f, 6.0f, 30.0f, 7.0f, 0.0f, 0x2a2a30u, 0, true);
    for (k = 0; k < 6; ++k) dot(c, x, -24.0f + (float)k * 9.6f, 6.0f, 2.4f, 0x55555eu, 1.0f);
    /* body */
    {
        float px[6] = {-24.0f, 24.0f, 22.0f, 14.0f, -14.0f, -22.0f};
        float py[6] = {11.0f, 11.0f, 58.0f, 70.0f, 70.0f, 58.0f};
        int i;
        for (i = 0; i < 6; ++i) py[i] += rumble;
        poly(c, x, px, py, 6, hot ? 0xf0a8a0u : 0xd8dde6u, true);
    }
    /* dust bag */
    oval(c, x, -6.0f, 30.0f + rumble, 15.0f, 13.0f, 0.0f, 0xd8343au, 0x9c1c24u, true);
    stroke(c, x, -15.0f, 30.0f, 3.0f, 30.0f, 0.8f, 0x7a1018u, 0.8f);
    /* screen face */
    {
        float px[4] = {-14.0f, 16.0f, 16.0f, -14.0f}, py[4] = {50.0f, 50.0f, 66.0f, 66.0f};
        int i;
        for (i = 0; i < 4; ++i) py[i] += rumble;
        poly(c, x, px, py, 4, 0x15151cu, true);
        if (hot) {
            stroke(c, x, -8.0f, 60.0f, -2.0f, 56.0f, 1.4f, 0xffd23fu, 1.0f);
            stroke(c, x, 4.0f, 60.0f, 10.0f, 56.0f, 1.4f, 0xffd23fu, 1.0f);
            stroke(c, x, -8.0f, 56.0f, -2.0f, 60.0f, 1.4f, 0xffd23fu, 1.0f);
            stroke(c, x, 4.0f, 56.0f, 10.0f, 60.0f, 1.4f, 0xffd23fu, 1.0f);
        } else {
            float ang = suck > 0.0f ? 1.0f : 0.0f;
            float bx2[4] = {-9.0f, -2.0f, -2.0f, -9.0f}, by2[4] = {61.0f + ang, 58.0f, 55.0f, 56.0f};
            float cx2[4] = {5.0f, 12.0f, 12.0f, 5.0f}, cy2[4] = {58.0f, 61.0f + ang, 56.0f, 55.0f};
            poly(c, x, bx2, by2, 4, 0xff3030u, false);
            poly(c, x, cx2, cy2, 4, 0xff3030u, false);
        }
    }
    /* hose arm */
    {
        float sx = 18.0f, sy = 44.0f + rumble, dx, dy;
        dirv(hose_a, &dx, &dy);
        hx = sx + dx * 34.0f;
        hy = sy + dy * 34.0f;
        limb(c, x, sx, sy, (sx + hx) * 0.5f + 3.0f, (sy + hy) * 0.5f + 3.0f, 6.0f, 0x6a7a90u);
        limb(c, x, (sx + hx) * 0.5f + 3.0f, (sy + hy) * 0.5f + 3.0f, hx, hy, 6.0f, 0x6a7a90u);
        oval(c, x, hx + dx * 3.0f, hy + dy * 3.0f, 6.0f, 4.0f, -hose_a + 1.57f, 0x30343cu, 0, true);
        if (suck > 0.0f) dot(c, x, hx + dx * 6.0f, hy + dy * 6.0f, 10.0f, 0xbfe8ffu, 0.25f);
    }
    if (hot) {
        for (k = 0; k < 3; ++k)
            dot(c, x, -10.0f + (float)k * 10.0f, 74.0f + fmodf(p->anim * 30.0f + (float)k * 7.0f, 18.0f), 4.0f, 0xe8f0f8u,
                0.5f);
    }
}

static void draw_doomball(sr_canvas *c, xf *x, const sg_puppet_pose *p)
{
    bool rolling = p->state == SG_ST_ATTACK && p->move == SG_MV_B_ROLL;
    float spin = rolling ? p->anim * 9.0f : sinf(p->anim * 2.0f) * 0.1f;
    float R = 34.0f, cy = 38.0f;
    int k;
    if (p->state == SG_ST_DEAD) x->alpha *= 0.8f;
    /* arms */
    if (!rolling) {
        float sw = p->state == SG_ST_ATTACK ? sinf((float)p->t * 0.3f) * 0.5f : sinf(p->anim * 3.0f) * 0.15f;
        limb(c, x, R - 6.0f, cy, R + 12.0f, cy - 10.0f + sw * 10.0f, 5.0f, 0x7e6414u);
        blob(c, x, R + 14.0f, cy - 12.0f + sw * 10.0f, 6.0f, 0x9a9aa6u, 0x6a6a7au);
        limb(c, x, -R + 6.0f, cy, -R - 10.0f, cy - 12.0f - sw * 10.0f, 5.0f, 0x7e6414u);
        blob(c, x, -R - 12.0f, cy - 14.0f - sw * 10.0f, 6.0f, 0x9a9aa6u, 0x6a6a7au);
    }
    blob(c, x, 0.0f, cy, R, 0xb8642eu, 0x7e3e18u);
    /* plates */
    for (k = 0; k < 6; ++k) {
        float a = spin + (float)k * PI_F / 3.0f;
        stroke(c, x, sinf(a) * R * 0.3f, cy + cosf(a) * R * 0.3f, sinf(a) * R * 0.98f, cy + cosf(a) * R * 0.98f, 2.0f,
               0xe0a830u, 1.0f);
        dot(c, x, sinf(a + 0.3f) * R * 0.75f, cy + cosf(a + 0.3f) * R * 0.75f, 1.4f, 0xf8e08au, 1.0f);
    }
    /* dome cockpit with the emperor inside */
    if (!rolling) {
        oval(c, x, 0.0f, cy + R - 4.0f, 13.0f, 10.0f, 0.0f, 0xaee6ffu, 0, true);
        blob(c, x, 1.0f, cy + R - 5.0f, 5.0f, 0xe7a94bu, 0);
        {
            float px[5] = {-3.0f, -3.0f, 1.0f, 5.0f, 5.0f}, py[5] = {cy + R, cy + R + 4.0f, cy + R + 2.0f,
                                                                    cy + R + 4.0f, cy + R};
            poly(c, x, px, py, 5, 0xffd23fu, false);
        }
        dot(c, x, -4.0f, cy + R - 1.0f, 3.0f, 0xffffffu, 0.5f);
    }
    /* lens */
    {
        float la = spin + 1.57f;
        float lx = rolling ? sinf(la) * R * 0.6f : R * 0.55f, ly = rolling ? cy + cosf(la) * R * 0.6f : cy + 2.0f;
        bool charging = p->state == SG_ST_ATTACK && p->move == SG_MV_B_LASER;
        blob(c, x, lx, ly, 8.0f, 0x2a2a30u, 0);
        dot(c, x, lx, ly, 5.0f, 0xff2a2au, 1.0f);
        dot(c, x, lx + 1.5f, ly + 1.5f, 1.6f, 0xffd0d0u, 1.0f);
        if (charging) dot(c, x, lx, ly, 14.0f, 0xff3030u, 0.3f + 0.2f * sinf(p->anim * 30.0f));
    }
}

/* ---- entry points ---------------------------------------------------------------- */

void sg_pose_from_actor(sg_puppet_pose *p, const sg_actor *a)
{
    memset(p, 0, sizeof(*p));
    p->kind = a->kind;
    p->hero = a->hero;
    p->variant = a->variant;
    p->state = a->state;
    p->move = a->move;
    p->t = a->t;
    p->face = a->face;
    p->anim = a->anim;
    p->walk_phase = a->walk_phase;
    p->z = a->z;
    p->flash = a->flash > 0;
    p->dizzy = a->dizzy > 0 || (a->state == SG_ST_HURT && a->hitstun > 40);
    p->hp = a->hp;
}

void sg_draw_puppet(sr_canvas *c, const sg_view *v, float x, float y, float scale, const sg_puppet_pose *p)
{
    rig r;
    pz z;
    xf t;
    rig_for(&r, p);
    memset(&t, 0, sizeof(t));
    t.sx = v->ox + v->shake_x + x * v->k;
    t.sy = v->oy + v->shake_y + y * v->k;
    t.u = v->k * scale * r.scale;
    t.f = p->face < 0 ? -1.0f : 1.0f;
    t.cr = 1.0f;
    t.alpha = 1.0f;
    t.white = p->flash ? (p->kind >= SG_K_CHAD ? 0.4f : 0.75f) : 0.0f;   /* big bodies: a tint, not a blank */
    g_ol = t.u * 1.15f;
    if (g_ol < 1.0f) g_ol = 1.0f;

    switch (p->kind) {
    case SG_K_MOPBOT: draw_mopbot(c, &t, p); return;
    case SG_K_PIGEON: draw_pigeon(c, &t, p); return;
    case SG_K_VACUUBOT: draw_vacuubot(c, &t, p); return;
    case SG_K_DOOMBALL: draw_doomball(c, &t, p); return;
    default: break;
    }
    make_pose(&z, p, &r);
    t.alpha = z.alpha;
    t.px = 0.0f;
    t.py = r.hip_h;
    t.cr = cosf(z.roll);
    t.sr = sinf(z.roll);
    t.drop = sg_absf_puppet(sinf(z.roll)) * (r.hip_h - 5.0f);

    if (z.ball) {
        float rr = 15.0f, cy = 15.0f;
        int k;
        t.cr = 1.0f;
        t.sr = 0.0f;
        t.drop = 0.0f;
        blob(c, &t, 0.0f, cy, rr, r.fur, r.fur_dark);
        for (k = 0; k < 3; ++k) {
            float a = z.spin + (float)k * 2.1f;
            stroke(c, &t, sinf(a) * rr * 0.3f, cy + cosf(a) * rr * 0.3f, sinf(a) * rr * 0.9f, cy + cosf(a) * rr * 0.9f, 2.4f,
                   r.outfit_c, 1.0f);
        }
        blob(c, &t, sinf(z.spin) * rr * 0.75f, cy + cosf(z.spin) * rr * 0.75f, 4.0f, 0xffc23au, 0);
        blob(c, &t, sinf(z.spin + 2.5f) * rr * 0.9f, cy + cosf(z.spin + 2.5f) * rr * 0.9f, 3.5f, r.fur, 0);
        return;
    }
    draw_tail(c, &t, &r, &z, p->anim);
    draw_leg(c, &t, &r, &z, false);
    draw_arm(c, &t, &r, &z, false);
    draw_torso(c, &t, &r, &z, p->anim);
    draw_leg(c, &t, &r, &z, true);
    draw_head(c, &t, &r, &z, p->anim);
    if (z.smear > 0.0f && r.weapon != WPN_NONE && r.weapon != WPN_YOYO && r.weapon != WPN_LID) {
        float xs[10], ys[10];
        int k;
        float a0 = z.sm0, span = z.sm1 - z.sm0;
        if (span > 1.6f) a0 = z.sm1 - 1.6f;
        if (span < -1.6f) a0 = z.sm1 + 1.6f;
        for (k = 0; k < 10; ++k) {
            float tx, ty;
            weapon_tip(&r, &z, lerpf(a0, z.sm1, (float)k / 9.0f), &tx, &ty);
            pt(&t, tx, ty, &xs[k], &ys[k]);
        }
        sr_polyline(c, xs, ys, 10, 5.0f * t.u, 0xffffffu, 0.22f * z.smear, 0, 0, 0.0f, SR_CAP_ROUND);
        sr_polyline(c, xs + 5, ys + 5, 5, 2.2f * t.u, 0xfff8c0u, 0.5f * z.smear, 0, 0, 0.0f, SR_CAP_ROUND);
    }
    if (r.weapon != WPN_LID) draw_weapon(c, &t, &r, &z);
    draw_arm(c, &t, &r, &z, true);
    if (r.weapon == WPN_LID) draw_weapon(c, &t, &r, &z);
}
