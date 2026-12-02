/* Actor physics, hero control, moves, hits, grabs, throws and projectiles. */
#include "sg_internal.h"

#include <string.h>

bool sg_actor_alive(const sg_actor *a)
{
    return a->used && a->state != SG_ST_DEAD && a->hp > 0;
}

bool sg_is_flier(const sg_actor *a)
{
    return a->kind == SG_K_PIGEON;
}

bool sg_actor_vulnerable(const sg_actor *a)
{
    if (!sg_actor_alive(a) || a->invuln > 0) return false;
    switch (a->state) {
    case SG_ST_DOWN: case SG_ST_GETUP: case SG_ST_DEAD: case SG_ST_THROWN: case SG_ST_ENTER: return false;
    default: return true;
    }
}

float sg_actor_height(const sg_actor *a)
{
    if (a->state == SG_ST_DOWN || a->state == SG_ST_DEAD) return 14.0f;
    if (a->kind == SG_K_HERO) return a->hero == SG_HERO_DOODLE ? 46.0f : a->hero == SG_HERO_CRUMBS ? 50.0f : 52.0f;
    return sg_enemy_info(a->kind)->h;
}

float sg_actor_width(const sg_actor *a)
{
    if (a->kind == SG_K_HERO) return a->hero == SG_HERO_CRUMBS ? 13.0f : 11.0f;
    return sg_enemy_info(a->kind)->w;
}

void sg_actor_set_state(sg_actor *a, unsigned state)
{
    a->state = (uint8_t)state;
    a->t = 0;
    if (state != SG_ST_ATTACK) a->move = SG_MV_NONE;
}

void sg_actor_start_move(sg_game *g, sg_actor *a, unsigned move)
{
    sg_move_def m = sg_move_info(a, move);
    sg_actor_set_state(a, SG_ST_ATTACK);
    a->move = (uint8_t)move;
    a->hit_mask = 0;
    a->multi_t = 0;
    a->buffered_next = false;
    if (m.cue) sg_game_cue(g, m.cue, a->team == 0 ? 0.8f : 0.6f, a->x);
}

static bool hittable_by(const sg_game *g, const sg_actor *a, int ai, const sg_actor *v, int vi)
{
    (void)g;
    if (!v->used || vi == ai || v->team == a->team) return false;
    if (v->state == SG_ST_GRABBED) return v->grab == ai;
    return sg_actor_vulnerable(v);
}

static void grab_release(sg_game *g, sg_actor *a)
{
    if (a->grab >= 0 && a->grab < SG_MAX_ACTORS) {
        sg_actor *o = &g->actors[a->grab];
        if (o->grab == (int)(a - g->actors)) o->grab = -1;
        if (o->state == SG_ST_GRABBED) {
            sg_actor_set_state(o, SG_ST_HURT);
            o->hitstun = 14;
            o->vx = (float)a->face * 70.0f;
        } else if (o->state == SG_ST_GRAB) {
            sg_actor_set_state(o, SG_ST_IDLE);
        }
    }
    a->grab = -1;
}

static void spark_at(sg_game *g, float x, float y, float z, bool heavy, uint32_t color)
{
    int k;
    sg_fx_spawn(g, SG_FX_SPARK, x, y, z, 0, 0, heavy ? 22.0f : 14.0f, heavy ? 12 : 8, color);
    for (k = 0; k < (heavy ? 6 : 3); ++k) {
        float vx = (sg_randf(g) - 0.5f) * 220.0f, vz = 60.0f + sg_randf(g) * 160.0f;
        sg_fx_spawn(g, SG_FX_STAR, x, y, z, vx, vz, 3.0f + sg_randf(g) * 2.0f, 20 + (int)(sg_randf(g) * 12.0f),
                    heavy ? 0xfff27au : 0xffffffu);
    }
}

void sg_apply_hit(sg_game *g, int ai, int vi, const sg_move_def *m, float dir)
{
    sg_actor *a = ai >= 0 ? &g->actors[ai] : NULL;
    sg_actor *v = &g->actors[vi];
    const sg_enemy_def *ed = sg_enemy_info(v->kind);
    float h = sg_actor_height(v), cz, cx;
    int dmg = m->damage;
    bool heavy = m->knock != SG_KNOCK_STAGGER || m->damage >= 12;
    bool hero_victim = v->kind == SG_K_HERO;

    cz = a ? sg_clampf(a->z + m->oz + m->h * 0.5f, v->z + 6.0f, v->z + h - 4.0f) : v->z + h * 0.6f;
    cx = v->x - dir * sg_actor_width(v) * 0.6f;

    /* Lid guards block from the front unless the move breaks guard. */
    if (v->kind == SG_K_SHIELD && !m->breaks_guard && (int)v->face == -(int)dir &&
        (v->state == SG_ST_IDLE || v->state == SG_ST_WALK || v->state == SG_ST_BLOCK) && !(a && a->z > 6.0f)) {
        v->stun_meter += dmg;
        if (v->stun_meter < 26) {
            sg_actor_set_state(v, SG_ST_BLOCK);
            v->vx = dir * 70.0f;
            v->hitstop = 5;
            if (a) {
                a->hitstop = 6;
                a->vx = -dir * 40.0f;
            }
            sg_game_cue(g, SG_CUE_CLANG, 0.8f, v->x);
            sg_fx_spawn(g, SG_FX_SPARK, cx, v->y, cz, 0, 0, 12.0f, 8, 0xdff6ffu);
            if (sg_randf(g) < 0.3f) sg_fx_bubble(g, cx, v->y, cz + 10.0f, 11, 0x9fd8ffu);
            return;
        }
        v->stun_meter = 0;   /* guard broken: the lid flies off for a moment */
        sg_fx_bubble(g, cx, v->y, cz + 14.0f, 4, 0xffffffu);
    }

    if (hero_victim) dmg = (int)((float)dmg * sg_diff_damage(g) + 0.5f);
    if (dmg < 1 && m->damage > 0) dmg = 1;
    if (v->state == SG_ST_GRAB) grab_release(g, v);
    v->hp -= dmg;
    v->flash = 6;
    v->hitstop = m->hitstop;
    if (a) a->hitstop = m->hitstop;
    v->last_hit_by = a ? a->player : -1;
    spark_at(g, cx, v->y, cz, heavy, hero_victim ? 0xff6a6au : 0xffffffu);
    if (m->hit_cue) sg_game_cue(g, m->hit_cue, heavy ? 1.0f : 0.8f, v->x);
    if (heavy && (!hero_victim || sg_randf(g) < 0.5f)) {
        unsigned word = sg_rand(g) % sg_bubble_count();
        if (m->hit_cue == SG_CUE_BONK) word = 1;
        else if (m->hit_cue == SG_CUE_CLANG) word = 11;
        sg_fx_bubble(g, cx, v->y, cz + 16.0f, word, hero_victim ? 0xff8d8du : 0xfff04au);
    }
    if (heavy) g->shake += g->reduced_motion ? 1.0f : 3.0f;
    if (hero_victim) {
        sg_game_cue(g, SG_CUE_HERO_HURT, 0.9f, v->x);
        if (v->player >= 0) {
            g->players[v->player].damage_taken += (unsigned)dmg;
            sg_add_meter(g, v->player, (float)dmg / 110.0f);
            g->players[v->player].combo = 0;
        }
    } else {
        if (sg_randf(g) < 0.35f) sg_game_cue(g, SG_CUE_ENEMY_HURT, 0.6f, v->x);
        if (a && a->player >= 0) {
            sg_player *p = &g->players[a->player];
            p->foe = vi;
            p->foe_t = 150;
            p->hits++;
            g->stats.hits++;
            p->combo++;
            p->combo_t = 80;
            if (p->combo > p->best_combo) p->best_combo = p->combo;
            if ((unsigned)p->combo > g->stats.max_combo) g->stats.max_combo = (unsigned)p->combo;
            if (p->combo == 10 || p->combo == 20 || p->combo == 30 || p->combo == 50)
                sg_game_cue(g, SG_CUE_COMBO, 0.8f, v->x);
            sg_add_score(g, a->player, 10u + (uint32_t)(p->combo > 1 ? p->combo * 5 : 0));
            sg_add_meter(g, a->player, 0.035f);
        }
    }

    if (ed->boss && !hero_victim) {
        if (v->hp <= 0) {
            v->hp = 0;
            sg_on_ko(g, vi);
            return;
        }
        if (m->knock != SG_KNOCK_STAGGER) v->stun_meter += dmg;
        if (v->stun_meter >= 46 && v->state != SG_ST_ATTACK) {
            v->stun_meter = 0;
            if (ed->weight > 0.0f) {
                sg_actor_set_state(v, SG_ST_LAUNCH);
                v->vx = dir * 120.0f;
                v->vz = 170.0f;
                v->z = 1.0f;
            } else {
                sg_actor_set_state(v, SG_ST_HURT);
                v->hitstun = 70;   /* overheated / dizzy */
                v->dizzy = 70;
            }
        } else if ((v->state == SG_ST_IDLE || v->state == SG_ST_WALK) && m->knock != SG_KNOCK_STAGGER &&
                   ed->weight > 0.0f) {
            sg_actor_set_state(v, SG_ST_HURT);
            v->hitstun = 10;
            v->vx = dir * 60.0f * ed->weight;
        }
        return;
    }

    if (v->armor > 0 && v->hp > 0) {
        v->armor--;
        return;
    }
    if (v->state == SG_ST_GRABBED && v->hp > 0) return;
    if (v->state == SG_ST_GRABBED || v->grab >= 0) {
        int other = v->grab;
        v->grab = -1;
        if (other >= 0 && g->actors[other].grab == vi) {
            g->actors[other].grab = -1;
            if (g->actors[other].state == SG_ST_GRAB) sg_actor_set_state(&g->actors[other], SG_ST_IDLE);
        }
    }
    v->face = (int8_t)(dir > 0 ? -1 : 1);
    if (m->knock == SG_KNOCK_STAGGER && v->z <= 0.5f && v->hp > 0 && v->down_hits < 7 &&
        !(sg_is_flier(v) && v->z > 4.0f)) {
        sg_actor_set_state(v, SG_ST_HURT);
        v->hitstun = hero_victim ? 18 : 20;
        v->vx = dir * m->push * ed->weight;
        v->down_hits++;
        if (hero_victim) v->down_hits++;
    } else {
        float w = hero_victim ? 1.0f : ed->weight;
        float lift = m->knock == SG_KNOCK_STAGGER ? 140.0f : m->lift;
        if (lift < 120.0f) lift = 120.0f;
        if (v->juggle > 2) lift *= 0.6f;
        sg_actor_set_state(v, SG_ST_LAUNCH);
        v->vx = dir * (m->push > 80.0f ? m->push : 80.0f) * (0.5f + 0.5f * w);
        v->vz = lift * (0.6f + 0.4f * w);
        if (v->z < 1.0f) v->z = 1.0f;
        v->down_hits = 0;
        v->juggle++;
    }
    if (v->hp <= 0) {
        v->hp = 0;
        if (v->state != SG_ST_LAUNCH) {
            sg_actor_set_state(v, SG_ST_LAUNCH);
            v->vx = dir * 160.0f;
            v->z = 1.0f;
        }
        if (v->vz < 200.0f) v->vz = 200.0f;
        if (!hero_victim) sg_on_ko(g, vi);
    }
}

void sg_hurt_hero(sg_game *g, int victim, int damage, unsigned knock, float dir)
{
    sg_move_def m;
    memset(&m, 0, sizeof(m));
    m.damage = (uint8_t)damage;
    m.knock = (uint8_t)knock;
    m.push = knock == SG_KNOCK_STAGGER ? 60.0f : 180.0f;
    m.lift = 160.0f;
    m.hitstop = 5;
    m.hit_cue = knock == SG_KNOCK_STAGGER ? SG_CUE_HIT_LIGHT : SG_CUE_HIT_HEAVY;
    m.breaks_guard = 1;
    sg_apply_hit(g, -1, victim, &m, dir);
}

/* ---- hits for the active frames of a move -------------------------------- */

static void hit_props(sg_game *g, sg_actor *a, const sg_move_def *m, float lo, float hi, float z0, float z1)
{
    int p;
    if (a->team != 0) return;
    for (p = 0; p < SG_MAX_PROPS; ++p) {
        sg_prop *pr = &g->props[p];
        uint64_t bit = (uint64_t)1 << (SG_PROP_BIT + p);
        float pw = pr->kind == SG_PROP_VENDING ? 20.0f : 13.0f, ph = pr->kind == SG_PROP_VENDING ? 60.0f : 34.0f;
        if (!pr->used || pr->broken || (a->hit_mask & bit)) continue;
        if (sg_absf(pr->y - a->y) > m->dy + 4.0f) continue;
        if (pr->x + pw < lo || pr->x - pw > hi || z0 > ph || z1 < 0.0f) continue;
        a->hit_mask |= bit;
        pr->hp -= m->damage;
        pr->flash = 6;
        a->hitstop = 3;
        sg_game_cue(g, pr->kind == SG_PROP_VENDING ? SG_CUE_GLASS : SG_CUE_HIT_LIGHT, 0.7f, pr->x);
        sg_fx_spawn(g, SG_FX_SPARK, pr->x, pr->y, 20.0f, 0, 0, 12.0f, 8, 0xffffffu);
        if (pr->hp <= 0) {
            int k;
            pr->broken = true;
            pr->t = 0;
            g->stats.props_broken++;
            sg_game_cue(g, SG_CUE_BREAK, 1.0f, pr->x);
            for (k = 0; k < 10; ++k)
                sg_fx_spawn(g, SG_FX_DEBRIS, pr->x, pr->y, 10.0f + sg_randf(g) * 30.0f, (sg_randf(g) - 0.5f) * 260.0f,
                            120.0f + sg_randf(g) * 200.0f, 3.0f + sg_randf(g) * 4.0f, 50, 0);
            if (pr->drop) (void)sg_spawn_item(g, pr->drop - 1u, pr->x, pr->y + 4.0f, 20.0f);
            if (a->player >= 0) sg_add_score(g, a->player, 50);
        }
    }
}

static bool move_hits(sg_game *g, int i, const sg_move_def *m)
{
    sg_actor *a = &g->actors[i];
    float f = (float)a->face;
    float x0 = a->x + f * m->ox, x1 = a->x + f * (m->ox + m->w);
    float lo = x0 < x1 ? x0 : x1, hi = x0 < x1 ? x1 : x0;
    float z0 = a->z + m->oz, z1 = z0 + m->h;
    bool any = false;
    int j;
    if (m->w <= 0.0f) return false;
    if (m->multi) {
        if (a->multi_t <= 0) {
            a->hit_mask = 0;
            a->multi_t = m->multi;
        }
        a->multi_t--;
    }
    for (j = 0; j < SG_MAX_ACTORS; ++j) {
        sg_actor *v = &g->actors[j];
        uint64_t bit = (uint64_t)1 << j;
        float vw, vh, dir;
        if (a->hit_mask & bit) continue;
        if (!hittable_by(g, a, i, v, j)) continue;
        if (sg_absf(v->y - a->y) > m->dy) continue;
        vw = sg_actor_width(v);
        vh = sg_actor_height(v);
        if (v->x + vw < lo || v->x - vw > hi) continue;
        if (v->z + vh < z0 || v->z > z1) continue;
        a->hit_mask |= bit;
        dir = m->ox < 0.0f && m->ox + m->w > 0.0f ? sg_signf(v->x - a->x) : f;
        sg_apply_hit(g, i, j, m, dir);
        any = true;
    }
    hit_props(g, a, m, lo, hi, z0, z1);
    return any;
}

/* ---- hero control -------------------------------------------------------- */

static void hero_start_chain(sg_game *g, sg_actor *a, bool connected)
{
    unsigned next = SG_MV_JAB1;
    if (a->state == SG_ST_ATTACK && connected) {
        if (a->move == SG_MV_JAB1) next = SG_MV_JAB2;
        else if (a->move == SG_MV_JAB2) next = SG_MV_JAB3;
        else if (a->move == SG_MV_JAB3) next = SG_MV_FINISH;
    }
    sg_actor_start_move(g, a, next);
}

void sg_hero_special(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    sg_player *p = a->player >= 0 ? &g->players[a->player] : NULL;
    bool air = a->z > 2.0f;
    sg_move_def m;
    if (p && p->meter >= 1.0f) {
        p->meter -= 1.0f;
    } else {
        a->hp -= 8;
        if (a->hp < 1) a->hp = 1;
        a->flash = 4;
    }
    if (p) p->specials++;
    g->stats.specials++;
    sg_actor_start_move(g, a, air ? SG_MV_AIR_SPECIAL : SG_MV_SPECIAL);
    m = sg_move_info(a, a->move);
    a->invuln = m.startup + m.active;
    if (air) {
        a->vz = 120.0f;
        a->vx = (float)a->face * 60.0f;
    }
    sg_fx_spawn(g, SG_FX_RING, a->x, a->y, 26.0f, 0, 0, 40.0f, 16, sg_hero_info(a->hero)->color);
    sg_fx_spawn(g, SG_FX_GLOW, a->x, a->y, 30.0f, 0, 60.0f, 6.0f, 30, 0x7cff3au);
}

static int find_grab_target(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    int j, best = -1;
    float best_dx = 1e9f;
    for (j = 0; j < SG_MAX_ACTORS; ++j) {
        sg_actor *v = &g->actors[j];
        float dx;
        if (!v->used || v->team == a->team || !sg_enemy_info(v->kind)->grabbable) continue;
        if (!sg_actor_vulnerable(v) || v->z > 1.0f || v->grab >= 0) continue;
        if (v->state != SG_ST_IDLE && v->state != SG_ST_WALK && v->state != SG_ST_HURT && v->state != SG_ST_BLOCK)
            continue;
        if (sg_absf(v->y - a->y) > 9.0f) continue;
        dx = (v->x - a->x) * (float)a->face;
        if (dx <= 0.0f || dx > sg_actor_width(a) + sg_actor_width(v) + 7.0f) continue;
        if (dx < best_dx) {
            best_dx = dx;
            best = j;
        }
    }
    return best;
}

static void hero_control(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    sg_player *p = &g->players[a->player];
    const sg_hero_def *h = sg_hero_info(a->hero);
    int dx = (p->pad.right ? 1 : 0) - (p->pad.left ? 1 : 0);
    int dy = (p->pad.down ? 1 : 0) - (p->pad.up ? 1 : 0);
    float speed = h->speed, slow = 1.0f;
    int s;

    for (s = 0; s < SG_MAX_SHOTS; ++s) {
        const sg_shot *sh = &g->shots[s];
        if (sh->used && sh->kind == SG_SHOT_PUDDLE && sg_absf(sh->x - a->x) < sh->w && sg_absf(sh->y - a->y) < sh->dy)
            slow = 0.5f;
    }
    /* specials and back attack first */
    if (p->buf_special > 0) {
        p->buf_special = 0;
        sg_hero_special(g, i);
        return;
    }
    if (p->buf_attack > 0 && p->buf_jump > 0) {
        p->buf_attack = p->buf_jump = 0;
        sg_actor_start_move(g, a, SG_MV_BACK_ATK);
        return;
    }
    if (p->buf_attack > 0 && p->pad.jump && p->prev.jump == false) {
        p->buf_attack = p->buf_jump = 0;
        sg_actor_start_move(g, a, SG_MV_BACK_ATK);
        return;
    }
    if (p->buf_attack > 0) {
        p->buf_attack = 0;
        if (p->running) {
            p->running = false;
            sg_actor_start_move(g, a, SG_MV_DASH_ATK);
            sg_fx_spawn(g, SG_FX_DUST, a->x, a->y, 0, (float)-a->face * 40.0f, 10.0f, 8.0f, 20, 0);
            return;
        }
        if (a->t > 30) a->chain = 0;
        sg_actor_start_move(g, a, SG_MV_JAB1);
        return;
    }
    if (p->buf_jump > 0) {
        p->buf_jump = 0;
        sg_actor_set_state(a, SG_ST_JUMP);
        a->vz = SG_JUMP_VZ;
        a->vx = (float)dx * speed * (p->running ? 1.7f : 1.0f) * slow;
        a->vy = (float)dy * speed * 0.55f * slow;
        a->z = 0.5f;
        a->cooldown = 0;   /* one jump attack per jump */
        sg_game_cue(g, SG_CUE_JUMP, 0.6f, a->x);
        sg_fx_spawn(g, SG_FX_DUST, a->x, a->y, 0, 0, 10.0f, 7.0f, 16, 0);
        return;
    }
    /* double-tap to run */
    if (dx != 0 && ((dx > 0 && !p->prev.right) || (dx < 0 && !p->prev.left))) {
        if (p->tap_dir == dx && p->tap_t < 14) {
            p->running = true;
            sg_game_cue(g, SG_CUE_DASH, 0.5f, a->x);
        }
        p->tap_dir = dx;
        p->tap_t = 0;
    }
    if (dx == 0 || dx != a->face) p->running = p->running && dx == a->face;
    if (dx != 0) a->face = (int8_t)dx;
    a->vx = (float)dx * speed * (p->running ? 1.75f : 1.0f) * slow;
    a->vy = (float)dy * speed * 0.62f * slow;
    if (dx == 0 && dy == 0) {
        if (a->state != SG_ST_IDLE) sg_actor_set_state(a, SG_ST_IDLE);
        a->think = 0;
    } else {
        unsigned want = p->running ? SG_ST_RUN : SG_ST_WALK;
        if (a->state != want) {
            a->state = (uint8_t)want;
            a->t = 0;
        }
        if (p->running && (a->t % 9) == 0)
            sg_fx_spawn(g, SG_FX_DUST, a->x - (float)a->face * 8.0f, a->y, 0, (float)-a->face * 30.0f, 8.0f, 5.0f, 14, 0);
        /* walking into a staggered or idle enemy grabs it */
        if (dx == a->face && !p->running) {
            int t = find_grab_target(g, i);
            if (t >= 0 && (g->actors[t].state == SG_ST_HURT || ++a->think > 7)) {
                sg_actor *v = &g->actors[t];
                a->think = 0;
                sg_actor_set_state(a, SG_ST_GRAB);
                sg_actor_set_state(v, SG_ST_GRABBED);
                a->grab = t;
                v->grab = i;
                a->grab_hits = 0;
                v->face = (int8_t)-a->face;
                a->vx = a->vy = v->vx = v->vy = 0;
                sg_game_cue(g, SG_CUE_GRAB, 0.7f, a->x);
                sg_fx_bubble(g, v->x, v->y, 56.0f, 10, 0xffffffu);
            } else if (t < 0) {
                a->think = 0;
            }
        } else {
            a->think = 0;
        }
    }
}

static void hero_grab(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    sg_player *p = &g->players[a->player];
    sg_actor *v;
    int dx = (p->pad.right ? 1 : 0) - (p->pad.left ? 1 : 0);
    if (a->grab < 0 || !g->actors[a->grab].used || g->actors[a->grab].state != SG_ST_GRABBED) {
        a->grab = -1;
        sg_actor_set_state(a, SG_ST_IDLE);
        return;
    }
    v = &g->actors[a->grab];
    v->x = a->x + (float)a->face * (sg_actor_width(a) + sg_actor_width(v) + 2.0f);
    v->y = a->y + 0.5f;
    v->z = 0.0f;
    v->t = 0;
    if (a->t > 110) {   /* wriggles free */
        grab_release(g, a);
        sg_actor_set_state(a, SG_ST_IDLE);
        return;
    }
    if (p->buf_attack > 0) {
        p->buf_attack = 0;
        if (dx == -a->face) sg_actor_start_move(g, a, SG_MV_THROW_B);
        else if (dx == a->face || a->grab_hits >= 3) sg_actor_start_move(g, a, SG_MV_THROW_F);
        else {
            sg_actor_start_move(g, a, SG_MV_KNEE);
            a->grab_hits++;
        }
        return;
    }
    if (p->buf_special > 0) {
        p->buf_special = 0;
        grab_release(g, a);
        sg_hero_special(g, i);
    }
}

/* ---- move scripts -------------------------------------------------------- */

static void do_throw(sg_game *g, int i, bool back)
{
    sg_actor *a = &g->actors[i];
    sg_actor *v;
    sg_move_def m = sg_move_info(a, back ? SG_MV_THROW_B : SG_MV_THROW_F);
    float dir = back ? -(float)a->face : (float)a->face;
    if (a->grab < 0) return;
    v = &g->actors[a->grab];
    a->grab = -1;
    v->grab = -1;
    sg_actor_set_state(v, SG_ST_THROWN);
    v->x = a->x + dir * 12.0f;
    v->z = 26.0f;
    v->vx = dir * m.push;
    v->vz = m.lift;
    v->face = (int8_t)-dir;
    v->thrower = i;
    v->hit_mask = 0;
    if (back) a->face = (int8_t)-a->face;
    if (a->player >= 0) g->players[a->player].throws++;
    g->stats.throws++;
}

static void hero_move_event(sg_game *g, int i, const sg_move_def *m)
{
    sg_actor *a = &g->actors[i];
    float f = (float)a->face;
    if (a->move == SG_MV_THROW_F && a->t == m->startup) do_throw(g, i, false);
    if (a->move == SG_MV_THROW_B && a->t == m->startup) do_throw(g, i, true);
    if (a->move == SG_MV_SPECIAL && a->t == m->startup) {
        switch (a->hero) {
        case SG_HERO_WEDGE: {
            int s = sg_spawn_shot(g, SG_SHOT_PUCK, 0, i, a->x + f * 22.0f, a->y, 12.0f, f * 430.0f, 0, 0);
            (void)s;
            g->shake += 2.0f;
            break;
        }
        case SG_HERO_MABEL:
            (void)sg_spawn_shot(g, SG_SHOT_WAVE, 0, i, a->x + 30.0f, a->y, 0, 250.0f, 0, 0);
            (void)sg_spawn_shot(g, SG_SHOT_WAVE, 0, i, a->x - 30.0f, a->y, 0, -250.0f, 0, 0);
            g->shake += g->reduced_motion ? 3.0f : 9.0f;
            sg_fx_spawn(g, SG_FX_RING, a->x + f * 24.0f, a->y, 0, 0, 0, 70.0f, 20, 0xffffffu);
            sg_fx_bubble(g, a->x + f * 20.0f, a->y, 50.0f, 7, 0xff86c8u);
            break;
        case SG_HERO_DOODLE:
            sg_fx_spawn(g, SG_FX_RING, a->x, a->y, 24.0f, 0, 0, 50.0f, 40, 0x9be22du);
            break;
        default:
            sg_fx_bubble(g, a->x, a->y, 46.0f, 15, 0xffd36au);
            break;
        }
    }
    if (a->move == SG_MV_SPECIAL && a->hero == SG_HERO_CRUMBS && a->t >= m->startup &&
        a->t < m->startup + m->active && (a->t % 5) == 0)
        sg_fx_spawn(g, SG_FX_DUST, a->x - f * 10.0f, a->y, 0, -f * 30.0f, 10.0f, 7.0f, 16, 0);
    if (a->move == SG_MV_SPECIAL && a->hero == SG_HERO_DOODLE && (a->t % 8) == 0 && a->t > m->startup &&
        a->t < m->startup + m->active)
        sg_game_cue(g, SG_CUE_YOYO, 0.4f, a->x);
    if (a->move == SG_MV_AIR_SPECIAL && a->t == m->startup) {
        a->vz = -440.0f;
        a->vx = f * 150.0f;
    }
}

static void enemy_move_event(sg_game *g, int i, const sg_move_def *m)
{
    sg_actor *a = &g->actors[i];
    float f = (float)a->face;
    switch (a->move) {
    case SG_MV_E_THROW_DART:
        if (a->t == m->startup) {
            int s = sg_spawn_shot(g, SG_SHOT_DART, 1, i, a->x + f * 14.0f, a->y, 30.0f, f * 250.0f, 0, 0);
            if (s >= 0) g->shots[s].damage = (uint8_t)(7.0f * sg_diff_damage(g) + 0.5f);
        }
        break;
    case SG_MV_E_CHARGE:
        if (a->t == 0) {
            a->armor = 3;
            sg_fx_text(g, a->x, a->y, 70.0f, -1, 0xff4040u);
        }
        if (a->t >= m->startup + m->active) a->armor = 0;
        if (a->t > m->startup && a->t < m->startup + m->active && (a->t % 6) == 0)
            sg_fx_spawn(g, SG_FX_DUST, a->x - f * 12.0f, a->y, 0, -f * 40.0f, 10.0f, 8.0f, 16, 0);
        break;
    case SG_MV_E_FLYKICK:
        if (a->t == m->startup) {
            a->vz = 230.0f;
            a->vx = f * 200.0f;
            a->z = 0.5f;
        }
        break;
    case SG_MV_E_DIVE:
        if (a->t == m->startup) {
            float dx = a->goal_x - a->x, dyy = a->goal_y - a->y;
            a->vx = dx / 0.55f;
            a->vy = dyy / 0.55f;
            a->vz = -(a->z - 8.0f) / 0.5f;
            sg_game_cue(g, SG_CUE_BOMB_FALL, 0.5f, a->x);
        }
        if (a->t > m->startup && a->z <= 8.0f) {
            a->z = 8.0f;
            a->vz = 0.0f;
            a->vx *= 0.9f;
            a->vy *= 0.9f;
        }
        if (a->t >= m->startup + m->active) {
            a->vz = 90.0f;
            a->vx *= 0.9f;
            a->vy *= 0.9f;
        }
        break;
    default:
        break;
    }
}

static bool is_air_move(unsigned move)
{
    return move == SG_MV_JUMP_ATK || move == SG_MV_AIR_SPECIAL || move == SG_MV_E_FLYKICK || move == SG_MV_B_FLOP;
}

static void land_effects(sg_game *g, sg_actor *a, bool heavy)
{
    sg_fx_spawn(g, SG_FX_DUST, a->x - 8.0f, a->y, 0, -30.0f, 6.0f, heavy ? 10.0f : 6.0f, 18, 0);
    sg_fx_spawn(g, SG_FX_DUST, a->x + 8.0f, a->y, 0, 30.0f, 6.0f, heavy ? 10.0f : 6.0f, 18, 0);
    sg_game_cue(g, heavy ? SG_CUE_SLAM : SG_CUE_LAND, heavy ? 0.9f : 0.5f, a->x);
}

static void update_attack(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    sg_move_def m = sg_move_info(a, a->move);
    int total = m.startup + m.active + m.recovery;
    bool active = a->t >= m.startup && a->t < m.startup + m.active;
    sg_player *p = a->player >= 0 ? &g->players[a->player] : NULL;
    bool grounded = a->z <= 0.0f && a->vz <= 0.0f;

    if (a->kind == SG_K_HERO) hero_move_event(g, i, &m);
    else if (sg_enemy_info(a->kind)->boss) sg_boss_move_event(g, i);
    else enemy_move_event(g, i, &m);
    if (a->state != SG_ST_ATTACK) return;

    if (m.lunge > 0.0f && grounded && !is_air_move(a->move)) {
        if (a->t < m.startup + m.active) {
            float k = a->t < m.startup ? 0.5f : 1.0f;
            if (a->move == SG_MV_DASH_ATK || (a->move == SG_MV_SPECIAL && a->hero == SG_HERO_CRUMBS) ||
                a->move == SG_MV_E_CHARGE || a->move == SG_MV_B_SPIN_DASH || a->move == SG_MV_B_ROLL)
                k = a->t < m.startup ? 0.2f : 1.0f;
            a->vx = (float)a->face * m.lunge * k;
        } else {
            a->vx *= 0.75f;
        }
        if (a->kind != SG_K_HERO || a->move != SG_MV_SPECIAL) a->vy *= 0.6f;
    } else if (grounded && !is_air_move(a->move) && a->move != SG_MV_E_DIVE) {
        a->vx *= 0.7f;
        a->vy *= 0.7f;
    }
    if (active || (a->move == SG_MV_JUMP_ATK && a->t >= m.startup && a->z > 0.0f) ||
        (a->move == SG_MV_E_FLYKICK && a->t >= m.startup && a->z > 0.0f) ||
        (a->move == SG_MV_AIR_SPECIAL && a->t >= m.startup && a->z > 0.0f))
        (void)move_hits(g, i, &m);

    /* hero chain: take the next press once the swing connects */
    if (p && a->move >= SG_MV_JAB1 && a->move <= SG_MV_JAB3 && p->buf_attack > 0 &&
        a->t >= m.startup + m.active - 1 && a->hit_mask != 0) {
        p->buf_attack = 0;
        hero_start_chain(g, a, true);
        return;
    }
    if (p && a->move == SG_MV_KNEE && a->t >= m.startup + m.active) {
        sg_actor_set_state(a, SG_ST_GRAB);
        a->t = 20;   /* knees use up grab time */
        return;
    }
    if (is_air_move(a->move)) {
        if (a->z <= 0.0f && a->t > m.startup) {
            a->z = 0.0f;
            if (a->move == SG_MV_AIR_SPECIAL) {
                (void)sg_spawn_shot(g, SG_SHOT_SHOCK, a->team, i, a->x, a->y, 0, 0, 0, 0);
                g->shake += 4.0f;
                land_effects(g, a, true);
            } else {
                land_effects(g, a, false);
            }
            if (a->move != SG_MV_B_FLOP) {
                sg_actor_set_state(a, SG_ST_IDLE);
                a->vx = a->vy = 0.0f;
                a->cooldown = a->kind == SG_K_HERO ? 0 : a->cooldown;
            }
        }
        if (a->state == SG_ST_ATTACK && a->t >= total && a->z <= 0.0f) sg_actor_set_state(a, SG_ST_IDLE);
        return;
    }
    if (a->t >= total) {
        sg_actor_set_state(a, a->grab >= 0 ? SG_ST_GRAB : SG_ST_IDLE);
        if (a->team == 1) sg_release_token(g, a);
    }
}

/* ---- per-actor update ------------------------------------------------------ */

static void physics(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    const sg_stage_def *st = sg_stage_info(g->stage);
    bool was_air = a->z > 0.0f;
    float px;
    bool flying = sg_is_flier(a) && a->hp > 0 &&
                  (a->state == SG_ST_IDLE || a->state == SG_ST_WALK || a->state == SG_ST_ATTACK ||
                   a->state == SG_ST_ENTER || a->state == SG_ST_HURT);
    if (a->state == SG_ST_GRABBED) return;
    if (!flying && (a->z > 0.0f || a->vz > 0.0f)) {
        a->vz -= SG_GRAVITY * SG_DT;
        a->z += a->vz * SG_DT;
        if (a->z <= 0.0f) {
            a->z = 0.0f;
        }
    } else if (flying) {
        a->z += a->vz * SG_DT;
        if (a->z < 0.0f) a->z = 0.0f;
    }
    px = a->x;
    a->x += a->vx * SG_DT;
    a->y += a->vy * SG_DT;
    if (st->conveyor_speed != 0.0f && a->z <= 0.0f && a->x > st->conveyor_x0 && a->x < st->conveyor_x1 &&
        !sg_enemy_info(a->kind)->boss)
        a->x += st->conveyor_speed * SG_DT;
    a->y = sg_clampf(a->y, 2.0f, SG_DEPTH - 2.0f);
    if (a->team == 0) {
        a->x = sg_clampf(a->x, g->cam_x + 12.0f, g->cam_x + (float)SG_CAM_W - 12.0f);
    } else if (a->state != SG_ST_ENTER) {
        float margin = g->locked ? 14.0f : -60.0f;
        if (g->locked && sg_enemy_info(a->kind)->boss) { float bw = sg_actor_width(a) + 6.0f; if (bw > margin) margin = bw; }   /* keep big bodies whole */
        /* once inside the arena, stay inside (test the pre-move position so outward motion is caught) */
        if (px >= g->cam_x + margin && px <= g->cam_x + (float)SG_CAM_W - margin) {
            a->x = sg_clampf(a->x, g->cam_x + margin, g->cam_x + (float)SG_CAM_W - margin);
        } else if (a->state == SG_ST_THROWN || a->state == SG_ST_LAUNCH) {
            /* bodies bounce off the screen edge while a wave is locked */
            if (g->locked) {
                float lo = g->cam_x + 8.0f, hi = g->cam_x + (float)SG_CAM_W - 8.0f;
                if (a->x < lo) { a->x = lo; a->vx = sg_absf(a->vx) * 0.4f; }
                if (a->x > hi) { a->x = hi; a->vx = -sg_absf(a->vx) * 0.4f; }
            }
        }
    }
    (void)was_air;
}

static void thrown_hits(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    int j;
    for (j = 0; j < SG_MAX_ACTORS; ++j) {
        sg_actor *v = &g->actors[j];
        uint64_t bit = (uint64_t)1 << j;
        sg_move_def m;
        if (j == i || !v->used || v->team != a->team || (a->hit_mask & bit) || !sg_actor_vulnerable(v)) continue;
        if (sg_absf(v->y - a->y) > 12.0f || sg_absf(v->x - a->x) > sg_actor_width(v) + 14.0f) continue;
        if (a->z > sg_actor_height(v) + 4.0f) continue;
        a->hit_mask |= bit;
        memset(&m, 0, sizeof(m));
        m.damage = 10;
        m.knock = SG_KNOCK_DOWN;
        m.push = 170.0f;
        m.lift = 150.0f;
        m.hitstop = 5;
        m.hit_cue = SG_CUE_HIT_HEAVY;
        m.breaks_guard = 1;
        sg_apply_hit(g, a->thrower, j, &m, sg_signf(a->vx));
        sg_fx_bubble(g, v->x, v->y, 50.0f, 5, 0xfff04au);
    }
}

void sg_update_actor(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    const sg_enemy_def *ed = sg_enemy_info(a->kind);
    bool hero = a->kind == SG_K_HERO;
    bool was_air;

    a->anim += SG_DT;
    if (a->flash > 0) a->flash--;
    if (a->hitstop > 0) {
        a->hitstop--;
        return;
    }
    if (a->invuln > 0) a->invuln--;
    if (a->cooldown > 0 && !hero) a->cooldown--;
    if (a->dizzy > 0) a->dizzy--;
    a->t++;
    was_air = a->z > 0.0f;

    switch (a->state) {
    case SG_ST_IDLE:
    case SG_ST_WALK:
    case SG_ST_RUN:
        if (hero && a->player >= 0) hero_control(g, i);
        else if (ed->boss) sg_ai_boss(g, i);
        else sg_ai_enemy(g, i);
        if (a->state == SG_ST_IDLE && !hero && !sg_is_flier(a)) {
            a->vx *= 0.8f;
            a->vy *= 0.8f;
        }
        if (a->state == SG_ST_WALK && !hero) {
            float sp = sg_absf(a->vx) + sg_absf(a->vy);
            a->walk_phase += sp * SG_DT * 0.09f;
        } else if (hero) {
            float sp = sg_absf(a->vx) + sg_absf(a->vy);
            a->walk_phase += sp * SG_DT * 0.09f;
        }
        break;
    case SG_ST_JUMP:
        if (hero && a->player >= 0) {
            sg_player *p = &g->players[a->player];
            if (p->buf_special > 0) {
                p->buf_special = 0;
                sg_hero_special(g, i);
                break;
            }
            if (p->buf_attack > 0 && a->cooldown == 0) {
                p->buf_attack = 0;
                a->cooldown = 1;
                sg_actor_start_move(g, a, SG_MV_JUMP_ATK);
                a->state = SG_ST_ATTACK;
                break;
            }
        }
        if (a->z <= 0.0f && a->t > 2) {
            sg_actor_set_state(a, SG_ST_IDLE);
            a->vx = a->vy = 0.0f;
            land_effects(g, a, false);
        }
        break;
    case SG_ST_ATTACK:
        update_attack(g, i);
        break;
    case SG_ST_HURT:
        a->vx *= 0.86f;
        a->vy *= 0.8f;
        if (a->t >= a->hitstun) {
            sg_actor_set_state(a, SG_ST_IDLE);
            if (!hero && a->down_hits > 0 && a->t > 0) a->cooldown = a->cooldown > 12 ? a->cooldown : 12;
        }
        if (!hero && a->t > 40) a->down_hits = 0;
        break;
    case SG_ST_LAUNCH:
    case SG_ST_THROWN:
        if (a->state == SG_ST_THROWN) thrown_hits(g, i);
        if (a->z <= 0.0f && a->t > 2) {
            bool thrown = a->state == SG_ST_THROWN;
            if (thrown) {
                sg_move_def tm = sg_move_info(a->thrower >= 0 ? &g->actors[a->thrower] : NULL, SG_MV_THROW_F);
                int dmg = tm.damage;
                a->hp -= dmg;
                a->flash = 6;
                g->shake += g->reduced_motion ? 1.0f : 5.0f;
                sg_fx_bubble(g, a->x, a->y, 30.0f, 13, 0xffffffu);
                if (a->thrower >= 0 && g->actors[a->thrower].player >= 0)
                    sg_add_score(g, g->actors[a->thrower].player, 100);
                if (a->hp <= 0) {
                    a->hp = 0;
                    a->last_hit_by = a->thrower >= 0 ? g->actors[a->thrower].player : -1;
                    if (!hero) sg_on_ko(g, i);
                }
            }
            if (a->vz < -170.0f && !thrown && a->juggle < 6) {
                a->vz = -a->vz * 0.32f;
                a->z = 0.5f;
                a->vx *= 0.6f;
                a->juggle = 6;
                land_effects(g, a, true);
            } else {
                sg_actor_set_state(a, SG_ST_DOWN);
                a->vx *= 0.3f;
                a->vz = 0.0f;
                a->juggle = 0;
                land_effects(g, a, true);
            }
        }
        break;
    case SG_ST_DOWN:
        a->vx *= 0.8f;
        a->vy = 0.0f;
        if (a->hp <= 0) {
            sg_actor_set_state(a, SG_ST_DEAD);
            if (hero) sg_hero_ko(g, i);
            break;
        }
        if (a->t >= (hero ? 30 : ed->boss ? 50 : 44)) {
            sg_actor_set_state(a, SG_ST_GETUP);
            a->invuln = 18;
        }
        break;
    case SG_ST_GETUP:
        a->vx = a->vy = 0.0f;
        if (a->t >= 16) {
            sg_actor_set_state(a, SG_ST_IDLE);
            a->down_hits = 0;
            if (hero) a->invuln = 50;
            else a->invuln = 6;
        }
        break;
    case SG_ST_GRAB:
        if (hero) hero_grab(g, i);
        else sg_actor_set_state(a, SG_ST_IDLE);
        break;
    case SG_ST_GRABBED:
        if (a->grab < 0 || g->actors[a->grab].grab != i) {
            a->grab = -1;
            sg_actor_set_state(a, SG_ST_HURT);
            a->hitstun = 10;
        }
        break;
    case SG_ST_BLOCK:
        a->vx *= 0.85f;
        if (a->t >= 18) sg_actor_set_state(a, SG_ST_IDLE);
        break;
    case SG_ST_DEAD:
        a->vx *= 0.8f;
        if (!hero && a->t >= 56) a->used = false;
        break;
    case SG_ST_ENTER:
        if (hero) {
            a->vx = 90.0f;
            a->face = 1;
            a->walk_phase += 90.0f * SG_DT * 0.09f;
            if (a->z <= 0.0f && a->t > 50) sg_actor_set_state(a, SG_ST_IDLE);
        } else if (ed->boss) {
            sg_ai_boss(g, i);
        } else {
            /* walk or drop onto the screen, then fight */
            float inside_lo = g->cam_x + 26.0f, inside_hi = g->cam_x + (float)SG_CAM_W - 26.0f;
            if (sg_is_flier(a)) {
                a->vx = a->x < inside_lo ? ed->speed : a->x > inside_hi ? -ed->speed : 0.0f;
                if (a->z < 60.0f) a->vz = 40.0f;
                else a->vz = 0.0f;
            } else if (a->z <= 0.0f) {
                a->vx = a->x < inside_lo ? ed->speed : a->x > inside_hi ? -ed->speed : 0.0f;
                a->walk_phase += ed->speed * SG_DT * 0.09f;
            }
            a->face = (int8_t)(a->vx > 0.0f ? 1 : a->vx < 0.0f ? -1 : a->face);
            if (a->x >= inside_lo && a->x <= inside_hi && (a->z <= 0.0f || sg_is_flier(a))) {
                sg_actor_set_state(a, SG_ST_IDLE);
                a->think = 10 + (int)(sg_rand(g) % 30u);
            }
            if (a->z <= 0.0f && was_air) land_effects(g, a, false);
        }
        break;
    case SG_ST_TAUNT:
        a->vx *= 0.8f;
        a->vy *= 0.8f;
        if (a->t >= 50) sg_actor_set_state(a, SG_ST_IDLE);
        break;
    default:
        sg_actor_set_state(a, SG_ST_IDLE);
        break;
    }
    physics(g, i);
}

/* ---- projectiles and hazards ---------------------------------------------- */

static void shot_dims(sg_shot *s)
{
    switch (s->kind) {
    case SG_SHOT_DART: s->w = 7; s->h = 6; s->dy = 8; s->life = 160; s->knock = SG_KNOCK_STAGGER; s->damage = 7; break;
    case SG_SHOT_PUCK: s->w = 10; s->h = 12; s->dy = 12; s->life = 90; s->knock = SG_KNOCK_DOWN; s->damage = 16; break;
    case SG_SHOT_WAVE: s->w = 12; s->h = 18; s->dy = 13; s->life = 36; s->knock = SG_KNOCK_DOWN; s->damage = 11; break;
    case SG_SHOT_SHAKE: s->w = 8; s->h = 10; s->dy = 9; s->life = 200; s->knock = SG_KNOCK_STAGGER; s->damage = 9; break;
    case SG_SHOT_PUDDLE: s->w = 26; s->h = 2; s->dy = 9; s->life = 330; s->knock = SG_KNOCK_STAGGER; s->damage = 0; break;
    case SG_SHOT_RING: s->w = 10; s->h = 22; s->dy = 8; s->life = 150; s->knock = SG_KNOCK_DOWN; s->damage = 11; break;
    case SG_SHOT_DEBRIS: s->w = 8; s->h = 10; s->dy = 9; s->life = 200; s->knock = SG_KNOCK_STAGGER; s->damage = 9; break;
    case SG_SHOT_BOMB: s->w = 8; s->h = 10; s->dy = 9; s->life = 400; s->knock = SG_KNOCK_DOWN; s->damage = 0; break;
    case SG_SHOT_BLAST: s->w = 24; s->h = 40; s->dy = 14; s->life = 14; s->knock = SG_KNOCK_DOWN; s->damage = 10; break;
    case SG_SHOT_LASER: s->w = 9; s->h = 80; s->dy = 9; s->life = 70; s->knock = SG_KNOCK_STAGGER; s->damage = 4; break;
    case SG_SHOT_CART: s->w = 20; s->h = 34; s->dy = 11; s->life = 400; s->knock = SG_KNOCK_DOWN; s->damage = 12; break;
    case SG_SHOT_BARREL: s->w = 14; s->h = 26; s->dy = 11; s->life = 500; s->knock = SG_KNOCK_DOWN; s->damage = 12; break;
    case SG_SHOT_STEAM: s->w = 16; s->h = 90; s->dy = 13; s->life = 130; s->knock = SG_KNOCK_STAGGER; s->damage = 6; break;
    case SG_SHOT_BALL: s->w = 22; s->h = 30; s->dy = 15; s->life = 260; s->knock = SG_KNOCK_DOWN; s->damage = 14; break;
    case SG_SHOT_SHOCK: s->w = 40; s->h = 14; s->dy = 18; s->life = 10; s->knock = SG_KNOCK_DOWN; s->damage = 12; break;
    default: s->w = 8; s->h = 8; s->dy = 8; s->life = 60; s->knock = SG_KNOCK_STAGGER; s->damage = 5; break;
    }
}

int sg_spawn_shot(sg_game *g, unsigned kind, unsigned team, int owner, float x, float y, float z, float vx, float vy,
                  float vz)
{
    int i;
    for (i = 0; i < SG_MAX_SHOTS; ++i) {
        sg_shot *s = &g->shots[i];
        if (s->used) continue;
        memset(s, 0, sizeof(*s));
        s->used = true;
        s->kind = (uint8_t)kind;
        s->team = (uint8_t)team;
        s->owner = owner;
        s->x = x;
        s->y = y;
        s->z = z;
        s->vx = vx;
        s->vy = vy;
        s->vz = vz;
        shot_dims(s);
        return i;
    }
    return -1;
}

static bool shot_live(const sg_shot *s)
{
    if (s->warn > 0) return false;
    switch (s->kind) {
    case SG_SHOT_PUDDLE: case SG_SHOT_BOMB: return false;
    case SG_SHOT_STEAM: return s->t > 50 && s->t < 110;
    case SG_SHOT_BALL: return s->z < 30.0f;
    case SG_SHOT_LASER: return s->t > 26;
    default: return true;
    }
}

static void shot_hit(sg_game *g, int si, int vi)
{
    sg_shot *s = &g->shots[si];
    sg_actor *v = &g->actors[vi];
    sg_move_def m;
    float dir = s->vx != 0.0f ? sg_signf(s->vx) : sg_signf(v->x - s->x);
    memset(&m, 0, sizeof(m));
    m.damage = s->damage;
    m.knock = s->knock;
    m.push = s->knock == SG_KNOCK_DOWN ? 190.0f : 60.0f;
    m.lift = 170.0f;
    m.hitstop = 4;
    m.breaks_guard = s->kind != SG_SHOT_DART && s->kind != SG_SHOT_DEBRIS;
    m.hit_cue = s->knock == SG_KNOCK_DOWN ? SG_CUE_HIT_HEAVY : SG_CUE_HIT_LIGHT;
    if (s->kind == SG_SHOT_CART || s->kind == SG_SHOT_BARREL || s->kind == SG_SHOT_BALL || s->kind == SG_SHOT_STEAM)
        g->stats.hazard_hits++;
    if (s->team == 1 && v->team == 0 && s->kind != SG_SHOT_BALL && s->kind != SG_SHOT_CART &&
        s->kind != SG_SHOT_BARREL && s->kind != SG_SHOT_STEAM && s->kind != SG_SHOT_BLAST)
        m.damage = (uint8_t)((float)m.damage / sg_diff_damage(g) + 0.5f);   /* already scaled at spawn */
    if (s->team == 0 && s->owner >= 0) {
        sg_apply_hit(g, s->owner, vi, &m, dir);
    } else {
        sg_apply_hit(g, -1, vi, &m, dir);
    }
    if (s->team == 0 && s->owner >= 0) g->actors[s->owner].hitstop = 0;
}

void sg_update_shots(sg_game *g)
{
    int i, j;
    for (i = 0; i < SG_MAX_SHOTS; ++i) {
        sg_shot *s = &g->shots[i];
        if (!s->used) continue;
        if (s->warn > 0) {
            s->warn--;
            if (s->warn == 0 && (s->kind == SG_SHOT_CART || s->kind == SG_SHOT_BARREL))
                sg_game_cue(g, s->kind == SG_SHOT_CART ? SG_CUE_CART : SG_CUE_ROLL, 0.9f, s->x);
            continue;
        }
        s->t++;
        s->spin += s->vx * SG_DT * 0.1f;
        switch (s->kind) {
        case SG_SHOT_SHAKE:
        case SG_SHOT_DEBRIS:
        case SG_SHOT_BOMB:
        case SG_SHOT_BARREL:
            s->vz -= SG_GRAVITY * SG_DT * (s->kind == SG_SHOT_BOMB ? 0.8f : 1.0f);
            break;
        case SG_SHOT_BALL:
            s->vz -= SG_GRAVITY * SG_DT * 0.7f;
            break;
        default:
            break;
        }
        s->x += s->vx * SG_DT;
        s->y += s->vy * SG_DT;
        s->z += s->vz * SG_DT;
        if (s->z < 0.0f && s->kind != SG_SHOT_STEAM) {
            s->z = 0.0f;
            if (s->kind == SG_SHOT_SHAKE) {
                s->kind = SG_SHOT_PUDDLE;
                shot_dims(s);
                s->vx = s->vy = s->vz = 0.0f;
                s->t = 0;
                sg_game_cue(g, SG_CUE_SPLASH, 0.7f, s->x);
            } else if (s->kind == SG_SHOT_BOMB || s->kind == SG_SHOT_BALL) {
                int b = sg_spawn_shot(g, SG_SHOT_BLAST, 2, -1, s->x, s->y, 0, 0, 0, 0);
                if (b >= 0 && s->kind == SG_SHOT_BALL) {
                    g->shots[b].damage = 14;
                    sg_game_cue(g, SG_CUE_GLASS, 1.0f, s->x);
                } else {
                    sg_game_cue(g, SG_CUE_EXPLODE, 1.0f, s->x);
                }
                if (b >= 0 && s->team == 1) g->shots[b].team = 1;
                g->shake += g->reduced_motion ? 1.5f : 5.0f;
                sg_fx_spawn(g, SG_FX_RING, s->x, s->y, 0, 0, 0, 40.0f, 16, 0xffd36au);
                for (j = 0; j < 8; ++j)
                    sg_fx_spawn(g, s->kind == SG_SHOT_BALL ? SG_FX_DEBRIS : SG_FX_SMOKE, s->x, s->y, 6.0f,
                                (sg_randf(g) - 0.5f) * 200.0f, 60.0f + sg_randf(g) * 140.0f, 6.0f + sg_randf(g) * 6.0f,
                                40, s->kind == SG_SHOT_BALL ? 0xd8e8ffu : 0x5a5060u);
                s->used = false;
                continue;
            } else if (s->kind == SG_SHOT_BARREL) {
                s->vz = s->vz < -60.0f ? -s->vz * 0.4f : 0.0f;
            } else if (s->kind == SG_SHOT_DEBRIS) {
                s->used = false;
                sg_fx_spawn(g, SG_FX_DUST, s->x, s->y, 0, 0, 10.0f, 6.0f, 14, 0);
                continue;
            }
        }
        if (s->kind == SG_SHOT_WAVE && (s->t % 4) == 0)
            sg_fx_spawn(g, SG_FX_DUST, s->x, s->y, 0, 0, 30.0f, 7.0f, 18, 0);
        if (s->kind == SG_SHOT_STEAM && s->t > 50 && s->t < 110 && (s->t % 3) == 0)
            sg_fx_spawn(g, SG_FX_SMOKE, s->x + (sg_randf(g) - 0.5f) * 12.0f, s->y, 4.0f, 0, 160.0f, 8.0f, 30, 0xe8f0f8u);
        if (s->kind == SG_SHOT_STEAM && s->t == 50) sg_game_cue(g, SG_CUE_STEAM, 0.8f, s->x);
        if (shot_live(s)) {
            for (j = 0; j < SG_MAX_ACTORS; ++j) {
                sg_actor *v = &g->actors[j];
                uint64_t bit = (uint64_t)1 << j;
                if (!v->used || (s->hit_mask & bit) || !sg_actor_vulnerable(v)) continue;
                if (v->state == SG_ST_GRABBED) continue;
                if (s->team != 2 && v->team == s->team) continue;
                if (sg_enemy_info(v->kind)->boss && s->team == 2) continue;
                if (sg_absf(v->y - s->y) > s->dy) continue;
                if (sg_absf(v->x - s->x) > s->w + sg_actor_width(v)) continue;
                if (s->z > v->z + sg_actor_height(v) || s->z + s->h < v->z) continue;
                s->hit_mask |= bit;
                shot_hit(g, i, j);
                if (s->kind == SG_SHOT_DART || s->kind == SG_SHOT_SHAKE || s->kind == SG_SHOT_DEBRIS) {
                    s->used = false;
                    break;
                }
            }
            /* steam and lasers re-hit after a pause */
            if (s->used && (s->kind == SG_SHOT_STEAM || s->kind == SG_SHOT_LASER) && (s->t % 20) == 0) s->hit_mask = 0;
        }
        if (!s->used) continue;
        if (s->t >= s->life || s->x < g->cam_x - 220.0f || s->x > g->cam_x + (float)SG_CAM_W + 220.0f) s->used = false;
    }
}
