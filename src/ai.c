/* The Fuzz Brigade's tactics, the four bosses, and the robot hero used by the
 * attract demo and the selftest. */
#include "sg_internal.h"

#include <math.h>

#include <string.h>

/* ---- shared helpers ------------------------------------------------------- */

static void face_toward(sg_actor *a, float x)
{
    if (x > a->x + 2.0f) a->face = 1;
    else if (x < a->x - 2.0f) a->face = -1;
}

static void steer(sg_actor *a, float gx, float gy, float speed, bool skates)
{
    float dx = gx - a->x, dy = gy - a->y;
    float vx = sg_absf(dx) < 3.0f ? 0.0f : sg_signf(dx) * speed;
    float vy = sg_absf(dy) < 2.0f ? 0.0f : sg_signf(dy) * speed * 0.6f;
    if (sg_absf(dx) < 12.0f) vx *= sg_absf(dx) / 12.0f;
    if (sg_absf(dy) < 8.0f) vy *= sg_absf(dy) / 8.0f;
    if (skates) {
        a->vx += (vx - a->vx) * 0.06f;
        a->vy += (vy - a->vy) * 0.08f;
    } else {
        a->vx = vx;
        a->vy = vy;
    }
    if (sg_absf(a->vx) + sg_absf(a->vy) > 4.0f) {
        if (a->state != SG_ST_WALK) {
            a->state = SG_ST_WALK;
            a->t = 0;
        }
    } else if (a->state != SG_ST_IDLE) {
        a->state = SG_ST_IDLE;
        a->t = 0;
    }
}

static void separate(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    int j;
    for (j = 0; j < SG_MAX_ACTORS; ++j) {
        const sg_actor *o = &g->actors[j];
        float dx, dy;
        if (j == i || !o->used || o->team != 1 || !sg_actor_alive(o)) continue;
        dx = a->x - o->x;
        dy = a->y - o->y;
        if (sg_absf(dx) < 20.0f && sg_absf(dy) < 9.0f) {
            a->vy += (dy >= 0.0f ? 1.0f : -1.0f) * 26.0f;
            a->vx += (dx >= 0.0f ? 1.0f : -1.0f) * 16.0f;
        }
    }
}

static int pick_target(sg_game *g, sg_actor *a)
{
    if (a->target >= 0 && a->target < SG_MAX_ACTORS && g->actors[a->target].used &&
        g->actors[a->target].team == 0 && sg_actor_alive(&g->actors[a->target]) && (g->tick % 90u) != 0u)
        return a->target;
    a->target = sg_nearest_hero(g, a->x, a->y, NULL);
    return a->target;
}

/* ---- grunts and friends ----------------------------------------------------- */

void sg_ai_enemy(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    const sg_enemy_def *d = sg_enemy_info(a->kind);
    float aggr = sg_diff_aggression(g);
    float speed = d->speed * (a->variant == 1 ? 1.4f : a->variant == 2 ? 1.15f : 1.0f);
    bool skates = a->variant == 1;
    int t = pick_target(g, a);
    sg_actor *h;
    float dx, dy, adx, ady, side;

    if (g->phase != SG_PHASE_PLAY) {
        steer(a, a->x, a->y, 0.0f, skates);
        return;
    }
    if (t < 0) {
        sg_release_token(g, a);
        steer(a, a->x, a->y, 0.0f, skates);
        return;
    }
    h = &g->actors[t];
    dx = h->x - a->x;
    dy = h->y - a->y;
    adx = sg_absf(dx);
    ady = sg_absf(dy);
    side = a->x < h->x ? -1.0f : 1.0f;
    if (a->think > 0) a->think--;

    switch (a->kind) {
    case SG_K_SLINGER: {
        float want = 150.0f + (float)a->orbit_side * 20.0f;
        float gx = h->x + side * want;
        if (gx < g->cam_x + 20.0f || gx > g->cam_x + (float)SG_CAM_W - 20.0f) gx = h->x - side * want;
        steer(a, gx, h->y + (float)a->orbit_side * 2.0f, speed, skates);
        face_toward(a, h->x);
        if (a->cooldown == 0 && ady < 7.0f && adx > 70.0f && adx < 280.0f && sg_take_token(g, a)) {
            a->vx = a->vy = 0.0f;
            sg_actor_start_move(g, a, SG_MV_E_THROW_DART);
            a->cooldown = (int)(110.0f / aggr) + (int)(sg_rand(g) % 50u);
        }
        break;
    }
    case SG_K_MOPBOT:
        steer(a, h->x - side * 30.0f, h->y, speed, false);
        face_toward(a, h->x);
        if (a->cooldown == 0 && adx < 48.0f && ady < 10.0f && sg_take_token(g, a)) {
            sg_actor_start_move(g, a, SG_MV_E_MOP_SPIN);
            a->cooldown = (int)(100.0f / aggr);
        }
        break;
    case SG_K_PIGEON: {
        float gx = h->x + (float)a->orbit_side * 90.0f;
        a->vz = (70.0f - a->z) * 2.0f;
        if (gx < g->cam_x + 30.0f || gx > g->cam_x + (float)SG_CAM_W - 30.0f) a->orbit_side = (int8_t)-a->orbit_side;
        steer(a, gx, h->y, speed, false);
        face_toward(a, h->x);
        if (a->cooldown == 0 && a->z > 50.0f && adx < 120.0f && sg_take_token(g, a)) {
            a->goal_x = h->x;
            a->goal_y = h->y;
            sg_actor_start_move(g, a, SG_MV_E_DIVE);
            a->cooldown = (int)(130.0f / aggr) + (int)(sg_rand(g) % 40u);
            a->orbit_side = (int8_t)-a->orbit_side;
        }
        break;
    }
    default: {
        bool attacker = a->cooldown == 0 && (a->token || (a->think == 0 && sg_take_token(g, a)));
        if (a->think == 0) a->think = 20 + (int)(sg_rand(g) % 40u);
        if (a->kind == SG_K_BRUISER && attacker && ady < 8.0f && adx > 90.0f && adx < 240.0f) {
            face_toward(a, h->x);
            a->vx = a->vy = 0.0f;
            sg_actor_start_move(g, a, SG_MV_E_CHARGE);
            a->cooldown = (int)(150.0f / aggr);
            break;
        }
        if (a->kind == SG_K_HOPPER && attacker && ady < 9.0f && adx > 60.0f && adx < 120.0f) {
            face_toward(a, h->x);
            sg_actor_start_move(g, a, SG_MV_E_FLYKICK);
            a->cooldown = (int)(110.0f / aggr);
            break;
        }
        if (attacker) {
            float reach = a->kind == SG_K_BRUISER ? 34.0f : 28.0f;
            steer(a, h->x + side * reach, h->y, speed * (a->kind == SG_K_HOPPER ? 1.1f : 1.0f), skates);
            face_toward(a, h->x);
            if (adx < reach + 8.0f && ady < 6.0f && sg_absf(h->z) < 30.0f) {
                a->vx = a->vy = 0.0f;
                sg_actor_start_move(g, a, a->kind == SG_K_SHIELD ? SG_MV_E_LID_BASH : SG_MV_E_PUNCH);
                a->cooldown = (int)(60.0f / aggr) + (int)(sg_rand(g) % 40u);
            } else if (a->t > 240) {
                sg_release_token(g, a);   /* give someone else a turn */
                a->cooldown = 40;
            }
        } else {
            /* circle at a polite distance, drifting through depth */
            float ring = 82.0f + (float)(i % 3) * 18.0f;
            float gx = h->x + side * ring;
            float gy = h->y + (float)a->orbit_side * (18.0f + (float)(i % 2) * 10.0f);
            if (gx < g->cam_x + 24.0f || gx > g->cam_x + (float)SG_CAM_W - 24.0f) gx = h->x - side * ring;
            if (a->think == 1 && (sg_rand(g) % 3u) == 0u) a->orbit_side = (int8_t)-a->orbit_side;
            steer(a, gx, sg_clampf(gy, 6.0f, SG_DEPTH - 6.0f), speed * 0.6f, skates);
            face_toward(a, h->x);
            if (a->think == 2 && (sg_rand(g) % 40u) == 0u && adx > 90.0f) {
                sg_actor_set_state(a, SG_ST_TAUNT);
                sg_game_cue(g, SG_CUE_TAUNT, 0.5f, a->x);
                a->vx = a->vy = 0.0f;
            }
        }
        break;
    }
    }
    if (a->state == SG_ST_WALK || a->state == SG_ST_IDLE) separate(g, i);
}

/* ---- bosses ------------------------------------------------------------------ */

static void boss_enter(sg_game *g, sg_actor *a)
{
    float stop = g->cam_x + (float)SG_CAM_W - 96.0f;
    if (a->kind == SG_K_FLUFFINGTON) {
        if (a->z <= 0.0f && a->t > 10) {
            sg_actor_set_state(a, SG_ST_TAUNT);
            sg_game_cue(g, SG_CUE_TAUNT, 1.0f, a->x);
        }
        return;
    }
    a->face = -1;
    if (a->x > stop) {
        a->vx = -(a->kind == SG_K_DOOMBALL ? 110.0f : 70.0f);
        a->walk_phase += 70.0f * SG_DT * 0.09f;
    } else {
        a->vx = 0.0f;
        sg_actor_set_state(a, SG_ST_TAUNT);
        sg_game_cue(g, SG_CUE_BOSS_ROAR, 1.0f, a->x);
        g->shake += 4.0f;
    }
}

static unsigned pick(sg_game *g, const uint8_t *moves, unsigned n)
{
    return moves[sg_rand(g) % n];
}

void sg_ai_boss(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    const sg_enemy_def *d = sg_enemy_info(a->kind);
    float aggr = sg_diff_aggression(g);
    bool angry = a->hp * 2 < a->max_hp;
    float speed = d->speed * (angry ? 1.3f : 1.0f);
    int t;
    sg_actor *h;
    float dx, dy, adx, ady;

    if (a->state == SG_ST_ENTER) {
        boss_enter(g, a);
        return;
    }
    if (g->phase != SG_PHASE_PLAY) {
        a->vx = a->vy = 0.0f;
        return;
    }
    if (a->dizzy > 0) {
        /* seeing stars: the punish window */
        a->vx *= 0.8f;
        a->vy *= 0.8f;
        return;
    }
    t = pick_target(g, a);
    if (t < 0) {
        a->vx = a->vy = 0.0f;
        return;
    }
    h = &g->actors[t];
    dx = h->x - a->x;
    dy = h->y - a->y;
    adx = sg_absf(dx);
    ady = sg_absf(dy);
    if (angry && a->phase == 0) {
        a->phase = 1;
        sg_banner_show(g, "BOSS IS FURIOUS!", "", 90, 3);
        sg_game_cue(g, SG_CUE_BOSS_ROAR, 1.0f, a->x);
        sg_actor_set_state(a, SG_ST_TAUNT);
        a->invuln = 30;
        return;
    }
    if (a->cooldown > 0) {
        /* reposition between attacks */
        switch (a->kind) {
        case SG_K_SCRATCHMO: {
            /* every third breather he scoots to the far edge to spin records; otherwise he grooves nearby */
            if (a->pattern % 3 == 0) {
                float edge = a->x > h->x ? g->cam_x + (float)SG_CAM_W - 60.0f : g->cam_x + 60.0f;
                steer(a, edge, h->y, speed * 0.75f, true);
            } else {
                steer(a, h->x + (a->x < h->x ? -70.0f : 70.0f), h->y + 14.0f * sinf((float)a->t * 0.05f), speed * 0.5f, false);
            }
            break;
        }
        case SG_K_DOOMBALL:
            steer(a, a->x < g->cam_x + (float)SG_CAM_W * 0.5f ? g->cam_x + 80.0f : g->cam_x + (float)SG_CAM_W - 80.0f,
                  h->y, speed * 0.6f, false);
            break;
        default:
            steer(a, h->x + (a->x < h->x ? -60.0f : 60.0f), h->y, speed * 0.7f, false);
            break;
        }
        face_toward(a, h->x);
        return;
    }
    face_toward(a, h->x);
    a->pattern++;
    switch (a->kind) {
    case SG_K_CHAD:
        if (adx < 70.0f && ady < 12.0f) {
            sg_actor_start_move(g, a, SG_MV_B_SWING);
        } else if ((a->pattern % 3) == 0 || adx > 180.0f) {
            static const uint8_t far_moves[2] = {SG_MV_B_SHAKE, SG_MV_B_FLOP};
            sg_actor_start_move(g, a, pick(g, far_moves, 2));
            a->goal_x = h->x;
            a->goal_y = h->y;
        } else {
            steer(a, h->x + (a->x < h->x ? -50.0f : 50.0f), h->y, speed, false);
            a->pattern--;
            return;
        }
        a->cooldown = (int)((angry ? 50.0f : 80.0f) / aggr);
        break;
    case SG_K_SCRATCHMO:
        if ((a->pattern % 4) == 3 && sg_enemies_alive(g) < 3u) {
            sg_actor_start_move(g, a, SG_MV_B_SUMMON);
        } else if (ady < 10.0f && adx > 80.0f && (a->pattern & 1)) {
            sg_actor_start_move(g, a, SG_MV_B_SPIN_DASH);
        } else if (adx > 100.0f) {
            sg_actor_start_move(g, a, SG_MV_B_WAVES);
        } else {
            sg_actor_start_move(g, a, SG_MV_B_SPIN_DASH);
        }
        a->cooldown = (int)((angry ? 60.0f : 90.0f) / aggr);
        break;
    case SG_K_VACUUBOT:
        if (a->pattern % 4 == 0 && a->pattern > 0) {
            /* overheats: free hits */
            sg_actor_set_state(a, SG_ST_HURT);
            a->hitstun = 150;
            a->dizzy = 150;
            sg_banner_show(g, "OVERHEATED!", "HIT IT NOW!", 90, 3);
            sg_game_cue(g, SG_CUE_STEAM, 1.0f, a->x);
            return;
        }
        if (adx < 110.0f && ady < 14.0f) sg_actor_start_move(g, a, SG_MV_B_SLAM);
        else if (a->pattern & 1) sg_actor_start_move(g, a, SG_MV_B_SUCK);
        else sg_actor_start_move(g, a, SG_MV_B_SPIT);
        a->cooldown = (int)((angry ? 50.0f : 75.0f) / aggr);
        break;
    case SG_K_DOOMBALL:
        if ((a->pattern % 3) == 1) {
            sg_actor_start_move(g, a, SG_MV_B_ROLL);
            a->goal_y = h->y;
        } else if ((a->pattern % 3) == 2) {
            sg_actor_start_move(g, a, SG_MV_B_BOMBS);
        } else {
            sg_actor_start_move(g, a, SG_MV_B_LASER);
            a->goal_x = h->x;
            a->goal_y = h->y;
        }
        a->cooldown = (int)((angry ? 55.0f : 80.0f) / aggr);
        break;
    case SG_K_FLUFFINGTON:
        if (a->pattern % 5 == 4 && sg_enemies_alive(g) < 3u) {
            sg_actor_start_move(g, a, SG_MV_B_SUMMON);
        } else if (adx > 90.0f || (a->pattern % 3) == 0) {
            sg_actor_start_move(g, a, SG_MV_B_BLINK);
            a->target = t;
        } else if (adx < 44.0f && ady < 9.0f) {
            sg_actor_start_move(g, a, SG_MV_B_SCEPTER);
        } else if (a->pattern % 4 == 1) {
            sg_actor_start_move(g, a, SG_MV_B_BOMBS);
        } else {
            steer(a, h->x + (a->x < h->x ? -32.0f : 32.0f), h->y, speed, false);
            a->pattern--;
            return;
        }
        a->cooldown = (int)((angry ? 26.0f : 40.0f) / aggr);
        break;
    default:
        break;
    }
}

void sg_boss_move_event(sg_game *g, int i)
{
    sg_actor *a = &g->actors[i];
    sg_move_def m = sg_move_info(a, a->move);
    float f = (float)a->face;
    int k, s;
    int at = a->t - m.startup;   /* ticks into the active window */
    switch (a->move) {
    case SG_MV_B_FLOP:
        if (a->t == m.startup) {
            float dist = a->goal_x - a->x;
            a->vz = 380.0f;
            a->z = 0.5f;
            a->vx = dist / 0.78f;
            a->vy = (a->goal_y - a->y) / 0.78f;
            sg_game_cue(g, SG_CUE_JUMP, 1.0f, a->x);
        }
        if (a->t > m.startup && a->z <= 0.0f && a->vz <= 0.0f && a->cooldown >= 0 && a->multi_t == 0) {
            a->multi_t = 1;
            a->vx = a->vy = 0.0f;
            (void)sg_spawn_shot(g, SG_SHOT_SHOCK, 1, i, a->x, a->y, 0, 0, 0, 0);
            if (a->phase > 0) {
                (void)sg_spawn_shot(g, SG_SHOT_WAVE, 1, i, a->x + 30.0f, a->y, 0, 220.0f, 0, 0);
                (void)sg_spawn_shot(g, SG_SHOT_WAVE, 1, i, a->x - 30.0f, a->y, 0, -220.0f, 0, 0);
            }
            g->shake += g->reduced_motion ? 3.0f : 10.0f;
            sg_game_cue(g, SG_CUE_SLAM, 1.0f, a->x);
            sg_fx_bubble(g, a->x, a->y, 40.0f, 12, 0xffb06au);
            sg_fx_spawn(g, SG_FX_RING, a->x, a->y, 0, 0, 0, 80.0f, 20, 0xffffffu);
            a->t = m.startup + m.active;   /* into recovery */
        }
        if (a->t >= m.startup + m.active + m.recovery) {
            a->multi_t = 0;
            sg_actor_set_state(a, SG_ST_IDLE);
        }
        break;
    case SG_MV_B_SHAKE:
        if (a->t == m.startup) {
            float dist = a->goal_x - a->x, tt = 0.8f;
            s = sg_spawn_shot(g, SG_SHOT_SHAKE, 1, i, a->x + f * 20.0f, a->y, 50.0f, dist / tt, (a->goal_y - a->y) / tt,
                              0.5f * SG_GRAVITY * tt - 50.0f / tt);
            if (s >= 0) g->shots[s].damage = (uint8_t)(9.0f * sg_diff_damage(g));
        }
        break;
    case SG_MV_B_SPIN_DASH:
        if (at == m.active) {
            a->dizzy = 60;   /* spun himself silly */
            sg_fx_bubble(g, a->x, a->y, 70.0f, 15, 0xffe85eu);
        }
        break;
    case SG_MV_B_WAVES:
        if (at >= 0 && at < m.active && at % 20 == 0) {
            /* two lanes of four, alternating, so there is always a gap to step into */
            int odd = (a->pattern + at / 20) & 1;
            for (k = odd; k < 4; k += 2) {
                s = sg_spawn_shot(g, SG_SHOT_RING, 1, i, a->x + f * 20.0f, 10.0f + (float)k * 21.0f, 10.0f, f * 165.0f,
                                  0, 0);
                if (s >= 0) g->shots[s].damage = (uint8_t)(8.0f * sg_diff_damage(g));
            }
            sg_game_cue(g, SG_CUE_SCRATCH, 0.9f, a->x);
        }
        break;
    case SG_MV_B_SUMMON:
        if (a->t == m.startup) {
            for (k = 0; k < 2; ++k) {
                int e = sg_spawn_actor(g, a->kind == SG_K_FLUFFINGTON ? SG_K_GRUNT : SG_K_GRUNT,
                                       k ? g->cam_x - 30.0f : g->cam_x + (float)SG_CAM_W + 30.0f,
                                       10.0f + sg_randf(g) * (SG_DEPTH - 20.0f), a->kind == SG_K_SCRATCHMO ? 1u : 2u);
                if (e >= 0 && (sg_rand(g) % 3u) == 0u) g->actors[e].drop = SG_ITEM_PUFF + 1;
            }
            sg_fx_bubble(g, a->x, a->y, 80.0f, 10, 0xffffffu);
        }
        break;
    case SG_MV_B_SUCK:
        if (at >= 0 && at < m.active) {
            for (k = 0; k < SG_MAX_ACTORS; ++k) {
                sg_actor *v = &g->actors[k];
                float ddx;
                if (!v->used || v->team != 0 || !sg_actor_alive(v)) continue;
                ddx = (v->x - a->x) * f;
                if (ddx > 0.0f && ddx < 240.0f && sg_absf(v->y - a->y) < 40.0f && v->state != SG_ST_DOWN) {
                    v->x -= f * 70.0f * SG_DT;
                    v->y += sg_signf(a->y - v->y) * 14.0f * SG_DT;
                }
            }
            if (at % 4 == 0)
                sg_fx_spawn(g, SG_FX_DUST, a->x + f * (60.0f + sg_randf(g) * 160.0f), a->y + (sg_randf(g) - 0.5f) * 60.0f,
                            10.0f + sg_randf(g) * 30.0f, -f * 220.0f, 0, 4.0f, 22, 0);
        }
        break;
    case SG_MV_B_SPIT:
        if (at >= 0 && at < m.active && at % 10 == 0) {
            int t = sg_nearest_hero(g, a->x, a->y, NULL);
            float tx = t >= 0 ? g->actors[t].x : a->x + f * 100.0f, ty = t >= 0 ? g->actors[t].y : a->y;
            float tt = 0.7f;
            tx += (sg_randf(g) - 0.5f) * 50.0f;
            s = sg_spawn_shot(g, SG_SHOT_DEBRIS, 1, i, a->x + f * 30.0f, a->y, 40.0f, (tx - a->x) / tt, (ty - a->y) / tt,
                              0.5f * SG_GRAVITY * tt - 40.0f / tt);
            if (s >= 0) g->shots[s].damage = (uint8_t)(9.0f * sg_diff_damage(g));
        }
        break;
    case SG_MV_B_ROLL:
        if (a->t < m.startup) {
            a->vx = -f * 30.0f;   /* wind back */
            a->vy = (a->goal_y - a->y) * 2.0f;
        }
        if (at == 0) {
            g->shake += 3.0f;
            sg_game_cue(g, SG_CUE_ROLL, 1.0f, a->x);
        }
        if (at >= 0 && at < m.active) {
            a->vy = 0.0f;
            if ((f > 0.0f && a->x > g->cam_x + (float)SG_CAM_W - 50.0f) || (f < 0.0f && a->x < g->cam_x + 50.0f)) {
                a->face = (int8_t)-a->face;
                a->t = m.startup + m.active;   /* crash into the wall: recovery */
                g->shake += g->reduced_motion ? 2.0f : 8.0f;
                sg_game_cue(g, SG_CUE_SLAM, 1.0f, a->x);
                a->dizzy = 80;
            }
        }
        break;
    case SG_MV_B_BOMBS:
        if (at >= 0 && at < m.active && at % (a->kind == SG_K_FLUFFINGTON ? 20 : 16) == 0) {
            int t = sg_nearest_hero(g, a->x, a->y, NULL);
            float tx = t >= 0 ? g->actors[t].x : a->x, ty = t >= 0 ? g->actors[t].y : a->y;
            tx += (sg_randf(g) - 0.5f) * 90.0f;
            ty = sg_clampf(ty + (sg_randf(g) - 0.5f) * 40.0f, 6.0f, SG_DEPTH - 6.0f);
            s = sg_spawn_shot(g, SG_SHOT_BOMB, 1, i, tx, ty, 240.0f, 0, 0, -40.0f);
            (void)s;
            sg_game_cue(g, SG_CUE_BOMB_FALL, 0.6f, tx);
        }
        break;
    case SG_MV_B_LASER:
        if (a->t == m.startup / 2) {
            s = sg_spawn_shot(g, SG_SHOT_LASER, 1, i, a->goal_x, a->goal_y, 0, 0, 0, 0);
            if (s >= 0) g->shots[s].damage = (uint8_t)(4.0f * sg_diff_damage(g) + 0.5f);
        }
        /* the beam creeps after its target */
        for (k = 0; k < SG_MAX_SHOTS; ++k) {
            sg_shot *sh = &g->shots[k];
            int t;
            if (!sh->used || sh->kind != SG_SHOT_LASER || sh->owner != i) continue;
            t = sg_nearest_hero(g, sh->x, sh->y, NULL);
            if (t >= 0) {
                sh->vx = sg_clampf((g->actors[t].x - sh->x) * 2.0f, -70.0f, 70.0f);
                sh->vy = sg_clampf((g->actors[t].y - sh->y) * 2.0f, -30.0f, 30.0f);
            }
        }
        break;
    case SG_MV_B_BLINK:
        if (a->t == m.startup) {
            int t = a->target >= 0 ? a->target : sg_nearest_hero(g, a->x, a->y, NULL);
            sg_fx_spawn(g, SG_FX_RING, a->x, a->y, 20.0f, 0, 0, 30.0f, 14, 0xe7a94bu);
            if (t >= 0) {
                sg_actor *h = &g->actors[t];
                float nx = h->x - (float)h->face * 34.0f;
                nx = sg_clampf(nx, g->cam_x + 20.0f, g->cam_x + (float)SG_CAM_W - 20.0f);
                a->x = nx;
                a->y = h->y;
                face_toward(a, h->x);
            }
            sg_fx_spawn(g, SG_FX_RING, a->x, a->y, 20.0f, 0, 0, 30.0f, 14, 0xe7a94bu);
            sg_fx_bubble(g, a->x, a->y, 60.0f, 14, 0xffe08au);
        }
        if (a->t >= m.startup + m.active + m.recovery) {
            sg_actor_set_state(a, SG_ST_IDLE);
            sg_actor_start_move(g, a, SG_MV_B_SCEPTER);
            a->cooldown = 10;
        }
        break;
    case SG_MV_B_SCEPTER:
        if (a->t == m.startup + m.active + m.recovery - 1 && a->pattern % 2 == 0 && a->multi_t == 0) {
            a->multi_t = 1;
            sg_actor_start_move(g, a, SG_MV_B_SCEPTER);   /* double tap */
            a->multi_t = 1;
            a->pattern++;
        }
        break;
    default:
        break;
    }
}

/* ---- robot hero -------------------------------------------------------------- */

void sg_bot_init(sg_bot *bot, uint32_t seed, float skill)
{
    memset(bot, 0, sizeof(*bot));
    bot->rng = seed ? seed : 1u;
    bot->target = -1;
    bot->skill = skill;
}

static uint32_t bot_rand(sg_bot *b)
{
    uint32_t x = b->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    b->rng = x;
    return x;
}

static float bot_randf(sg_bot *b)
{
    return (float)(bot_rand(b) >> 8) / 16777216.0f;
}

static bool danger_in_lane(const sg_game *g, const sg_actor *me, float *away)
{
    int i;
    for (i = 0; i < SG_MAX_SHOTS; ++i) {
        const sg_shot *s = &g->shots[i];
        float ahead;
        if (!s->used || s->team == 0) continue;
        if (s->kind == SG_SHOT_PUDDLE) continue;
        if (s->kind == SG_SHOT_BOMB || s->kind == SG_SHOT_BALL || s->kind == SG_SHOT_LASER || s->kind == SG_SHOT_STEAM) {
            if (sg_absf(s->x - me->x) < 40.0f && sg_absf(s->y - me->y) < 26.0f) {
                *away = me->y > s->y ? 1.0f : -1.0f;
                if (me->y > SG_DEPTH - 16.0f) *away = -1.0f;
                if (me->y < 16.0f) *away = 1.0f;
                return true;
            }
            continue;
        }
        if (sg_absf(s->y - me->y) > s->dy + 10.0f) continue;
        ahead = (me->x - s->x) * sg_signf(s->vx);
        if (s->kind == SG_SHOT_RING && ahead > 0.0f && ahead < 46.0f) {
            *away = 0.0f;   /* low rings: hop over */
            return true;
        }
        if (ahead > -10.0f && ahead < 260.0f) {
            *away = me->y > SG_DEPTH * 0.5f ? -1.0f : 1.0f;
            return true;
        }
    }
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        const sg_actor *a = &g->actors[i];
        sg_move_def m;
        if (!a->used || a->team != 1 || a->state != SG_ST_ATTACK) continue;
        if (!sg_enemy_info(a->kind)->boss && a->move != SG_MV_E_CHARGE) continue;
        m = sg_move_info(a, a->move);
        if (a->move == SG_MV_B_ROLL || a->move == SG_MV_E_CHARGE) {
            /* rolling and dashing attackers: stay out of their lane until they stop */
            if (a->t > m.startup + m.active) continue;
        } else if (a->t > m.startup + 4) {
            continue;
        }
        if (sg_absf(a->y - me->y) < 26.0f && sg_absf(a->x - me->x) < 260.0f) {
            *away = me->y > a->y ? 1.0f : -1.0f;
            if (me->y > SG_DEPTH - 14.0f) *away = -1.0f;
            if (me->y < 14.0f) *away = 1.0f;
            return true;
        }
    }
    return false;
}

void sg_bot_pad(sg_bot *b, const sg_game *g, unsigned player, sg_pad *pad)
{
    const sg_player *p = &g->players[player];
    const sg_actor *me;
    int i, best = -1, near_count = 0;
    float bd = 1e9f, gx, gy, away = 0.0f;
    bool pulse;
    memset(pad, 0, sizeof(*pad));
    if (!p->joined) return;
    pulse = (g->tick % 6u) < 3u;
    if (g->phase == SG_PHASE_CONTINUE || (p->out && g->phase == SG_PHASE_PLAY)) {
        pad->attack = pulse;
        return;
    }
    if (p->actor < 0 || g->phase != SG_PHASE_PLAY) return;
    me = &g->actors[p->actor];
    if (!sg_actor_alive(me)) return;
    if (me->state == SG_ST_GRAB) {
        pad->attack = pulse;
        pad->right = me->face > 0 && (bot_rand(b) % 4u) == 0u;
        pad->left = me->face < 0 && (bot_rand(b) % 4u) == 0u;
        return;
    }
    if (b->think > 0) {
        b->think--;
        *pad = b->last;
        pad->attack = pad->attack && pulse;
        return;
    }
    /* pick a target: nearest enemy, preferring ones in our lane */
    for (i = 0; i < SG_MAX_ACTORS; ++i) {
        const sg_actor *a = &g->actors[i];
        float d;
        if (!a->used || a->team != 1 || !sg_actor_alive(a)) continue;
        if (a->x < g->cam_x - 10.0f || a->x > g->cam_x + (float)SG_CAM_W + 10.0f) continue;
        d = sg_absf(a->x - me->x) + sg_absf(a->y - me->y) * 2.5f;
        if (sg_is_flier(a) && a->z > 30.0f) d += 140.0f;
        if (d < 70.0f) near_count++;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    /* food when hurt */
    if (me->hp < 55) {
        for (i = 0; i < SG_MAX_ITEMS; ++i) {
            const sg_item *it = &g->items[i];
            if (it->used && it->kind <= SG_ITEM_GOLDEN && sg_absf(it->x - me->x) < 260.0f) {
                gx = it->x;
                gy = it->y;
                pad->right = gx > me->x + 4.0f;
                pad->left = gx < me->x - 4.0f;
                pad->down = gy > me->y + 3.0f;
                pad->up = gy < me->y - 3.0f;
                b->last = *pad;
                return;
            }
        }
    }
    if (danger_in_lane(g, me, &away) && bot_randf(b) < 0.55f + 0.45f * b->skill) {
        if (away == 0.0f) {
            pad->jump = me->z <= 0.0f;
            b->last = *pad;
            b->last.jump = false;
            b->think = 10;
            return;
        }
        pad->down = away > 0.0f;
        pad->up = away < 0.0f;
        b->last = *pad;
        b->think = 6;
        return;
    }
    if (best < 0) {
        /* nothing to hit: break props, then head right */
        for (i = 0; i < SG_MAX_PROPS; ++i) {
            const sg_prop *pr = &g->props[i];
            if (pr->used && !pr->broken && pr->x > g->cam_x && pr->x < g->cam_x + (float)SG_CAM_W) {
                gx = pr->x - 24.0f;
                gy = pr->y;
                pad->right = gx > me->x + 4.0f;
                pad->left = gx < me->x - 4.0f;
                pad->down = gy > me->y + 3.0f;
                pad->up = gy < me->y - 3.0f;
                if (sg_absf(gx - me->x) < 8.0f && sg_absf(gy - me->y) < 6.0f) {
                    pad->right = me->face < 0;
                    pad->attack = pulse;
                }
                b->last = *pad;
                return;
            }
        }
        if (!g->locked || g->go_t > 0) pad->right = true;
        b->last = *pad;
        return;
    }
    {
        const sg_actor *t = &g->actors[best];
        float side = me->x < t->x ? -1.0f : 1.0f;
        float reach = 26.0f * sg_hero_info(me->hero)->reach + sg_actor_width(t);
        float dx, dy;
        bool boss = sg_enemy_info(t->kind)->boss;
        if (boss && t->state == SG_ST_ATTACK) reach += 40.0f;   /* hang back while it swings */
        gx = t->x + side * (reach - 4.0f);
        if (gx < g->cam_x + 16.0f || gx > g->cam_x + (float)SG_CAM_W - 16.0f) gx = t->x - side * (reach - 4.0f);
        gy = t->y;
        dx = gx - me->x;
        dy = gy - me->y;
        pad->right = dx > 4.0f;
        pad->left = dx < -4.0f;
        pad->down = dy > 2.5f;
        pad->up = dy < -2.5f;
        if (sg_absf(t->x - me->x) < reach + 6.0f && sg_absf(t->y - me->y) < 7.0f &&
            sg_absf(t->z - me->z) < 40.0f) {
            bool facing = (t->x - me->x) * (float)me->face > 0.0f;
            if (!facing) {
                pad->right = t->x > me->x;
                pad->left = t->x < me->x;
            } else {
                pad->left = pad->right = false;
                pad->attack = pulse;
            }
            if (near_count >= 3 && p->meter >= 1.0f && bot_randf(b) < 0.05f + 0.1f * b->skill) pad->special = true;
        } else if (sg_absf(t->x - me->x) < 80.0f && sg_absf(t->x - me->x) > 50.0f && sg_absf(t->y - me->y) < 6.0f &&
                   bot_randf(b) < 0.02f * b->skill) {
            pad->jump = true;
            pad->attack = false;
        }
        if (boss && p->meter >= 1.0f && sg_absf(t->x - me->x) < 70.0f && sg_absf(t->y - me->y) < 12.0f &&
            bot_randf(b) < 0.02f)
            pad->special = true;
    }
    b->last = *pad;
    b->think = (int)(bot_randf(b) * (1.0f - b->skill) * 10.0f);
}
