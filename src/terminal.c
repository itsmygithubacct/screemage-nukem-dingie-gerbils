/* Kitty-graphics terminal front end. */
#include "sg_input.h"
#include "sg_session.h"

#include "kilix_game_runtime.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct term_state {
    sg_session *session;
    sg_input_router router;
    uint8_t *rgba;
    size_t rgba_size;
    double clock;
    bool started;
} term_state;

static bool term_start(kilix_game_host *host, void *user)
{
    term_state *t = user;
    kittyts_session *ts = kilix_game_host_terminal(host);
    sg_input_router_init(&t->router, !kittyts_has_release_events(ts), true);
    t->started = true;
    return sg_session_resize(t->session, kittyts_width(ts), kittyts_height(ts));
}

static void term_event(kilix_game_host *host, void *user, const kittyin_event *e)
{
    term_state *t = user;
    sg_app *app = &t->session->app;
    if (e->kind == KITTYIN_EVENT_KEY) {
        const kittykb_event *k = &e->data.key;
        /* In raw mode Ctrl+C arrives as input, either ETX or a Kitty chord. */
        if (k->action == KITTYKB_ACTION_PRESS &&
            (k->key == 3u ||
             ((k->modifiers & KITTYKB_MOD_CTRL) &&
              (kittykb_event_matches_key(k, 'c') || kittykb_event_matches_key(k, 'C'))))) {
            sg_input_release_all(&t->router, app);
            kilix_game_host_request_stop(host);
            return;
        }
        sg_key_phase phase = k->action == KITTYKB_ACTION_RELEASE ? SG_KEY_RELEASE
                           : k->action == KITTYKB_ACTION_REPEAT ? SG_KEY_REPEAT : SG_KEY_PRESS;
        uint32_t text = k->text_length ? k->text[0] : 0u;
        sg_input_key(&t->router, app, k->key, text, phase);
    } else if (e->kind == KITTYIN_EVENT_MOUSE) {
        const kittyin_mouse_event *m = &e->data.mouse;
        if (m->pixel_coordinates) sg_app_pointer(app, m->x, m->y);
        if (m->action == KITTYIN_MOUSE_PRESS || m->action == KITTYIN_MOUSE_RELEASE)
            sg_input_mouse(&t->router, app, m->button, m->action == KITTYIN_MOUSE_PRESS);
        else if (m->action == KITTYIN_MOUSE_WHEEL && m->wheel_y)
            sg_app_wheel(app, m->wheel_y > 0 ? 1 : -1);
    } else if (e->kind == KITTYIN_EVENT_FOCUS && !e->data.focus.focused) {
        sg_input_release_all(&t->router, app);
        sg_app_pause(app);
    }
}

static bool term_step(kilix_game_host *host, void *user, double seconds)
{
    term_state *t = user;
    t->clock += seconds;
    sg_input_step(&t->router, &t->session->app, seconds, (int64_t)(t->clock * 1000.0));
    sg_app_tick(&t->session->app);
    if (sg_app_should_quit(&t->session->app)) kilix_game_host_request_stop(host);
    return true;
}

static bool term_render(kilix_game_host *host, void *user, double alpha)
{
    term_state *t = user;
    kittyts_session *ts = kilix_game_host_terminal(host);
    int w = 0, h = 0;
    size_t need;
    (void)alpha;
    if (kittyts_check_resize(ts, &w, &h)) {
        if (!sg_session_resize(t->session, w, h)) return false;
    }
    sg_session_render(t->session);
    sg_session_audio(t->session, 1.0 / 60.0);
    need = (size_t)t->session->canvas.w * (size_t)t->session->canvas.h * 4u;
    if (need > t->rgba_size) {
        uint8_t *p = realloc(t->rgba, need);
        if (!p) return false;
        t->rgba = p;
        t->rgba_size = need;
    }
    if (!sr_pack_rgba(&t->session->canvas, t->rgba, need)) return false;
    return kittyts_present(ts, t->rgba, t->session->canvas.w, t->session->canvas.h);
}

static void term_stop(kilix_game_host *host, void *user)
{
    term_state *t = user;
    (void)host;
    sg_input_router_close(&t->router);
    free(t->rgba);
    t->rgba = NULL;
}

int sg_terminal_run(sg_session *session)
{
    static term_state state;
    kilix_game_host host;
    kilix_game_host_options options;
    kilix_game_host_callbacks callbacks = {term_start, term_event, term_step, term_render, term_stop};
    int rc;
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        fputs("screemage-nukem-dingie-gerbils: needs an interactive terminal with Kitty graphics (kitty,\n"
              "Ghostty, WezTerm, Konsole), or a Wayland session for the GPU window.\n"
              "Try --render-test for a screenshot.\n",
              stderr);
        return 1;
    }
    memset(&state, 0, sizeof(state));
    state.session = session;
    kilix_game_host_options_init(&options);
    options.clock.step_ns = INT64_C(1000000000) / SG_TICK_HZ;
    options.clock.max_steps_per_frame = 12;
    options.terminal.framebuffer.min_width = 64;
    options.terminal.framebuffer.min_height = 64;
    options.terminal.framebuffer.max_width = 2560;
    options.terminal.framebuffer.max_height = 1440;
    options.terminal.mouse_tracking = KITTYIN_MOUSE_TRACKING_MOTION;
    options.terminal.pixel_mouse = true;
    options.terminal.focus_events = true;
    /* A terminal that is still opening its tab can answer the graphics
     * probe late: wait longer, then start once more, so a late reply
     * still counts instead of ending the game before it starts. */
    options.terminal.framebuffer.probe_timeout_ms = 3000;
    rc = kilix_game_host_run(&host, &options, &callbacks, &state);
    if (rc != EXIT_SUCCESS && host.terminal_errno == ENOTSUP &&
        host.suspension_count == 0)
        rc = kilix_game_host_run(&host, &options, &callbacks, &state);
    if (rc != 0 && !state.started)
        fputs("screemage-nukem-dingie-gerbils: this terminal did not accept Kitty graphics and keyboard modes.\n"
              "Use a Kitty-graphics terminal, or --renderer=gl in a Wayland session.\n",
              stderr);
    return rc;
}
