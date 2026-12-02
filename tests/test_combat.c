/* Combat rules: chains, knockdowns, grabs and throws, specials, damage,
 * lives, shots, arena bounds and determinism. */
#include "sg_game.h"
#include "../src/sg_internal.h"
#include "test_util.h"

#include <math.h>
#include <string.h>

static sg_game g;
static const sg_pad no_pads[SG_MAX_PLAYERS];

static void tick(int n)
{
    while (n-- > 0) sg_game_tick(&g, no_pads);
}

static void tick_pad(const sg_pad *p1, int n)
{
    sg_pad pads[SG_MAX_PLAYERS];
    memset(pads, 0, sizeof(pads));
    pads[0] = *p1;
    while (n-- > 0) sg_game_tick(&g, pads);
}

static void clear_enemies(void)
{
    int i;
    for (i = 0; i < SG_MAX_ACTORS; ++i)
        if (g.actors[i].used && g.actors[i].team == 1) g.actors[i].used = false;
}

/* A one-player game in play with no enemies and no scripted waves nearby. */
static int arena(unsigned hero, unsigned difficulty)
{
    sg_game_options o;
    int guard = 0, h;
    memset(&o, 0, sizeof(o));
    o.mode = SG_MODE_STORY;
    o.difficulty = (uint8_t)difficulty;
    o.players = 1;
    o.heroes[0] = (uint8_t)hero;
    o.seed = 1234u;
    sg_game_init(&g, &o);
    while (g.phase != SG_PHASE_PLAY && guard++ < 1000) tick(1);
    clear_enemies();
    h = g.players[0].actor;
    g.actors[h].x = g.cam_x + 80.0f;
    g.actors[h].y = 40.0f;
    g.actors[h].z = 0.0f;
    g.actors[h].face = 1;
    g.actors[h].invuln = 0;
    sg_actor_set_state(&g.actors[h], SG_ST_IDLE);
    return h;
}

static int grunt_at(float dx)
{
    int h = g.players[0].actor;
    int e = sg_spawn_actor(&g, SG_K_GRUNT, g.actors[h].x + dx, g.actors[h].y, 0);
    if (e >= 0) {
        sg_actor_set_state(&g.actors[e], SG_ST_IDLE);
        g.actors[e].face = -1;
        g.actors[e].cooldown = 10000;   /* passive dummy */
        g.actors[e].think = 10000;
    }
    return e;
}

static void press_attack(void)
{
    sg_pad p;
    memset(&p, 0, sizeof(p));
    p.attack = true;
    tick_pad(&p, 1);
    memset(&p, 0, sizeof(p));
    tick_pad(&p, 1);
}

static void test_jab_hits(void)
{
    int h = arena(SG_HERO_WEDGE, SG_DIFF_NORMAL), e = grunt_at(24.0f), hp;
    CHECK(e >= 0);
    if (e < 0) return;
    hp = g.actors[e].hp;
    press_attack();
    tick(12);
    CHECK(g.actors[e].hp < hp);
    CHECK(g.players[0].hits >= 1);
    CHECK(g.actors[h].state == SG_ST_ATTACK || g.actors[h].state == SG_ST_IDLE);
}

static void test_chain_knocks_down(void)
{
    int e, i;
    bool down = false;
    arena(SG_HERO_MABEL, SG_DIFF_NORMAL);
    e = grunt_at(24.0f);
    g.actors[e].hp = 500;
    g.actors[e].max_hp = 500;
    for (i = 0; i < 8 && !down; ++i) {
        int k;
        press_attack();
        for (k = 0; k < 8; ++k) {
            tick(1);
            if (g.actors[e].state == SG_ST_LAUNCH || g.actors[e].state == SG_ST_DOWN) down = true;
        }
    }
    CHECK(down);
    CHECK(g.players[0].combo >= 2);
}

static void test_grab_and_throw(void)
{
    int h = arena(SG_HERO_CRUMBS, SG_DIFF_NORMAL), e = grunt_at(30.0f), t;
    sg_pad p;
    bool grabbed = false, thrown = false;
    memset(&p, 0, sizeof(p));
    p.right = true;
    for (t = 0; t < 90 && !grabbed; ++t) {
        tick_pad(&p, 1);
        grabbed = g.actors[h].state == SG_ST_GRAB;
    }
    CHECK(grabbed);
    if (!grabbed) return;
    CHECK(g.actors[e].state == SG_ST_GRABBED);
    memset(&p, 0, sizeof(p));
    p.left = true;
    p.attack = true;
    tick_pad(&p, 1);
    memset(&p, 0, sizeof(p));
    for (t = 0; t < 40 && !thrown; ++t) {
        tick_pad(&p, 1);
        thrown = g.actors[e].state == SG_ST_THROWN;
    }
    CHECK(thrown);
    CHECK(g.players[0].throws >= 1);
}

static void test_special_costs_meter(void)
{
    int h = arena(SG_HERO_DOODLE, SG_DIFF_NORMAL);
    sg_pad p;
    float before;
    g.players[0].meter = 2.0f;
    before = g.players[0].meter;
    memset(&p, 0, sizeof(p));
    p.special = true;
    tick_pad(&p, 1);
    memset(&p, 0, sizeof(p));
    tick_pad(&p, 2);
    CHECK(g.actors[h].state == SG_ST_ATTACK);
    CHECK(g.players[0].meter <= before - 0.99f);
    CHECK(g.players[0].specials == 1);
}

static void test_special_without_meter_costs_health(void)
{
    int h = arena(SG_HERO_WEDGE, SG_DIFF_NORMAL), hp;
    sg_pad p;
    g.players[0].meter = 0.0f;
    hp = g.actors[h].hp;
    memset(&p, 0, sizeof(p));
    p.special = true;
    tick_pad(&p, 1);
    memset(&p, 0, sizeof(p));
    tick_pad(&p, 2);
    CHECK(g.actors[h].state == SG_ST_ATTACK);
    CHECK(g.actors[h].hp < hp);
    CHECK(g.actors[h].hp > 0);
}

static void test_difficulty_scales_damage(void)
{
    int h, hp_easy, hp_hard;
    h = arena(SG_HERO_WEDGE, SG_DIFF_EASY);
    CHECK(sg_diff_damage(&g) < 1.0f);
    hp_easy = g.actors[h].hp;
    h = arena(SG_HERO_WEDGE, SG_DIFF_HARD);
    CHECK(sg_diff_damage(&g) > 1.0f);
    hp_hard = g.actors[h].hp;
    CHECK(hp_easy == hp_hard);   /* heroes start equal; enemies hit harder */
}

static void test_ko_costs_a_life_and_respawns(void)
{
    int h = arena(SG_HERO_WEDGE, SG_DIFF_NORMAL), lives = g.players[0].lives, t, again = -1;
    sg_hurt_hero(&g, h, 999, SG_KNOCK_DOWN, 1.0f);
    CHECK(g.actors[h].hp <= 0);
    tick(400);
    CHECK(g.players[0].lives == lives - 1);
    for (t = 0; t < 300 && again < 0; ++t) {
        tick(1);
        if (g.players[0].actor >= 0 && g.actors[g.players[0].actor].hp > 0) again = g.players[0].actor;
    }
    CHECK(again >= 0);
    CHECK(g.phase == SG_PHASE_PLAY);
}

static void test_last_life_leads_to_continue(void)
{
    int h = arena(SG_HERO_MABEL, SG_DIFF_NORMAL), t;
    g.players[0].lives = 1;
    sg_hurt_hero(&g, h, 999, SG_KNOCK_DOWN, 1.0f);
    for (t = 0; t < 600 && g.phase != SG_PHASE_CONTINUE; ++t) tick(1);
    CHECK(g.phase == SG_PHASE_CONTINUE);
    CHECK(g.players[0].out);
    CHECK(sg_game_continue(&g, 0));
    tick(5);
    CHECK(g.phase == SG_PHASE_PLAY);
    CHECK(!g.players[0].out);
    CHECK(g.players[0].continues_used == 1);
}

static void test_ring_can_be_jumped(void)
{
    int h = arena(SG_HERO_WEDGE, SG_DIFF_NORMAL), s, hp;
    hp = g.actors[h].hp;
    g.actors[h].z = 60.0f;
    g.actors[h].vz = 0.0f;
    sg_actor_set_state(&g.actors[h], SG_ST_JUMP);
    s = sg_spawn_shot(&g, SG_SHOT_RING, 1, -1, g.actors[h].x, g.actors[h].y, 10.0f, 0, 0, 0);
    CHECK(s >= 0);
    tick(1);
    CHECK(g.actors[h].hp == hp);
    /* the same ring hits a hero standing in its lane */
    h = arena(SG_HERO_WEDGE, SG_DIFF_NORMAL);
    hp = g.actors[h].hp;
    s = sg_spawn_shot(&g, SG_SHOT_RING, 1, -1, g.actors[h].x, g.actors[h].y, 10.0f, 0, 0, 0);
    tick(1);
    CHECK(g.actors[h].hp < hp);
}

static void test_boss_stays_in_arena(void)
{
    int b, t;
    sg_game_options o;
    memset(&o, 0, sizeof(o));
    o.mode = SG_MODE_STORY;
    o.difficulty = SG_DIFF_NORMAL;
    o.players = 1;
    o.stage = 1;
    o.seed = 77u;
    o.lives = 99;
    sg_game_init(&g, &o);
    sg_game_skip_to_boss(&g);
    for (t = 0; t < 2000 && g.boss < 0; ++t) tick(1);
    b = g.boss;
    CHECK(b >= 0);
    if (b < 0) return;
    for (t = 0; t < 600 && g.actors[b].state == SG_ST_ENTER; ++t) tick(1);
    g.actors[b].vx = 4000.0f;   /* a wild dash toward the edge */
    for (t = 0; t < 120; ++t) {
        tick(1);
        if (g.actors[b].x > g.cam_x + (float)SG_CAM_W || g.actors[b].x < g.cam_x) break;
    }
    CHECK(g.actors[b].x <= g.cam_x + (float)SG_CAM_W);
    CHECK(g.actors[b].x >= g.cam_x);
}

static uint32_t run_hash(uint32_t seed)
{
    sg_game_options o;
    sg_bot b;
    uint32_t h = 2166136261u;
    int t, i;
    memset(&o, 0, sizeof(o));
    o.mode = SG_MODE_STORY;
    o.difficulty = SG_DIFF_NORMAL;
    o.players = 1;
    o.seed = seed;
    sg_game_init(&g, &o);
    sg_bot_init(&b, seed, 0.8f);
    for (t = 0; t < 3000; ++t) {
        sg_pad pads[SG_MAX_PLAYERS];
        memset(pads, 0, sizeof(pads));
        sg_bot_pad(&b, &g, 0, &pads[0]);
        sg_game_tick(&g, pads);
    }
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        if (!g.actors[i].used) continue;
        h = (h ^ (uint32_t)lroundf(g.actors[i].x * 16.0f)) * 16777619u;
        h = (h ^ (uint32_t)g.actors[i].hp) * 16777619u;
    }
    return (h ^ sg_total_score(&g)) * 16777619u;
}

static void test_determinism(void)
{
    uint32_t a = run_hash(99u), b = run_hash(99u), c = run_hash(100u);
    CHECK(a == b);
    CHECK(a != c);
}

static void test_cues_have_valid_ids(void)
{
    sg_cue_event ev;
    unsigned n = 0;
    arena(SG_HERO_WEDGE, SG_DIFF_NORMAL);
    grunt_at(24.0f);
    press_attack();
    tick(20);
    while (sg_game_pop_cue(&g, &ev)) {
        CHECK(ev.cue < SG_CUE_COUNT);
        ++n;
    }
    CHECK(n > 0);
}

int main(void)
{
    RUN(test_jab_hits);
    RUN(test_chain_knocks_down);
    RUN(test_grab_and_throw);
    RUN(test_special_costs_meter);
    RUN(test_special_without_meter_costs_health);
    RUN(test_difficulty_scales_damage);
    RUN(test_ko_costs_a_life_and_respawns);
    RUN(test_last_life_leads_to_continue);
    RUN(test_ring_can_be_jumped);
    RUN(test_boss_stays_in_arena);
    RUN(test_determinism);
    RUN(test_cues_have_valid_ids);
    return test_summary("combat");
}
