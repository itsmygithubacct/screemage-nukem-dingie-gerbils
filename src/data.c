/* Static game data: heroes, enemies, frame data, stage scripts. */
#include "sg_game.h"

#include <stddef.h>

static const sg_hero_def heroes[SG_HERO_COUNT] = {
    {"WEDGE", "THE CAPTAIN", "HOCKEY STICK", "GLOW PUCK",
     "Give me one hundred and ten percent! Then another ten!",
     0x22c7b8u, 0x12857au, 0xd9b27cu, 0xa47e50u, 104.0f, 1.0f, 1.0f, 1.0f, 3, 3, 3, 3},
    {"MABEL", "THE DEMOLISHER", "SLEDGEHAMMER", "GROUND POUND",
     "Everything is load-bearing until it isn't.",
     0xe8459cu, 0xa52a6cu, 0xb9bcc6u, 0x83879au, 88.0f, 1.15f, 1.35f, 1.15f, 5, 2, 4, 3},
    {"DOODLE", "THE SUGAR RUSH", "TWIN YO-YOS", "AROUND THE BLOCK",
     "I had nine sodas! NINE! Let's GOOOO!",
     0x9be22du, 0x5f9a14u, 0xe58d3cu, 0xa85b20u, 128.0f, 1.3f, 0.78f, 0.8f, 2, 5, 5, 2},
    {"CRUMBS", "THE SNACK SAGE", "FRYING PAN", "BELLY BOWL",
     "A full stomach is a full heart. Also a heavy one.",
     0xffc23au, 0xc78a12u, 0xf2e2c2u, 0xc9b28cu, 94.0f, 0.95f, 1.12f, 1.5f, 4, 2, 2, 5},
};

static const sg_enemy_def enemies[SG_K_COUNT] = {
    {"HERO", 100, 100, 11, 52, 1.0f, 0, 0, 0, false, false},
    {"FUZZ GRUNT", 30, 70, 11, 52, 1.0f, 100, 0x8a8f9cu, 0x5d616cu, false, true},
    {"DART SLINGER", 26, 74, 11, 52, 1.0f, 150, 0xf08a24u, 0xb05e10u, false, true},
    {"BRUISER", 74, 52, 16, 62, 0.6f, 300, 0xd63a3au, 0x922222u, false, true},
    {"HOPPER", 28, 96, 11, 50, 1.0f, 200, 0x9b59d0u, 0x6a3696u, false, true},
    {"LID GUARD", 42, 60, 12, 52, 0.9f, 250, 0x3a7bd5u, 0x24528fu, false, true},
    {"MOP-BOT", 34, 110, 14, 34, 0.8f, 200, 0xc8d0d8u, 0x7f8a96u, false, false},
    {"PIGEON DRONE", 14, 120, 10, 18, 1.0f, 150, 0x7a7f99u, 0x4c5066u, false, false},
    {"CHAD THUNDERCHUNK", 430, 62, 20, 76, 0.25f, 10000, 0xe0773cu, 0x9c4a1eu, true, false},
    {"DJ SCRATCHMO", 470, 84, 15, 62, 0.35f, 15000, 0xb7a8c9u, 0x7b6c8fu, true, false},
    {"VACUUBOT 9000", 560, 44, 34, 82, 0.0f, 20000, 0xd8dde6u, 0x8d96a6u, true, false},
    {"THE DOOM BALL", 520, 70, 40, 84, 0.0f, 15000, 0xc9a227u, 0x7e6414u, true, false},
    {"EMPEROR FLUFFINGTON", 380, 96, 12, 46, 0.5f, 30000, 0xe7a94bu, 0xa8701fu, true, false},
};

#define MV(st, ac, rc, ca, ox, w, oz, h, dy, dmg, kn, push, lift, hs, cue, hcue, lunge, multi, gb) \
    {st, ac, rc, ca, ox, w, oz, h, dy, dmg, kn, push, lift, hs, cue, hcue, lunge, multi, gb}

static const sg_move_def moves[SG_MV_COUNT] = {
    [SG_MV_NONE] = MV(1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    [SG_MV_JAB1] = MV(4, 3, 8, 5, 4, 26, 14, 30, 10, 6, SG_KNOCK_STAGGER, 30, 0, 4, SG_CUE_WHOOSH, SG_CUE_HIT_LIGHT, 30, 0, 0),
    [SG_MV_JAB2] = MV(4, 3, 9, 5, 4, 27, 14, 30, 10, 6, SG_KNOCK_STAGGER, 30, 0, 4, SG_CUE_WHOOSH, SG_CUE_HIT_LIGHT, 30, 0, 0),
    [SG_MV_JAB3] = MV(5, 3, 11, 6, 4, 29, 10, 36, 10, 8, SG_KNOCK_STAGGER, 45, 0, 5, SG_CUE_WHOOSH, SG_CUE_HIT_LIGHT, 40, 0, 0),
    [SG_MV_FINISH] = MV(7, 4, 18, 0, 2, 34, 6, 44, 11, 13, SG_KNOCK_DOWN, 200, 150, 8, SG_CUE_WHOOSH_BIG, SG_CUE_HIT_HEAVY, 70, 0, 1),
    [SG_MV_JUMP_ATK] = MV(3, 16, 6, 0, 0, 30, -6, 40, 11, 11, SG_KNOCK_DOWN, 160, 110, 6, SG_CUE_WHOOSH, SG_CUE_HIT_HEAVY, 0, 0, 1),
    [SG_MV_DASH_ATK] = MV(3, 12, 14, 0, 0, 30, 4, 36, 11, 12, SG_KNOCK_DOWN, 200, 130, 6, SG_CUE_DASH, SG_CUE_HIT_HEAVY, 250, 0, 1),
    [SG_MV_BACK_ATK] = MV(3, 5, 16, 0, -34, 68, 4, 40, 12, 10, SG_KNOCK_DOWN, 170, 120, 6, SG_CUE_WHOOSH_BIG, SG_CUE_HIT_HEAVY, 0, 0, 1),
    [SG_MV_KNEE] = MV(4, 3, 8, 6, 0, 26, 0, 50, 12, 7, SG_KNOCK_STAGGER, 0, 0, 5, SG_CUE_WHOOSH, SG_CUE_HIT_LIGHT, 0, 0, 0),
    [SG_MV_THROW_F] = MV(10, 2, 16, 0, 0, 0, 0, 0, 0, 14, SG_KNOCK_DOWN, 230, 170, 4, SG_CUE_THROW, SG_CUE_SLAM, 0, 0, 1),
    [SG_MV_THROW_B] = MV(12, 2, 16, 0, 0, 0, 0, 0, 0, 16, SG_KNOCK_DOWN, 230, 190, 4, SG_CUE_THROW, SG_CUE_SLAM, 0, 0, 1),
    [SG_MV_SPECIAL] = MV(8, 20, 16, 0, -30, 60, 0, 50, 14, 14, SG_KNOCK_DOWN, 220, 160, 8, SG_CUE_SPECIAL, SG_CUE_HIT_HEAVY, 0, 0, 1),
    [SG_MV_AIR_SPECIAL] = MV(4, 24, 10, 0, -8, 44, -10, 44, 13, 14, SG_KNOCK_DOWN, 200, 140, 8, SG_CUE_SPECIAL, SG_CUE_HIT_HEAVY, 0, 0, 1),
    [SG_MV_E_PUNCH] = MV(13, 3, 18, 0, 4, 24, 16, 28, 9, 8, SG_KNOCK_STAGGER, 50, 0, 5, SG_CUE_WHOOSH, SG_CUE_HIT_LIGHT, 40, 0, 0),
    [SG_MV_E_THROW_DART] = MV(16, 2, 22, 0, 0, 0, 0, 0, 0, 7, SG_KNOCK_STAGGER, 40, 0, 4, SG_CUE_DART, SG_CUE_HIT_LIGHT, 0, 0, 0),
    [SG_MV_E_CHARGE] = MV(28, 44, 26, 0, 0, 30, 4, 50, 11, 14, SG_KNOCK_DOWN, 220, 160, 6, SG_CUE_TAUNT, SG_CUE_HIT_HEAVY, 230, 0, 1),
    [SG_MV_E_FLYKICK] = MV(12, 22, 12, 0, 2, 26, 0, 36, 10, 10, SG_KNOCK_DOWN, 170, 120, 5, SG_CUE_JUMP, SG_CUE_HIT_HEAVY, 0, 0, 0),
    [SG_MV_E_LID_BASH] = MV(14, 4, 20, 0, 2, 26, 8, 40, 10, 9, SG_KNOCK_STAGGER, 110, 0, 5, SG_CUE_WHOOSH, SG_CUE_CLANG, 30, 0, 0),
    [SG_MV_E_MOP_SPIN] = MV(22, 64, 30, 0, -26, 52, 0, 30, 12, 5, SG_KNOCK_STAGGER, 90, 0, 3, SG_CUE_SPIN, SG_CUE_HIT_LIGHT, 0, 14, 0),
    [SG_MV_E_DIVE] = MV(22, 40, 24, 0, -10, 20, -6, 24, 11, 8, SG_KNOCK_STAGGER, 70, 0, 4, SG_CUE_BOMB_FALL, SG_CUE_HIT_LIGHT, 0, 0, 0),
    [SG_MV_B_SWING] = MV(22, 6, 26, 0, -6, 64, 4, 60, 16, 16, SG_KNOCK_DOWN, 240, 170, 8, SG_CUE_WHOOSH_BIG, SG_CUE_HIT_HEAVY, 40, 0, 1),
    [SG_MV_B_FLOP] = MV(20, 50, 30, 0, -40, 80, 0, 40, 18, 18, SG_KNOCK_DOWN, 200, 190, 8, SG_CUE_BOSS_ROAR, SG_CUE_HIT_HEAVY, 0, 0, 1),
    [SG_MV_B_SHAKE] = MV(18, 2, 22, 0, 0, 0, 0, 0, 0, 10, SG_KNOCK_STAGGER, 60, 0, 4, SG_CUE_WHOOSH, SG_CUE_SPLASH, 0, 0, 0),
    [SG_MV_B_WAVES] = MV(20, 30, 24, 0, 0, 0, 0, 0, 0, 10, SG_KNOCK_DOWN, 160, 120, 5, SG_CUE_SCRATCH, SG_CUE_HIT_HEAVY, 0, 0, 0),
    [SG_MV_B_SPIN_DASH] = MV(24, 50, 24, 0, -20, 40, 0, 50, 14, 14, SG_KNOCK_DOWN, 220, 160, 6, SG_CUE_SPIN, SG_CUE_HIT_HEAVY, 280, 0, 1),
    [SG_MV_B_SUMMON] = MV(30, 2, 40, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, SG_CUE_TAUNT, 0, 0, 0, 0),
    [SG_MV_B_SUCK] = MV(30, 110, 30, 0, 10, 220, 0, 40, 40, 4, SG_KNOCK_STAGGER, 0, 0, 2, SG_CUE_VACUUM, SG_CUE_HIT_LIGHT, 0, 0, 0),
    [SG_MV_B_SPIT] = MV(20, 30, 26, 0, 0, 0, 0, 0, 0, 9, SG_KNOCK_STAGGER, 90, 0, 4, SG_CUE_EXPLODE, SG_CUE_HIT_LIGHT, 0, 0, 0),
    [SG_MV_B_SLAM] = MV(30, 6, 34, 0, 10, 110, 0, 30, 10, 16, SG_KNOCK_DOWN, 200, 180, 8, SG_CUE_WHOOSH_BIG, SG_CUE_HIT_HEAVY, 0, 0, 1),
    [SG_MV_B_ROLL] = MV(40, 70, 30, 0, -40, 80, 0, 80, 22, 16, SG_KNOCK_DOWN, 260, 200, 6, SG_CUE_ROLL, SG_CUE_HIT_HEAVY, 330, 0, 1),
    [SG_MV_B_BOMBS] = MV(20, 60, 30, 0, 0, 0, 0, 0, 0, 12, SG_KNOCK_DOWN, 160, 160, 5, SG_CUE_BOMB_FALL, SG_CUE_EXPLODE, 0, 0, 0),
    [SG_MV_B_LASER] = MV(36, 60, 30, 0, 0, 0, 0, 0, 0, 3, SG_KNOCK_STAGGER, 30, 0, 2, SG_CUE_LASER, SG_CUE_HIT_LIGHT, 0, 0, 0),
    [SG_MV_B_SCEPTER] = MV(12, 5, 16, 0, 2, 32, 8, 36, 11, 11, SG_KNOCK_STAGGER, 80, 0, 5, SG_CUE_WHOOSH, SG_CUE_HIT_LIGHT, 60, 0, 0),
    [SG_MV_B_BLINK] = MV(24, 2, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, SG_CUE_SPECIAL, 0, 0, 0, 0),
};

const sg_hero_def *sg_hero_info(unsigned hero)
{
    return hero < SG_HERO_COUNT ? &heroes[hero] : &heroes[0];
}

const sg_enemy_def *sg_enemy_info(unsigned kind)
{
    return kind < SG_K_COUNT ? &enemies[kind] : &enemies[0];
}

static uint8_t scale_ticks(uint8_t t, int delta)
{
    int v = (int)t + delta;
    return (uint8_t)(v < 1 ? 1 : v);
}

sg_move_def sg_move_info(const sg_actor *a, unsigned move)
{
    sg_move_def m = moves[move < SG_MV_COUNT ? move : 0];
    if (a && a->kind == SG_K_HERO && move <= SG_MV_AIR_SPECIAL) {
        const sg_hero_def *h = sg_hero_info(a->hero);
        int d;
        m.w *= h->reach;
        m.damage = (uint8_t)((float)m.damage * h->power + 0.5f);
        switch (a->hero) {
        case SG_HERO_MABEL: d = 2; m.hitstop = (uint8_t)(m.hitstop + 2); m.push *= 1.15f; break;
        case SG_HERO_DOODLE: d = -1; break;
        case SG_HERO_CRUMBS: d = 1; m.hitstop = (uint8_t)(m.hitstop + 1); break;
        default: d = 0; break;
        }
        if (move >= SG_MV_JAB1 && move <= SG_MV_FINISH) {
            m.startup = scale_ticks(m.startup, d);
            m.recovery = scale_ticks(m.recovery, d);
            m.cancel_at = scale_ticks(m.cancel_at, d / 2);
            if (a->hero == SG_HERO_WEDGE) m.cue = m.cue == SG_CUE_WHOOSH ? SG_CUE_WHOOSH : m.cue;
            if (move != SG_MV_FINISH) m.hit_cue = a->hero == SG_HERO_WEDGE    ? SG_CUE_STICK
                                                  : a->hero == SG_HERO_MABEL  ? SG_CUE_HIT_HEAVY
                                                  : a->hero == SG_HERO_DOODLE ? SG_CUE_YOYO
                                                                              : SG_CUE_BONK;
            else m.hit_cue = a->hero == SG_HERO_MABEL ? SG_CUE_HAMMER
                           : a->hero == SG_HERO_CRUMBS ? SG_CUE_BONK : SG_CUE_HIT_HEAVY;
        }
        if (move == SG_MV_THROW_F || move == SG_MV_THROW_B) {
            m.push *= h->throw_power;
            m.damage = (uint8_t)((float)moves[move].damage * h->throw_power + 0.5f);
        }
        if (move == SG_MV_SPECIAL) {
            switch (a->hero) {
            case SG_HERO_WEDGE: /* the puck does the damage; the swing is a short poke */
                m.startup = 10; m.active = 4; m.recovery = 16; m.ox = 4; m.w = 28; m.damage = 8;
                m.cue = SG_CUE_PUCK;
                break;
            case SG_HERO_MABEL: /* hammer slam on both sides plus ripples */
                m.startup = 14; m.active = 6; m.recovery = 20; m.ox = -46; m.w = 92; m.oz = 0; m.h = 40;
                m.damage = 20; m.dy = 18; m.cue = SG_CUE_POUND; m.hit_cue = SG_CUE_HAMMER;
                break;
            case SG_HERO_DOODLE: /* yo-yos orbit: multi-hit all round */
                m.startup = 6; m.active = 40; m.recovery = 14; m.ox = -44; m.w = 88; m.oz = 0; m.h = 56;
                m.damage = 5; m.multi = 8; m.knock = SG_KNOCK_STAGGER; m.push = 60; m.lift = 0;
                m.dy = 16; m.cue = SG_CUE_SPIN; m.hit_cue = SG_CUE_YOYO; m.hitstop = 3;
                break;
            default: /* crumbs belly bowl: roll forward through everything */
                m.startup = 8; m.active = 34; m.recovery = 16; m.ox = -12; m.w = 40; m.oz = 0; m.h = 34;
                m.damage = 16; m.lunge = 300; m.cue = SG_CUE_ROLL; m.hit_cue = SG_CUE_BONK; m.dy = 14;
                break;
            }
        }
        if (move == SG_MV_DASH_ATK && a->hero == SG_HERO_CRUMBS) m.hit_cue = SG_CUE_BONK;
    }
    return m;
}

static const char *const stage_names[4] = {
    "STRIP MALL AFTER DARK", "ROLLER RINK RUMBLE", "THE NUKEM BOTTLING PLANT", "THE DOOM BALL"};
static const char *const stage_subs[4] = {
    "Somebody is stealing every cheese puff in town.",
    "The Fuzz Brigade booked the rink for a disco heist.",
    "Where the glow soda gets made. Do not drink the floor.",
    "Emperor Fluffington's rolling fortress of fluff.",
};
static const char *const boss_quotes[4] = {
    "LEG DAY IS EVERY DAY!",
    "Let me drop the beat. On your HEADS.",
    "DUST DETECTED. DUST WILL BE REMOVED.",
    "Kneel before your rodent emperor! ...Kneel LOWER.",
};

unsigned sg_stage_count(void) { return 4u; }
const char *sg_stage_name(unsigned s) { return stage_names[s < 4u ? s : 0u]; }
const char *sg_stage_subtitle(unsigned s) { return stage_subs[s < 4u ? s : 0u]; }
const char *sg_boss_quote(unsigned s) { return boss_quotes[s < 4u ? s : 0u]; }
const char *sg_boss_name(unsigned s)
{
    static const unsigned kinds[4] = {SG_K_CHAD, SG_K_SCRATCHMO, SG_K_VACUUBOT, SG_K_DOOMBALL};
    return enemies[kinds[s < 4u ? s : 0u]].name;
}

const char *sg_difficulty_name(unsigned d)
{
    static const char *const names[SG_DIFF_COUNT] = {"EASY", "NORMAL", "HARD", "GNARLY"};
    return names[d < SG_DIFF_COUNT ? d : 1u];
}

/* ---- stage scripts ------------------------------------------------------ */

#define W1(k, v, s, n) {{{k, v, s, n}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}}
#define W2(k, v, s, n, k2, v2, s2, n2) {{{k, v, s, n}, {k2, v2, s2, n2}, {0, 0, 0, 0}, {0, 0, 0, 0}}}
#define W3(k, v, s, n, k2, v2, s2, n2, k3, v3, s3, n3) \
    {{{k, v, s, n}, {k2, v2, s2, n2}, {k3, v3, s3, n3}, {0, 0, 0, 0}}}
#define R 1
#define L (-1)
#define B 0

static const sg_segment_def s1_segments[] = {
    {300, 2, {W1(SG_K_GRUNT, 0, R, 2), W2(SG_K_GRUNT, 0, L, 1, SG_K_GRUNT, 0, R, 2)}, SG_HAZ_NONE},
    {760, 3, {W2(SG_K_GRUNT, 0, R, 2, SG_K_SLINGER, 0, L, 1), W1(SG_K_GRUNT, 0, L, 2),
              W2(SG_K_SLINGER, 0, R, 1, SG_K_GRUNT, 0, R, 2)}, SG_HAZ_CARTS},
    {1260, 3, {W2(SG_K_SHIELD, 0, R, 1, SG_K_GRUNT, 0, L, 2), W2(SG_K_HOPPER, 0, R, 1, SG_K_GRUNT, 0, L, 1),
               W2(SG_K_SLINGER, 0, L, 1, SG_K_GRUNT, 0, R, 2)}, SG_HAZ_NONE},
    {1760, 2, {W2(SG_K_BRUISER, 0, R, 1, SG_K_GRUNT, 0, L, 2), W2(SG_K_SLINGER, 0, R, 2, SG_K_HOPPER, 0, L, 1)},
     SG_HAZ_CARTS},
};
static const sg_prop_place s1_props[] = {
    {SG_PROP_TRASH, 420, 20, SG_ITEM_PUFF + 1}, {SG_PROP_VENDING, 980, 4, SG_ITEM_BAG + 1},
    {SG_PROP_TRASH, 1180, 70, SG_ITEM_SODA + 1}, {SG_PROP_CRATE, 1500, 30, SG_ITEM_TROPHY + 1},
    {SG_PROP_VENDING, 2020, 4, SG_ITEM_BAG + 1}, {SG_PROP_TRASH, 2240, 60, SG_ITEM_PUFF + 1},
};

static const sg_segment_def s2_segments[] = {
    {300, 2, {W1(SG_K_GRUNT, 1, R, 3), W2(SG_K_HOPPER, 0, L, 1, SG_K_GRUNT, 1, R, 2)}, SG_HAZ_NONE},
    {800, 3, {W2(SG_K_SLINGER, 0, R, 2, SG_K_GRUNT, 1, L, 2), W2(SG_K_HOPPER, 0, R, 2, SG_K_GRUNT, 1, L, 1),
              W2(SG_K_SHIELD, 0, L, 1, SG_K_GRUNT, 1, R, 2)}, SG_HAZ_BALLS},
    {1320, 3, {W2(SG_K_BRUISER, 0, R, 1, SG_K_GRUNT, 1, L, 2), W2(SG_K_HOPPER, 0, L, 2, SG_K_SLINGER, 0, R, 1),
               W3(SG_K_GRUNT, 1, R, 2, SG_K_GRUNT, 1, L, 2, SG_K_SLINGER, 0, R, 1)}, SG_HAZ_NONE},
    {1880, 3, {W2(SG_K_SHIELD, 0, R, 2, SG_K_HOPPER, 0, L, 1), W2(SG_K_BRUISER, 0, L, 1, SG_K_GRUNT, 1, R, 2),
               W2(SG_K_SLINGER, 0, R, 2, SG_K_HOPPER, 0, L, 2)}, SG_HAZ_BALLS},
};
static const sg_prop_place s2_props[] = {
    {SG_PROP_SPEAKER, 560, 6, SG_ITEM_PUFF + 1}, {SG_PROP_CRATE, 1080, 64, SG_ITEM_BAG + 1},
    {SG_PROP_SPEAKER, 1560, 6, SG_ITEM_SODA + 1}, {SG_PROP_TRASH, 1700, 72, SG_ITEM_TROPHY + 1},
    {SG_PROP_SPEAKER, 2200, 6, SG_ITEM_BAG + 1}, {SG_PROP_CRATE, 2400, 50, SG_ITEM_PLUSH + 1},
};

static const sg_segment_def s3_segments[] = {
    {300, 2, {W2(SG_K_MOPBOT, 0, R, 2, SG_K_GRUNT, 0, L, 1), W2(SG_K_SHIELD, 0, R, 1, SG_K_GRUNT, 0, L, 2)},
     SG_HAZ_NONE},
    {820, 3, {W2(SG_K_GRUNT, 0, R, 2, SG_K_SLINGER, 0, L, 1), W2(SG_K_MOPBOT, 0, L, 2, SG_K_HOPPER, 0, R, 1),
              W2(SG_K_BRUISER, 0, R, 1, SG_K_SLINGER, 0, L, 1)}, SG_HAZ_CONVEYOR},
    {1340, 3, {W2(SG_K_SHIELD, 0, L, 2, SG_K_MOPBOT, 0, R, 1), W2(SG_K_HOPPER, 0, R, 2, SG_K_GRUNT, 2, L, 1),
               W2(SG_K_BRUISER, 0, L, 1, SG_K_MOPBOT, 0, R, 2)}, SG_HAZ_BARRELS},
    {1880, 3, {W2(SG_K_GRUNT, 2, R, 2, SG_K_SLINGER, 2, L, 1), W2(SG_K_SHIELD, 0, R, 1, SG_K_HOPPER, 0, L, 2),
               W3(SG_K_MOPBOT, 0, R, 2, SG_K_BRUISER, 0, L, 1, SG_K_GRUNT, 0, R, 1)}, SG_HAZ_STEAM},
};
static const sg_prop_place s3_props[] = {
    {SG_PROP_BARREL, 520, 12, SG_ITEM_PUFF + 1}, {SG_PROP_CRATE, 1150, 66, SG_ITEM_BAG + 1},
    {SG_PROP_BARREL, 1620, 8, SG_ITEM_SODA + 1}, {SG_PROP_CRATE, 2150, 70, SG_ITEM_BAG + 1},
    {SG_PROP_BARREL, 2300, 20, SG_ITEM_TROPHY + 1},
};

static const sg_segment_def s4_segments[] = {
    {300, 3, {W2(SG_K_GRUNT, 2, R, 2, SG_K_PIGEON, 0, L, 1), W2(SG_K_SLINGER, 2, L, 1, SG_K_HOPPER, 2, R, 1),
              W2(SG_K_SHIELD, 2, R, 1, SG_K_PIGEON, 0, L, 2)}, SG_HAZ_NONE},
    {800, 4, {W2(SG_K_GRUNT, 2, B, 3, SG_K_PIGEON, 0, R, 1), W2(SG_K_HOPPER, 2, B, 2, SG_K_SLINGER, 2, R, 1),
              W2(SG_K_BRUISER, 2, B, 1, SG_K_MOPBOT, 0, L, 2), W3(SG_K_SHIELD, 2, B, 1, SG_K_GRUNT, 2, B, 2, SG_K_PIGEON, 0, R, 2)},
     SG_HAZ_ELEVATOR},
    {1340, 3, {W2(SG_K_BRUISER, 2, R, 1, SG_K_SLINGER, 2, L, 2), W2(SG_K_MOPBOT, 0, R, 2, SG_K_HOPPER, 2, L, 2),
               W3(SG_K_GRUNT, 2, R, 2, SG_K_SHIELD, 2, L, 1, SG_K_PIGEON, 0, R, 2)}, SG_HAZ_NONE},
};
static const sg_prop_place s4_props[] = {
    {SG_PROP_CRATE, 560, 62, SG_ITEM_BAG + 1}, {SG_PROP_CRATE, 1220, 14, SG_ITEM_GOLDEN + 1},
    {SG_PROP_CRATE, 1640, 66, SG_ITEM_BAG + 1}, {SG_PROP_CRATE, 1760, 10, SG_ITEM_SODA + 1},
};

#undef R
#undef L
#undef B

static const sg_stage_def stages[4] = {
    {2700, 4, s1_segments, 6, s1_props, SG_K_CHAD, 0, 0, 0},
    {2900, 4, s2_segments, 6, s2_props, SG_K_SCRATCHMO, 0, 0, 0},
    {2900, 4, s3_segments, 5, s3_props, SG_K_VACUUBOT, 820, 1300, -34},
    {2300, 3, s4_segments, 4, s4_props, SG_K_DOOMBALL, 0, 0, 0},
};

const sg_stage_def *sg_stage_info(unsigned stage)
{
    return &stages[stage < 4u ? stage : 0u];
}

static const char *const words[] = {
    "POW!", "BONK!", "WHAM!", "THWACK!", "KRAK!", "BOINK!", "SPLAT!", "ZOING!",
    "KA-BLAM!", "OOF!", "YOINK!", "CLANG!", "SMOOSH!", "THUD!", "ZAP!", "FWOOSH!",
};

const char *sg_bubble_word(unsigned w)
{
    return words[w % (sizeof(words) / sizeof(words[0]))];
}

unsigned sg_bubble_count(void)
{
    return (unsigned)(sizeof(words) / sizeof(words[0]));
}
