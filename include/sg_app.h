#ifndef SG_APP_H
#define SG_APP_H

/*
 * Platform-neutral application: attract loop, menus, character select,
 * stage cards, the running game, pause/options/help, high scores and the
 * ending. Front ends translate input into sg_action presses/releases (and
 * pointer moves), call sg_app_tick at SG_TICK_HZ and sg_app_render per frame.
 */

#include "sg_game.h"
#include "sg_scores.h"
#include "soft_raster.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum sg_action {
    /* per-player controls, held */
    SG_ACT_P1_LEFT = 0,
    SG_ACT_P1_RIGHT,
    SG_ACT_P1_UP,
    SG_ACT_P1_DOWN,
    SG_ACT_P1_ATTACK,
    SG_ACT_P1_JUMP,
    SG_ACT_P1_SPECIAL,
    SG_ACT_P2_LEFT,
    SG_ACT_P2_RIGHT,
    SG_ACT_P2_UP,
    SG_ACT_P2_DOWN,
    SG_ACT_P2_ATTACK,
    SG_ACT_P2_JUMP,
    SG_ACT_P2_SPECIAL,
    /* menu and system, pressed */
    SG_ACT_UP,
    SG_ACT_DOWN,
    SG_ACT_LEFT,
    SG_ACT_RIGHT,
    SG_ACT_CONFIRM,
    SG_ACT_BACK,
    SG_ACT_PAUSE,
    SG_ACT_HELP,
    SG_ACT_JOIN,       /* player 2 joins on the select screen */
    SG_ACT_QUIT,
    SG_ACT_COUNT
} sg_action;

#define SG_PLAYER_ACTIONS 7

typedef enum sg_renderer_choice { SG_RENDERER_AUTO = 0, SG_RENDERER_GL, SG_RENDERER_SCALAR } sg_renderer_choice;

typedef struct sg_settings {
    uint8_t difficulty;       /* sg_difficulty */
    uint8_t master;           /* 0..10 */
    uint8_t music;            /* 0..10 */
    uint8_t sfx;              /* 0..10 */
    uint8_t shake;            /* 0 off, 1 reduced, 2 full */
    uint8_t flash;            /* 0 reduced, 1 full */
    uint8_t renderer;         /* sg_renderer_choice, applies next launch */
    uint8_t hints;            /* 1: show control hints in the HUD */
} sg_settings;

void sg_settings_default(sg_settings *s);
bool sg_settings_encode(const sg_settings *s, uint8_t *out, size_t capacity, size_t *size);
bool sg_settings_decode(const uint8_t *in, size_t size, sg_settings *s);

typedef enum sg_screen {
    SG_SCREEN_INTRO = 0,      /* cartoon intro (attract) */
    SG_SCREEN_TITLE,          /* title menu */
    SG_SCREEN_DEMO,           /* attract: robots play */
    SG_SCREEN_SHOWCASE,       /* attract: high scores and how to play */
    SG_SCREEN_SELECT,         /* character select */
    SG_SCREEN_STAGESEL,       /* story start stage */
    SG_SCREEN_CARD,           /* stage title card */
    SG_SCREEN_GAME,
    SG_SCREEN_ENDING,
    SG_SCREEN_INITIALS,
    SG_SCREEN_COUNT
} sg_screen;

typedef enum sg_overlay {
    SG_OVERLAY_NONE = 0,
    SG_OVERLAY_PAUSE,
    SG_OVERLAY_OPTIONS,
    SG_OVERLAY_HELP,
    SG_OVERLAY_SCORES,
    SG_OVERLAY_CONFIRM_QUIT
} sg_overlay;

/* Persistence hooks so the app stays free of file I/O policy. */
typedef struct sg_app_storage {
    void *user;
    bool (*save_settings)(void *user, const sg_settings *settings);
    bool (*save_scores)(void *user, const sg_save *save);
} sg_app_storage;

#define SG_MENU_MAX 10

/* A clickable menu row in canvas pixels, filled by rendering. */
typedef struct sg_hit_rect {
    int x, y, w, h;
    int row;
} sg_hit_rect;

typedef struct sg_art sg_art;
typedef struct sg_renderer sg_renderer;

typedef struct sg_app {
    sg_game game;
    sg_settings settings;
    sg_save save;
    sg_app_storage storage;
    const sg_art *art;

    sg_screen screen;
    sg_overlay overlay;
    sg_overlay overlay_return;
    int menu_row;
    int help_page;
    int screen_t;             /* ticks on this screen */
    int idle_t;               /* ticks without input (title -> attract) */
    unsigned attract_step;
    bool quit;

    /* select */
    uint8_t mode;             /* sg_mode chosen */
    bool p2_joined;
    int cursor[SG_MAX_PLAYERS];
    bool locked[SG_MAX_PLAYERS];
    int start_stage;

    /* demo bots */
    sg_bot bots[SG_MAX_PLAYERS];

    /* inputs */
    bool held[SG_ACT_COUNT];
    bool tapped[SG_ACT_COUNT];      /* pressed since the last tick */
    bool retrigger[SG_ACT_COUNT];   /* pressed again while still delivered */
    bool delivered[SG_ACT_COUNT];   /* value the game saw last tick */
    int pointer_x, pointer_y;
    bool pointer_valid;
    sg_hit_rect hits[SG_MENU_MAX];
    unsigned hit_count;

    /* initials */
    char initials[4];
    int initials_pos;
    int initials_table;       /* 0 story, 1 horde */
    int initials_player;
    bool initials_pending[SG_MAX_PLAYERS];
    int last_rank;

    /* flow */
    bool booting;             /* first intro after launch leads to the title */
    uint8_t last_phase;       /* game phase seen on the previous tick */
    int card_stage;
    int stagesel;
    int scores_tab;
    int confirm_row;
    int pause_row;
    int options_row;
    int demo_t;
    int ending_t;
    bool game_paused_by_focus;

    /* ui sounds for the audio front end */
    uint8_t ui_cues[16];
    unsigned ui_cue_head, ui_cue_count;

    uint32_t seed;
    double time;
} sg_app;

void sg_app_init(sg_app *app, const sg_settings *settings, const sg_save *save, const sg_art *art,
                 const sg_app_storage *storage, uint32_t seed);
void sg_app_action(sg_app *app, sg_action action, bool down);
/* Typed letter while entering initials (A-Z, 0-9). */
void sg_app_text(sg_app *app, uint32_t codepoint);
/* Pointer in canvas pixels; click: 1 left, 2 middle, 3 right; wheel -1/+1. */
void sg_app_pointer(sg_app *app, int x, int y);
void sg_app_click(sg_app *app, unsigned button, bool down);
void sg_app_wheel(sg_app *app, int delta);
void sg_app_tick(sg_app *app);
void sg_app_render(sg_app *app, sg_renderer *renderer, sr_canvas *canvas);
bool sg_app_should_quit(const sg_app *app);
/* Whether the keyboard is split between two players right now. */
bool sg_app_split_keys(const sg_app *app);
/* Whether the current screen takes menu input rather than player controls. */
bool sg_app_in_menu(const sg_app *app);
/* Next menu sound (an sg_cue), false when none. */
bool sg_app_pop_cue(sg_app *app, unsigned *cue);
/* Length of the cartoon intro in ticks (ui.c). */
int sg_intro_ticks(void);
/* Song the current screen wants (sg_song). */
unsigned sg_app_song(const sg_app *app);
/* Pauses a running game (focus loss). */
void sg_app_pause(sg_app *app);
/* Starts a game immediately (tests, scenes). */
void sg_app_start(sg_app *app, unsigned mode, unsigned players, unsigned hero1, unsigned hero2, unsigned stage);
/* Goes to a screen (tests, scenes). */
void sg_app_goto(sg_app *app, sg_screen screen);

#endif
