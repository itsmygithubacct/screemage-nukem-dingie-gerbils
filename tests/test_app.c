/* App: settings and save codecs, score tables, screen flow, select and
 * join, pause and quit, initials, input routing for split keyboards,
 * legacy terminals and gamepads. */
#include "sg_app.h"
#include "sg_input.h"
#include "sg_scores.h"
#include "test_util.h"

#include <string.h>
#include <unistd.h>
#ifdef __linux__
#include <linux/joystick.h>
#endif

static sg_app app;
static unsigned saved_settings, saved_scores;

static bool on_settings(void *user, const sg_settings *s)
{
    (void)user;
    (void)s;
    saved_settings++;
    return true;
}

static bool on_scores(void *user, const sg_save *s)
{
    (void)user;
    (void)s;
    saved_scores++;
    return true;
}

static void fresh(void)
{
    sg_app_storage st;
    memset(&st, 0, sizeof(st));
    st.save_settings = on_settings;
    st.save_scores = on_scores;
    saved_settings = saved_scores = 0;
    sg_app_init(&app, NULL, NULL, NULL, &st, 42u);
}

static void ticks(int n)
{
    while (n-- > 0) sg_app_tick(&app);
}

static void press(sg_action a)
{
    ticks(10);   /* screens ignore presses for a few ticks after they open */
    sg_app_action(&app, a, true);
    sg_app_tick(&app);
    sg_app_action(&app, a, false);
    sg_app_tick(&app);
}

static void test_settings_codec(void)
{
    sg_settings s, d;
    uint8_t buf[64];
    size_t n = 0;
    sg_settings_default(&s);
    CHECK(s.difficulty == SG_DIFF_NORMAL);
    CHECK(s.master <= 10 && s.music <= 10 && s.sfx <= 10);
    s.master = 3;
    s.music = 7;
    s.shake = 0;
    s.renderer = SG_RENDERER_SCALAR;
    CHECK(sg_settings_encode(&s, buf, sizeof(buf), &n));
    CHECK(n > 0 && n <= sizeof(buf));
    memset(&d, 0, sizeof(d));
    CHECK(sg_settings_decode(buf, n, &d));
    CHECK(memcmp(&s, &d, sizeof(s)) == 0);
    CHECK(!sg_settings_decode(buf, n - 1, &d));
    buf[0] ^= 0xffu;
    CHECK(!sg_settings_decode(buf, n, &d));
    CHECK(!sg_settings_encode(&s, buf, 4, &n));
}

static void test_settings_decode_clamps(void)
{
    sg_settings s, d;
    uint8_t buf[64];
    size_t n = 0;
    sg_settings_default(&s);
    CHECK(sg_settings_encode(&s, buf, sizeof(buf), &n));
    /* volume bytes far out of range must not survive decoding */
    {
        size_t i;
        for (i = 6; i < n; ++i) buf[i] = 0xee;
    }
    if (sg_settings_decode(buf, n, &d)) {
        CHECK(d.master <= 10 && d.music <= 10 && d.sfx <= 10);
        CHECK(d.difficulty < SG_DIFF_COUNT);
        CHECK(d.shake <= 2 && d.flash <= 1 && d.renderer <= SG_RENDERER_SCALAR);
    }
}

static void test_scores(void)
{
    sg_score_table t;
    sg_score_entry e;
    int i;
    char name[4] = {'a', '!', 'Z', 0};
    memset(&t, 0, sizeof(t));
    memset(&e, 0, sizeof(e));
    CHECK(sg_score_rank(&t, 10u) == 0);
    for (i = 0; i < 12; ++i) {
        e.score = (uint32_t)(1000 * (i + 1));
        memcpy(e.name, "ABC", 4);
        CHECK(sg_score_insert(&t, &e) >= 0 || i >= SG_SCORE_ENTRIES);
    }
    CHECK(t.count == SG_SCORE_ENTRIES);
    CHECK(t.entries[0].score == 12000u);
    for (i = 1; i < (int)t.count; ++i) CHECK(t.entries[i - 1].score >= t.entries[i].score);
    CHECK(sg_score_rank(&t, 100u) == -1);
    e.score = 12000u;
    memcpy(e.name, "TIE", 4);
    CHECK(sg_score_insert(&t, &e) == 1);   /* ties go after */
    sg_score_name_sanitize(name);
    CHECK(name[0] == 'A' && name[1] == ' ' && name[2] == 'Z' && name[3] == 0);
}

static void test_save_codec(void)
{
    sg_save s, d;
    uint8_t buf[SG_SAVE_MAX_BYTES];
    size_t n = 0;
    sg_save_default(&s);
    CHECK(s.unlocked == 1);
    s.unlocked = 3;
    s.wins = 2;
    s.best_wave = 17;
    s.story.count = 1;
    memcpy(s.story.entries[0].name, "MBL", 4);
    s.story.entries[0].score = 98000u;
    s.story.entries[0].hero = SG_HERO_MABEL;
    CHECK(sg_save_encode(&s, buf, sizeof(buf), &n));
    memset(&d, 0, sizeof(d));
    CHECK(sg_save_decode(buf, n, &d));
    CHECK(d.unlocked == 3 && d.wins == 2 && d.best_wave == 17);
    CHECK(d.story.count == 1 && d.story.entries[0].score == 98000u);
    CHECK(strcmp(d.story.entries[0].name, "MBL") == 0);
    CHECK(!sg_save_decode(buf, n / 2, &d));
}

static void test_boot_to_title_to_game(void)
{
    int t;
    fresh();
    CHECK(app.screen == SG_SCREEN_INTRO);
    press(SG_ACT_CONFIRM);
    CHECK(app.screen == SG_SCREEN_TITLE);
    CHECK(app.menu_row == 0);
    press(SG_ACT_CONFIRM);   /* story */
    CHECK(app.screen == SG_SCREEN_SELECT);
    press(SG_ACT_RIGHT);
    CHECK(app.cursor[0] == 1);
    press(SG_ACT_CONFIRM);   /* lock in Mabel */
    CHECK(app.locked[0]);
    for (t = 0; t < 400 && app.screen != SG_SCREEN_GAME; ++t) ticks(1);
    CHECK(app.screen == SG_SCREEN_GAME);
    CHECK(app.game.players[0].hero == SG_HERO_MABEL);
    CHECK(!app.game.players[1].joined);
}

static void test_join_and_unique_heroes(void)
{
    int t;
    fresh();
    press(SG_ACT_CONFIRM);
    press(SG_ACT_CONFIRM);
    CHECK(app.screen == SG_SCREEN_SELECT);
    press(SG_ACT_JOIN);
    CHECK(app.p2_joined);
    CHECK(sg_app_split_keys(&app));
    press(SG_ACT_P1_ATTACK);   /* P1 locks Wedge */
    CHECK(app.locked[0]);
    /* P2's cursor never rests on a hero P1 has locked */
    {
        int k;
        for (k = 0; k < 8; ++k) {
            press(SG_ACT_P2_LEFT);
            CHECK(app.cursor[1] != app.cursor[0]);
        }
    }
    press(SG_ACT_P2_ATTACK);
    CHECK(app.locked[1]);
    CHECK(app.cursor[0] != app.cursor[1]);
    for (t = 0; t < 400 && app.screen != SG_SCREEN_GAME; ++t) ticks(1);
    CHECK(app.screen == SG_SCREEN_GAME);
    CHECK(app.game.players[1].joined);
    CHECK(app.game.players[0].hero != app.game.players[1].hero);
}

static void test_pause_and_quit_confirm(void)
{
    sg_input_router r;
    fresh();
    sg_input_router_init(&r, false, false);
    sg_app_start(&app, SG_MODE_STORY, 1, 0, 1, 0);
    CHECK(app.screen == SG_SCREEN_GAME);
    sg_input_key(&r, &app, KITTYKB_KEY_ESCAPE, 0, SG_KEY_PRESS);
    CHECK(app.overlay == SG_OVERLAY_PAUSE);
    sg_input_key(&r, &app, KITTYKB_KEY_ESCAPE, 0, SG_KEY_REPEAT);
    sg_input_key(&r, &app, KITTYKB_KEY_ESCAPE, 0, SG_KEY_RELEASE);
    CHECK(app.overlay == SG_OVERLAY_PAUSE && !sg_app_should_quit(&app));
    {
        uint64_t tick = app.game.tick;
        ticks(30);
        CHECK(app.game.tick == tick);   /* frozen */
    }
    sg_input_key(&r, &app, KITTYKB_KEY_ESCAPE, 0, SG_KEY_PRESS);
    sg_input_key(&r, &app, KITTYKB_KEY_ESCAPE, 0, SG_KEY_RELEASE);
    CHECK(app.overlay == SG_OVERLAY_NONE && !sg_app_should_quit(&app));
    sg_input_router_close(&r);
    press(SG_ACT_QUIT);
    CHECK(app.overlay == SG_OVERLAY_CONFIRM_QUIT);
    CHECK(!sg_app_should_quit(&app));
    press(SG_ACT_BACK);
    CHECK(app.overlay != SG_OVERLAY_CONFIRM_QUIT);
    CHECK(!sg_app_should_quit(&app));
    sg_app_pause(&app);
    CHECK(app.overlay == SG_OVERLAY_PAUSE);
}

static void test_quit_on_every_screen(void)
{
    int screen;
    for (screen = 0; screen < SG_SCREEN_COUNT; ++screen) {
        fresh();
        sg_app_goto(&app, (sg_screen)screen);
        sg_app_action(&app, SG_ACT_QUIT, true);
        sg_app_action(&app, SG_ACT_QUIT, false);
        CHECK(app.overlay == SG_OVERLAY_CONFIRM_QUIT);
        CHECK(app.confirm_row == 1);
        CHECK(!sg_app_should_quit(&app));
        ticks(240);
        CHECK(app.overlay == SG_OVERLAY_CONFIRM_QUIT);
        press(SG_ACT_QUIT);
        CHECK(sg_app_should_quit(&app));
    }
}

static void test_q_is_still_an_initial(void)
{
    sg_input_router r;
    fresh();
    sg_app_goto(&app, SG_SCREEN_INITIALS);
    sg_input_router_init(&r, false, false);
    sg_input_key(&r, &app, 'q', 'q', SG_KEY_PRESS);
    sg_input_key(&r, &app, 'q', 0, SG_KEY_RELEASE);
    CHECK(app.initials[0] == 'Q');
    CHECK(app.overlay == SG_OVERLAY_NONE);
    CHECK(!sg_app_should_quit(&app));
    sg_input_router_close(&r);
}

static void test_options_change_and_save(void)
{
    uint8_t before;
    fresh();
    press(SG_ACT_CONFIRM);
    sg_app_goto(&app, SG_SCREEN_TITLE);
    app.menu_row = 2;   /* options */
    press(SG_ACT_CONFIRM);
    CHECK(app.overlay == SG_OVERLAY_OPTIONS);
    app.options_row = 1;   /* master volume */
    before = app.settings.master;
    press(SG_ACT_LEFT);
    CHECK(app.settings.master == before - 1);
    press(SG_ACT_BACK);
    CHECK(app.overlay == SG_OVERLAY_NONE);
    CHECK(saved_settings >= 1u);
}

static void test_initials_entry(void)
{
    int t;
    fresh();
    sg_app_start(&app, SG_MODE_STORY, 1, SG_HERO_DOODLE, 0, 0);
    app.game.players[0].score = 777777u;
    app.game.phase = SG_PHASE_GAMEOVER;
    app.game.phase_t = 0;
    for (t = 0; t < 2000 && app.screen == SG_SCREEN_GAME; ++t) ticks(1);
    CHECK(app.screen == SG_SCREEN_INITIALS);
    CHECK(strncmp(app.initials, "DOO", 3) == 0);
    sg_app_text(&app, 'z');
    sg_app_text(&app, 'a');
    sg_app_text(&app, 'p');
    ticks(1);
    CHECK(strcmp(app.initials, "ZAP") == 0);
    press(SG_ACT_CONFIRM);
    for (t = 0; t < 10 && app.screen == SG_SCREEN_INITIALS; ++t) press(SG_ACT_CONFIRM);
    CHECK(app.screen == SG_SCREEN_TITLE);
    CHECK(app.save.story.count >= 1);
    CHECK(app.save.story.entries[0].score == 777777u);
    CHECK(strcmp(app.save.story.entries[0].name, "ZAP") == 0);
    CHECK(saved_scores >= 1u);
}

static void test_attract_cycle(void)
{
    int t;
    bool demo = false;
    fresh();
    press(SG_ACT_CONFIRM);
    CHECK(app.screen == SG_SCREEN_TITLE);
    for (t = 0; t < 60 * 60 && !demo; ++t) {
        ticks(1);
        demo = app.screen == SG_SCREEN_DEMO || app.screen == SG_SCREEN_INTRO;
    }
    CHECK(demo);
    press(SG_ACT_CONFIRM);
    CHECK(app.screen == SG_SCREEN_TITLE);
}

#ifdef __linux__
/* Feed the same connection snapshots and input changes as a Linux joystick. */
static void pad_report(int fd, uint8_t type, uint8_t control, int16_t value)
{
    const struct js_event report = {0, value, type, control};
    CHECK(write(fd, &report, sizeof report) == (ssize_t)sizeof report);
}

static void test_pad_connection(void)
{
    static sg_input_router r;
    int fd[2];
    if (pipe(fd) != 0) {
        CHECK(false);
        return;
    }
    fresh();
    sg_app_start(&app, SG_MODE_STORY, 1, 0, 1, 0);
    sg_input_router_init(&r, false, true);
    CHECK(kittyin_gamepads_set_directory(&r.pads, "/nonexistent-test-pads"));
    CHECK(kittyin_gamepads_attach_fd(&r.pads, 0, fd[0], "test controller", 8, 12));
    pad_report(fd[1], JS_EVENT_BUTTON | JS_EVENT_INIT, 0, 1);
    pad_report(fd[1], JS_EVENT_AXIS | JS_EVENT_INIT, 0, -32767);
    sg_input_step(&r, &app, 0.01, 0);
    CHECK(!app.held[SG_ACT_P1_JUMP] && !app.held[SG_ACT_P1_LEFT]);
    pad_report(fd[1], JS_EVENT_AXIS, 0, 32767);
    pad_report(fd[1], JS_EVENT_BUTTON, 0, 1);
    sg_input_step(&r, &app, 0.01, 10);
    CHECK(app.held[SG_ACT_P1_RIGHT] && app.held[SG_ACT_P1_JUMP]);
    sg_input_key(&r, &app, 'd', 'd', SG_KEY_PRESS);
    close(fd[1]);
    sg_input_step(&r, &app, 0.01, 20);
    CHECK(app.held[SG_ACT_P1_RIGHT] && !app.held[SG_ACT_P1_JUMP]);
    sg_input_key(&r, &app, 'd', 'd', SG_KEY_RELEASE);
    CHECK(!app.held[SG_ACT_P1_RIGHT]);
    sg_input_router_close(&r);
}
#endif

static void test_input_mapping(void)
{
    sg_key_map m;
    fresh();
    press(SG_ACT_CONFIRM);
    m = sg_input_map_key(&app, 'w');
    CHECK(m.hold[0] == SG_ACT_P1_UP);
    m = sg_input_map_key(&app, KITTYKB_KEY_UP);
    CHECK(m.hold[0] == SG_ACT_P1_UP);
    CHECK(m.pulse == SG_ACT_UP && m.repeat_pulse);
    m = sg_input_map_key(&app, KITTYKB_KEY_ENTER);
    CHECK(m.pulse == SG_ACT_CONFIRM);
    m = sg_input_map_key(&app, KITTYKB_KEY_ESCAPE);
    CHECK(m.pulse == SG_ACT_BACK);
    m = sg_input_map_key(&app, 'p');
    CHECK(m.pulse == SG_ACT_PAUSE);
    m = sg_input_map_key(&app, 'f');
    CHECK(m.hold[0] == SG_ACT_P1_ATTACK);
    /* split keyboard: arrows and J/K/L belong to player 2 */
    app.p2_joined = true;
    sg_app_goto(&app, SG_SCREEN_GAME);
    CHECK(sg_app_split_keys(&app));
    m = sg_input_map_key(&app, KITTYKB_KEY_UP);
    CHECK(m.hold[0] == SG_ACT_P2_UP);
    m = sg_input_map_key(&app, 'j');
    CHECK(m.hold[0] == SG_ACT_P2_ATTACK);
    m = sg_input_map_key(&app, 'w');
    CHECK(m.hold[0] == SG_ACT_P1_UP);
}

static void test_router_kitty_and_legacy(void)
{
    sg_input_router r;
    int i;
    fresh();
    sg_app_start(&app, SG_MODE_STORY, 1, 0, 1, 0);
    sg_input_router_init(&r, false, false);
    sg_input_key(&r, &app, 'd', 'd', SG_KEY_PRESS);
    CHECK(app.held[SG_ACT_P1_RIGHT]);
    sg_input_step(&r, &app, 2.0, 2000);
    CHECK(app.held[SG_ACT_P1_RIGHT]);   /* kitty: held until released */
    sg_input_key(&r, &app, 'd', 'd', SG_KEY_RELEASE);
    CHECK(!app.held[SG_ACT_P1_RIGHT]);
    sg_input_router_close(&r);

    sg_input_router_init(&r, true, false);
    sg_input_key(&r, &app, 'd', 'd', SG_KEY_PRESS);
    CHECK(app.held[SG_ACT_P1_RIGHT]);
    for (i = 0; i < 120; ++i) sg_input_step(&r, &app, 1.0 / 60.0, 1000 + i * 16);
    CHECK(!app.held[SG_ACT_P1_RIGHT]);   /* legacy: times out */
    /* a quick tap of attack still reaches the game as a press */
    {
        unsigned hits = app.game.players[0].hits;
        int h = app.game.players[0].actor, t;
        bool attacked = false;
        (void)hits;
        for (t = 0; t < 600 && app.game.phase != SG_PHASE_PLAY; ++t) sg_app_tick(&app);
        h = app.game.players[0].actor;
        sg_input_key(&r, &app, 'f', 'f', SG_KEY_PRESS);
        for (t = 0; t < 12 && !attacked; ++t) {
            sg_input_step(&r, &app, 1.0 / 60.0, 4000 + t * 16);
            sg_app_tick(&app);
            attacked = h >= 0 && app.game.actors[h].state == SG_ST_ATTACK;
        }
        CHECK(attacked);
    }
    sg_input_release_all(&r, &app);
    for (i = 0; i < SG_ACT_COUNT; ++i) CHECK(!app.held[i]);
    sg_input_router_close(&r);
}

static void test_songs_follow_screens(void)
{
    unsigned title, game;
    fresh();
    press(SG_ACT_CONFIRM);
    title = sg_app_song(&app);
    sg_app_start(&app, SG_MODE_STORY, 1, 0, 1, 2);
    ticks(5);
    game = sg_app_song(&app);
    CHECK(title != game);
}

int main(void)
{
    RUN(test_settings_codec);
    RUN(test_settings_decode_clamps);
    RUN(test_scores);
    RUN(test_save_codec);
    RUN(test_boot_to_title_to_game);
    RUN(test_join_and_unique_heroes);
    RUN(test_pause_and_quit_confirm);
    RUN(test_quit_on_every_screen);
    RUN(test_q_is_still_an_initial);
    RUN(test_options_change_and_save);
    RUN(test_initials_entry);
    RUN(test_attract_cycle);
#ifdef __linux__
    RUN(test_pad_connection);
#endif
    RUN(test_input_mapping);
    RUN(test_router_kitty_and_legacy);
    RUN(test_songs_follow_screens);
    return test_summary("app");
}
