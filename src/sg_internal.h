#ifndef SG_INTERNAL_H
#define SG_INTERNAL_H

/* Functions shared between game.c, combat.c and ai.c only. */

#include "sg_game.h"

#define SG_GRAVITY 980.0f
#define SG_JUMP_VZ 300.0f
#define SG_PROP_BIT 40

static inline float sg_absf(float v) { return v < 0.0f ? -v : v; }
static inline float sg_clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float sg_signf(float v) { return v < 0.0f ? -1.0f : 1.0f; }

void sg_update_actor(sg_game *g, int index);
void sg_update_shots(sg_game *g);
void sg_update_hazards(sg_game *g);
void sg_on_ko(sg_game *g, int victim);
void sg_add_score(sg_game *g, int player, uint32_t points);
void sg_add_meter(sg_game *g, int player, float amount);
void sg_hero_ko(sg_game *g, int index);
float sg_diff_damage(const sg_game *g);
float sg_diff_hp(const sg_game *g);
float sg_diff_aggression(const sg_game *g);
int sg_nearest_hero(const sg_game *g, float x, float y, float *dist);
void sg_release_token(sg_game *g, sg_actor *a);
bool sg_take_token(sg_game *g, sg_actor *a);
void sg_kill_all_enemies(sg_game *g);
/* Starts a hero move, spending meter or health for specials. */
void sg_hero_special(sg_game *g, int index);
bool sg_is_flier(const sg_actor *a);
void sg_boss_move_event(sg_game *g, int index);

#endif
