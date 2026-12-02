/* Game flow: stages, waves, camera, hazards, players, items, score, effects. */
#include "sg_internal.h"

#include <stdio.h>
#include <string.h>

uint32_t sg_rand(sg_game *g)
{
    uint32_t x = g->rng ? g->rng : 0x6d2b79f5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return x;
}

float sg_randf(sg_game *g)
{
    return (float)(sg_rand(g) >> 8) / 16777216.0f;
}

float sg_diff_damage(const sg_game *g)
{
    static const float k[SG_DIFF_COUNT] = {0.65f, 1.0f, 1.3f, 1.6f};
    return k[g->difficulty < SG_DIFF_COUNT ? g->difficulty : 1];
}

float sg_diff_hp(const sg_game *g)
{
    static const float k[SG_DIFF_COUNT] = {0.8f, 1.0f, 1.2f, 1.4f};
    float players = 0.0f;
    unsigned p;
    for (p = 0; p < SG_MAX_PLAYERS; ++p)
        if (g->players[p].joined) players += 1.0f;
    return k[g->difficulty < SG_DIFF_COUNT ? g->difficulty : 1] * (players > 1.0f ? 1.25f : 1.0f);
}

float sg_diff_aggression(const sg_game *g)
{
    static const float k[SG_DIFF_COUNT] = {0.7f, 1.0f, 1.3f, 1.6f};
    return k[g->difficulty < SG_DIFF_COUNT ? g->difficulty : 1];
}

static int max_continues(const sg_game *g)
{
    static const int k[SG_DIFF_COUNT] = {9, 5, 3, 1};
    return g->mode == SG_MODE_HORDE ? 0 : k[g->difficulty < SG_DIFF_COUNT ? g->difficulty : 1];
}

void sg_game_cue(sg_game *g, unsigned cue, float gain, float x)
{
    sg_cue_event *e;
    float pan = ((x - g->cam_x) / (float)SG_CAM_W) * 2.0f - 1.0f;
    if (g->cue_count >= SG_MAX_CUES) return;
    e = &g->cues[(g->cue_head + g->cue_count) % SG_MAX_CUES];
    e->cue = (uint8_t)cue;
    e->gain = gain;
    e->pan = sg_clampf(pan, -1.0f, 1.0f);
    g->cue_count++;
}

bool sg_game_pop_cue(sg_game *g, sg_cue_event *out)
{
    if (g->cue_count == 0) return false;
    *out = g->cues[g->cue_head];
    g->cue_head = (g->cue_head + 1u) % SG_MAX_CUES;
    g->cue_count--;
    return true;
}

void sg_fx_spawn(sg_game *g, unsigned kind, float x, float y, float z, float vx, float vz, float size, int life,
                 uint32_t color)
{
    sg_fx *f = &g->fx[g->fx_next];
    g->fx_next = (g->fx_next + 1u) % SG_MAX_FX;
    memset(f, 0, sizeof(*f));
    f->used = true;
    f->kind = (uint8_t)kind;
    f->x = x;
    f->y = y;
    f->z = z;
    f->vx = vx;
    f->vz = vz;
    f->size = size;
    f->life = life > 0 ? life : 1;
    f->color = color;
    f->spin = sg_randf(g) * 6.28f;
}

void sg_fx_bubble(sg_game *g, float x, float y, float z, unsigned word, uint32_t color)
{
    sg_fx *f;
    sg_fx_spawn(g, SG_FX_BUBBLE, x, y, z, 0, 30.0f, 1.0f, 34, color);
    f = &g->fx[(g->fx_next + SG_MAX_FX - 1u) % SG_MAX_FX];
    f->text = (uint8_t)word;
    f->spin = (sg_randf(g) - 0.5f) * 0.5f;
}

void sg_fx_text(sg_game *g, float x, float y, float z, int value, uint32_t color)
{
    sg_fx *f;
    sg_fx_spawn(g, value == -1 ? SG_FX_TEXT : SG_FX_SCORE, x, y, z, 0, 40.0f, 1.0f, 50, color);
    f = &g->fx[(g->fx_next + SG_MAX_FX - 1u) % SG_MAX_FX];
    f->value = value;
}

void sg_banner_show(sg_game *g, const char *top, const char *bottom, int ticks, unsigned style)
{
    unsigned i, slot = 0;
    for (i = 0; i < SG_MAX_BANNERS; ++i)
        if (g->banners[i].life == 0 || g->banners[i].style == style) {
            slot = i;
            break;
        }
    snprintf(g->banners[slot].top, sizeof(g->banners[slot].top), "%s", top ? top : "");
    snprintf(g->banners[slot].bottom, sizeof(g->banners[slot].bottom), "%s", bottom ? bottom : "");
    g->banners[slot].t = 0;
    g->banners[slot].life = ticks;
    g->banners[slot].style = (uint8_t)style;
}

uint32_t sg_total_score(const sg_game *g)
{
    return g->players[0].score + g->players[1].score;
}

void sg_add_score(sg_game *g, int player, uint32_t points)
{
    sg_player *p;
    if (player < 0 || player >= SG_MAX_PLAYERS || g->demo) {
        if (player >= 0 && player < SG_MAX_PLAYERS) g->players[player].score += points;
        return;
    }
    p = &g->players[player];
    p->score += points;
    while (p->score >= p->next_extend) {
        p->lives++;
        p->next_extend += p->next_extend < 100000u ? 100000u : 200000u;
        sg_game_cue(g, SG_CUE_EXTEND, 1.0f, g->cam_x + (float)SG_CAM_W * 0.5f);
        if (p->actor >= 0) sg_fx_text(g, g->actors[p->actor].x, g->actors[p->actor].y, 70.0f, -2, 0x7cff3au);
    }
}

void sg_add_meter(sg_game *g, int player, float amount)
{
    sg_player *p;
    if (player < 0 || player >= SG_MAX_PLAYERS) return;
    p = &g->players[player];
    p->meter += amount;
    if (p->meter > 3.0f) p->meter = 3.0f;
}

unsigned sg_enemies_alive(const sg_game *g)
{
    unsigned n = 0, i;
    for (i = 0; i < SG_MAX_ACTORS; ++i)
        if (g->actors[i].used && g->actors[i].team == 1 && g->actors[i].state != SG_ST_DEAD && g->actors[i].hp > 0) ++n;
    return n;
}

bool sg_any_hero_alive(const sg_game *g)
{
    unsigned i;
    for (i = 0; i < SG_MAX_ACTORS; ++i)
        if (g->actors[i].used && g->actors[i].team == 0 && sg_actor_alive(&g->actors[i])) return true;
    return false;
}

int sg_nearest_hero(const sg_game *g, float x, float y, float *dist)
{
    int i, best = -1;
    float bd = 1e9f;
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        const sg_actor *a = &g->actors[i];
        float d;
        if (!a->used || a->team != 0 || !sg_actor_alive(a)) continue;
        d = sg_absf(a->x - x) + sg_absf(a->y - y) * 1.6f;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    if (dist) *dist = bd;
    return best;
}

bool sg_take_token(sg_game *g, sg_actor *a)
{
    static const unsigned limit[SG_DIFF_COUNT] = {1, 2, 3, 4};
    unsigned lim = limit[g->difficulty < SG_DIFF_COUNT ? g->difficulty : 1];
    if (g->players[1].joined && g->players[0].joined) lim += 1;
    if (a->token) return true;
    if (g->tokens_out >= lim) return false;
    a->token = true;
    g->tokens_out++;
    return true;
}

void sg_release_token(sg_game *g, sg_actor *a)
{
    if (!a->token) return;
    a->token = false;
    if (g->tokens_out > 0) g->tokens_out--;
}

int sg_spawn_actor(sg_game *g, unsigned kind, float x, float y, unsigned variant)
{
    int i;
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        sg_actor *a = &g->actors[i];
        const sg_enemy_def *d = sg_enemy_info(kind);
        float hp;
        if (a->used) continue;
        memset(a, 0, sizeof(*a));
        a->used = true;
        a->team = 1;
        a->kind = (uint8_t)kind;
        a->player = -1;
        a->variant = (uint8_t)variant;
        a->x = x;
        a->y = y;
        a->face = x < g->cam_x + (float)SG_CAM_W * 0.5f ? 1 : -1;
        hp = (float)d->hp * sg_diff_hp(g) * (variant == 2 ? 1.45f : 1.0f);
        if (d->boss && g->mode == SG_MODE_HORDE) hp *= 0.6f;
        a->hp = a->max_hp = (int)(hp + 0.5f);
        a->grab = -1;
        a->target = -1;
        a->thrower = -1;
        a->last_hit_by = -1;
        a->orbit_side = (int8_t)((sg_rand(g) & 1u) ? 1 : -1);
        a->state = SG_ST_ENTER;
        a->anim = sg_randf(g) * 3.0f;
        if (kind == SG_K_PIGEON) a->z = 70.0f;
        return i;
    }
    return -1;
}

int sg_spawn_hero(sg_game *g, unsigned player)
{
    sg_player *p = &g->players[player];
    int i = p->actor;
    sg_actor *a;
    if (i < 0) {
        for (i = 0; i < SG_MAX_ACTORS; ++i)
            if (!g->actors[i].used) break;
        if (i >= SG_MAX_ACTORS) return -1;
    }
    a = &g->actors[i];
    memset(a, 0, sizeof(*a));
    a->used = true;
    a->team = 0;
    a->kind = SG_K_HERO;
    a->hero = p->hero;
    a->player = (int8_t)player;
    a->hp = a->max_hp = 100;
    a->face = 1;
    a->grab = -1;
    a->target = -1;
    a->thrower = -1;
    a->last_hit_by = -1;
    a->y = player == 0 ? 34.0f : 58.0f;
    a->x = g->cam_x + 60.0f + (float)player * 34.0f;
    p->actor = i;
    return i;
}

int sg_spawn_item(sg_game *g, unsigned kind, float x, float y, float z)
{
    int i;
    for (i = 0; i < SG_MAX_ITEMS; ++i) {
        sg_item *it = &g->items[i];
        if (it->used) continue;
        memset(it, 0, sizeof(*it));
        it->used = true;
        it->kind = (uint8_t)kind;
        it->x = x;
        it->y = sg_clampf(y, 4.0f, SG_DEPTH - 4.0f);
        it->z = z;
        it->vz = 140.0f;
        return i;
    }
    return -1;
}

/* ---- KOs ------------------------------------------------------------------- */

void sg_kill_all_enemies(sg_game *g)
{
    int i;
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        sg_actor *a = &g->actors[i];
        if (!a->used || a->team != 1 || a->state == SG_ST_DEAD || i == g->boss) continue;
        a->hp = 0;
        sg_release_token(g, a);
        sg_actor_set_state(a, SG_ST_LAUNCH);
        a->vz = 220.0f;
        a->z = 1.0f;
        a->vx = (a->x < g->cam_x + (float)SG_CAM_W * 0.5f ? -1.0f : 1.0f) * 120.0f;
    }
}

void sg_on_ko(sg_game *g, int vi)
{
    sg_actor *v = &g->actors[vi];
    const sg_enemy_def *d = sg_enemy_info(v->kind);
    int p = v->last_hit_by;
    sg_release_token(g, v);
    g->stats.kos++;
    if (p >= 0 && p < SG_MAX_PLAYERS) {
        g->players[p].kos++;
        sg_add_score(g, p, d->score * (v->variant == 2 ? 2u : 1u));
        sg_fx_text(g, v->x, v->y, sg_actor_height(v) + 10.0f, (int)(d->score * (v->variant == 2 ? 2u : 1u)),
                   0xfff04au);
    }
    sg_game_cue(g, d->boss ? SG_CUE_BOSS_ROAR : SG_CUE_ENEMY_KO, 1.0f, v->x);
    if (v->kind == SG_K_MOPBOT) {
        int b = sg_spawn_shot(g, SG_SHOT_BLAST, 2, -1, v->x, v->y, 0, 0, 0, 0);
        if (b >= 0) g->shots[b].damage = 10;
        sg_game_cue(g, SG_CUE_EXPLODE, 1.0f, v->x);
        g->shake += g->reduced_motion ? 1.0f : 4.0f;
        sg_fx_spawn(g, SG_FX_RING, v->x, v->y, 10.0f, 0, 0, 44.0f, 16, 0xffb03au);
    }
    if (v->drop) (void)sg_spawn_item(g, v->drop - 1u, v->x, v->y, 20.0f);
    else if (!d->boss && g->mode == SG_MODE_STORY && (sg_rand(g) % 100u) < 7u)
        (void)sg_spawn_item(g, SG_ITEM_PUFF, v->x, v->y, 20.0f);
    else if (!d->boss && g->mode == SG_MODE_HORDE && (sg_rand(g) % 100u) < 10u)
        (void)sg_spawn_item(g, (sg_rand(g) & 3u) == 0u ? SG_ITEM_SODA : SG_ITEM_PUFF, v->x, v->y, 20.0f);
    if (!d->boss) return;

    if (v->kind == SG_K_DOOMBALL) {
        /* the ball cracks open: the emperor himself steps out */
        int e;
        sg_actor_set_state(v, SG_ST_DEAD);
        g->shake += 10.0f;
        g->flash = 0.8f;
        g->flash_color = 0xffffffu;
        sg_game_cue(g, SG_CUE_EXPLODE, 1.0f, v->x);
        e = sg_spawn_actor(g, SG_K_FLUFFINGTON, v->x, v->y, 0);
        if (e >= 0) {
            g->actors[e].z = 60.0f;
            g->actors[e].vz = 200.0f;
            g->actors[e].invuln = 120;
            g->boss = e;
        }
        sg_banner_show(g, "THE EMPEROR HIMSELF!", "\"You scuffed my BALL. Now it's personal.\"", 200, 1);
        return;
    }
    sg_actor_set_state(v, SG_ST_DEAD);
    g->stats.bosses_beaten++;
    g->slowmo = g->reduced_motion ? 40 : 110;
    g->flash = 0.9f;
    g->flash_color = 0xffffffu;
    g->shake += g->reduced_motion ? 3.0f : 12.0f;
    sg_kill_all_enemies(g);
    g->clear_t = 1;
    if (g->mode == SG_MODE_HORDE) {
        g->clear_t = 0;
        g->boss = -1;
        g->boss_spawned = false;
        sg_banner_show(g, "BOSS DOWN!", "+5000 TEAM BONUS", 150, 3);
        if (p >= 0) sg_add_score(g, p, 5000);
    }
}

void sg_hero_ko(sg_game *g, int index)
{
    sg_actor *a = &g->actors[index];
    sg_player *p;
    if (a->player < 0) return;
    p = &g->players[a->player];
    sg_game_cue(g, SG_CUE_HERO_KO, 1.0f, a->x);
    if (a->grab >= 0) {
        sg_actor *o = &g->actors[a->grab];
        if (o->grab == index) o->grab = -1;
        if (o->state == SG_ST_GRABBED) sg_actor_set_state(o, SG_ST_IDLE);
        a->grab = -1;
    }
    p->deaths++;
    g->stats.deaths++;
    p->lives--;
    p->combo = 0;
    if (p->lives > 0) {
        p->respawn = 110;
    } else {
        p->out = true;
        p->respawn = 0;
    }
}

bool sg_game_continue(sg_game *g, unsigned pi)
{
    sg_player *p;
    if (pi >= SG_MAX_PLAYERS) return false;
    p = &g->players[pi];
    if (!p->joined || !p->out || p->continues_used >= max_continues(g)) return false;
    p->continues_used++;
    g->stats.continues++;
    p->out = false;
    p->lives = g->start_lives;
    p->respawn = 1;
    p->meter = 1.0f;
    if (g->phase == SG_PHASE_CONTINUE) {
        g->phase = SG_PHASE_PLAY;
        g->phase_t = 0;
    }
    sg_game_cue(g, SG_CUE_START, 1.0f, g->cam_x + (float)SG_CAM_W * 0.5f);
    return true;
}

static void respawn_hero(sg_game *g, unsigned pi)
{
    sg_player *p = &g->players[pi];
    int i = sg_spawn_hero(g, pi);
    sg_actor *a;
    if (i < 0) return;
    a = &g->actors[i];
    a->x = g->cam_x + 90.0f + (float)pi * 60.0f;
    a->y = 30.0f + (float)pi * 20.0f;
    a->z = 200.0f;
    a->state = SG_ST_JUMP;
    a->invuln = 160;
    a->cooldown = 1;
    if (p->meter < 1.0f) p->meter = 1.0f;
    sg_fx_spawn(g, SG_FX_GLOW, a->x, a->y, 120.0f, 0, -60.0f, 8.0f, 40, 0x7cff3au);
}

/* ---- stage setup ----------------------------------------------------------- */

static void clear_world(sg_game *g)
{
    unsigned p;
    memset(g->actors, 0, sizeof(g->actors));
    memset(g->shots, 0, sizeof(g->shots));
    memset(g->items, 0, sizeof(g->items));
    memset(g->props, 0, sizeof(g->props));
    memset(g->fx, 0, sizeof(g->fx));
    memset(g->banners, 0, sizeof(g->banners));
    g->fx_next = 0;
    g->tokens_out = 0;
    for (p = 0; p < SG_MAX_PLAYERS; ++p) g->players[p].actor = -1;
}

static void place_props(sg_game *g, const sg_stage_def *st)
{
    unsigned i;
    for (i = 0; i < st->prop_count && i < SG_MAX_PROPS; ++i) {
        sg_prop *p = &g->props[i];
        p->used = true;
        p->kind = st->props[i].kind;
        p->x = st->props[i].x;
        p->y = st->props[i].y;
        p->drop = st->props[i].drop;
        p->hp = p->kind == SG_PROP_VENDING ? 30 : p->kind == SG_PROP_SPEAKER ? 24 : 14;
    }
}

void sg_game_start_stage(sg_game *g, unsigned stage)
{
    const sg_stage_def *st;
    unsigned p;
    clear_world(g);
    g->stage = (uint8_t)(stage % sg_stage_count());
    st = sg_stage_info(g->stage);
    g->stage_len = st->length;
    g->cam_x = 0.0f;
    g->cam_limit = st->length - (float)SG_CAM_W;
    g->segment = 0;
    g->locked = false;
    g->wave = 0;
    g->wave_t = 0;
    g->spawn_queue = 0;
    g->go_t = 0;
    g->hazard_t = 120;
    g->boss_spawned = false;
    g->boss = -1;
    g->elevator = 0;
    g->elevator_y = 0.0f;
    g->clear_t = 0;
    g->slowmo = 0;
    g->freeze = 0;
    g->shake = 0.0f;
    g->flash = 0.0f;
    g->phase = SG_PHASE_INTRO;
    g->phase_t = 0;
    if (g->mode == SG_MODE_STORY) place_props(g, st);
    if (g->mode == SG_MODE_HORDE) {
        g->stage_len = 1400.0f;
        g->cam_x = 300.0f;
        g->cam_limit = g->cam_x;
        g->locked = true;
        g->wave_t = 90;
    }
    for (p = 0; p < SG_MAX_PLAYERS; ++p) {
        sg_player *pl = &g->players[p];
        int i;
        if (!pl->joined || pl->out) continue;
        i = sg_spawn_hero(g, p);
        if (i < 0) continue;
        g->actors[i].x = g->cam_x - 30.0f - (float)p * 34.0f;
        g->actors[i].state = SG_ST_ENTER;
        pl->respawn = 0;
        pl->running = false;
    }
}

void sg_game_init(sg_game *g, const sg_game_options *o)
{
    unsigned p;
    static const int lives[SG_DIFF_COUNT] = {5, 3, 3, 2};
    memset(g, 0, sizeof(*g));
    g->rng = o && o->seed ? o->seed : 0x2545f491u;
    g->mode = o ? o->mode : SG_MODE_STORY;
    g->difficulty = o ? o->difficulty : SG_DIFF_NORMAL;
    if (g->difficulty >= SG_DIFF_COUNT) g->difficulty = SG_DIFF_NORMAL;
    g->reduced_motion = o ? o->reduced_motion : false;
    g->demo = o ? o->demo : false;
    g->start_lives = o && o->lives > 0 ? o->lives : lives[g->difficulty];
    g->boss = -1;
    for (p = 0; p < SG_MAX_PLAYERS; ++p) {
        sg_player *pl = &g->players[p];
        pl->joined = o ? p < (o->players ? o->players : 1u) : p == 0;
        pl->hero = (uint8_t)(o ? o->heroes[p] % SG_HERO_COUNT : p);
        pl->lives = g->start_lives;
        pl->next_extend = 50000u;
        pl->actor = -1;
        pl->meter = 1.0f;
    }
    sg_game_start_stage(g, o ? o->stage : 0u);
}

/* ---- waves ------------------------------------------------------------------ */

static unsigned wave_total(const sg_wave_def *w)
{
    unsigned i, n = 0;
    for (i = 0; i < 4; ++i) n += w->spawns[i].kind ? w->spawns[i].count : 0u;
    return n;
}

static unsigned extra_per_wave(const sg_game *g)
{
    unsigned n = 0;
    if (g->difficulty >= SG_DIFF_HARD) n++;
    if (g->difficulty >= SG_DIFF_GNARLY) n++;
    if (g->players[0].joined && g->players[1].joined) n++;
    return n;
}

static void spawn_enemy_at_side(sg_game *g, unsigned kind, unsigned variant, int side)
{
    float x, y = 8.0f + sg_randf(g) * (SG_DEPTH - 16.0f);
    int i;
    if (g->difficulty == SG_DIFF_GNARLY && variant == 0 && (sg_rand(g) % 4u) == 0u && kind <= SG_K_SHIELD) variant = 2;
    if (side > 0) x = g->cam_x + (float)SG_CAM_W + 26.0f + sg_randf(g) * 24.0f;
    else if (side < 0) x = g->cam_x - 26.0f - sg_randf(g) * 24.0f;
    else x = g->cam_x + 70.0f + sg_randf(g) * ((float)SG_CAM_W - 140.0f);
    i = sg_spawn_actor(g, kind, x, y, variant);
    if (i < 0) return;
    if (side == 0 && kind != SG_K_PIGEON) {
        g->actors[i].z = 230.0f;
        g->actors[i].vz = -40.0f;
    }
    if (kind == SG_K_BRUISER && g->mode == SG_MODE_STORY && (sg_rand(g) % 2u) == 0u) g->actors[i].drop = SG_ITEM_PUFF + 1;
    if (variant == 2 && (sg_rand(g) % 3u) == 0u) g->actors[i].drop = SG_ITEM_SODA + 1;
}

static void spawn_from_wave(sg_game *g, const sg_wave_def *w)
{
    unsigned total = wave_total(w), extra = extra_per_wave(g);
    unsigned k = total + extra - (unsigned)g->spawn_queue, i, n = 0;
    if (k >= total) {
        /* difficulty extras: grunts (skaters on the rink) from alternating sides */
        spawn_enemy_at_side(g, SG_K_GRUNT, g->stage == 1 ? 1u : g->stage == 3 ? 2u : 0u, (k & 1u) ? 1 : -1);
        return;
    }
    for (i = 0; i < 4; ++i) {
        const sg_spawn *s = &w->spawns[i];
        if (!s->kind) continue;
        if (k < n + s->count) {
            spawn_enemy_at_side(g, s->kind, s->variant, s->side);
            return;
        }
        n += s->count;
    }
}

static void start_wave(sg_game *g, const sg_wave_def *w)
{
    g->spawn_queue = (int)(wave_total(w) + extra_per_wave(g));
    g->spawn_t = 0;
    g->stats.waves++;
}

/* Horde: endless generated waves. */
static unsigned horde_kind(sg_game *g, unsigned wave)
{
    static const uint8_t pool[] = {SG_K_GRUNT, SG_K_GRUNT, SG_K_SLINGER, SG_K_HOPPER, SG_K_SHIELD,
                                   SG_K_BRUISER, SG_K_MOPBOT, SG_K_PIGEON};
    unsigned span = 2u + wave;
    if (span > sizeof(pool)) span = sizeof(pool);
    return pool[sg_rand(g) % span];
}

static void horde_update(sg_game *g)
{
    if (g->boss >= 0 || g->spawn_queue > 0) {
        if (g->spawn_queue > 0 && --g->spawn_t <= 0) {
            unsigned w = (unsigned)g->horde_wave;
            int side = (sg_rand(g) & 1u) ? 1 : -1;
            unsigned kind = horde_kind(g, w);
            spawn_enemy_at_side(g, kind, w >= 6u && (sg_rand(g) % 3u) == 0u ? 2u : 0u, kind == SG_K_PIGEON ? side : side);
            g->spawn_queue--;
            g->spawn_t = w > 8u ? 22 : 34;
        }
        return;
    }
    if (sg_enemies_alive(g) > 0) return;
    if (g->wave_t > 0) {
        g->wave_t--;
        return;
    }
    g->horde_wave++;
    g->stats.waves++;
    if (g->horde_wave > 1) {
        char top[40];
        snprintf(top, sizeof(top), "WAVE %d", g->horde_wave);
        sg_banner_show(g, top, g->horde_wave % 5 == 0 ? "BOSS INCOMING" : "HERE THEY COME", 110, 2);
        sg_game_cue(g, SG_CUE_GO, 0.8f, g->cam_x + (float)SG_CAM_W * 0.5f);
    }
    if (g->horde_wave % 6 == 0) g->stage = (uint8_t)((g->stage + 1u) % sg_stage_count());
    if (g->horde_wave % 3 == 0) {
        (void)sg_spawn_item(g, g->horde_wave % 6 == 0 ? SG_ITEM_BAG : SG_ITEM_PUFF,
                            g->cam_x + 120.0f + sg_randf(g) * 240.0f, 20.0f + sg_randf(g) * 40.0f, 120.0f);
    }
    if (g->horde_wave % 5 == 0) {
        static const uint8_t bosses[4] = {SG_K_CHAD, SG_K_SCRATCHMO, SG_K_VACUUBOT, SG_K_FLUFFINGTON};
        unsigned b = bosses[((unsigned)g->horde_wave / 5u - 1u) % 4u];
        int i = sg_spawn_actor(g, b, g->cam_x + (float)SG_CAM_W + 50.0f, SG_DEPTH * 0.5f, 0);
        if (i >= 0) g->boss = i;
        g->boss_spawned = true;
        sg_game_cue(g, SG_CUE_BOSS_INTRO, 1.0f, g->cam_x + (float)SG_CAM_W * 0.5f);
        g->spawn_queue = g->horde_wave / 5;
    } else {
        g->spawn_queue = 2 + g->horde_wave / 2;
        if (g->spawn_queue > 9) g->spawn_queue = 9;
        g->spawn_queue += (int)extra_per_wave(g);
    }
    g->spawn_t = 30;
    g->wave_t = 100;
}

static void lock_boss(sg_game *g)
{
    const sg_stage_def *st = sg_stage_info(g->stage);
    int i;
    char bottom[64];
    g->locked = true;
    g->boss_spawned = true;
    i = sg_spawn_actor(g, st->boss, g->cam_x + (float)SG_CAM_W + 60.0f, SG_DEPTH * 0.5f, 0);
    g->boss = i;
    g->phase = SG_PHASE_BOSS_INTRO;
    g->phase_t = 0;
    snprintf(bottom, sizeof(bottom), "\"%s\"", sg_boss_quote(g->stage));
    sg_banner_show(g, sg_boss_name(g->stage), bottom, 170, 1);
    sg_game_cue(g, SG_CUE_BOSS_INTRO, 1.0f, g->cam_x + (float)SG_CAM_W * 0.5f);
}

void sg_game_skip_to_boss(sg_game *g)
{
    const sg_stage_def *st = sg_stage_info(g->stage);
    float max_cam = g->stage_len - (float)SG_CAM_W;
    int i;
    if (g->mode != SG_MODE_STORY || g->boss_spawned) return;
    sg_kill_all_enemies(g);
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        sg_actor *a = &g->actors[i];
        if (a->used && a->team != 0) a->used = false;
    }
    g->segment = st->segment_count;
    g->cam_x = max_cam;
    g->locked = false;
    g->elevator = 0;
    g->spawn_queue = 0;
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        sg_actor *a = &g->actors[i];
        if (a->used && a->team == 0) a->x = max_cam + 90.0f + (float)a->player * 40.0f;
    }
    for (i = 0; i < SG_MAX_SHOTS; ++i) g->shots[i].used = false;
    g->phase = SG_PHASE_PLAY;
    g->phase_t = 0;
    lock_boss(g);
}

static void story_update(sg_game *g)
{
    const sg_stage_def *st = sg_stage_info(g->stage);
    float max_cam = g->stage_len - (float)SG_CAM_W;
    if (!g->locked) {
        float sum = 0.0f, n = 0.0f, target;
        int i;
        for (i = 0; i < SG_MAX_ACTORS; ++i) {
            const sg_actor *a = &g->actors[i];
            if (a->used && a->team == 0 && sg_actor_alive(a)) {
                sum += a->x;
                n += 1.0f;
            }
        }
        if (n > 0.0f) {
            target = sum / n - (float)SG_CAM_W * 0.42f;
            if (target > g->cam_x) g->cam_x += (target - g->cam_x) < 2.6f ? (target - g->cam_x) : 2.6f;
        }
        if (g->segment < st->segment_count && g->cam_x >= st->segments[g->segment].lock_x) {
            g->cam_x = st->segments[g->segment].lock_x;
            g->locked = true;
            g->wave = 0;
            g->go_t = 0;
            g->hazard_t = 150;
            g->hazard_count = 0;
            start_wave(g, &st->segments[g->segment].waves[0]);
        } else if (g->segment >= st->segment_count && !g->boss_spawned && g->cam_x >= max_cam) {
            g->cam_x = max_cam;
            lock_boss(g);
        }
        if (g->cam_x > max_cam) g->cam_x = max_cam;
        if (g->go_t > 0) g->go_t--;
        return;
    }
    if (g->boss_spawned) return;
    {
        const sg_segment_def *seg = &st->segments[g->segment];
        const sg_wave_def *w = &seg->waves[g->wave];
        if (g->spawn_queue > 0) {
            if (--g->spawn_t <= 0) {
                spawn_from_wave(g, w);
                g->spawn_queue--;
                g->spawn_t = 26;
            }
            return;
        }
        if (sg_enemies_alive(g) > (g->wave + 1 < seg->wave_count ? 1u : 0u)) {
            g->wave_t = 0;
            return;
        }
        if (++g->wave_t < 24) return;
        g->wave_t = 0;
        if (g->wave + 1 < seg->wave_count) {
            g->wave++;
            start_wave(g, &seg->waves[g->wave]);
            return;
        }
        if (sg_enemies_alive(g) > 0) return;
        g->locked = false;
        g->segment++;
        g->go_t = 240;
        sg_banner_show(g, "GO!", "", 120, 2);
        sg_game_cue(g, SG_CUE_GO, 1.0f, g->cam_x + (float)SG_CAM_W * 0.5f);
    }
}

/* ---- hazards ------------------------------------------------------------- */

static int random_hero(sg_game *g)
{
    int ids[SG_MAX_PLAYERS], n = 0, i;
    for (i = 0; i < SG_MAX_ACTORS && n < SG_MAX_PLAYERS; ++i)
        if (g->actors[i].used && g->actors[i].team == 0 && sg_actor_alive(&g->actors[i])) ids[n++] = i;
    return n ? ids[sg_rand(g) % (unsigned)n] : -1;
}

void sg_update_hazards(sg_game *g)
{
    const sg_stage_def *st = sg_stage_info(g->stage);
    unsigned hz;
    int h, s;
    if (g->mode != SG_MODE_STORY || !g->locked || g->boss_spawned || g->segment >= st->segment_count) return;
    hz = st->segments[g->segment].hazard;
    if (hz == SG_HAZ_ELEVATOR) {
        g->elevator++;
        g->elevator_y += 46.0f * SG_DT;
        return;
    }
    if (hz == SG_HAZ_NONE || hz == SG_HAZ_CONVEYOR) return;
    if (--g->hazard_t > 0) return;
    h = random_hero(g);
    if (h < 0) return;
    g->hazard_count++;
    switch (hz) {
    case SG_HAZ_CARTS: {
        int side = (sg_rand(g) & 1u) ? 1 : -1;
        float y = sg_clampf(g->actors[h].y + (sg_randf(g) - 0.5f) * 10.0f, 8.0f, SG_DEPTH - 8.0f);
        s = sg_spawn_shot(g, SG_SHOT_CART, 2, -1, side > 0 ? g->cam_x + (float)SG_CAM_W + 40.0f : g->cam_x - 40.0f,
                          y, 0, -(float)side * 330.0f, 0, 0);
        if (s >= 0) g->shots[s].warn = 66;
        sg_game_cue(g, SG_CUE_ALARM, 0.7f, side > 0 ? g->cam_x + (float)SG_CAM_W : g->cam_x);
        g->hazard_t = 210 + (int)(sg_rand(g) % 120u);
        break;
    }
    case SG_HAZ_BALLS:
        s = sg_spawn_shot(g, SG_SHOT_BALL, 2, -1, g->actors[h].x + (sg_randf(g) - 0.5f) * 30.0f, g->actors[h].y, 250.0f,
                          0, 0, 0);
        (void)s;
        sg_game_cue(g, SG_CUE_BOMB_FALL, 0.7f, g->actors[h].x);
        g->hazard_t = 170 + (int)(sg_rand(g) % 100u);
        break;
    case SG_HAZ_BARRELS: {
        float y = sg_clampf(g->actors[h].y + (sg_randf(g) - 0.5f) * 14.0f, 8.0f, SG_DEPTH - 8.0f);
        s = sg_spawn_shot(g, SG_SHOT_BARREL, 2, -1, g->cam_x + (float)SG_CAM_W + 40.0f, y, 0, -210.0f, 0, 0);
        if (s >= 0) g->shots[s].warn = 50;
        sg_game_cue(g, SG_CUE_ALARM, 0.6f, g->cam_x + (float)SG_CAM_W);
        g->hazard_t = 190 + (int)(sg_rand(g) % 100u);
        break;
    }
    case SG_HAZ_STEAM: {
        /* vents sit at fixed spots on the floor of this segment */
        float lock = st->segments[g->segment].lock_x;
        unsigned v = sg_rand(g) % 3u;
        s = sg_spawn_shot(g, SG_SHOT_STEAM, 2, -1, lock + 60.0f + 100.0f * (float)v, SG_DEPTH * (0.3f + 0.2f * (float)v), 0,
                          0, 0, 0);
        (void)s;
        g->hazard_t = 120 + (int)(sg_rand(g) % 60u);
        break;
    }
    default:
        break;
    }
}

/* ---- items, effects, players ------------------------------------------------- */

static void update_items(sg_game *g)
{
    int i, j;
    for (i = 0; i < SG_MAX_ITEMS; ++i) {
        sg_item *it = &g->items[i];
        if (!it->used) continue;
        it->t++;
        if (it->z > 0.0f || it->vz > 0.0f) {
            it->vz -= SG_GRAVITY * SG_DT;
            it->z += it->vz * SG_DT;
            if (it->z <= 0.0f) {
                it->z = 0.0f;
                it->vz = it->vz < -120.0f ? -it->vz * 0.35f : 0.0f;
            }
        }
        if (it->t > 900 && it->kind != SG_ITEM_PLUSH) {
            it->used = false;
            continue;
        }
        if (it->z > 4.0f) continue;
        for (j = 0; j < SG_MAX_ACTORS; ++j) {
            sg_actor *a = &g->actors[j];
            sg_player *p;
            if (!a->used || a->team != 0 || !sg_actor_alive(a) || a->player < 0 || a->z > 6.0f) continue;
            if (sg_absf(a->x - it->x) > 16.0f || sg_absf(a->y - it->y) > 11.0f) continue;
            p = &g->players[a->player];
            switch (it->kind) {
            case SG_ITEM_PUFF:
                a->hp += 25;
                sg_fx_text(g, it->x, it->y, 40.0f, -3, 0xffc23au);
                break;
            case SG_ITEM_BAG:
                a->hp += 60;
                sg_fx_text(g, it->x, it->y, 40.0f, -3, 0xffc23au);
                break;
            case SG_ITEM_GOLDEN:
                a->hp = a->max_hp;
                p->meter = 3.0f;
                sg_fx_text(g, it->x, it->y, 40.0f, -4, 0xfff04au);
                break;
            case SG_ITEM_SODA:
                sg_add_meter(g, a->player, 1.0f);
                sg_fx_text(g, it->x, it->y, 40.0f, -5, 0x7cff3au);
                break;
            case SG_ITEM_TROPHY:
                sg_add_score(g, a->player, 2500);
                sg_fx_text(g, it->x, it->y, 40.0f, 2500, 0xfff04au);
                break;
            default:
                p->lives++;
                sg_fx_text(g, it->x, it->y, 40.0f, -2, 0x7cff3au);
                sg_game_cue(g, SG_CUE_EXTEND, 1.0f, it->x);
                break;
            }
            if (a->hp > a->max_hp) a->hp = a->max_hp;
            p->food++;
            g->stats.food++;
            sg_add_score(g, a->player, 100);
            sg_game_cue(g, SG_CUE_PICKUP, 0.9f, it->x);
            sg_fx_spawn(g, SG_FX_GLOW, it->x, it->y, 10.0f, 0, 50.0f, 5.0f, 26, 0xfff7a0u);
            it->used = false;
            break;
        }
    }
}

static void update_fx(sg_game *g)
{
    unsigned i;
    for (i = 0; i < SG_MAX_FX; ++i) {
        sg_fx *f = &g->fx[i];
        if (!f->used) continue;
        if (++f->t >= f->life) {
            f->used = false;
            continue;
        }
        switch (f->kind) {
        case SG_FX_STAR:
        case SG_FX_DEBRIS:
            f->vz -= SG_GRAVITY * SG_DT * 0.8f;
            f->x += f->vx * SG_DT;
            f->z += f->vz * SG_DT;
            if (f->z < 0.0f) {
                f->z = 0.0f;
                f->vz = -f->vz * 0.4f;
                f->vx *= 0.6f;
            }
            f->spin += 0.3f;
            break;
        case SG_FX_DUST:
        case SG_FX_SMOKE:
        case SG_FX_GLOW:
            f->x += f->vx * SG_DT;
            f->z += f->vz * SG_DT;
            f->vx *= 0.92f;
            f->vz *= 0.94f;
            break;
        case SG_FX_BUBBLE:
        case SG_FX_SCORE:
        case SG_FX_TEXT:
            f->z += f->vz * SG_DT;
            f->vz *= 0.9f;
            break;
        default:
            break;
        }
    }
    for (i = 0; i < SG_MAX_BANNERS; ++i) {
        sg_banner *b = &g->banners[i];
        if (b->life == 0) continue;
        if (++b->t >= b->life) b->life = 0;
    }
}

static bool everyone_out(const sg_game *g);

static void update_players(sg_game *g, const sg_pad pads[SG_MAX_PLAYERS])
{
    unsigned p;
    for (p = 0; p < SG_MAX_PLAYERS; ++p) {
        sg_player *pl = &g->players[p];
        pl->prev = pl->pad;
        pl->pad = pads ? pads[p] : (sg_pad){0};
        if (!pl->joined) continue;
        if (pl->pad.attack && !pl->prev.attack) pl->buf_attack = 7;
        else if (pl->buf_attack > 0) pl->buf_attack--;
        if (pl->pad.jump && !pl->prev.jump) pl->buf_jump = 4;
        else if (pl->buf_jump > 0) pl->buf_jump--;
        if (pl->pad.special && !pl->prev.special) pl->buf_special = 5;
        else if (pl->buf_special > 0) pl->buf_special--;
        if (pl->tap_t < 1000) pl->tap_t++;
        if (pl->foe_t > 0) pl->foe_t--;
        if (pl->combo_t > 0 && --pl->combo_t == 0) {
            if (pl->combo >= 8 && pl->actor >= 0) {
                char top[40];
                snprintf(top, sizeof(top), "%d HIT COMBO!", pl->combo);
                sg_banner_show(g, top, "", 80, 3);
                sg_add_score(g, (int)p, (uint32_t)pl->combo * 50u);
            }
            pl->combo = 0;
        }
        if (pl->respawn > 0 && g->phase == SG_PHASE_PLAY && --pl->respawn == 0 && !pl->out) respawn_hero(g, p);
        /* a player who is out can buy back in while a partner keeps fighting */
        /* drop back in while a partner is still fighting; alone, the countdown handles it */
        if (pl->out && g->phase == SG_PHASE_PLAY && pl->pad.attack && !pl->prev.attack && !everyone_out(g))
            (void)sg_game_continue(g, p);
    }
}

static bool everyone_out(const sg_game *g)
{
    unsigned p;
    for (p = 0; p < SG_MAX_PLAYERS; ++p)
        if (g->players[p].joined && !g->players[p].out) return false;
    return true;
}

static void stage_clear_tally(sg_game *g)
{
    unsigned p;
    char bottom[64];
    for (p = 0; p < SG_MAX_PLAYERS; ++p) {
        sg_player *pl = &g->players[p];
        if (!pl->joined || pl->actor < 0) continue;
        sg_add_score(g, (int)p, (uint32_t)(g->actors[pl->actor].hp > 0 ? g->actors[pl->actor].hp : 0) * 50u + 3000u);
    }
    snprintf(bottom, sizeof(bottom), "HEALTH BONUS + 3000 STAGE BONUS");
    sg_banner_show(g, g->stage + 1u >= sg_stage_count() ? "FLUFFINGTON IS TOAST!" : "STAGE CLEAR!", bottom, 300, 3);
    g->stats.stages_cleared++;
    sg_game_cue(g, SG_CUE_STAGE_CLEAR, 1.0f, g->cam_x + (float)SG_CAM_W * 0.5f);
}

void sg_game_tick(sg_game *g, const sg_pad pads[SG_MAX_PLAYERS])
{
    int i;
    g->tick++;
    g->phase_t++;
    g->stats.ticks++;
    update_players(g, pads);
    if (g->shake > 0.0f) g->shake = g->shake * 0.86f - 0.05f;
    if (g->shake < 0.0f) g->shake = 0.0f;
    if (g->shake > 14.0f) g->shake = 14.0f;
    if (g->flash > 0.0f) g->flash -= 0.05f;
    if (g->flash < 0.0f) g->flash = 0.0f;

    switch (g->phase) {
    case SG_PHASE_INTRO:
        if (g->phase_t == 1) {
            if (g->mode == SG_MODE_STORY) {
                char top[40];
                snprintf(top, sizeof(top), "STAGE %u", (unsigned)g->stage + 1u);
                sg_banner_show(g, top, sg_stage_name(g->stage), 150, 0);
            } else {
                sg_banner_show(g, "HORDE MODE", "SURVIVE AS LONG AS YOU CAN", 150, 0);
            }
        }
        for (i = 0; i < SG_MAX_ACTORS; ++i)
            if (g->actors[i].used) sg_update_actor(g, i);
        if (g->phase_t >= 140) {
            g->phase = SG_PHASE_PLAY;
            g->phase_t = 0;
            for (i = 0; i < SG_MAX_ACTORS; ++i)
                if (g->actors[i].used && g->actors[i].team == 0 && g->actors[i].state == SG_ST_ENTER)
                    sg_actor_set_state(&g->actors[i], SG_ST_IDLE);
        }
        update_fx(g);
        return;
    case SG_PHASE_BOSS_INTRO:
        if (g->boss >= 0) sg_update_actor(g, g->boss);
        for (i = 0; i < SG_MAX_ACTORS; ++i) {
            sg_actor *a = &g->actors[i];
            if (a->used && a->team == 0 && a->state != SG_ST_DEAD) {
                if (a->state == SG_ST_WALK || a->state == SG_ST_RUN) sg_actor_set_state(a, SG_ST_IDLE);
                if (a->state == SG_ST_IDLE) a->vx = a->vy = 0.0f;
                if (a->state != SG_ST_IDLE) sg_update_actor(g, i);
            }
        }
        update_fx(g);
        if (g->phase_t >= 170) {
            g->phase = SG_PHASE_PLAY;
            g->phase_t = 0;
        }
        return;
    case SG_PHASE_CLEAR:
        if (g->phase_t == 1) stage_clear_tally(g);
        for (i = 0; i < SG_MAX_ACTORS; ++i) {
            sg_actor *a = &g->actors[i];
            if (!a->used) continue;
            if (a->team == 0 && (a->state == SG_ST_IDLE || a->state == SG_ST_WALK || a->state == SG_ST_RUN)) {
                if (a->state != SG_ST_TAUNT && g->phase_t == 40) sg_actor_set_state(a, SG_ST_TAUNT);
                a->vx = a->vy = 0.0f;
            }
            if (a->state == SG_ST_TAUNT && a->t >= 49) a->t = 0;   /* keep celebrating */
            if (!(a->team == 0 && a->state == SG_ST_IDLE)) sg_update_actor(g, i);
        }
        update_fx(g);
        if (g->phase_t >= 330) {
            g->phase = (g->mode == SG_MODE_STORY && g->stage + 1u >= sg_stage_count()) ? SG_PHASE_VICTORY
                                                                                          : SG_PHASE_DONE;
            g->phase_t = 0;
        }
        return;
    case SG_PHASE_CONTINUE:
        update_fx(g);
        for (i = 0; i < SG_MAX_PLAYERS; ++i) {
            sg_player *pl = &g->players[i];
            if (pl->joined && pl->out && pl->pad.attack && !pl->prev.attack && g->phase_t > 20)
                (void)sg_game_continue(g, (unsigned)i);
        }
        if (g->phase == SG_PHASE_CONTINUE && g->phase_t % 60 == 0)
            sg_game_cue(g, SG_CUE_CONTINUE, 0.8f, g->cam_x + (float)SG_CAM_W * 0.5f);
        if (g->phase == SG_PHASE_CONTINUE && g->phase_t >= 600) {
            g->phase = SG_PHASE_GAMEOVER;
            g->phase_t = 0;
            sg_game_cue(g, SG_CUE_GAME_OVER, 1.0f, g->cam_x + (float)SG_CAM_W * 0.5f);
        }
        return;
    case SG_PHASE_GAMEOVER:
        update_fx(g);
        if (g->phase_t >= 300) {
            g->phase = SG_PHASE_DONE;
            g->phase_t = 0;
        }
        return;
    case SG_PHASE_VICTORY:
        for (i = 0; i < SG_MAX_ACTORS; ++i)
            if (g->actors[i].used && g->actors[i].team == 0 && g->actors[i].state == SG_ST_IDLE && g->phase_t % 60 == 1)
                sg_actor_set_state(&g->actors[i], SG_ST_TAUNT);
        for (i = 0; i < SG_MAX_ACTORS; ++i)
            if (g->actors[i].used) sg_update_actor(g, i);
        update_fx(g);
        if (g->phase_t >= 420) {
            g->phase = SG_PHASE_DONE;
            g->phase_t = 0;
        }
        return;
    case SG_PHASE_DONE:
        return;
    default:
        break;
    }

    /* PLAY */
    if (g->freeze > 0) {
        g->freeze--;
        update_fx(g);
        return;
    }
    if (g->slowmo > 0) {
        g->slowmo--;
        if ((g->tick & 1u) == 0u) {
            update_fx(g);
            return;
        }
    }
    for (i = 0; i < SG_MAX_ACTORS; ++i)
        if (g->actors[i].used) sg_update_actor(g, i);
    sg_update_shots(g);
    sg_update_hazards(g);
    if (g->mode == SG_MODE_STORY) story_update(g);
    else horde_update(g);
    update_items(g);
    for (i = 0; i < SG_MAX_PROPS; ++i) {
        sg_prop *p = &g->props[i];
        if (!p->used) continue;
        if (p->flash > 0) p->flash--;
        p->t++;
    }
    update_fx(g);

    if (g->clear_t > 0 && ++g->clear_t > 170) {
        g->clear_t = 0;
        g->phase = SG_PHASE_CLEAR;
        g->phase_t = 0;
        return;
    }
    if (everyone_out(g)) {
        bool any_respawn = false;
        unsigned p;
        for (p = 0; p < SG_MAX_PLAYERS; ++p)
            if (g->players[p].joined && g->players[p].respawn > 0) any_respawn = true;
        if (!any_respawn && !sg_any_hero_alive(g)) {
            bool can_continue = false;
            for (p = 0; p < SG_MAX_PLAYERS; ++p)
                if (g->players[p].joined && g->players[p].continues_used < max_continues(g)) can_continue = true;
            g->phase = can_continue ? SG_PHASE_CONTINUE : SG_PHASE_GAMEOVER;
            g->phase_t = 0;
            if (!can_continue) sg_game_cue(g, SG_CUE_GAME_OVER, 1.0f, g->cam_x + (float)SG_CAM_W * 0.5f);
        }
    }
}
