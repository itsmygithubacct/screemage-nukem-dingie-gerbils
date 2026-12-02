#ifndef SG_GAME_H
#define SG_GAME_H

/*
 * The simulation: heroes, the Fuzz Brigade, bosses, projectiles, pickups,
 * breakables, stage scripting and scoring. Pure and deterministic: no I/O,
 * no wall clock. Advanced at SG_TICK_HZ by sg_game_tick with one sg_pad per
 * player. Front ends read state to draw it and drain sound cues.
 *
 * Space: x runs along the stage (world units), y is depth into the floor
 * (0 = back edge, SG_DEPTH = front edge) and z is height above the floor.
 * The camera shows SG_CAM_W units of x; world screen y = SG_FLOOR_Y + y * SG_DEPTH_SQUASH - z.
 */

#include <stdbool.h>
#include <stdint.h>

#define SG_TICK_HZ 60
#define SG_DT (1.0f / (float)SG_TICK_HZ)
#define SG_VIEW_W 480          /* logical screen (menus, HUD) */
#define SG_VIEW_H 270
#define SG_CAM_W 320           /* world units the camera shows */
#define SG_CAM_H 180
#define SG_WORLD_ZOOM 1.5f     /* SG_VIEW_W / SG_CAM_W */
#define SG_FLOOR_Y 104.0f      /* world screen y of the back edge of the floor */
#define SG_DEPTH_SQUASH 0.8f   /* depth units drawn per screen unit */
#define SG_DEPTH 84.0f

#define SG_MAX_PLAYERS 2
#define SG_MAX_ACTORS 40
#define SG_MAX_SHOTS 40
#define SG_MAX_ITEMS 24
#define SG_MAX_PROPS 16
#define SG_MAX_FX 192
#define SG_MAX_CUES 64
#define SG_MAX_BANNERS 4

typedef enum sg_hero {
    SG_HERO_WEDGE = 0,
    SG_HERO_MABEL,
    SG_HERO_DOODLE,
    SG_HERO_CRUMBS,
    SG_HERO_COUNT
} sg_hero;

typedef enum sg_kind {
    SG_K_HERO = 0,
    SG_K_GRUNT,      /* grey tracksuit weasel: walks up and punches */
    SG_K_SLINGER,    /* orange: keeps away and throws rubber darts */
    SG_K_BRUISER,    /* big red: charges with armour */
    SG_K_HOPPER,     /* purple: flying kicks, flips away */
    SG_K_SHIELD,     /* blue: blocks with a trash-can lid */
    SG_K_MOPBOT,     /* cleaning robot: spins, explodes when wrecked */
    SG_K_PIGEON,     /* drone pigeon: circles high and dives */
    SG_K_CHAD,       /* boss 1 */
    SG_K_SCRATCHMO,  /* boss 2 */
    SG_K_VACUUBOT,   /* boss 3 */
    SG_K_DOOMBALL,   /* boss 4, phase 1 */
    SG_K_FLUFFINGTON,/* boss 4, phase 2 */
    SG_K_COUNT
} sg_kind;

typedef enum sg_state {
    SG_ST_IDLE = 0,
    SG_ST_WALK,
    SG_ST_RUN,
    SG_ST_JUMP,       /* airborne by choice */
    SG_ST_ATTACK,     /* performing move (ground or air) */
    SG_ST_HURT,       /* hitstun on the ground */
    SG_ST_LAUNCH,     /* knocked into the air */
    SG_ST_DOWN,       /* lying on the floor */
    SG_ST_GETUP,
    SG_ST_GRAB,       /* holding a victim */
    SG_ST_GRABBED,
    SG_ST_THROWN,     /* flying as a thrown body (hits others) */
    SG_ST_BLOCK,
    SG_ST_DEAD,       /* KO'd, blinking out */
    SG_ST_ENTER,      /* scripted entrance (drop-in, boss intro) */
    SG_ST_TAUNT,
    SG_ST_COUNT
} sg_state;

typedef enum sg_move {
    SG_MV_NONE = 0,
    /* hero chains (per-hero data scales them) */
    SG_MV_JAB1,
    SG_MV_JAB2,
    SG_MV_JAB3,
    SG_MV_FINISH,
    SG_MV_JUMP_ATK,
    SG_MV_DASH_ATK,
    SG_MV_BACK_ATK,
    SG_MV_KNEE,
    SG_MV_THROW_F,
    SG_MV_THROW_B,
    SG_MV_SPECIAL,
    SG_MV_AIR_SPECIAL,
    /* enemies */
    SG_MV_E_PUNCH,
    SG_MV_E_THROW_DART,
    SG_MV_E_CHARGE,
    SG_MV_E_FLYKICK,
    SG_MV_E_LID_BASH,
    SG_MV_E_MOP_SPIN,
    SG_MV_E_DIVE,
    /* bosses */
    SG_MV_B_SWING,      /* chad barbell swing */
    SG_MV_B_FLOP,       /* chad belly flop (jump + land shockwave) */
    SG_MV_B_SHAKE,      /* chad protein shake toss */
    SG_MV_B_WAVES,      /* scratchmo sound rings */
    SG_MV_B_SPIN_DASH,  /* scratchmo turntable dash */
    SG_MV_B_SUMMON,     /* call backup */
    SG_MV_B_SUCK,       /* vacuubot suction */
    SG_MV_B_SPIT,       /* vacuubot debris */
    SG_MV_B_SLAM,       /* hose slam */
    SG_MV_B_ROLL,       /* doom ball roll across */
    SG_MV_B_BOMBS,      /* bomb drop */
    SG_MV_B_LASER,      /* eye laser sweep */
    SG_MV_B_SCEPTER,    /* fluffington scepter combo */
    SG_MV_B_BLINK,      /* fluffington teleport */
    SG_MV_COUNT
} sg_move;

typedef enum sg_knock { SG_KNOCK_STAGGER = 0, SG_KNOCK_LAUNCH, SG_KNOCK_DOWN } sg_knock;

/* Frame data for one attack. Hitbox is relative to the attacker, mirrored
 * by facing: x from ox to ox+w in front, z from oz to oz+h, depth +-dy. */
typedef struct sg_move_def {
    uint8_t startup, active, recovery;
    uint8_t cancel_at;        /* tick from which the next chain input is taken */
    float ox, w, oz, h, dy;
    uint8_t damage;
    uint8_t knock;            /* sg_knock */
    float push, lift;         /* knockback x and z velocity */
    uint8_t hitstop;
    uint8_t cue;              /* swing cue */
    uint8_t hit_cue;
    float lunge;              /* forward velocity during startup/active */
    uint8_t multi;            /* rehit interval in ticks (0 = once per target) */
    uint8_t breaks_guard;
} sg_move_def;

typedef struct sg_hero_def {
    const char *name;
    const char *title;        /* "The Captain" */
    const char *weapon;
    const char *special;
    const char *quote;
    uint32_t color, color_dark, fur, fur_dark;
    float speed;              /* walk speed, units/s */
    float reach;              /* chain hitbox scale */
    float power;              /* damage scale */
    float throw_power;
    uint8_t stat_power, stat_speed, stat_reach, stat_grip;   /* 1..5 for select screen */
} sg_hero_def;

typedef struct sg_enemy_def {
    const char *name;
    int hp;
    float speed;
    float w, h;               /* hurtbox half width, height */
    float weight;             /* knockback scale (0..1) */
    uint32_t score;
    uint32_t color, color_dark;
    bool boss;
    bool grabbable;
} sg_enemy_def;

typedef struct sg_actor {
    bool used;
    uint8_t team;             /* 0 heroes, 1 enemies */
    uint8_t kind;             /* sg_kind */
    uint8_t hero;             /* sg_hero when kind == SG_K_HERO */
    int8_t player;            /* owning player, or -1 */
    uint8_t variant;          /* 0 normal, 1 skates, 2 elite */
    uint8_t state;            /* sg_state */
    uint8_t move;             /* sg_move while attacking */
    uint8_t chain;            /* hero chain step (0..3) */
    int8_t face;              /* +1 right, -1 left */
    float x, y, z, vx, vy, vz;
    int hp, max_hp;
    int t;                    /* ticks in state */
    int hitstun;
    int invuln;
    int hitstop;
    int flash;                /* white hit flash ticks */
    int armor;                /* hits absorbed without flinch */
    int juggle;               /* hits taken in the air */
    int grab;                 /* actor index held / holding, -1 */
    int grab_hits;
    int down_hits;            /* combo hits since last knockdown */
    uint64_t hit_mask;        /* actors 0..39 and props 40..55 hit by this move */
    int multi_t;
    bool buffered_next;
    int throw_dir;
    int thrower;              /* who threw this body */
    float anim;               /* free-running animation clock (s) */
    float walk_phase;
    /* AI */
    int target;
    int think;
    bool token;
    int8_t orbit_side;
    float goal_x, goal_y;
    int cooldown;
    int phase;                /* boss phase */
    int pattern;
    int stun_meter;
    int last_hit_by;          /* player index or -1 */
    int dizzy;                /* boss/enemy stars */
    uint8_t drop;             /* item to drop on KO */
} sg_actor;

typedef enum sg_shot_kind {
    SG_SHOT_DART = 0,     /* slinger rubber dart */
    SG_SHOT_PUCK,         /* wedge special */
    SG_SHOT_WAVE,         /* mabel ground pound ripple */
    SG_SHOT_SHAKE,        /* chad protein shake (arcs, leaves a puddle) */
    SG_SHOT_PUDDLE,       /* slippery puddle (slows) */
    SG_SHOT_RING,         /* scratchmo sound ring travelling a lane */
    SG_SHOT_DEBRIS,       /* vacuubot spit */
    SG_SHOT_BOMB,         /* doom ball bomb */
    SG_SHOT_BLAST,        /* explosion area */
    SG_SHOT_LASER,        /* laser beam segment */
    SG_SHOT_CART,         /* runaway shopping cart (hazard) */
    SG_SHOT_BARREL,       /* rolling glow-soda barrel (hazard) */
    SG_SHOT_STEAM,        /* steam vent column (hazard) */
    SG_SHOT_BALL,         /* falling mirror ball (hazard) */
    SG_SHOT_SHOCK,        /* landing shockwave (chad flop) */
    SG_SHOT_KIND_COUNT
} sg_shot_kind;

typedef struct sg_shot {
    bool used;
    uint8_t kind;
    uint8_t team;             /* 0 hurts enemies, 1 hurts heroes, 2 hurts everyone */
    int owner;                /* actor index or -1 */
    float x, y, z, vx, vy, vz;
    float w, h, dy;           /* half width, height, depth half range */
    int life, t;
    int warn;                 /* ticks of warning before it becomes live */
    uint8_t damage;
    uint8_t knock;
    uint64_t hit_mask;
    float spin;
} sg_shot;

typedef enum sg_item_kind {
    SG_ITEM_PUFF = 0,     /* cheese puff: +25 hp */
    SG_ITEM_BAG,          /* bag of puffs: +60 hp */
    SG_ITEM_GOLDEN,       /* golden puff: full hp + full meter */
    SG_ITEM_SODA,         /* glow soda can: +1 meter segment */
    SG_ITEM_TROPHY,       /* bowling trophy: 2500 points */
    SG_ITEM_PLUSH,        /* gerbil plush: extra life */
    SG_ITEM_KIND_COUNT
} sg_item_kind;

typedef struct sg_item {
    bool used;
    uint8_t kind;
    float x, y, z, vz;
    int t;
} sg_item;

typedef enum sg_prop_kind {
    SG_PROP_TRASH = 0,
    SG_PROP_VENDING,
    SG_PROP_CRATE,
    SG_PROP_SPEAKER,
    SG_PROP_BARREL,
    SG_PROP_KIND_COUNT
} sg_prop_kind;

typedef struct sg_prop {
    bool used;
    uint8_t kind;
    float x, y;
    int hp;
    int flash;
    uint8_t drop;             /* sg_item_kind + 1, 0 none */
    bool broken;
    int t;
} sg_prop;

typedef enum sg_fx_kind {
    SG_FX_SPARK = 0,      /* hit star burst */
    SG_FX_BUBBLE,         /* comic word bubble (text id) */
    SG_FX_DUST,
    SG_FX_STAR,           /* small spinning star */
    SG_FX_SCORE,          /* floating number */
    SG_FX_RING,           /* expanding ring */
    SG_FX_SMOKE,
    SG_FX_DEBRIS,         /* chunks of broken props */
    SG_FX_GLOW,           /* green glow motes */
    SG_FX_AFTERIMAGE,     /* dash ghost of an actor */
    SG_FX_TEXT,           /* small floating text (YUM!, 1UP!) */
    SG_FX_KIND_COUNT
} sg_fx_kind;

typedef struct sg_fx {
    bool used;
    uint8_t kind;
    uint8_t text;             /* bubble word index */
    float x, y, z, vx, vy, vz;
    float size, spin;
    int t, life;
    uint32_t color;
    int value;
    int8_t face;
    uint8_t a, b;             /* afterimage hero/kind, state */
} sg_fx;

typedef enum sg_cue {
    SG_CUE_WHOOSH = 0,
    SG_CUE_WHOOSH_BIG,
    SG_CUE_HIT_LIGHT,
    SG_CUE_HIT_HEAVY,
    SG_CUE_STICK,
    SG_CUE_HAMMER,
    SG_CUE_YOYO,
    SG_CUE_BONK,
    SG_CUE_CLANG,
    SG_CUE_JUMP,
    SG_CUE_LAND,
    SG_CUE_DASH,
    SG_CUE_GRAB,
    SG_CUE_THROW,
    SG_CUE_SLAM,
    SG_CUE_ENEMY_KO,
    SG_CUE_ENEMY_HURT,
    SG_CUE_HERO_HURT,
    SG_CUE_HERO_KO,
    SG_CUE_SPECIAL,
    SG_CUE_PUCK,
    SG_CUE_POUND,
    SG_CUE_SPIN,
    SG_CUE_ROLL,
    SG_CUE_EXPLODE,
    SG_CUE_PICKUP,
    SG_CUE_EXTEND,
    SG_CUE_BREAK,
    SG_CUE_GLASS,
    SG_CUE_DART,
    SG_CUE_CART,
    SG_CUE_ALARM,
    SG_CUE_STEAM,
    SG_CUE_BOSS_ROAR,
    SG_CUE_BOSS_INTRO,
    SG_CUE_GO,
    SG_CUE_STAGE_CLEAR,
    SG_CUE_GAME_OVER,
    SG_CUE_CONTINUE,
    SG_CUE_MENU_MOVE,
    SG_CUE_MENU_SELECT,
    SG_CUE_MENU_BACK,
    SG_CUE_START,
    SG_CUE_SCRATCH,
    SG_CUE_VACUUM,
    SG_CUE_LASER,
    SG_CUE_BOMB_FALL,
    SG_CUE_TAUNT,
    SG_CUE_COMBO,
    SG_CUE_SPLASH,
    SG_CUE_COUNT
} sg_cue;

typedef struct sg_cue_event {
    uint8_t cue;
    float gain;
    float pan;                /* -1 left .. 1 right */
} sg_cue_event;

/* One player's controls for one tick. */
typedef struct sg_pad {
    bool left, right, up, down;
    bool attack, jump, special;
} sg_pad;

typedef enum sg_mode { SG_MODE_STORY = 0, SG_MODE_HORDE } sg_mode;
typedef enum sg_difficulty { SG_DIFF_EASY = 0, SG_DIFF_NORMAL, SG_DIFF_HARD, SG_DIFF_GNARLY, SG_DIFF_COUNT } sg_difficulty;

typedef enum sg_phase {
    SG_PHASE_INTRO = 0,   /* stage title card, heroes walk in */
    SG_PHASE_PLAY,
    SG_PHASE_BOSS_INTRO,  /* boss name banner, action frozen */
    SG_PHASE_CLEAR,       /* stage clear tally */
    SG_PHASE_CONTINUE,    /* everyone out: continue countdown */
    SG_PHASE_GAMEOVER,
    SG_PHASE_VICTORY,     /* final boss beaten */
    SG_PHASE_DONE         /* app should move on */
} sg_phase;

typedef struct sg_player {
    bool joined;
    bool out;                 /* no lives left (may continue) */
    uint8_t hero;
    int lives;
    uint32_t score;
    uint32_t next_extend;
    int actor;                /* actor slot or -1 */
    int respawn;              /* ticks until drop-in */
    sg_pad pad, prev;
    int buf_attack, buf_jump, buf_special;
    int tap_dir, tap_t;       /* double-tap dash detection */
    bool running;
    float meter;              /* 0..3 nukem segments */
    int combo, combo_t, best_combo;
    int continues_used;
    int foe;                  /* enemy last hit, for the HUD bar */
    int foe_t;
    /* stats */
    unsigned kos, hits, deaths, throws, specials, food, damage_taken;
} sg_player;

typedef struct sg_banner {
    char top[40];
    char bottom[64];
    int t, life;
    uint8_t style;            /* 0 plain, 1 boss, 2 GO, 3 combo */
} sg_banner;

typedef struct sg_stats {
    unsigned kos, hits, throws, specials, deaths, continues;
    unsigned stages_cleared, bosses_beaten, waves;
    unsigned food, props_broken, hazard_hits, max_combo;
    unsigned ticks;
} sg_stats;

typedef struct sg_game {
    uint32_t rng;
    uint64_t tick;
    uint8_t mode;             /* sg_mode */
    uint8_t difficulty;       /* sg_difficulty */
    uint8_t stage;            /* 0..3 */
    uint8_t phase;            /* sg_phase */
    int phase_t;
    int start_lives;

    sg_player players[SG_MAX_PLAYERS];
    sg_actor actors[SG_MAX_ACTORS];
    sg_shot shots[SG_MAX_SHOTS];
    sg_item items[SG_MAX_ITEMS];
    sg_prop props[SG_MAX_PROPS];
    sg_fx fx[SG_MAX_FX];
    unsigned fx_next;

    /* camera and scripting */
    float cam_x;              /* left edge of the view */
    float cam_limit;          /* the camera may not pass this (lock) */
    float stage_len;
    int segment;              /* next lock segment index */
    bool locked;              /* fighting a wave group */
    int wave;                 /* wave within segment */
    int wave_t;
    int spawn_queue;          /* spawns left in this wave */
    int spawn_t;
    int go_t;                 /* GO arrow ticks */
    int hazard_t;             /* set-piece timer */
    int hazard_count;
    bool boss_spawned;
    int boss;                 /* boss actor slot or -1 */
    int boss_hp_shown;
    int elevator;             /* stage 4 elevator ride ticks */
    float elevator_y;
    int horde_wave;
    int clear_t;
    unsigned tokens_out;

    /* juice */
    float shake;
    float flash;
    uint32_t flash_color;
    int slowmo;               /* ticks of half-speed */
    int freeze;               /* global hitstop for big moments */

    sg_banner banners[SG_MAX_BANNERS];
    sg_cue_event cues[SG_MAX_CUES];
    unsigned cue_head, cue_count;

    sg_stats stats;
    bool reduced_motion;
    bool demo;                /* attract demo: no score saving */
} sg_game;

typedef struct sg_game_options {
    uint8_t mode, difficulty, stage;
    uint8_t players;          /* 1 or 2 */
    uint8_t heroes[SG_MAX_PLAYERS];
    int lives;                /* 0 = by difficulty */
    uint32_t seed;
    bool reduced_motion;
    bool demo;
} sg_game_options;

/* ---- data (src/data.c) ---- */
const sg_hero_def *sg_hero_info(unsigned hero);
const sg_enemy_def *sg_enemy_info(unsigned kind);
/* Frame data for a move as performed by actor a (hero moves are scaled). */
sg_move_def sg_move_info(const sg_actor *a, unsigned move);
const char *sg_stage_name(unsigned stage);
const char *sg_stage_subtitle(unsigned stage);
const char *sg_boss_name(unsigned stage);
const char *sg_boss_quote(unsigned stage);
const char *sg_difficulty_name(unsigned difficulty);
unsigned sg_stage_count(void);

/* Stage scripts. */
typedef struct sg_spawn {
    uint8_t kind;
    uint8_t variant;
    int8_t side;              /* -1 left, 1 right, 0 back/drop-in */
    uint8_t count;
} sg_spawn;

typedef struct sg_wave_def {
    sg_spawn spawns[4];
} sg_wave_def;

typedef struct sg_segment_def {
    float lock_x;             /* camera left edge while locked */
    uint8_t wave_count;
    sg_wave_def waves[4];
    uint8_t hazard;           /* sg_hazard active while locked */
} sg_segment_def;

typedef enum sg_hazard {
    SG_HAZ_NONE = 0,
    SG_HAZ_CARTS,
    SG_HAZ_BALLS,
    SG_HAZ_BARRELS,
    SG_HAZ_STEAM,
    SG_HAZ_CONVEYOR,
    SG_HAZ_ELEVATOR
} sg_hazard;

typedef struct sg_prop_place {
    uint8_t kind;
    float x, y;
    uint8_t drop;             /* sg_item_kind + 1 */
} sg_prop_place;

typedef struct sg_stage_def {
    float length;
    uint8_t segment_count;
    const sg_segment_def *segments;
    uint8_t prop_count;
    const sg_prop_place *props;
    uint8_t boss;             /* sg_kind */
    float conveyor_x0, conveyor_x1, conveyor_speed;
} sg_stage_def;

const sg_stage_def *sg_stage_info(unsigned stage);

/* ---- game (src/game.c, src/combat.c) ---- */
void sg_game_init(sg_game *g, const sg_game_options *options);
/* Starts stage n (keeps players, scores and lives). */
void sg_game_start_stage(sg_game *g, unsigned stage);
void sg_game_tick(sg_game *g, const sg_pad pads[SG_MAX_PLAYERS]);
/* Jumps a story stage straight to its boss (scenes and tests). */
void sg_game_skip_to_boss(sg_game *g);
/* Continue for player p after the countdown (true if allowed). */
bool sg_game_continue(sg_game *g, unsigned p);
bool sg_game_pop_cue(sg_game *g, sg_cue_event *out);
void sg_game_cue(sg_game *g, unsigned cue, float gain, float x);
uint32_t sg_rand(sg_game *g);
float sg_randf(sg_game *g);   /* [0,1) */
int sg_spawn_actor(sg_game *g, unsigned kind, float x, float y, unsigned variant);
int sg_spawn_hero(sg_game *g, unsigned player);
int sg_spawn_shot(sg_game *g, unsigned kind, unsigned team, int owner, float x, float y, float z, float vx,
                  float vy, float vz);
int sg_spawn_item(sg_game *g, unsigned kind, float x, float y, float z);
void sg_fx_spawn(sg_game *g, unsigned kind, float x, float y, float z, float vx, float vz, float size,
                 int life, uint32_t color);
void sg_fx_bubble(sg_game *g, float x, float y, float z, unsigned word, uint32_t color);
void sg_fx_text(sg_game *g, float x, float y, float z, int value, uint32_t color);
void sg_banner_show(sg_game *g, const char *top, const char *bottom, int ticks, unsigned style);
unsigned sg_enemies_alive(const sg_game *g);
bool sg_any_hero_alive(const sg_game *g);
/* Hit-test helpers shared with AI and tests. */
bool sg_actor_alive(const sg_actor *a);
bool sg_actor_vulnerable(const sg_actor *a);
float sg_actor_height(const sg_actor *a);
float sg_actor_width(const sg_actor *a);
void sg_actor_set_state(sg_actor *a, unsigned state);
void sg_actor_start_move(sg_game *g, sg_actor *a, unsigned move);
/* Applies a hit as if move m by attacker landed (tests and specials). */
void sg_apply_hit(sg_game *g, int attacker, int victim, const sg_move_def *m, float dir);
void sg_hurt_hero(sg_game *g, int victim, int damage, unsigned knock, float dir);
uint32_t sg_total_score(const sg_game *g);
const char *sg_bubble_word(unsigned word);
unsigned sg_bubble_count(void);

/* ---- AI (src/ai.c) ---- */
void sg_ai_enemy(sg_game *g, int index);
void sg_ai_boss(sg_game *g, int index);
/* Robot player for demos and selftests. */
typedef struct sg_bot {
    uint32_t rng;
    int target;
    int think;
    int dodge;
    bool want_attack;
    int jump_cd;
    int special_cd;
    float skill;              /* 0..1 */
    sg_pad last;
} sg_bot;
void sg_bot_init(sg_bot *bot, uint32_t seed, float skill);
void sg_bot_pad(sg_bot *bot, const sg_game *g, unsigned player, sg_pad *pad);

#endif
