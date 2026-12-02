#include "sg_session.h"
#include "sg_gpu.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define SETTINGS_FILE "settings.kxps"
#define SCORES_FILE "scores.kxhs"
#define SAVE_MAX 4096

kilixstate_result sg_persist_open(kilixstate_store *store, const char *base, const char *filename, size_t max)
{
    kilixstate_options options;
    kilixstate_options_init(&options);
    options.app_id = "screemage-nukem-dingie-gerbils";
    options.filename = filename;
    options.base_directory = base;
    options.max_payload = max;
    options.format = KILIXSTATE_FORMAT_CRC32;
    return kilixstate_store_init(store, &options);
}

bool sg_persist_load_settings(kilixstate_store *store, sg_settings *settings)
{
    uint8_t bytes[64];
    size_t size = 0;
    if (kilixstate_load(store, bytes, sizeof(bytes), &size) != KILIXSTATE_OK) return false;
    return sg_settings_decode(bytes, size, settings);
}

bool sg_persist_save_settings(kilixstate_store *store, const sg_settings *settings)
{
    uint8_t bytes[64];
    size_t size = 0;
    return sg_settings_encode(settings, bytes, sizeof(bytes), &size) &&
           kilixstate_save(store, bytes, size) == KILIXSTATE_OK;
}

bool sg_persist_load_save(kilixstate_store *store, sg_save *save)
{
    uint8_t bytes[SAVE_MAX];
    size_t size = 0;
    if (kilixstate_load(store, bytes, sizeof(bytes), &size) != KILIXSTATE_OK) return false;
    return sg_save_decode(bytes, size, save);
}

bool sg_persist_save_save(kilixstate_store *store, const sg_save *save)
{
    uint8_t bytes[SAVE_MAX];
    size_t size = 0;
    return sg_save_encode(save, bytes, sizeof(bytes), &size) && kilixstate_save(store, bytes, size) == KILIXSTATE_OK;
}

static bool save_settings_cb(void *user, const sg_settings *settings)
{
    sg_session *s = user;
    sg_audio_set_volumes(&s->audio, settings);
    return s->settings_ready && sg_persist_save_settings(&s->settings_store, settings);
}

static bool save_scores_cb(void *user, const sg_save *save)
{
    sg_session *s = user;
    return s->scores_ready && sg_persist_save_save(&s->scores_store, save);
}

bool sg_session_open(sg_session *s, const sg_launch *launch)
{
    sg_settings settings;
    sg_save save;
    sg_app_storage storage;
    uint32_t seed = (uint32_t)time(NULL) ^ 0x9e3779b9u;
    memset(s, 0, sizeof(*s));
    sg_settings_default(&settings);
    sg_save_default(&save);
    s->settings_ready = sg_persist_open(&s->settings_store, NULL, SETTINGS_FILE, 64) == KILIXSTATE_OK;
    s->scores_ready = sg_persist_open(&s->scores_store, NULL, SCORES_FILE, SAVE_MAX) == KILIXSTATE_OK;
    if (s->settings_ready) (void)sg_persist_load_settings(&s->settings_store, &settings);
    if (s->scores_ready) {
        sg_save loaded;
        if (sg_persist_load_save(&s->scores_store, &loaded)) save = loaded;
    }
    if (launch && launch->difficulty >= 0 && launch->difficulty < SG_DIFF_COUNT)
        settings.difficulty = (uint8_t)launch->difficulty;
    (void)sg_art_load(&s->art);
    sg_renderer_init(&s->renderer, &s->art);
    storage.user = s;
    storage.save_settings = save_settings_cb;
    storage.save_scores = save_scores_cb;
    sg_app_init(&s->app, &settings, &save, &s->art, &storage, seed);
    if (launch && launch->skip_intro) {
        s->app.booting = false;
        sg_app_goto(&s->app, SG_SCREEN_TITLE);
    }
    s->audio_ready = sg_audio_init(&s->audio, &s->app.settings);
    return true;
}

void sg_session_close(sg_session *s)
{
    if (s->settings_ready) {
        (void)sg_persist_save_settings(&s->settings_store, &s->app.settings);
        kilixstate_store_close(&s->settings_store);
    }
    if (s->scores_ready) kilixstate_store_close(&s->scores_store);
    if (s->audio_ready) sg_audio_shutdown(&s->audio);
    sr_canvas_free(&s->canvas);
    sg_renderer_free(&s->renderer);
    sg_art_free(&s->art);
}

bool sg_session_resize(sg_session *s, int width, int height)
{
    if (width < 64) width = 64;
    if (height < 64) height = 64;
    if (s->canvas.px && s->canvas.w == width && s->canvas.h == height) return true;
    sr_canvas_free(&s->canvas);
    return sr_canvas_init(&s->canvas, width, height);
}

void sg_session_render(sg_session *s)
{
    if (s->canvas.px) sg_app_render(&s->app, &s->renderer, &s->canvas);
}

void sg_session_audio(sg_session *s, double seconds)
{
    if (s->audio_ready) {
        sg_audio_frame(&s->audio, &s->app, seconds);
    } else {
        sg_cue_event e;
        unsigned c;
        while (sg_app_pop_cue(&s->app, &c)) {
        }
        while (sg_game_pop_cue(&s->app.game, &e)) {
        }
    }
}

int sg_run(const sg_launch *launch)
{
    static sg_session session;
    unsigned renderer;
    int rc = 2;
    if (!sg_session_open(&session, launch)) return 1;
    renderer = launch && launch->renderer_forced ? launch->renderer : session.app.settings.renderer;
    if (renderer != SG_RENDERER_SCALAR) {
        rc = sg_gpu_run(&session);
        if (rc == 2 && renderer == SG_RENDERER_GL && launch && launch->renderer_forced) {
            fputs("screemage-nukem-dingie-gerbils: the GPU window is unavailable here (needs a Wayland session"
                  " with EGL and GLES2); try --renderer=scalar\n", stderr);
            sg_session_close(&session);
            return 1;
        }
    }
    if (rc == 2) rc = sg_terminal_run(&session);
    sg_session_close(&session);
    return rc;
}
