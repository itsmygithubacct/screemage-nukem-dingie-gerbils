/* Application flow: attract loop, menus, select, stage cards, the game,
 * overlays, the ending and initials. Pure logic; drawing lives in ui.c. */
#include "sg_app.h"
#include "sg_music.h"

#include <string.h>

#define SETTINGS_MAGIC 0x53475354u   /* "SGST" */
#define SETTINGS_VERSION 1u

enum { TITLE_STORY = 0, TITLE_HORDE, TITLE_OPTIONS, TITLE_HELP, TITLE_SCORES, TITLE_QUIT, TITLE_ROWS };
enum { PAUSE_RESUME = 0, PAUSE_OPTIONS, PAUSE_HELP, PAUSE_QUIT, PAUSE_ROWS };
enum {
    OPT_DIFFICULTY = 0, OPT_MASTER, OPT_MUSIC, OPT_SFX, OPT_SHAKE, OPT_FLASH, OPT_HINTS, OPT_RENDERER, OPT_BACK,
    OPT_ROWS
};

#define IDLE_TO_ATTRACT 1200
#define DEMO_TICKS 2700
#define SHOWCASE_TICKS 720
#define CARD_TICKS 170
#define ENDING_TICKS 1500
#define HELP_PAGES 3

/* ---- settings -------------------------------------------------------------- */

void sg_settings_default(sg_settings *s)
{
    memset(s, 0, sizeof(*s));
    s->difficulty = SG_DIFF_NORMAL;
    s->master = 8;
    s->music = 7;
    s->sfx = 8;
    s->shake = 2;
    s->flash = 1;
    s->renderer = SG_RENDERER_AUTO;
    s->hints = 1;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

bool sg_settings_encode(const sg_settings *s, uint8_t *out, size_t capacity, size_t *size)
{
    if (!s || !out || capacity < 16) return false;
    memset(out, 0, 16);
    put32(out, SETTINGS_MAGIC);
    out[4] = SETTINGS_VERSION;
    out[5] = s->difficulty;
    out[6] = s->master;
    out[7] = s->music;
    out[8] = s->sfx;
    out[9] = s->shake;
    out[10] = s->flash;
    out[11] = s->renderer;
    out[12] = s->hints;
    if (size) *size = 16;
    return true;
}

bool sg_settings_decode(const uint8_t *in, size_t size, sg_settings *s)
{
    sg_settings d;
    if (!in || !s || size != 16 || get32(in) != SETTINGS_MAGIC || in[4] != SETTINGS_VERSION) return false;
    sg_settings_default(&d);
    d.difficulty = in[5] < SG_DIFF_COUNT ? in[5] : (uint8_t)SG_DIFF_NORMAL;
    d.master = in[6] <= 10 ? in[6] : 8;
    d.music = in[7] <= 10 ? in[7] : 7;
    d.sfx = in[8] <= 10 ? in[8] : 8;
    d.shake = in[9] <= 2 ? in[9] : 2;
    d.flash = in[10] <= 1 ? in[10] : 1;
    d.renderer = in[11] <= SG_RENDERER_SCALAR ? in[11] : (uint8_t)SG_RENDERER_AUTO;
    d.hints = in[12] ? 1 : 0;
    *s = d;
    return true;
}

/* ---- helpers --------------------------------------------------------------- */

static void cue(sg_app *app, unsigned c)
{
    if (app->ui_cue_count >= 16) return;
    app->ui_cues[(app->ui_cue_head + app->ui_cue_count) % 16u] = (uint8_t)c;
    app->ui_cue_count++;
}

bool sg_app_pop_cue(sg_app *app, unsigned *c)
{
    if (!app->ui_cue_count) return false;
    *c = app->ui_cues[app->ui_cue_head];
    app->ui_cue_head = (app->ui_cue_head + 1u) % 16u;
    app->ui_cue_count--;
    return true;
}

static uint32_t next_seed(sg_app *app)
{
    app->seed = app->seed * 1664525u + 1013904223u;
    return app->seed ^ (app->seed >> 15);
}

static void save_settings(sg_app *app)
{
    if (app->storage.save_settings) (void)app->storage.save_settings(app->storage.user, &app->settings);
}

static void save_scores(sg_app *app)
{
    if (app->storage.save_scores) (void)app->storage.save_scores(app->storage.user, &app->save);
}

static void clear_players(sg_app *app)
{
    unsigned i;
    for (i = 0; i < SG_ACT_COUNT; ++i) app->held[i] = app->tapped[i] = app->retrigger[i] = app->delivered[i] = false;
}

void sg_app_goto(sg_app *app, sg_screen screen)
{
    app->screen = screen;
    app->screen_t = 0;
    app->idle_t = 0;
    app->hit_count = 0;
    if (screen == SG_SCREEN_TITLE) {
        app->menu_row = 0;
        app->overlay = SG_OVERLAY_NONE;
    }
    if (screen == SG_SCREEN_SELECT) {
        app->locked[0] = app->locked[1] = false;
        app->p2_joined = false;
        app->cursor[0] = 0;
        app->cursor[1] = 2;
    }
}

void sg_app_init(sg_app *app, const sg_settings *settings, const sg_save *save, const sg_art *art,
                 const sg_app_storage *storage, uint32_t seed)
{
    memset(app, 0, sizeof(*app));
    if (settings) app->settings = *settings;
    else sg_settings_default(&app->settings);
    if (save) app->save = *save;
    else sg_save_default(&app->save);
    if (app->save.unlocked < 1) app->save.unlocked = 1;
    if (app->save.unlocked > 4) app->save.unlocked = 4;
    app->art = art;
    if (storage) app->storage = *storage;
    app->seed = seed ? seed : 0x5eedu;
    app->booting = true;
    app->last_rank = -1;
    sg_app_goto(app, SG_SCREEN_INTRO);
}

bool sg_app_should_quit(const sg_app *app) { return app->quit; }

bool sg_app_split_keys(const sg_app *app)
{
    return app->p2_joined && (app->screen == SG_SCREEN_SELECT || app->screen == SG_SCREEN_STAGESEL ||
                              app->screen == SG_SCREEN_CARD || app->screen == SG_SCREEN_GAME);
}

bool sg_app_in_menu(const sg_app *app)
{
    return app->overlay != SG_OVERLAY_NONE || (app->screen != SG_SCREEN_GAME && app->screen != SG_SCREEN_DEMO);
}

void sg_app_start(sg_app *app, unsigned mode, unsigned players, unsigned hero1, unsigned hero2, unsigned stage)
{
    sg_game_options o;
    memset(&o, 0, sizeof(o));
    o.mode = (uint8_t)(mode == SG_MODE_HORDE ? SG_MODE_HORDE : SG_MODE_STORY);
    o.difficulty = app->settings.difficulty;
    o.stage = (uint8_t)(stage < sg_stage_count() ? stage : 0u);
    o.players = (uint8_t)(players >= 2 ? 2 : 1);
    o.heroes[0] = (uint8_t)(hero1 % SG_HERO_COUNT);
    o.heroes[1] = (uint8_t)(hero2 % SG_HERO_COUNT);
    o.seed = next_seed(app);
    o.reduced_motion = app->settings.shake < 2;
    app->mode = o.mode;
    app->p2_joined = o.players == 2;
    app->cursor[0] = o.heroes[0];
    app->cursor[1] = o.heroes[1];
    sg_game_init(&app->game, &o);
    app->last_phase = app->game.phase;
    clear_players(app);
    sg_app_goto(app, SG_SCREEN_GAME);
}

static void start_demo(sg_app *app)
{
    sg_game_options o;
    uint32_t r = next_seed(app);
    unsigned h1 = r % 4u, h2 = (h1 + 1u + (r >> 8) % 3u) % 4u;
    memset(&o, 0, sizeof(o));
    o.mode = SG_MODE_STORY;
    o.difficulty = SG_DIFF_NORMAL;
    o.stage = (uint8_t)((r >> 12) % sg_stage_count());
    o.players = 2;
    o.heroes[0] = (uint8_t)h1;
    o.heroes[1] = (uint8_t)h2;
    o.seed = next_seed(app);
    o.demo = true;
    o.lives = 9;
    sg_game_init(&app->game, &o);
    sg_bot_init(&app->bots[0], next_seed(app), 0.85f);
    sg_bot_init(&app->bots[1], next_seed(app), 0.75f);
    app->last_phase = app->game.phase;
    app->demo_t = 0;
    sg_app_goto(app, SG_SCREEN_DEMO);
}

void sg_app_pause(sg_app *app)
{
    if (app->screen == SG_SCREEN_GAME && app->overlay == SG_OVERLAY_NONE) {
        app->overlay = SG_OVERLAY_PAUSE;
        app->pause_row = 0;
    }
}

static void open_overlay(sg_app *app, sg_overlay o)
{
    app->overlay_return = app->overlay;
    app->overlay = o;
    if (o == SG_OVERLAY_OPTIONS) app->options_row = 0;
    if (o == SG_OVERLAY_HELP) app->help_page = 0;
    if (o == SG_OVERLAY_CONFIRM_QUIT) app->confirm_row = 1;
    if (o == SG_OVERLAY_SCORES) app->scores_tab = app->initials_table;
    cue(app, SG_CUE_MENU_SELECT);
}

static void close_overlay(sg_app *app)
{
    if (app->overlay == SG_OVERLAY_OPTIONS) save_settings(app);
    app->overlay = app->overlay_return;
    app->overlay_return = SG_OVERLAY_NONE;
    if (app->overlay == SG_OVERLAY_SCORES || app->overlay == SG_OVERLAY_HELP || app->overlay == SG_OVERLAY_OPTIONS)
        app->overlay = SG_OVERLAY_NONE;
    cue(app, SG_CUE_MENU_BACK);
}

/* ---- results and initials --------------------------------------------------------- */

static void begin_results(sg_app *app)
{
    const sg_game *g = &app->game;
    const sg_score_table *t = g->mode == SG_MODE_HORDE ? &app->save.horde : &app->save.story;
    unsigned p;
    bool any = false;
    app->initials_table = g->mode == SG_MODE_HORDE ? 1 : 0;
    if (g->mode == SG_MODE_HORDE && g->horde_wave > app->save.best_wave) app->save.best_wave = (uint16_t)g->horde_wave;
    for (p = 0; p < SG_MAX_PLAYERS; ++p) {
        app->initials_pending[p] = g->players[p].joined && g->players[p].score > 0 &&
                                   sg_score_rank(t, g->players[p].score) >= 0;
        any = any || app->initials_pending[p];
    }
    save_scores(app);
    app->last_rank = -1;
    if (any) {
        app->initials_player = app->initials_pending[0] ? 0 : 1;
        memcpy(app->initials, sg_hero_info(g->players[app->initials_player].hero)->name, 3);
        app->initials[3] = 0;
        app->initials_pos = 0;
        sg_app_goto(app, SG_SCREEN_INITIALS);
    } else {
        sg_app_goto(app, SG_SCREEN_TITLE);
    }
}

static void commit_initials(sg_app *app)
{
    const sg_game *g = &app->game;
    sg_score_table *t = app->initials_table ? &app->save.horde : &app->save.story;
    const sg_player *pl = &g->players[app->initials_player];
    sg_score_entry e;
    memset(&e, 0, sizeof(e));
    memcpy(e.name, app->initials, 4);
    sg_score_name_sanitize(e.name);
    e.score = pl->score;
    e.hero = pl->hero;
    e.stage = (uint8_t)(g->mode == SG_MODE_HORDE ? (g->horde_wave > 255 ? 255 : g->horde_wave) : (int)g->stage + 1);
    e.players = (uint8_t)(g->players[1].joined ? 2 : 1);
    e.difficulty = g->difficulty;
    app->last_rank = sg_score_insert(t, &e);
    app->initials_pending[app->initials_player] = false;
    save_scores(app);
    cue(app, SG_CUE_MENU_SELECT);
    if (app->initials_player == 0 && app->initials_pending[1]) {
        app->initials_player = 1;
        memcpy(app->initials, sg_hero_info(g->players[1].hero)->name, 3);
        app->initials[3] = 0;
        app->initials_pos = 0;
        app->screen_t = 0;
        return;
    }
    sg_app_goto(app, SG_SCREEN_TITLE);
    app->overlay = SG_OVERLAY_SCORES;
    app->overlay_return = SG_OVERLAY_NONE;
    app->scores_tab = app->initials_table;
}

static char cycle_char(char c, int d)
{
    static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
    const int n = (int)sizeof(set) - 1;
    int i;
    for (i = 0; i < n; ++i)
        if (set[i] == c) break;
    if (i >= n) i = 0;
    i = (i + d + n) % n;
    return set[i];
}

void sg_app_text(sg_app *app, uint32_t cp)
{
    if (app->screen != SG_SCREEN_INITIALS || app->overlay != SG_OVERLAY_NONE) return;
    if (cp >= 'a' && cp <= 'z') cp -= 32;
    if (!((cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9'))) return;
    app->initials[app->initials_pos] = (char)cp;
    cue(app, SG_CUE_MENU_MOVE);
    if (app->initials_pos < 2) app->initials_pos++;
}

/* ---- menus ------------------------------------------------------------------------- */

static void option_change(sg_app *app, int d)
{
    sg_settings *s = &app->settings;
    switch (app->options_row) {
    case OPT_DIFFICULTY: s->difficulty = (uint8_t)((s->difficulty + SG_DIFF_COUNT + d) % SG_DIFF_COUNT); break;
    case OPT_MASTER: s->master = (uint8_t)(d > 0 ? (s->master < 10 ? s->master + 1 : 10) : (s->master > 0 ? s->master - 1 : 0)); break;
    case OPT_MUSIC: s->music = (uint8_t)(d > 0 ? (s->music < 10 ? s->music + 1 : 10) : (s->music > 0 ? s->music - 1 : 0)); break;
    case OPT_SFX: s->sfx = (uint8_t)(d > 0 ? (s->sfx < 10 ? s->sfx + 1 : 10) : (s->sfx > 0 ? s->sfx - 1 : 0)); break;
    case OPT_SHAKE: s->shake = (uint8_t)((s->shake + 3 + d) % 3); break;
    case OPT_FLASH: s->flash ^= 1u; break;
    case OPT_HINTS: s->hints ^= 1u; break;
    case OPT_RENDERER: s->renderer = (uint8_t)((s->renderer + 3 + d) % 3); break;
    default: return;
    }
    app->game.reduced_motion = s->shake < 2;
    cue(app, SG_CUE_MENU_MOVE);
}

static int wrap(int v, int n) { return (v % n + n) % n; }

static void move_row(sg_app *app, int *row, int n, int d)
{
    *row = wrap(*row + d, n);
    cue(app, SG_CUE_MENU_MOVE);
}

static void title_confirm(sg_app *app)
{
    switch (app->menu_row) {
    case TITLE_STORY:
    case TITLE_HORDE:
        app->mode = app->menu_row == TITLE_HORDE ? SG_MODE_HORDE : SG_MODE_STORY;
        cue(app, SG_CUE_START);
        sg_app_goto(app, SG_SCREEN_SELECT);
        break;
    case TITLE_OPTIONS: open_overlay(app, SG_OVERLAY_OPTIONS); break;
    case TITLE_HELP: open_overlay(app, SG_OVERLAY_HELP); break;
    case TITLE_SCORES:
        app->initials_table = 0;
        app->last_rank = -1;
        open_overlay(app, SG_OVERLAY_SCORES);
        break;
    default: open_overlay(app, SG_OVERLAY_CONFIRM_QUIT); break;
    }
}

static void overlay_action(sg_app *app, sg_action a)
{
    if (a == SG_ACT_QUIT && app->overlay != SG_OVERLAY_CONFIRM_QUIT) {
        open_overlay(app, SG_OVERLAY_CONFIRM_QUIT);
        return;
    }
    switch (app->overlay) {
    case SG_OVERLAY_PAUSE:
        if (a == SG_ACT_UP) move_row(app, &app->pause_row, PAUSE_ROWS, -1);
        else if (a == SG_ACT_DOWN) move_row(app, &app->pause_row, PAUSE_ROWS, 1);
        else if (a == SG_ACT_BACK || a == SG_ACT_PAUSE) {
            app->overlay = SG_OVERLAY_NONE;
            cue(app, SG_CUE_MENU_BACK);
        } else if (a == SG_ACT_HELP) {
            open_overlay(app, SG_OVERLAY_HELP);
        } else if (a == SG_ACT_CONFIRM) {
            switch (app->pause_row) {
            case PAUSE_RESUME: app->overlay = SG_OVERLAY_NONE; cue(app, SG_CUE_MENU_SELECT); break;
            case PAUSE_OPTIONS: open_overlay(app, SG_OVERLAY_OPTIONS); break;
            case PAUSE_HELP: open_overlay(app, SG_OVERLAY_HELP); break;
            default:
                app->overlay = SG_OVERLAY_NONE;
                cue(app, SG_CUE_MENU_BACK);
                sg_app_goto(app, SG_SCREEN_TITLE);
                break;
            }
        }
        break;
    case SG_OVERLAY_OPTIONS:
        if (a == SG_ACT_UP) move_row(app, &app->options_row, OPT_ROWS, -1);
        else if (a == SG_ACT_DOWN) move_row(app, &app->options_row, OPT_ROWS, 1);
        else if (a == SG_ACT_LEFT) option_change(app, -1);
        else if (a == SG_ACT_RIGHT) option_change(app, 1);
        else if (a == SG_ACT_CONFIRM) {
            if (app->options_row == OPT_BACK) close_overlay(app);
            else option_change(app, 1);
        } else if (a == SG_ACT_BACK || a == SG_ACT_PAUSE) close_overlay(app);
        break;
    case SG_OVERLAY_HELP:
        if (a == SG_ACT_LEFT || a == SG_ACT_UP) {
            app->help_page = wrap(app->help_page - 1, HELP_PAGES);
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_RIGHT || a == SG_ACT_DOWN) {
            app->help_page = wrap(app->help_page + 1, HELP_PAGES);
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_CONFIRM) {
            if (app->help_page + 1 < HELP_PAGES) {
                app->help_page++;
                cue(app, SG_CUE_MENU_MOVE);
            } else {
                close_overlay(app);
            }
        } else if (a == SG_ACT_BACK || a == SG_ACT_HELP || a == SG_ACT_PAUSE) {
            close_overlay(app);
        }
        break;
    case SG_OVERLAY_SCORES:
        if (a == SG_ACT_LEFT || a == SG_ACT_RIGHT) {
            app->scores_tab ^= 1;
            app->last_rank = -1;
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_CONFIRM || a == SG_ACT_BACK || a == SG_ACT_PAUSE) {
            close_overlay(app);
        }
        break;
    case SG_OVERLAY_CONFIRM_QUIT:
        if (a == SG_ACT_LEFT || a == SG_ACT_RIGHT || a == SG_ACT_UP || a == SG_ACT_DOWN) {
            app->confirm_row ^= 1;
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_CONFIRM) {
            if (app->confirm_row == 0) app->quit = true;
            else close_overlay(app);
        } else if (a == SG_ACT_QUIT) {
            app->quit = true;
        } else if (a == SG_ACT_BACK || a == SG_ACT_PAUSE) {
            close_overlay(app);
        }
        break;
    default:
        break;
    }
}

/* ---- select ------------------------------------------------------------------------ */

static bool hero_taken(const sg_app *app, int p, int hero)
{
    int o = p ^ 1;
    return app->p2_joined && app->locked[o] && app->cursor[o] == hero;
}

static void select_move(sg_app *app, int p, int d)
{
    int k;
    if (app->locked[p]) return;
    for (k = 0; k < 4; ++k) {
        app->cursor[p] = wrap(app->cursor[p] + d, SG_HERO_COUNT);
        if (!hero_taken(app, p, app->cursor[p])) break;
    }
    cue(app, SG_CUE_MENU_MOVE);
}

static void select_lock(sg_app *app, int p)
{
    if (app->locked[p] || hero_taken(app, p, app->cursor[p])) return;
    app->locked[p] = true;
    app->screen_t = 0;
    cue(app, SG_CUE_MENU_SELECT);
    /* push the other cursor off a hero just taken */
    if (app->p2_joined && !app->locked[p ^ 1] && app->cursor[p ^ 1] == app->cursor[p]) select_move(app, p ^ 1, 1);
}

static void select_join(sg_app *app)
{
    if (app->p2_joined) return;
    app->p2_joined = true;
    app->locked[1] = false;
    app->cursor[1] = wrap(app->cursor[0] + 2, SG_HERO_COUNT);
    if (hero_taken(app, 1, app->cursor[1])) app->cursor[1] = wrap(app->cursor[1] + 1, SG_HERO_COUNT);
    cue(app, SG_CUE_EXTEND);
}

static void select_back(sg_app *app)
{
    if (app->p2_joined && app->locked[1]) app->locked[1] = false;
    else if (app->locked[0]) app->locked[0] = false;
    else if (app->p2_joined) app->p2_joined = false;
    else {
        sg_app_goto(app, SG_SCREEN_TITLE);
        app->menu_row = app->mode == SG_MODE_HORDE ? TITLE_HORDE : TITLE_STORY;
    }
    cue(app, SG_CUE_MENU_BACK);
}

static void select_done(sg_app *app)
{
    if (app->mode == SG_MODE_STORY && app->save.unlocked > 1) {
        app->stagesel = app->save.unlocked - 1;
        sg_app_goto(app, SG_SCREEN_STAGESEL);
    } else {
        app->card_stage = 0;
        sg_app_start(app, app->mode, app->p2_joined ? 2u : 1u, (unsigned)app->cursor[0], (unsigned)app->cursor[1], 0);
        sg_app_goto(app, SG_SCREEN_CARD);
    }
}

static void select_action(sg_app *app, sg_action a)
{
    bool split = app->p2_joined;
    if (a == SG_ACT_JOIN) {
        select_join(app);
        return;
    }
    if (a == SG_ACT_BACK) {
        select_back(app);
        return;
    }
    if (!split) {
        if (a == SG_ACT_LEFT || a == SG_ACT_UP) select_move(app, 0, -1);
        else if (a == SG_ACT_RIGHT || a == SG_ACT_DOWN) select_move(app, 0, 1);
        else if (a == SG_ACT_CONFIRM) select_lock(app, 0);
        else if (a == SG_ACT_P2_ATTACK) select_join(app);   /* second gamepad */
        return;
    }
    switch (a) {
    case SG_ACT_P1_LEFT: case SG_ACT_P1_UP: select_move(app, 0, -1); break;
    case SG_ACT_P1_RIGHT: case SG_ACT_P1_DOWN: select_move(app, 0, 1); break;
    case SG_ACT_P1_ATTACK: case SG_ACT_P1_SPECIAL: select_lock(app, 0); break;
    case SG_ACT_P1_JUMP: if (app->locked[0]) { app->locked[0] = false; cue(app, SG_CUE_MENU_BACK); } break;
    case SG_ACT_P2_LEFT: case SG_ACT_P2_UP: select_move(app, 1, -1); break;
    case SG_ACT_P2_RIGHT: case SG_ACT_P2_DOWN: select_move(app, 1, 1); break;
    case SG_ACT_P2_ATTACK: case SG_ACT_P2_SPECIAL: select_lock(app, 1); break;
    case SG_ACT_P2_JUMP: if (app->locked[1]) { app->locked[1] = false; cue(app, SG_CUE_MENU_BACK); } break;
    case SG_ACT_CONFIRM:
        /* Enter locks whoever is still choosing, player one first */
        if (!app->locked[0]) select_lock(app, 0);
        else select_lock(app, 1);
        break;
    default: break;
    }
}

/* ---- actions ------------------------------------------------------------------------- */

static bool is_player_action(sg_action a) { return a <= SG_ACT_P2_SPECIAL; }

void sg_app_action(sg_app *app, sg_action a, bool down)
{
    if ((unsigned)a >= SG_ACT_COUNT) return;
    app->held[a] = down;
    if (!down) return;
    if (is_player_action(a)) {
        /* a press must reach the game as an edge even when it is tapped
         * within one tick, or re-pressed before a release was seen */
        if (app->delivered[a]) app->retrigger[a] = true;
        app->tapped[a] = true;
    }
    app->idle_t = 0;

    if (app->overlay != SG_OVERLAY_NONE) {
        if (!is_player_action(a)) overlay_action(app, a);
        return;
    }
    switch (app->screen) {
    case SG_SCREEN_INTRO:
        if (a == SG_ACT_QUIT) {
            open_overlay(app, SG_OVERLAY_CONFIRM_QUIT);
            return;
        }
        if (app->screen_t < 8 || is_player_action(a)) return;
        app->booting = false;
        cue(app, SG_CUE_MENU_SELECT);
        sg_app_goto(app, SG_SCREEN_TITLE);
        break;
    case SG_SCREEN_DEMO:
    case SG_SCREEN_SHOWCASE:
        if (is_player_action(a) && app->screen == SG_SCREEN_DEMO) return;
        if (a == SG_ACT_QUIT) {
            sg_app_goto(app, SG_SCREEN_TITLE);
            open_overlay(app, SG_OVERLAY_CONFIRM_QUIT);
            return;
        }
        sg_app_goto(app, SG_SCREEN_TITLE);
        break;
    case SG_SCREEN_TITLE:
        if (a == SG_ACT_UP) move_row(app, &app->menu_row, TITLE_ROWS, -1);
        else if (a == SG_ACT_DOWN) move_row(app, &app->menu_row, TITLE_ROWS, 1);
        else if (a == SG_ACT_CONFIRM) title_confirm(app);
        else if (a == SG_ACT_HELP) open_overlay(app, SG_OVERLAY_HELP);
        else if (a == SG_ACT_QUIT || a == SG_ACT_BACK) open_overlay(app, SG_OVERLAY_CONFIRM_QUIT);
        else if (a == SG_ACT_JOIN) {
            app->mode = SG_MODE_STORY;
            sg_app_goto(app, SG_SCREEN_SELECT);
            select_join(app);
        }
        break;
    case SG_SCREEN_SELECT:
        if (a == SG_ACT_HELP) open_overlay(app, SG_OVERLAY_HELP);
        else if (a == SG_ACT_QUIT) open_overlay(app, SG_OVERLAY_CONFIRM_QUIT);
        else select_action(app, a);
        break;
    case SG_SCREEN_STAGESEL:
        if (a == SG_ACT_LEFT || a == SG_ACT_UP || a == SG_ACT_P1_LEFT || a == SG_ACT_P2_LEFT) {
            app->stagesel = wrap(app->stagesel - 1, app->save.unlocked);
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_RIGHT || a == SG_ACT_DOWN || a == SG_ACT_P1_RIGHT || a == SG_ACT_P2_RIGHT) {
            app->stagesel = wrap(app->stagesel + 1, app->save.unlocked);
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_CONFIRM || a == SG_ACT_P1_ATTACK || a == SG_ACT_P2_ATTACK) {
            cue(app, SG_CUE_START);
            app->card_stage = app->stagesel;
            sg_app_start(app, SG_MODE_STORY, app->p2_joined ? 2u : 1u, (unsigned)app->cursor[0],
                         (unsigned)app->cursor[1], (unsigned)app->stagesel);
            sg_app_goto(app, SG_SCREEN_CARD);
        } else if (a == SG_ACT_BACK) {
            bool joined = app->p2_joined;
            int c0 = app->cursor[0], c1 = app->cursor[1];
            sg_app_goto(app, SG_SCREEN_SELECT);
            app->p2_joined = joined;
            app->cursor[0] = c0;
            app->cursor[1] = c1;
            cue(app, SG_CUE_MENU_BACK);
        }
        break;
    case SG_SCREEN_CARD:
        if (a == SG_ACT_CONFIRM || a == SG_ACT_P1_ATTACK || a == SG_ACT_P2_ATTACK) {
            if (app->screen_t > 20) app->screen_t = CARD_TICKS;
        }
        break;
    case SG_SCREEN_GAME:
        if (a == SG_ACT_PAUSE || a == SG_ACT_BACK) {
            sg_app_pause(app);
            cue(app, SG_CUE_MENU_SELECT);
        } else if (a == SG_ACT_HELP) {
            sg_app_pause(app);
            open_overlay(app, SG_OVERLAY_HELP);
        } else if (a == SG_ACT_QUIT) {
            sg_app_pause(app);
            open_overlay(app, SG_OVERLAY_CONFIRM_QUIT);
        }
        break;
    case SG_SCREEN_ENDING:
        if (!is_player_action(a) && app->screen_t > 120) begin_results(app);
        break;
    case SG_SCREEN_INITIALS:
        if (a == SG_ACT_UP || a == SG_ACT_P1_UP || a == SG_ACT_P2_UP) {
            app->initials[app->initials_pos] = cycle_char(app->initials[app->initials_pos], 1);
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_DOWN || a == SG_ACT_P1_DOWN || a == SG_ACT_P2_DOWN) {
            app->initials[app->initials_pos] = cycle_char(app->initials[app->initials_pos], -1);
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_LEFT || a == SG_ACT_BACK) {
            if (app->initials_pos > 0) app->initials_pos--;
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_RIGHT) {
            if (app->initials_pos < 2) app->initials_pos++;
            cue(app, SG_CUE_MENU_MOVE);
        } else if (a == SG_ACT_CONFIRM || a == SG_ACT_P1_ATTACK || a == SG_ACT_P2_ATTACK) {
            if (app->initials_pos < 2) {
                app->initials_pos++;
                cue(app, SG_CUE_MENU_MOVE);
            } else {
                commit_initials(app);
            }
        }
        break;
    default:
        break;
    }
}

/* ---- pointer ------------------------------------------------------------------------- */

static int hit_row(const sg_app *app, int x, int y)
{
    unsigned i;
    for (i = 0; i < app->hit_count; ++i) {
        const sg_hit_rect *h = &app->hits[i];
        if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) return h->row;
    }
    return -1;
}

static int *pointer_row(sg_app *app, int *count)
{
    switch (app->overlay) {
    case SG_OVERLAY_PAUSE: *count = PAUSE_ROWS; return &app->pause_row;
    case SG_OVERLAY_OPTIONS: *count = OPT_ROWS; return &app->options_row;
    case SG_OVERLAY_CONFIRM_QUIT: *count = 2; return &app->confirm_row;
    case SG_OVERLAY_NONE:
        if (app->screen == SG_SCREEN_TITLE) {
            *count = TITLE_ROWS;
            return &app->menu_row;
        }
        if (app->screen == SG_SCREEN_SELECT && !app->locked[0]) {
            *count = SG_HERO_COUNT;
            return &app->cursor[0];
        }
        if (app->screen == SG_SCREEN_STAGESEL) {
            *count = app->save.unlocked;
            return &app->stagesel;
        }
        return NULL;
    default: return NULL;
    }
}

void sg_app_pointer(sg_app *app, int x, int y)
{
    int row, n = 0, *target;
    bool moved = !app->pointer_valid || x != app->pointer_x || y != app->pointer_y;
    app->pointer_x = x;
    app->pointer_y = y;
    app->pointer_valid = true;
    if (!moved) return;
    row = hit_row(app, x, y);
    target = pointer_row(app, &n);
    if (row >= 0 && row < 100 && target && row < n && *target != row) {
        if (app->screen == SG_SCREEN_SELECT && app->overlay == SG_OVERLAY_NONE && hero_taken(app, 0, row)) return;
        *target = row;
        cue(app, SG_CUE_MENU_MOVE);
    }
}

void sg_app_click(sg_app *app, unsigned button, bool down)
{
    int row;
    app->idle_t = 0;
    if (!sg_app_in_menu(app)) {
        /* in play the mouse is a third set of buttons for player one */
        if (button == 1) sg_app_action(app, SG_ACT_P1_ATTACK, down);
        else if (button == 3) sg_app_action(app, SG_ACT_P1_JUMP, down);
        else if (button == 2) sg_app_action(app, SG_ACT_P1_SPECIAL, down);
        return;
    }
    if (!down) return;
    if (button == 3) {
        sg_app_action(app, SG_ACT_BACK, true);
        app->held[SG_ACT_BACK] = false;
        return;
    }
    if (button != 1) return;
    row = app->pointer_valid ? hit_row(app, app->pointer_x, app->pointer_y) : -1;
    /* rows >= 100 are buttons: 100 back/close, 101 previous, 102 next */
    if (row == 100) {
        sg_app_action(app, SG_ACT_BACK, true);
    } else if (row == 101) {
        sg_app_action(app, SG_ACT_LEFT, true);
    } else if (row == 102) {
        sg_app_action(app, SG_ACT_RIGHT, true);
    } else if (row >= 0 || app->screen == SG_SCREEN_INTRO || app->screen == SG_SCREEN_DEMO ||
               app->screen == SG_SCREEN_SHOWCASE || app->screen == SG_SCREEN_CARD || app->screen == SG_SCREEN_ENDING ||
               app->overlay == SG_OVERLAY_HELP || app->overlay == SG_OVERLAY_SCORES) {
        if (row >= 0 && app->overlay == SG_OVERLAY_OPTIONS && row != OPT_BACK) {
            app->options_row = row;
            option_change(app, 1);
        } else {
            sg_app_action(app, SG_ACT_CONFIRM, true);
        }
    }
    app->held[SG_ACT_CONFIRM] = false;
    app->held[SG_ACT_BACK] = false;
    app->held[SG_ACT_LEFT] = false;
    app->held[SG_ACT_RIGHT] = false;
}

void sg_app_wheel(sg_app *app, int delta)
{
    if (!sg_app_in_menu(app) || delta == 0) return;
    if (app->overlay == SG_OVERLAY_HELP || app->overlay == SG_OVERLAY_SCORES || app->screen == SG_SCREEN_SELECT ||
        app->screen == SG_SCREEN_STAGESEL)
        sg_app_action(app, delta > 0 ? SG_ACT_RIGHT : SG_ACT_LEFT, true);
    else
        sg_app_action(app, delta > 0 ? SG_ACT_DOWN : SG_ACT_UP, true);
    app->held[SG_ACT_LEFT] = app->held[SG_ACT_RIGHT] = app->held[SG_ACT_UP] = app->held[SG_ACT_DOWN] = false;
}

/* ---- tick ---------------------------------------------------------------------------- */

static void pads_from_held(sg_app *app, sg_pad pads[SG_MAX_PLAYERS])
{
    bool v[SG_ACT_P2_SPECIAL + 1];
    unsigned p, a;
    for (a = 0; a <= SG_ACT_P2_SPECIAL; ++a) {
        if (app->retrigger[a]) {
            v[a] = false;
            app->retrigger[a] = false;
        } else {
            v[a] = app->held[a] || app->tapped[a];
            app->tapped[a] = false;
        }
        app->delivered[a] = v[a];
    }
    for (p = 0; p < SG_MAX_PLAYERS; ++p) {
        unsigned b = p * SG_PLAYER_ACTIONS;
        pads[p].left = v[b + 0];
        pads[p].right = v[b + 1];
        pads[p].up = v[b + 2];
        pads[p].down = v[b + 3];
        pads[p].attack = v[b + 4];
        pads[p].jump = v[b + 5];
        pads[p].special = v[b + 6];
    }
}

static void game_finished(sg_app *app)
{
    sg_game *g = &app->game;
    uint8_t prev = app->last_phase;
    if (g->mode == SG_MODE_STORY && prev == SG_PHASE_CLEAR) {
        unsigned next = (unsigned)g->stage + 1u;
        if (next + 1u > app->save.unlocked && next < sg_stage_count()) {
            app->save.unlocked = (uint8_t)(next + 1u);
            save_scores(app);
        }
        app->card_stage = (int)next;
        sg_game_start_stage(g, next);
        sg_app_goto(app, SG_SCREEN_CARD);
        return;
    }
    if (prev == SG_PHASE_VICTORY) {
        app->save.wins++;
        app->save.unlocked = (uint8_t)sg_stage_count();
        save_scores(app);
        app->ending_t = 0;
        sg_app_goto(app, SG_SCREEN_ENDING);
        return;
    }
    begin_results(app);
}

void sg_app_tick(sg_app *app)
{
    sg_pad pads[SG_MAX_PLAYERS];
    app->time += SG_DT;
    app->screen_t++;
    app->idle_t++;
    if (app->overlay != SG_OVERLAY_NONE) {
        /* the world holds still under overlays, but title screens keep breathing */
        return;
    }
    switch (app->screen) {
    case SG_SCREEN_INTRO:
        if (app->screen_t >= sg_intro_ticks()) {
            if (app->booting) {
                app->booting = false;
                sg_app_goto(app, SG_SCREEN_TITLE);
            } else {
                start_demo(app);
            }
        }
        break;
    case SG_SCREEN_TITLE:
        if (app->idle_t >= IDLE_TO_ATTRACT) {
            app->attract_step++;
            if (app->attract_step % 2u == 1u) start_demo(app);
            else sg_app_goto(app, SG_SCREEN_INTRO);
        }
        break;
    case SG_SCREEN_DEMO: {
        sg_game *g = &app->game;
        sg_bot_pad(&app->bots[0], g, 0, &pads[0]);
        sg_bot_pad(&app->bots[1], g, 1, &pads[1]);
        sg_game_tick(g, pads);
        app->demo_t++;
        if (app->demo_t >= DEMO_TICKS || g->phase == SG_PHASE_DONE || g->phase == SG_PHASE_GAMEOVER ||
            g->phase == SG_PHASE_CONTINUE) {
            sg_app_goto(app, SG_SCREEN_SHOWCASE);
        }
        break;
    }
    case SG_SCREEN_SHOWCASE:
        if (app->screen_t >= SHOWCASE_TICKS) sg_app_goto(app, SG_SCREEN_TITLE);
        break;
    case SG_SCREEN_SELECT:
        if ((app->locked[0] && (!app->p2_joined || app->locked[1])) && app->screen_t >= 40) select_done(app);
        break;
    case SG_SCREEN_CARD:
        if (app->screen_t >= CARD_TICKS) {
            app->screen = SG_SCREEN_GAME;
            app->screen_t = 0;
        }
        break;
    case SG_SCREEN_GAME: {
        sg_game *g = &app->game;
        pads_from_held(app, pads);
        if (!app->p2_joined) memset(&pads[1], 0, sizeof(pads[1]));
        app->last_phase = g->phase;
        sg_game_tick(g, pads);
        if (g->phase == SG_PHASE_DONE) game_finished(app);
        break;
    }
    case SG_SCREEN_ENDING:
        app->ending_t++;
        if (app->screen_t >= ENDING_TICKS) begin_results(app);
        break;
    default:
        break;
    }
}

unsigned sg_app_song(const sg_app *app)
{
    const sg_game *g = &app->game;
    switch (app->screen) {
    case SG_SCREEN_INTRO: return SG_SONG_INTRO;
    case SG_SCREEN_TITLE:
    case SG_SCREEN_SHOWCASE: return SG_SONG_TITLE;
    case SG_SCREEN_SELECT:
    case SG_SCREEN_STAGESEL:
    case SG_SCREEN_CARD: return SG_SONG_SELECT;
    case SG_SCREEN_ENDING: return SG_SONG_VICTORY;
    case SG_SCREEN_INITIALS: return SG_SONG_CLEAR;
    case SG_SCREEN_GAME:
    case SG_SCREEN_DEMO:
        switch (g->phase) {
        case SG_PHASE_CLEAR: return SG_SONG_CLEAR;
        case SG_PHASE_CONTINUE:
        case SG_PHASE_GAMEOVER: return SG_SONG_GAMEOVER;
        case SG_PHASE_VICTORY:
        case SG_PHASE_DONE: return g->mode == SG_MODE_STORY && g->stage + 1u >= sg_stage_count() ? SG_SONG_VICTORY : SG_SONG_CLEAR;
        default: break;
        }
        if (g->boss >= 0 && g->boss < SG_MAX_ACTORS && g->actors[g->boss].used && g->actors[g->boss].team == 1)
            return g->actors[g->boss].kind == SG_K_DOOMBALL || g->actors[g->boss].kind == SG_K_FLUFFINGTON
                       ? SG_SONG_FINAL_BOSS
                       : SG_SONG_BOSS;
        if (g->mode == SG_MODE_HORDE) return SG_SONG_HORDE;
        return SG_SONG_STAGE1 + (g->stage % 4u);
    default: return SG_SONG_TITLE;
    }
}
