#include "sg_sfx.h"

#include <stdio.h>
#include <string.h>

static const char *const names[SG_CUE_COUNT] = {
    [SG_CUE_WHOOSH] = "whoosh",
    [SG_CUE_WHOOSH_BIG] = "whoosh-big",
    [SG_CUE_HIT_LIGHT] = "hit-light",
    [SG_CUE_HIT_HEAVY] = "hit-heavy",
    [SG_CUE_STICK] = "stick",
    [SG_CUE_HAMMER] = "hammer",
    [SG_CUE_YOYO] = "yoyo",
    [SG_CUE_BONK] = "bonk",
    [SG_CUE_CLANG] = "clang",
    [SG_CUE_JUMP] = "jump",
    [SG_CUE_LAND] = "land",
    [SG_CUE_DASH] = "dash",
    [SG_CUE_GRAB] = "grab",
    [SG_CUE_THROW] = "throw",
    [SG_CUE_SLAM] = "slam",
    [SG_CUE_ENEMY_KO] = "enemy-ko",
    [SG_CUE_ENEMY_HURT] = "enemy-hurt",
    [SG_CUE_HERO_HURT] = "hero-hurt",
    [SG_CUE_HERO_KO] = "hero-ko",
    [SG_CUE_SPECIAL] = "special",
    [SG_CUE_PUCK] = "puck",
    [SG_CUE_POUND] = "pound",
    [SG_CUE_SPIN] = "spin",
    [SG_CUE_ROLL] = "roll",
    [SG_CUE_EXPLODE] = "explode",
    [SG_CUE_PICKUP] = "pickup",
    [SG_CUE_EXTEND] = "extend",
    [SG_CUE_BREAK] = "break",
    [SG_CUE_GLASS] = "glass",
    [SG_CUE_DART] = "dart",
    [SG_CUE_CART] = "cart",
    [SG_CUE_ALARM] = "alarm",
    [SG_CUE_STEAM] = "steam",
    [SG_CUE_BOSS_ROAR] = "boss-roar",
    [SG_CUE_BOSS_INTRO] = "boss-intro",
    [SG_CUE_GO] = "go",
    [SG_CUE_STAGE_CLEAR] = "stage-clear",
    [SG_CUE_GAME_OVER] = "game-over",
    [SG_CUE_CONTINUE] = "continue",
    [SG_CUE_MENU_MOVE] = "menu-move",
    [SG_CUE_MENU_SELECT] = "menu-select",
    [SG_CUE_MENU_BACK] = "menu-back",
    [SG_CUE_START] = "start",
    [SG_CUE_SCRATCH] = "scratch",
    [SG_CUE_VACUUM] = "vacuum",
    [SG_CUE_LASER] = "laser",
    [SG_CUE_BOMB_FALL] = "bomb-fall",
    [SG_CUE_TAUNT] = "taunt",
    [SG_CUE_COMBO] = "combo",
    [SG_CUE_SPLASH] = "splash",
};

const char *sg_sfx_name(unsigned cue)
{
    return cue < SG_CUE_COUNT ? names[cue] : NULL;
}

/* sin(2 pi x) from a range-reduced odd polynomial: no libm, so results are
 * identical everywhere IEEE doubles are. */
double sg_sin01(double x)
{
    double t, t2;
    x -= (double)(long long)x;
    if (x < 0.0) x += 1.0;
    if (x > 0.75) x -= 1.0;
    else if (x > 0.25) x = 0.5 - x;
    t = x * 6.283185307179586;
    t2 = t * t;
    return t * (1.0 + t2 * (-1.0 / 6.0 + t2 * (1.0 / 120.0 + t2 * (-1.0 / 5040.0 + t2 * (1.0 / 362880.0 +
               t2 * (-1.0 / 39916800.0 + t2 * (1.0 / 6227020800.0)))))));
}

typedef enum wave {
    W_SINE = 0,
    W_TRI,
    W_SQUARE,   /* pulse with duty */
    W_SAW,
    W_NOISE,    /* low-passed noise, cutoff follows the pitch glide */
    W_HISS,     /* high-passed noise (cutoff follows the glide) */
    W_RING      /* two detuned pulses multiplied plus a sine: bell/metal */
} wave;

/* One layer: wave gliding from f0 to f1 with an attack and an exponential
 * decay (e-fold seconds); optional pulse duty, vibrato and tremolo. */
typedef struct layer {
    uint8_t wave;
    float start, length;
    float f0, f1;
    float gain;
    float attack, decay;
    float duty;
    float vib_rate, vib_depth;   /* Hz, fraction of pitch */
    float trem_rate;             /* Hz, full-depth amplitude chop */
} layer;

#define MAX_LAYERS 24

typedef struct recipe {
    float length;
    unsigned count;
    layer layers[MAX_LAYERS];
} recipe;

static layer *add(recipe *r, unsigned w, float start, float len, float f0, float f1, float gain, float attack,
                  float decay)
{
    layer *l;
    if (r->count >= MAX_LAYERS) return &r->layers[MAX_LAYERS - 1];
    l = &r->layers[r->count++];
    memset(l, 0, sizeof(*l));
    l->wave = (uint8_t)w;
    l->start = start;
    l->length = len;
    l->f0 = f0;
    l->f1 = f1;
    l->gain = gain;
    l->attack = attack > 0.0005f ? attack : 0.0005f;
    l->decay = decay > 0.001f ? decay : 0.001f;
    l->duty = 0.5f;
    return l;
}

static const float pow2_12[49] = {
    0.25000f, 0.26487f, 0.28062f, 0.29730f, 0.31498f, 0.33371f, 0.35355f, 0.37458f, 0.39685f,
    0.42045f, 0.44545f, 0.47194f, 0.50000f, 0.52973f, 0.56123f, 0.59460f, 0.62996f, 0.66742f,
    0.70711f, 0.74915f, 0.79370f, 0.84090f, 0.89090f, 0.94387f, 1.00000f, 1.05946f, 1.12246f,
    1.18921f, 1.25992f, 1.33484f, 1.41421f, 1.49831f, 1.58740f, 1.68179f, 1.78180f, 1.88775f,
    2.00000f, 2.11893f, 2.24492f, 2.37841f, 2.51984f, 2.66968f, 2.82843f, 2.99661f, 3.17480f,
    3.36359f, 3.56359f, 3.77550f, 4.00000f,
};

/* Frequency of a note given in semitones from A4 (440 Hz). */
static float note(int semitones_from_a4)
{
    float f = 440.0f;
    while (semitones_from_a4 > 24) { f *= 2.0f; semitones_from_a4 -= 12; }
    while (semitones_from_a4 < -24) { f *= 0.5f; semitones_from_a4 += 12; }
    return f * pow2_12[semitones_from_a4 + 24];
}

/* A run of equal-length notes. */
static void jingle(recipe *r, const int *notes, int count, float step, float start, unsigned w, float gain,
                   float duty)
{
    int i;
    for (i = 0; i < count; ++i) {
        float f = note(notes[i]);
        layer *l = add(r, w, start + step * (float)i, step * 1.7f, f, f, gain, 0.004f, step * 0.9f);
        l->duty = duty;
    }
}

/* A melody with individual note lengths (seconds). */
static float melody(recipe *r, const int *notes, const float *lens, int count, float start, unsigned w, float gain,
                    float duty)
{
    int i;
    float t = start;
    for (i = 0; i < count; ++i) {
        float f = note(notes[i]);
        layer *l = add(r, w, t, lens[i] * 1.15f + 0.03f, f, f, gain, 0.005f, lens[i] * 0.9f + 0.04f);
        l->duty = duty;
        if (lens[i] > 0.3f) {
            l->vib_rate = 5.5f;
            l->vib_depth = 0.008f;
        }
        t += lens[i];
    }
    return t;
}

static void build(unsigned cue, recipe *r)
{
    layer *l;
    memset(r, 0, sizeof(*r));
    switch (cue) {
    case SG_CUE_WHOOSH:
        r->length = 0.2f;
        add(r, W_NOISE, 0, 0.18f, 700, 3200, 0.75f, 0.05f, 0.05f);
        add(r, W_HISS, 0.02f, 0.14f, 2500, 6000, 0.2f, 0.04f, 0.04f);
        break;
    case SG_CUE_WHOOSH_BIG:
        r->length = 0.34f;
        add(r, W_NOISE, 0, 0.32f, 350, 2600, 0.8f, 0.09f, 0.08f);
        add(r, W_SINE, 0.02f, 0.25f, 220, 90, 0.25f, 0.06f, 0.08f);
        add(r, W_HISS, 0.05f, 0.24f, 1800, 5000, 0.18f, 0.07f, 0.06f);
        break;
    case SG_CUE_HIT_LIGHT:
        r->length = 0.18f;
        add(r, W_NOISE, 0, 0.06f, 3800, 2000, 0.65f, 0.001f, 0.014f);
        add(r, W_SQUARE, 0, 0.12f, 240, 110, 0.3f, 0.001f, 0.03f);
        add(r, W_SINE, 0, 0.15f, 150, 60, 0.55f, 0.001f, 0.04f);
        break;
    case SG_CUE_HIT_HEAVY:
        r->length = 0.38f;
        add(r, W_NOISE, 0, 0.12f, 2800, 900, 0.75f, 0.001f, 0.035f);
        add(r, W_SINE, 0, 0.34f, 120, 38, 0.8f, 0.001f, 0.09f);
        add(r, W_SQUARE, 0, 0.2f, 170, 55, 0.3f, 0.001f, 0.05f);
        add(r, W_HISS, 0, 0.03f, 6000, 6000, 0.25f, 0.0005f, 0.008f);
        break;
    case SG_CUE_STICK:
        r->length = 0.22f;
        add(r, W_TRI, 0, 0.1f, 920, 620, 0.45f, 0.0005f, 0.02f);
        add(r, W_TRI, 0, 0.08f, 1460, 1300, 0.25f, 0.0005f, 0.015f);
        add(r, W_NOISE, 0, 0.03f, 5200, 5200, 0.4f, 0.0005f, 0.008f);
        add(r, W_SINE, 0, 0.15f, 190, 100, 0.45f, 0.001f, 0.035f);
        break;
    case SG_CUE_HAMMER:
        r->length = 0.55f;
        add(r, W_SINE, 0, 0.5f, 75, 34, 0.9f, 0.001f, 0.15f);
        add(r, W_NOISE, 0, 0.15f, 1300, 500, 0.65f, 0.001f, 0.05f);
        add(r, W_SQUARE, 0, 0.3f, 92, 44, 0.25f, 0.001f, 0.08f);
        add(r, W_RING, 0, 0.25f, 330, 300, 0.12f, 0.001f, 0.06f);
        break;
    case SG_CUE_YOYO:
        r->length = 0.3f;
        l = add(r, W_SQUARE, 0, 0.13f, 600, 1900, 0.22f, 0.01f, 0.2f);
        l->duty = 0.25f;
        l = add(r, W_SQUARE, 0.13f, 0.15f, 1900, 560, 0.22f, 0.005f, 0.2f);
        l->duty = 0.25f;
        add(r, W_HISS, 0, 0.26f, 4000, 7000, 0.12f, 0.03f, 0.1f);
        break;
    case SG_CUE_BONK:
        r->length = 0.95f;
        add(r, W_RING, 0, 0.9f, 520, 505, 0.42f, 0.0005f, 0.32f);
        add(r, W_SINE, 0, 0.8f, 1310, 1290, 0.25f, 0.0005f, 0.24f);
        add(r, W_SINE, 0, 0.6f, 2140, 2120, 0.15f, 0.0005f, 0.16f);
        add(r, W_NOISE, 0, 0.03f, 4200, 4200, 0.35f, 0.0005f, 0.008f);
        add(r, W_SINE, 0, 0.3f, 140, 70, 0.4f, 0.001f, 0.05f);
        break;
    case SG_CUE_CLANG:
        r->length = 0.65f;
        add(r, W_RING, 0, 0.6f, 780, 770, 0.38f, 0.0005f, 0.18f);
        add(r, W_SINE, 0, 0.5f, 2410, 2400, 0.2f, 0.0005f, 0.14f);
        add(r, W_SINE, 0, 0.45f, 3270, 3260, 0.12f, 0.0005f, 0.1f);
        add(r, W_HISS, 0, 0.04f, 6000, 6000, 0.4f, 0.0005f, 0.015f);
        break;
    case SG_CUE_JUMP:
        r->length = 0.17f;
        l = add(r, W_SQUARE, 0, 0.15f, 280, 760, 0.25f, 0.003f, 0.1f);
        l->duty = 0.5f;
        add(r, W_NOISE, 0, 0.05f, 1400, 1400, 0.25f, 0.002f, 0.02f);
        break;
    case SG_CUE_LAND:
        r->length = 0.16f;
        add(r, W_NOISE, 0, 0.1f, 850, 500, 0.5f, 0.001f, 0.03f);
        add(r, W_SINE, 0, 0.14f, 95, 50, 0.5f, 0.001f, 0.045f);
        break;
    case SG_CUE_DASH:
        r->length = 0.24f;
        add(r, W_NOISE, 0, 0.22f, 1500, 4200, 0.55f, 0.02f, 0.07f);
        l = add(r, W_SQUARE, 0, 0.16f, 200, 420, 0.12f, 0.01f, 0.06f);
        l->duty = 0.125f;
        break;
    case SG_CUE_GRAB:
        r->length = 0.15f;
        add(r, W_NOISE, 0, 0.05f, 2100, 1500, 0.45f, 0.001f, 0.02f);
        add(r, W_SQUARE, 0, 0.12f, 330, 250, 0.2f, 0.001f, 0.04f);
        add(r, W_SINE, 0, 0.1f, 160, 120, 0.3f, 0.001f, 0.03f);
        break;
    case SG_CUE_THROW:
        r->length = 0.38f;
        add(r, W_NOISE, 0, 0.34f, 450, 2200, 0.7f, 0.06f, 0.1f);
        l = add(r, W_SQUARE, 0, 0.25f, 520, 190, 0.15f, 0.01f, 0.08f);
        l->duty = 0.25f;
        break;
    case SG_CUE_SLAM:
        r->length = 0.52f;
        add(r, W_SINE, 0, 0.5f, 85, 30, 0.9f, 0.001f, 0.12f);
        add(r, W_NOISE, 0, 0.25f, 650, 300, 0.65f, 0.001f, 0.07f);
        add(r, W_HISS, 0, 0.03f, 3200, 3200, 0.3f, 0.0005f, 0.01f);
        break;
    case SG_CUE_ENEMY_KO:
        r->length = 0.75f;
        l = add(r, W_SQUARE, 0, 0.26f, 1150, 1850, 0.2f, 0.005f, 0.15f);
        l->duty = 0.25f;
        l->vib_rate = 22.0f;
        l->vib_depth = 0.04f;
        l = add(r, W_SINE, 0.24f, 0.48f, 230, 470, 0.5f, 0.005f, 0.2f);
        l->vib_rate = 14.0f;
        l->vib_depth = 0.12f;
        add(r, W_NOISE, 0, 0.05f, 3000, 3000, 0.3f, 0.001f, 0.015f);
        break;
    case SG_CUE_ENEMY_HURT:
        r->length = 0.16f;
        l = add(r, W_SQUARE, 0, 0.13f, 720, 440, 0.2f, 0.002f, 0.05f);
        l->duty = 0.25f;
        add(r, W_NOISE, 0, 0.03f, 3200, 3200, 0.3f, 0.0005f, 0.01f);
        break;
    case SG_CUE_HERO_HURT:
        r->length = 0.24f;
        l = add(r, W_SQUARE, 0, 0.09f, 1500, 2350, 0.2f, 0.003f, 0.08f);
        l->duty = 0.125f;
        l = add(r, W_SQUARE, 0.07f, 0.15f, 2350, 1150, 0.2f, 0.003f, 0.08f);
        l->duty = 0.125f;
        l->vib_rate = 18.0f;
        l->vib_depth = 0.03f;
        break;
    case SG_CUE_HERO_KO:
        r->length = 1.0f;
        l = add(r, W_SQUARE, 0, 0.65f, 2100, 300, 0.22f, 0.004f, 0.35f);
        l->duty = 0.125f;
        l->vib_rate = 9.0f;
        l->vib_depth = 0.05f;
        add(r, W_SINE, 0.55f, 0.4f, 85, 32, 0.8f, 0.001f, 0.12f);
        add(r, W_NOISE, 0.55f, 0.2f, 600, 300, 0.5f, 0.001f, 0.06f);
        break;
    case SG_CUE_SPECIAL: {
        static const int n[] = {0, 4, 7, 12, 16, 19};
        r->length = 0.7f;
        add(r, W_SAW, 0, 0.45f, 200, 1200, 0.14f, 0.05f, 0.3f);
        jingle(r, n, 6, 0.045f, 0.03f, W_SQUARE, 0.17f, 0.25f);
        add(r, W_HISS, 0.05f, 0.5f, 7000, 9000, 0.12f, 0.03f, 0.25f);
        break;
    }
    case SG_CUE_PUCK:
        r->length = 0.4f;
        add(r, W_TRI, 0, 0.1f, 950, 650, 0.45f, 0.0005f, 0.02f);
        add(r, W_NOISE, 0, 0.03f, 5000, 5000, 0.4f, 0.0005f, 0.008f);
        l = add(r, W_SQUARE, 0.03f, 0.3f, 900, 1500, 0.14f, 0.01f, 0.15f);
        l->duty = 0.125f;
        add(r, W_HISS, 0.03f, 0.3f, 5000, 8000, 0.15f, 0.02f, 0.12f);
        break;
    case SG_CUE_POUND:
        r->length = 1.05f;
        add(r, W_SINE, 0, 1.0f, 62, 24, 0.95f, 0.001f, 0.3f);
        add(r, W_NOISE, 0, 0.6f, 320, 120, 0.7f, 0.001f, 0.2f);
        add(r, W_NOISE, 0, 0.08f, 2200, 1200, 0.45f, 0.0005f, 0.03f);
        add(r, W_SQUARE, 0, 0.4f, 72, 36, 0.2f, 0.001f, 0.15f);
        break;
    case SG_CUE_SPIN: {
        int i;
        r->length = 0.55f;
        for (i = 0; i < 4; ++i)
            add(r, W_NOISE, 0.11f * (float)i, 0.13f, 900, 3400, 0.55f, 0.03f, 0.04f);
        l = add(r, W_SQUARE, 0, 0.5f, 420, 900, 0.1f, 0.02f, 0.3f);
        l->duty = 0.25f;
        l->vib_rate = 9.0f;
        l->vib_depth = 0.08f;
        break;
    }
    case SG_CUE_ROLL:
        r->length = 0.65f;
        l = add(r, W_NOISE, 0, 0.6f, 380, 260, 0.75f, 0.04f, 0.4f);
        l->trem_rate = 16.0f;
        l = add(r, W_SINE, 0, 0.6f, 75, 60, 0.45f, 0.04f, 0.4f);
        l->vib_rate = 12.0f;
        l->vib_depth = 0.1f;
        break;
    case SG_CUE_EXPLODE:
        r->length = 1.25f;
        add(r, W_NOISE, 0, 1.0f, 1300, 180, 0.85f, 0.001f, 0.25f);
        add(r, W_SINE, 0, 1.0f, 72, 28, 0.75f, 0.001f, 0.3f);
        add(r, W_HISS, 0, 0.06f, 5000, 5000, 0.35f, 0.0005f, 0.025f);
        add(r, W_SQUARE, 0, 0.5f, 55, 40, 0.15f, 0.001f, 0.2f);
        break;
    case SG_CUE_PICKUP: {
        static const int n[] = {7, 12, 19};
        int i;
        r->length = 0.6f;
        for (i = 0; i < 3; ++i) {
            add(r, W_NOISE, 0.09f * (float)i, 0.07f, 2600, 1600, 0.5f, 0.002f, 0.02f);
            add(r, W_SINE, 0.09f * (float)i, 0.06f, 180, 120, 0.3f, 0.002f, 0.02f);
        }
        jingle(r, n, 3, 0.055f, 0.28f, W_SQUARE, 0.18f, 0.25f);
        break;
    }
    case SG_CUE_EXTEND: {
        static const int n[] = {0, 4, 7, 12, 7, 12, 16, 19};
        r->length = 1.05f;
        jingle(r, n, 8, 0.075f, 0.0f, W_SQUARE, 0.18f, 0.5f);
        jingle(r, n, 8, 0.075f, 0.0f, W_TRI, 0.2f, 0.5f);
        break;
    }
    case SG_CUE_BREAK:
        r->length = 0.62f;
        add(r, W_NOISE, 0, 0.3f, 1900, 700, 0.75f, 0.001f, 0.08f);
        add(r, W_HISS, 0, 0.08f, 5200, 5200, 0.3f, 0.0005f, 0.03f);
        add(r, W_SINE, 0, 0.2f, 125, 60, 0.5f, 0.001f, 0.08f);
        add(r, W_TRI, 0.06f, 0.08f, 720, 600, 0.25f, 0.001f, 0.03f);
        add(r, W_TRI, 0.14f, 0.08f, 540, 470, 0.22f, 0.001f, 0.03f);
        add(r, W_NOISE, 0.22f, 0.12f, 1200, 900, 0.35f, 0.001f, 0.04f);
        break;
    case SG_CUE_GLASS:
        r->length = 0.75f;
        add(r, W_HISS, 0, 0.5f, 7000, 6000, 0.45f, 0.0005f, 0.15f);
        add(r, W_SINE, 0, 0.3f, 3100, 3080, 0.18f, 0.0005f, 0.1f);
        add(r, W_SINE, 0.03f, 0.3f, 4210, 4190, 0.14f, 0.0005f, 0.08f);
        add(r, W_SINE, 0.07f, 0.3f, 2630, 2620, 0.14f, 0.0005f, 0.09f);
        add(r, W_SINE, 0.11f, 0.3f, 5310, 5300, 0.1f, 0.0005f, 0.07f);
        add(r, W_SINE, 0.16f, 0.3f, 3720, 3700, 0.1f, 0.0005f, 0.07f);
        break;
    case SG_CUE_DART:
        r->length = 0.16f;
        l = add(r, W_SQUARE, 0, 0.12f, 1850, 600, 0.18f, 0.002f, 0.06f);
        l->duty = 0.125f;
        add(r, W_HISS, 0, 0.1f, 5000, 5000, 0.25f, 0.01f, 0.03f);
        break;
    case SG_CUE_CART:
        r->length = 0.95f;
        l = add(r, W_NOISE, 0, 0.9f, 1400, 1100, 0.6f, 0.05f, 0.5f);
        l->trem_rate = 22.0f;
        l = add(r, W_SQUARE, 0, 0.9f, 110, 100, 0.12f, 0.05f, 0.5f);
        l->duty = 0.25f;
        l->trem_rate = 11.0f;
        add(r, W_RING, 0.1f, 0.2f, 1800, 1700, 0.08f, 0.002f, 0.05f);
        add(r, W_RING, 0.45f, 0.2f, 1650, 1600, 0.08f, 0.002f, 0.05f);
        break;
    case SG_CUE_ALARM: {
        int i;
        r->length = 1.0f;
        for (i = 0; i < 4; ++i) {
            float f = (i & 1) ? 660.0f : 880.0f;
            l = add(r, W_SQUARE, 0.12f * (float)i * 2.0f, 0.13f, f, f, 0.2f, 0.004f, 0.4f);
            l->duty = 0.5f;
            l = add(r, W_SQUARE, 0.12f * (float)(i * 2 + 1), 0.13f, f * 0.75f, f * 0.75f, 0.2f, 0.004f, 0.4f);
            l->duty = 0.5f;
        }
        break;
    }
    case SG_CUE_STEAM:
        r->length = 0.95f;
        add(r, W_HISS, 0, 0.9f, 5500, 4000, 0.55f, 0.04f, 0.45f);
        add(r, W_NOISE, 0, 0.9f, 2200, 1500, 0.35f, 0.06f, 0.4f);
        break;
    case SG_CUE_BOSS_ROAR:
        r->length = 1.25f;
        l = add(r, W_SAW, 0, 1.15f, 150, 78, 0.35f, 0.06f, 0.6f);
        l->vib_rate = 7.0f;
        l->vib_depth = 0.06f;
        l = add(r, W_SQUARE, 0, 1.15f, 74, 44, 0.25f, 0.06f, 0.6f);
        l->vib_rate = 7.0f;
        l->vib_depth = 0.05f;
        add(r, W_NOISE, 0, 1.0f, 750, 400, 0.45f, 0.05f, 0.4f);
        break;
    case SG_CUE_BOSS_INTRO: {
        static const int stab[] = {-21, -18, -14};
        static const int stab2[] = {-20, -17, -13};
        static const int stab3[] = {-15, -12, -9};
        int i;
        r->length = 1.7f;
        for (i = 0; i < 3; ++i) {
            add(r, W_SAW, 0.0f, 0.3f, note(stab[i]), note(stab[i]), 0.12f, 0.004f, 0.18f);
            add(r, W_SAW, 0.35f, 0.3f, note(stab2[i]), note(stab2[i]), 0.12f, 0.004f, 0.18f);
            l = add(r, W_SAW, 0.7f, 0.95f, note(stab3[i]), note(stab3[i]), 0.12f, 0.004f, 0.5f);
            l->vib_rate = 5.0f;
            l->vib_depth = 0.01f;
        }
        add(r, W_NOISE, 0, 0.2f, 900, 400, 0.45f, 0.001f, 0.06f);
        add(r, W_NOISE, 0.35f, 0.2f, 900, 400, 0.45f, 0.001f, 0.06f);
        add(r, W_SINE, 0.7f, 0.9f, 55, 40, 0.6f, 0.002f, 0.4f);
        add(r, W_HISS, 0.7f, 0.9f, 6000, 6000, 0.15f, 0.002f, 0.35f);
        break;
    }
    case SG_CUE_GO:
        r->length = 0.55f;
        add(r, W_SINE, 0, 0.2f, 1760, 1760, 0.35f, 0.002f, 0.1f);
        add(r, W_TRI, 0, 0.2f, 880, 880, 0.2f, 0.002f, 0.08f);
        add(r, W_SINE, 0.18f, 0.35f, 1760, 1760, 0.35f, 0.002f, 0.13f);
        add(r, W_TRI, 0.18f, 0.35f, 880, 880, 0.2f, 0.002f, 0.1f);
        break;
    case SG_CUE_STAGE_CLEAR: {
        static const int mel[] = {3, 7, 10, 15, 12, 15, 17, 19};
        static const float len[] = {0.12f, 0.12f, 0.12f, 0.36f, 0.12f, 0.12f, 0.24f, 1.0f};
        static const int bass[] = {-21, -16, -14, -21};
        static const float blen[] = {0.48f, 0.36f, 0.36f, 1.0f};
        static const int hi[] = {7, 10, 15, 19, 15, 19, 22, 22};
        r->length = 2.6f;
        melody(r, mel, len, 8, 0.0f, W_SQUARE, 0.2f, 0.5f);
        melody(r, hi, len, 8, 0.0f, W_SQUARE, 0.09f, 0.25f);
        melody(r, bass, blen, 4, 0.0f, W_TRI, 0.35f, 0.5f);
        add(r, W_HISS, 0.84f, 0.8f, 8000, 8000, 0.12f, 0.002f, 0.35f);
        break;
    }
    case SG_CUE_GAME_OVER: {
        static const int mel[] = {-2, -5, -7};
        static const float len[] = {0.3f, 0.3f, 0.3f};
        r->length = 2.5f;
        melody(r, mel, len, 3, 0.0f, W_SAW, 0.16f, 0.5f);
        melody(r, mel, len, 3, 0.0f, W_TRI, 0.26f, 0.5f);
        l = add(r, W_SAW, 0.9f, 1.5f, note(-9), note(-14), 0.16f, 0.01f, 0.7f);
        l->vib_rate = 6.0f;
        l->vib_depth = 0.03f;
        l = add(r, W_TRI, 0.9f, 1.5f, note(-9), note(-14), 0.28f, 0.01f, 0.7f);
        l->vib_rate = 6.0f;
        l->vib_depth = 0.03f;
        add(r, W_SINE, 0.9f, 1.4f, note(-33), note(-33), 0.35f, 0.02f, 0.7f);
        break;
    }
    case SG_CUE_CONTINUE:
        r->length = 0.13f;
        l = add(r, W_SQUARE, 0, 0.1f, 1000, 1000, 0.18f, 0.001f, 0.04f);
        l->duty = 0.25f;
        add(r, W_TRI, 0, 0.1f, 500, 500, 0.25f, 0.001f, 0.04f);
        break;
    case SG_CUE_MENU_MOVE:
        r->length = 0.07f;
        l = add(r, W_SQUARE, 0, 0.06f, 1320, 1320, 0.14f, 0.001f, 0.018f);
        l->duty = 0.25f;
        break;
    case SG_CUE_MENU_SELECT:
        r->length = 0.2f;
        add(r, W_SQUARE, 0, 0.07f, 1320, 1320, 0.15f, 0.001f, 0.03f);
        add(r, W_SQUARE, 0.06f, 0.12f, 1976, 1976, 0.15f, 0.001f, 0.045f);
        break;
    case SG_CUE_MENU_BACK:
        r->length = 0.2f;
        add(r, W_SQUARE, 0, 0.07f, 1320, 1320, 0.14f, 0.001f, 0.03f);
        add(r, W_SQUARE, 0.06f, 0.12f, 880, 880, 0.14f, 0.001f, 0.045f);
        break;
    case SG_CUE_START: {
        static const int n[] = {0, 7, 12, 16, 19, 24};
        r->length = 1.1f;
        jingle(r, n, 6, 0.07f, 0.0f, W_SQUARE, 0.2f, 0.5f);
        jingle(r, n, 6, 0.07f, 0.0f, W_TRI, 0.2f, 0.5f);
        add(r, W_HISS, 0.35f, 0.7f, 7000, 7000, 0.18f, 0.002f, 0.3f);
        break;
    }
    case SG_CUE_SCRATCH:
        r->length = 0.42f;
        l = add(r, W_NOISE, 0, 0.4f, 2800, 900, 0.6f, 0.01f, 0.2f);
        l->vib_rate = 9.0f;
        l->vib_depth = 0.5f;
        l = add(r, W_SAW, 0, 0.4f, 320, 150, 0.15f, 0.01f, 0.2f);
        l->vib_rate = 9.0f;
        l->vib_depth = 0.35f;
        break;
    case SG_CUE_VACUUM:
        r->length = 1.25f;
        l = add(r, W_SAW, 0, 1.2f, 180, 270, 0.14f, 0.2f, 1.0f);
        l->vib_rate = 4.0f;
        l->vib_depth = 0.02f;
        add(r, W_NOISE, 0, 1.2f, 1300, 2000, 0.4f, 0.2f, 1.0f);
        add(r, W_TRI, 0, 1.2f, 520, 780, 0.12f, 0.2f, 1.0f);
        break;
    case SG_CUE_LASER:
        r->length = 0.36f;
        l = add(r, W_SQUARE, 0, 0.32f, 2400, 300, 0.2f, 0.002f, 0.12f);
        l->duty = 0.125f;
        add(r, W_SINE, 0, 0.3f, 1200, 150, 0.25f, 0.002f, 0.1f);
        break;
    case SG_CUE_BOMB_FALL:
        r->length = 1.0f;
        add(r, W_SINE, 0, 0.95f, 2200, 620, 0.3f, 0.05f, 2.0f);
        add(r, W_HISS, 0, 0.9f, 5000, 3000, 0.06f, 0.05f, 1.0f);
        break;
    case SG_CUE_TAUNT: {
        int i;
        r->length = 0.58f;
        for (i = 0; i < 5; ++i) {
            float f = ((i & 1) ? 1100.0f : 900.0f) - 40.0f * (float)i;
            l = add(r, W_SQUARE, 0.1f * (float)i, 0.075f, f, f * 0.85f, 0.18f, 0.003f, 0.04f);
            l->duty = 0.25f;
            l->vib_rate = 30.0f;
            l->vib_depth = 0.03f;
        }
        break;
    }
    case SG_CUE_COMBO: {
        static const int n[] = {12, 16, 19, 24};
        r->length = 0.48f;
        jingle(r, n, 4, 0.04f, 0.0f, W_TRI, 0.3f, 0.5f);
        jingle(r, n, 4, 0.04f, 0.0f, W_SQUARE, 0.1f, 0.25f);
        break;
    }
    case SG_CUE_SPLASH:
        r->length = 0.62f;
        add(r, W_NOISE, 0, 0.4f, 2600, 1500, 0.6f, 0.002f, 0.15f);
        add(r, W_NOISE, 0, 0.5f, 600, 400, 0.4f, 0.005f, 0.2f);
        l = add(r, W_SINE, 0.05f, 0.4f, 420, 160, 0.25f, 0.005f, 0.12f);
        l->vib_rate = 25.0f;
        l->vib_depth = 0.15f;
        break;
    default:
        break;
    }
}

static double expo(double x)
{
    /* e^x for x <= 0 via squaring of a short series: deterministic. */
    double r = 1.0, term = 1.0, y;
    int k, sq = 0;
    if (x < -40.0) return 0.0;
    y = x;
    while (y < -0.5) { y *= 0.5; ++sq; }
    for (k = 1; k < 12; ++k) {
        term *= y / k;
        r += term;
    }
    while (sq-- > 0) r *= r;
    return r;
}

/* Loudness target per cue (RMS of the whole cue, full scale = 1). */
static double target_rms(unsigned cue)
{
    switch (cue) {
    case SG_CUE_MENU_MOVE: case SG_CUE_MENU_SELECT: case SG_CUE_MENU_BACK: case SG_CUE_CONTINUE: return 0.06;
    case SG_CUE_ROLL: case SG_CUE_VACUUM: case SG_CUE_CART: case SG_CUE_STEAM: case SG_CUE_ALARM:
    case SG_CUE_BOMB_FALL: return 0.08;
    case SG_CUE_GLASS: case SG_CUE_TAUNT: case SG_CUE_DART: case SG_CUE_HERO_HURT: return 0.09;
    default: return 0.11;
    }
}

static double pulse(double phase, double duty)
{
    return phase < duty ? 0.7 : -0.7;
}

size_t sg_sfx_render(unsigned cue, int16_t *out, size_t capacity)
{
    static recipe r;
    static double mix[SG_SFX_MAX_FRAMES];
    size_t frames, i;
    unsigned li;
    double peak = 0.0;
    if (cue >= SG_CUE_COUNT || !out) return 0;
    build(cue, &r);
    frames = (size_t)(r.length * (float)SG_SFX_RATE);
    if (frames == 0 || frames > capacity || frames > SG_SFX_MAX_FRAMES) return 0;
    memset(mix, 0, frames * sizeof(double));
    for (li = 0; li < r.count; ++li) {
        const layer *L = &r.layers[li];
        size_t s0 = (size_t)(L->start * (float)SG_SFX_RATE), n = (size_t)(L->length * (float)SG_SFX_RATE);
        double phase = 0.0, phase2 = 0.0, lp = 0.0, ratio, f;
        uint32_t noise = 0x12345u + cue * 7919u + li * 104729u;
        if (L->gain <= 0.0f || n == 0) continue;
        ratio = L->f0 > 0.0f ? (double)L->f1 / (double)L->f0 : 1.0;
        for (i = 0; i < n && s0 + i < frames; ++i) {
            double t = (double)i / SG_SFX_RATE, u = (double)i / (double)n, env, v;
            f = (double)L->f0 * (1.0 + (ratio - 1.0) * u * (0.6 + 0.4 * u));
            if (L->vib_depth > 0.0f) f *= 1.0 + (double)L->vib_depth * sg_sin01(t * (double)L->vib_rate);
            phase += f / SG_SFX_RATE;
            phase -= (double)(long long)phase;
            switch (L->wave) {
            case W_SINE: v = sg_sin01(phase); break;
            case W_TRI: v = phase < 0.5 ? 4.0 * phase - 1.0 : 3.0 - 4.0 * phase; break;
            case W_SQUARE: v = pulse(phase, (double)L->duty); break;
            case W_SAW: v = 2.0 * phase - 1.0; break;
            case W_RING:
                phase2 += f * 1.4142 / SG_SFX_RATE;
                phase2 -= (double)(long long)phase2;
                v = 0.55 * pulse(phase, 0.5) * pulse(phase2, 0.5) / 0.49 * 0.7 + 0.45 * sg_sin01(phase * 2.76);
                break;
            default: {
                double a, nz;
                noise ^= noise << 13;
                noise ^= noise >> 17;
                noise ^= noise << 5;
                nz = (double)(noise >> 8) / 8388608.0 - 1.0;
                a = f / (double)SG_SFX_RATE * 6.283185307179586;
                if (a > 1.0) a = 1.0;
                lp += (nz - lp) * a;
                v = L->wave == W_HISS ? (nz - lp) * 0.9 : lp * 1.6;
                break;
            }
            }
            env = t < (double)L->attack ? t / (double)L->attack
                                        : expo(-(t - (double)L->attack) / (double)L->decay);
            if (L->trem_rate > 0.0f) env *= 0.55 + 0.45 * sg_sin01(t * (double)L->trem_rate);
            if (u > 0.85) env *= (1.0 - u) / 0.15;   /* de-click tail */
            mix[s0 + i] += v * env * (double)L->gain;
        }
    }
    {
        double sum = 0.0, rms, scale;
        for (i = 0; i < frames; ++i) {
            double a = mix[i] < 0 ? -mix[i] : mix[i];
            if (a > peak) peak = a;
            sum += mix[i] * mix[i];
        }
        /* Loudness-match the cues by RMS, never past 0.88 full scale. */
        rms = sum > 0.0 ? sum / (double)frames : 0.0;
        {
            double rr = rms > 0.0 ? rms : 1e-12, x = rr;
            int k;
            for (k = 0; k < 40; ++k) x = 0.5 * (x + rr / x);   /* sqrt */
            rms = x;
        }
        scale = rms > 1e-9 ? target_rms(cue) / rms : 1.0;
        if (scale > 4.0) scale = 4.0;
        if (peak * scale > 0.88) scale = 0.88 / peak;
        for (i = 0; i < frames; ++i) {
            double v = mix[i] * scale;
            if (i < 32) v *= (double)i / 32.0;
            if (i + 128 > frames) v *= (double)(frames - i) / 128.0;
            out[i] = (int16_t)(v * 32767.0);
        }
    }
    return frames;
}

static void le16(uint8_t *p, unsigned v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void le32(uint8_t *p, uint32_t v)
{
    le16(p, v & 0xffffu);
    le16(p + 2, v >> 16);
}

bool sg_wav_write(const char *path, const int16_t *frames, size_t count, unsigned rate)
{
    uint8_t h[44];
    size_t i;
    FILE *f;
    bool ok;
    uint32_t bytes = (uint32_t)(count * 2u);
    if (!path || (!frames && count)) return false;
    memcpy(h, "RIFF", 4);
    le32(h + 4, 36u + bytes);
    memcpy(h + 8, "WAVEfmt ", 8);
    le32(h + 16, 16);
    le16(h + 20, 1);
    le16(h + 22, 1);
    le32(h + 24, rate);
    le32(h + 28, rate * 2u);
    le16(h + 32, 2);
    le16(h + 34, 16);
    memcpy(h + 36, "data", 4);
    le32(h + 40, bytes);
    f = fopen(path, "wb");
    if (!f) return false;
    ok = fwrite(h, 1, 44, f) == 44;
    for (i = 0; ok && i < count; ++i) {
        uint8_t s[2];
        le16(s, (unsigned)(uint16_t)frames[i]);
        ok = fwrite(s, 1, 2, f) == 2;
    }
    if (fclose(f) != 0) ok = false;
    return ok;
}
