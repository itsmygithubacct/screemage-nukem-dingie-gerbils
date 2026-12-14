/* --render-test scenes: build an app state, render it, write an image. */
#include "sg_scenes.h"
#include "sg_app.h"
#include "sg_png.h"
#include "sg_render.h"

#include <stdlib.h>
#include <string.h>

typedef struct scene {
    const char *name;
    const char *description;
} scene;

static const scene scenes[] = {
    {"intro", "cartoon intro: the pet store"},
    {"intro-splash", "cartoon intro: the soda truck"},
    {"rollcall", "cartoon intro: hero roll call"},
    {"chant", "cartoon intro: the chant and logo"},
    {"villain", "cartoon intro: Emperor Fluffington"},
    {"title", "title menu"},
    {"select", "character select, one player"},
    {"select-2p", "character select, two players ready"},
    {"stagesel", "story stage select"},
    {"card", "stage title card"},
    {"stage1", "stage 1 brawl, two players"},
    {"stage2", "stage 2 brawl"},
    {"stage3", "stage 3 brawl"},
    {"stage4", "stage 4 brawl"},
    {"solo", "stage 1, one player with control hints"},
    {"boss1", "boss: Chad Thunderchunk"},
    {"boss2", "boss: DJ Scratchmo"},
    {"boss3", "boss: Vacuubot 9000"},
    {"boss4", "boss: the Doom Ball"},
    {"horde", "horde mode"},
    {"clear", "stage clear tally"},
    {"continue", "continue countdown"},
    {"gameover", "game over"},
    {"demo", "attract-mode demo"},
    {"pause", "pause menu"},
    {"options", "options"},
    {"help", "how to play"},
    {"help-moves", "how to play: moves"},
    {"scores", "high scores"},
    {"initials", "initials entry"},
    {"ending", "the ending"},
    {"quit", "quit confirmation"},
};
#define SCENE_COUNT (sizeof(scenes) / sizeof(scenes[0]))

unsigned sg_scene_count(void) { return (unsigned)SCENE_COUNT; }
const char *sg_scene_name(unsigned i) { return i < SCENE_COUNT ? scenes[i].name : NULL; }
const char *sg_scene_description(unsigned i) { return i < SCENE_COUNT ? scenes[i].description : NULL; }

static void run(sg_app *app, int ticks)
{
    int i;
    for (i = 0; i < ticks; ++i) sg_app_tick(app);
}

/* Plays the current game with robot pads. */
static void bots(sg_app *app, int ticks, unsigned players)
{
    sg_bot b[2];
    int i;
    sg_bot_init(&b[0], 11u, 0.85f);
    sg_bot_init(&b[1], 23u, 0.8f);
    for (i = 0; i < ticks; ++i) {
        sg_pad pads[2];
        memset(pads, 0, sizeof(pads));
        sg_bot_pad(&b[0], &app->game, 0, &pads[0]);
        if (players > 1) sg_bot_pad(&b[1], &app->game, 1, &pads[1]);
        sg_game_tick(&app->game, pads);
        app->time += SG_DT;
    }
}

static void idle(sg_app *app, int ticks)
{
    sg_pad pads[2];
    int i;
    memset(pads, 0, sizeof(pads));
    for (i = 0; i < ticks; ++i) {
        sg_game_tick(&app->game, pads);
        app->time += SG_DT;
    }
}

static bool ends_with(const char *s, const char *suffix)
{
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && strcmp(s + a - b, suffix) == 0;
}

static bool build(sg_app *app, const char *name)
{
    if (!strcmp(name, "intro")) run(app, 200);
    else if (!strcmp(name, "intro-splash")) run(app, 330 + 250);
    else if (!strcmp(name, "rollcall")) run(app, 1350 + 95 + 60);
    else if (!strcmp(name, "chant")) run(app, 1350 + 380 + 200);
    else if (!strcmp(name, "villain")) run(app, 1350 + 380 + 260 + 230);
    else if (!strcmp(name, "title")) { sg_app_goto(app, SG_SCREEN_TITLE); run(app, 90); }
    else if (!strcmp(name, "select")) {
        sg_app_goto(app, SG_SCREEN_SELECT);
        app->cursor[0] = 1;
        run(app, 40);
    } else if (!strcmp(name, "select-2p")) {
        sg_app_goto(app, SG_SCREEN_SELECT);
        sg_app_action(app, SG_ACT_JOIN, true);
        app->cursor[0] = 0;
        app->cursor[1] = 3;
        app->locked[0] = app->locked[1] = true;
        run(app, 12);
        app->screen_t = 12;
    } else if (!strcmp(name, "stagesel")) {
        app->save.unlocked = 3;
        sg_app_goto(app, SG_SCREEN_STAGESEL);
        app->stagesel = 1;
        run(app, 30);
    } else if (!strcmp(name, "card")) {
        sg_app_start(app, SG_MODE_STORY, 2, 1, 2, 1);
        app->card_stage = 1;
        sg_app_goto(app, SG_SCREEN_CARD);
        run(app, 70);
    } else if (!strncmp(name, "stage", 5) && name[5] >= '1' && name[5] <= '4' && !name[6]) {
        unsigned st = (unsigned)(name[5] - '1');
        static const int scene_ticks[] = {750, 850, 750, 1150};
        sg_app_start(app, SG_MODE_STORY, 2, st, (st + 1u) % 4u, st);
        bots(app, scene_ticks[st], 2);
    } else if (!strcmp(name, "solo")) {
        sg_app_start(app, SG_MODE_STORY, 1, 2, 0, 0);
        bots(app, 330, 1);
    } else if (!strncmp(name, "boss", 4) && name[4] >= '1' && name[4] <= '4' && !name[5]) {
        unsigned st = (unsigned)(name[4] - '1');
        sg_app_start(app, SG_MODE_STORY, 2, (st + 1u) % 4u, (st + 3u) % 4u, st);
        bots(app, 200, 2);
        sg_game_skip_to_boss(&app->game);
        bots(app, st == 1 ? 525 : 420, 2);
    } else if (!strcmp(name, "horde")) {
        sg_app_start(app, SG_MODE_HORDE, 2, 3, 1, 0);
        bots(app, 1500, 2);
    } else if (!strcmp(name, "clear")) {
        sg_app_start(app, SG_MODE_STORY, 2, 0, 1, 0);
        bots(app, 200, 2);
        sg_game_skip_to_boss(&app->game);
        bots(app, 200, 2);
        {
            int i;
            for (i = 0; i < SG_MAX_ACTORS; ++i)
                if (app->game.actors[i].used && app->game.actors[i].team == 1) app->game.actors[i].hp = 1;
        }
        {
            int guard = 0;
            while (app->game.phase != SG_PHASE_CLEAR && guard++ < 6000) {
                int i;
                for (i = 0; i < SG_MAX_ACTORS; ++i)
                    if (app->game.actors[i].used && app->game.actors[i].team == 1 && app->game.actors[i].hp > 1)
                        app->game.actors[i].hp = 1;
                bots(app, 1, 2);
            }
        }
        bots(app, 150, 2);
    } else if (!strcmp(name, "continue") || !strcmp(name, "gameover")) {
        int guard = 0;
        sg_app_start(app, SG_MODE_STORY, 1, 1, 0, 0);
        bots(app, 400, 1);
        app->game.players[0].lives = 1;
        while (app->game.phase != SG_PHASE_CONTINUE && guard++ < 2000) {
            int h = app->game.players[0].actor;
            if (h >= 0 && app->game.actors[h].used && app->game.actors[h].hp > 0 && app->game.actors[h].invuln == 0)
                sg_hurt_hero(&app->game, h, 999, SG_KNOCK_DOWN, 1.0f);
            bots(app, 1, 1);
        }
        if (!strcmp(name, "continue")) {
            idle(app, 130);
        } else {
            app->game.phase = SG_PHASE_GAMEOVER;
            app->game.phase_t = 0;
            idle(app, 60);
        }
    } else if (!strcmp(name, "demo")) {
        sg_app_goto(app, SG_SCREEN_TITLE);
        app->idle_t = 100000;
        run(app, 1);
        run(app, 600);
    } else if (!strcmp(name, "pause") || !strcmp(name, "options") || !strcmp(name, "help") ||
               !strcmp(name, "help-moves") || !strcmp(name, "quit")) {
        sg_app_start(app, SG_MODE_STORY, 1, 0, 0, 0);
        bots(app, 500, 1);
        sg_app_pause(app);
        if (!strcmp(name, "options")) {
            app->pause_row = 1;
            sg_app_action(app, SG_ACT_CONFIRM, true);
            app->options_row = 1;
        } else if (!strcmp(name, "help") || !strcmp(name, "help-moves")) {
            sg_app_action(app, SG_ACT_HELP, true);
            if (!strcmp(name, "help-moves")) app->help_page = 1;
        } else if (!strcmp(name, "quit")) {
            sg_app_action(app, SG_ACT_QUIT, true);
        }
    } else if (!strcmp(name, "scores")) {
        sg_app_goto(app, SG_SCREEN_TITLE);
        app->menu_row = 4;
        sg_app_action(app, SG_ACT_CONFIRM, true);
        app->last_rank = 2;
        run(app, 1);
    } else if (!strcmp(name, "initials")) {
        sg_app_start(app, SG_MODE_STORY, 1, 1, 0, 2);
        app->game.players[0].score = 131250;
        app->initials_player = 0;
        memcpy(app->initials, "MAB", 4);
        app->initials_pos = 1;
        sg_app_goto(app, SG_SCREEN_INITIALS);
        run(app, 20);
    } else if (!strcmp(name, "ending")) {
        sg_app_start(app, SG_MODE_STORY, 2, 0, 3, 3);
        app->game.players[0].score = 254300;
        app->game.players[1].score = 198750;
        app->save.wins = 3;
        sg_app_goto(app, SG_SCREEN_ENDING);
        run(app, 1100);
    } else {
        return false;
    }
    return true;
}

bool sg_scene_render(const char *name, const char *output, int w, int h, FILE *err)
{
    static sg_app app;
    static struct sg_art art;
    static struct sg_renderer renderer;
    sr_canvas canvas;
    bool ok;
    if (w <= 0 || h <= 0) {
        w = 1600;
        h = 900;
    }
    (void)sg_art_load(&art);
    sg_renderer_init(&renderer, &art);
    sg_app_init(&app, NULL, NULL, &art, NULL, 12345u);
    if (!build(&app, name)) {
        if (err) fprintf(err, "screemage-nukem-dingie-gerbils: unknown scene '%s' (see --list-scenes)\n", name);
        sg_renderer_free(&renderer);
        sg_art_free(&art);
        return false;
    }
    if (!sr_canvas_init(&canvas, w, h)) {
        sg_renderer_free(&renderer);
        sg_art_free(&art);
        return false;
    }
    sg_app_render(&app, &renderer, &canvas);
    ok = ends_with(output, ".ppm") ? sr_write_ppm(&canvas, output) : sg_png_write(&canvas, output);
    if (!ok && err) fprintf(err, "screemage-nukem-dingie-gerbils: could not write %s\n", output);
    sr_canvas_free(&canvas);
    sg_renderer_free(&renderer);
    sg_art_free(&art);
    return ok;
}
