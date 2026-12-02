/* Enemies and bosses: every boss can be reached and beaten by the robot
 * player, enemies keep to the floor, stage scripts are sane, horde waves
 * escalate. */
#include "sg_game.h"
#include "test_util.h"

#include <math.h>
#include <string.h>

static sg_game g;

static void start(unsigned mode, unsigned stage, unsigned difficulty, unsigned players, uint32_t seed)
{
    sg_game_options o;
    memset(&o, 0, sizeof(o));
    o.mode = (uint8_t)mode;
    o.difficulty = (uint8_t)difficulty;
    o.stage = (uint8_t)stage;
    o.players = (uint8_t)players;
    o.heroes[0] = (uint8_t)(seed % SG_HERO_COUNT);
    o.heroes[1] = (uint8_t)((seed + 1u) % SG_HERO_COUNT);
    o.seed = seed;
    o.lives = 99;
    sg_game_init(&g, &o);
}

/* Runs bots until the stage ends; returns ticks used or -1. */
static int bots_until_done(int max_ticks, bool check_bounds)
{
    sg_bot b[SG_MAX_PLAYERS];
    int t, i;
    sg_bot_init(&b[0], 5u, 0.85f);
    sg_bot_init(&b[1], 9u, 0.85f);
    for (t = 0; t < max_ticks; ++t) {
        sg_pad pads[SG_MAX_PLAYERS];
        memset(pads, 0, sizeof(pads));
        sg_bot_pad(&b[0], &g, 0, &pads[0]);
        sg_bot_pad(&b[1], &g, 1, &pads[1]);
        sg_game_tick(&g, pads);
        if (check_bounds && (t % 15) == 0) {
            for (i = 0; i < SG_MAX_ACTORS; ++i) {
                const sg_actor *a = &g.actors[i];
                if (!a->used) continue;
                CHECK(a->y >= 0.0f && a->y <= SG_DEPTH);
                CHECK(a->z >= 0.0f && a->z < 600.0f);
                CHECK(isfinite(a->x) && isfinite(a->vx));
                CHECK(a->hp <= a->max_hp);
            }
        }
        if (g.phase == SG_PHASE_CLEAR || g.phase == SG_PHASE_VICTORY || g.phase == SG_PHASE_GAMEOVER) return t;
    }
    return -1;
}

static void test_stage_scripts(void)
{
    unsigned s, k, w, i;
    CHECK(sg_stage_count() == 4u);
    for (s = 0; s < sg_stage_count(); ++s) {
        const sg_stage_def *st = sg_stage_info(s);
        float last = 0.0f;
        CHECK(st->segment_count > 0);
        CHECK(sg_enemy_info(st->boss)->boss);
        for (k = 0; k < st->segment_count; ++k) {
            const sg_segment_def *seg = &st->segments[k];
            CHECK(seg->lock_x > last);
            CHECK(seg->lock_x + (float)SG_CAM_W <= st->length + 1.0f);
            last = seg->lock_x;
            CHECK(seg->wave_count > 0);
            for (w = 0; w < seg->wave_count; ++w)
                for (i = 0; i < 4; ++i)
                    if (seg->waves[w].spawns[i].kind) CHECK(!sg_enemy_info(seg->waves[w].spawns[i].kind)->boss);
        }
        for (k = 0; k < st->prop_count; ++k) {
            CHECK(st->props[k].x > 0.0f && st->props[k].x < st->length);
            CHECK(st->props[k].y >= 0.0f && st->props[k].y <= SG_DEPTH);
        }
    }
}

static void test_bosses_beatable(void)
{
    unsigned s;
    for (s = 0; s < sg_stage_count(); ++s) {
        int t;
        start(SG_MODE_STORY, s, SG_DIFF_NORMAL, 1, 3u + s);
        sg_game_skip_to_boss(&g);
        t = bots_until_done(60 * 60 * 15, s == 1);
        if (t < 0) printf("  stage %u boss not beaten (phase %u)\n", s + 1, g.phase);
        CHECK(t > 0);
        CHECK(g.phase == SG_PHASE_CLEAR);
        if (s + 1 == sg_stage_count()) {
            /* the final tally leads into the victory phase */
            static const sg_pad idle[SG_MAX_PLAYERS];
            int k;
            for (k = 0; k < 1200 && g.phase != SG_PHASE_VICTORY; ++k) sg_game_tick(&g, idle);
            CHECK(g.phase == SG_PHASE_VICTORY);
        }
    }
}

static void test_first_stage_cleared_on_easy(void)
{
    int t;
    start(SG_MODE_STORY, 0, SG_DIFF_EASY, 1, 11u);
    t = bots_until_done(60 * 60 * 10, true);
    CHECK(t > 0);
    CHECK(g.phase == SG_PHASE_CLEAR);
    CHECK(g.stats.kos >= 10u);
    CHECK(g.players[0].score > 0u);
}

static void test_two_players_cooperate(void)
{
    int t;
    start(SG_MODE_STORY, 0, SG_DIFF_NORMAL, 2, 21u);
    CHECK(g.players[1].joined);
    t = bots_until_done(60 * 60 * 10, false);
    CHECK(t > 0);
    CHECK(g.players[0].kos > 0u && g.players[1].kos > 0u);
}

static void test_horde_escalates(void)
{
    sg_bot b;
    int t;
    int first_wave;
    start(SG_MODE_HORDE, 0, SG_DIFF_NORMAL, 1, 31u);
    sg_bot_init(&b, 4u, 0.9f);
    first_wave = g.horde_wave;
    for (t = 0; t < 60 * 60 * 4; ++t) {
        sg_pad pads[SG_MAX_PLAYERS];
        memset(pads, 0, sizeof(pads));
        sg_bot_pad(&b, &g, 0, &pads[0]);
        sg_game_tick(&g, pads);
    }
    CHECK(g.horde_wave > first_wave + 2);
}

static void test_enemy_tables(void)
{
    unsigned k;
    for (k = 1; k < SG_K_COUNT; ++k) {
        const sg_enemy_def *d = sg_enemy_info(k);
        CHECK(d->name && d->name[0]);
        CHECK(d->hp > 0);
        CHECK(d->score > 0u);
    }
    for (k = 0; k < SG_HERO_COUNT; ++k) {
        const sg_hero_def *h = sg_hero_info(k);
        CHECK(h->name && h->special && h->quote);
        CHECK(h->stat_power >= 1 && h->stat_power <= 5);
        CHECK(h->speed > 0.0f);
    }
}

int main(void)
{
    RUN(test_enemy_tables);
    RUN(test_stage_scripts);
    RUN(test_first_stage_cleared_on_easy);
    RUN(test_two_players_cooperate);
    RUN(test_bosses_beatable);
    RUN(test_horde_escalates);
    return test_summary("ai");
}
