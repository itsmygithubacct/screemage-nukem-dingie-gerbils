/* Robot play-throughs for --selftest and make test. */
#include "sg_selftest.h"

#include <math.h>
#include <string.h>

#define RUN_TICK_CAP (60 * 60 * 30)   /* 30 minutes of game time per run */

static void fail(sg_selftest_report *r, const char *what, uint64_t tick, int index)
{
    if (!r->failures)
        snprintf(r->first_failure, sizeof(r->first_failure), "%s (tick %llu, actor %d)", what,
                 (unsigned long long)tick, index);
    r->failures++;
}

static void check(const sg_game *g, sg_selftest_report *r)
{
    int i;
    if (!isfinite(g->cam_x) || g->cam_x < -1.0f || g->cam_x > g->stage_len) fail(r, "camera out of range", g->tick, -1);
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        const sg_actor *a = &g->actors[i];
        if (!a->used) continue;
        if (!isfinite(a->x) || !isfinite(a->y) || !isfinite(a->z) || !isfinite(a->vx) || !isfinite(a->vz)) {
            fail(r, "non-finite actor state", g->tick, i);
            continue;
        }
        if (a->y < -0.5f || a->y > SG_DEPTH + 0.5f) fail(r, "actor outside the floor depth", g->tick, i);
        if (a->z < -0.5f || a->z > 400.0f) fail(r, "actor height out of range", g->tick, i);
        if (a->hp > a->max_hp) fail(r, "hp above max", g->tick, i);
        if (a->team == 0 && a->state != SG_ST_DEAD && (a->x < g->cam_x - 40.0f || a->x > g->cam_x + SG_CAM_W + 40.0f))
            fail(r, "hero left the screen", g->tick, i);
    }
    for (i = 0; i < SG_MAX_PLAYERS; ++i) {
        const sg_player *p = &g->players[i];
        if (!p->joined) continue;
        if (p->meter < 0.0f || p->meter > 3.001f) fail(r, "meter out of range", g->tick, i);
        if (p->lives < 0 || p->lives > 99) fail(r, "lives out of range", g->tick, i);
    }
}

static uint32_t hash_game(const sg_game *g)
{
    uint32_t h = 2166136261u;
    int i;
#define MIX(v) do { h ^= (uint32_t)(v); h *= 16777619u; } while (0)
    MIX(g->tick);
    MIX(g->stage);
    MIX(g->phase);
    MIX(g->rng);
    for (i = 0; i < SG_MAX_PLAYERS; ++i) MIX(g->players[i].score);
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        const sg_actor *a = &g->actors[i];
        if (!a->used) continue;
        MIX(a->kind);
        MIX(a->hp);
        MIX((int32_t)(a->x * 16.0f));
        MIX((int32_t)(a->y * 16.0f));
    }
#undef MIX
    return h;
}

typedef struct run_result {
    uint32_t hash;
    bool victory;
    unsigned cleared;
    double minutes;
} run_result;

static run_result play(uint32_t seed, unsigned index, sg_selftest_report *r, FILE *log, bool record)
{
    static sg_game g;
    sg_game_options o;
    sg_bot bots[2];
    run_result res;
    unsigned players = 1u + (index % 2u);
    uint64_t stage_start = 0;
    uint8_t last_phase;
    memset(&o, 0, sizeof(o));
    memset(&res, 0, sizeof(res));
    o.mode = SG_MODE_STORY;
    o.difficulty = (uint8_t)(index % 3u);   /* easy, normal, hard */
    o.players = (uint8_t)players;
    o.heroes[0] = (uint8_t)(index % 4u);
    o.heroes[1] = (uint8_t)((index + 2u) % 4u);
    o.seed = seed + index * 7919u;
    sg_game_init(&g, &o);
    sg_bot_init(&bots[0], o.seed ^ 0xa5a5u, 0.8f);
    sg_bot_init(&bots[1], o.seed ^ 0x5a5au, 0.8f);
    if (record) r->stage_attempts[0]++;
    last_phase = g.phase;
    while (g.tick < RUN_TICK_CAP) {
        sg_pad pads[2];
        memset(pads, 0, sizeof(pads));
        sg_bot_pad(&bots[0], &g, 0, &pads[0]);
        if (players > 1) sg_bot_pad(&bots[1], &g, 1, &pads[1]);
        last_phase = g.phase;
        sg_game_tick(&g, pads);
        if (record) check(&g, r);
        if (g.phase != SG_PHASE_DONE) continue;
        if (last_phase == SG_PHASE_CLEAR && g.stage + 1u < sg_stage_count()) {
            if (record) {
                r->stage_clears[g.stage]++;
                r->stage_minutes[g.stage] += (double)(g.tick - stage_start) / 3600.0;
                r->stage_attempts[g.stage + 1u]++;
            }
            res.cleared++;
            stage_start = g.tick;
            sg_game_start_stage(&g, g.stage + 1u);
            continue;
        }
        if (last_phase == SG_PHASE_VICTORY) {
            res.victory = true;
            res.cleared++;
            if (record) {
                r->stage_clears[g.stage]++;
                r->stage_minutes[g.stage] += (double)(g.tick - stage_start) / 3600.0;
            }
        }
        break;
    }
    res.minutes = (double)g.tick / 3600.0;
    res.hash = hash_game(&g);
    if (record) {
        r->deaths += g.stats.deaths;
        r->continues += g.stats.continues;
        r->kos += g.stats.kos;
        r->specials += g.stats.specials;
        r->throws += g.stats.throws;
        if (g.stats.max_combo > r->max_combo) r->max_combo = g.stats.max_combo;
        if (log)
            fprintf(log, "  run %2u: %uP %-6s %-6s+%-6s cleared %u%s in %.1f min, %u KOs, %u deaths, %u continues\n",
                    index, players, sg_difficulty_name(o.difficulty), sg_hero_info(o.heroes[0])->name,
                    players > 1 ? sg_hero_info(o.heroes[1])->name : "-", res.cleared, res.victory ? " (WIN)" : "",
                    res.minutes, g.stats.kos, g.stats.deaths, g.stats.continues);
    }
    return res;
}

static unsigned horde(uint32_t seed, sg_selftest_report *r)
{
    static sg_game g;
    sg_game_options o;
    sg_bot bots[2];
    memset(&o, 0, sizeof(o));
    o.mode = SG_MODE_HORDE;
    o.difficulty = SG_DIFF_NORMAL;
    o.players = 2;
    o.heroes[0] = 1;
    o.heroes[1] = 3;
    o.seed = seed ^ 0x40de;
    sg_game_init(&g, &o);
    sg_bot_init(&bots[0], 3u, 0.8f);
    sg_bot_init(&bots[1], 4u, 0.8f);
    while (g.tick < 60 * 60 * 15 && g.phase != SG_PHASE_DONE && g.phase != SG_PHASE_GAMEOVER) {
        sg_pad pads[2];
        memset(pads, 0, sizeof(pads));
        sg_bot_pad(&bots[0], &g, 0, &pads[0]);
        sg_bot_pad(&bots[1], &g, 1, &pads[1]);
        sg_game_tick(&g, pads);
        check(&g, r);
    }
    return (unsigned)g.horde_wave;
}

bool sg_selftest_run(unsigned runs, uint32_t seed, sg_selftest_report *r, FILE *log)
{
    unsigned i;
    run_result first, again;
    memset(&first, 0, sizeof(first));
    memset(r, 0, sizeof(*r));
    for (i = 0; i < runs; ++i) {
        run_result res = play(seed, i, r, log, true);
        r->runs++;
        r->stages_cleared += res.cleared;
        if (res.victory) r->victories++;
        r->minutes_total += res.minutes;
        if (i == 0) first = res;
    }
    for (i = 0; i < 4; ++i)
        if (r->stage_clears[i]) r->stage_minutes[i] /= (double)r->stage_clears[i];
    again = play(seed, 0, r, NULL, false);
    r->deterministic = runs == 0 || again.hash == first.hash;
    r->horde_waves_best = horde(seed, r);
    return r->failures == 0 && r->deterministic && r->stages_cleared > 0;
}
