#include "sg_audio.h"
#include "sg_app.h"
#include "sg_paths.h"
#include "sg_sfx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static kilix_game_audio_cue_spec cue_specs[SG_CUE_COUNT];
static char cue_paths[SG_CUE_COUNT][48];

static void build_specs(void)
{
    unsigned i;
    for (i = 0; i < SG_CUE_COUNT; ++i) {
        snprintf(cue_paths[i], sizeof(cue_paths[i]), "assets/audio/%s.wav", sg_sfx_name(i));
        cue_specs[i].cue = i;
        cue_specs[i].variant = 0;
        cue_specs[i].relative_path = cue_paths[i];
        cue_specs[i].gain = 1.0f;
        cue_specs[i].pitch = 1.0f;
        cue_specs[i].required = false;
    }
}

double sg_audio_min_gap(unsigned cue)
{
    switch (cue) {
    case SG_CUE_WHOOSH: case SG_CUE_LAND: return 0.04;
    case SG_CUE_HIT_LIGHT: case SG_CUE_ENEMY_HURT: return 0.035;
    case SG_CUE_HIT_HEAVY: case SG_CUE_STICK: case SG_CUE_HAMMER: case SG_CUE_YOYO: case SG_CUE_BONK:
    case SG_CUE_CLANG: return 0.05;
    case SG_CUE_MENU_MOVE: return 0.03;
    case SG_CUE_STEAM: case SG_CUE_VACUUM: case SG_CUE_LASER: case SG_CUE_ALARM: return 0.4;
    case SG_CUE_CONTINUE: return 0.5;
    default: return 0.07;
    }
}

static bool is_ui(unsigned cue)
{
    return cue == SG_CUE_MENU_MOVE || cue == SG_CUE_MENU_SELECT || cue == SG_CUE_MENU_BACK || cue == SG_CUE_START;
}

static void generator(float *dst, size_t frames, void *user)
{
    sg_music_render(user, dst, frames, SG_SFX_RATE);
}

bool sg_audio_init(sg_audio *a, const sg_settings *settings)
{
    kilix_game_audio_options o;
    char root[4096], error[256];
    memset(a, 0, sizeof(*a));
    sg_music_init(&a->music);
    if (getenv("SCREEMAGE_MUTE")) return false;
    build_specs();
    if (!sg_data_root(root, sizeof(root))) return false;
    kilix_game_audio_options_init(&o);
    o.cue_count = SG_CUE_COUNT;
    o.random_seed = 7u;
    o.data.local_root = root;
    o.cues = cue_specs;
    o.cue_spec_count = SG_CUE_COUNT;
    o.mixer.sample_rate = SG_SFX_RATE;
    o.mixer.max_voices = 28;
    o.mixer.output_channels = 2;
    o.start_mixer = true;
    o.require_mixer = true;
    if (!kilix_game_audio_init(&a->audio, &o, error, sizeof(error))) return false;
    a->ready = true;
    pcmmix_set_generator(&a->audio.mixer, generator, &a->music);
    sg_audio_set_volumes(a, settings);
    return true;
}

void sg_audio_shutdown(sg_audio *a)
{
    if (!a->ready) return;
    pcmmix_set_generator(&a->audio.mixer, NULL, NULL);
    kilix_game_audio_shutdown(&a->audio);
    a->ready = false;
}

void sg_audio_set_volumes(sg_audio *a, const sg_settings *s)
{
    float master = (float)s->master / 10.0f;
    if (!a->ready) return;
    kilix_game_audio_set_bus(&a->audio, KILIX_GAME_AUDIO_BUS_MASTER, master);
    kilix_game_audio_set_bus(&a->audio, KILIX_GAME_AUDIO_BUS_SFX, (float)s->sfx / 10.0f);
    kilix_game_audio_set_bus(&a->audio, KILIX_GAME_AUDIO_BUS_UI, (float)s->sfx / 10.0f);
    /* The generator mixes after the buses, so it carries master itself. */
    atomic_store(&a->music.gain_milli, (unsigned)(master * (float)s->music / 10.0f * 0.5f * 1000.0f));
}

static void play(sg_audio *a, unsigned cue, float gain, float pan, unsigned *played)
{
    if (!a->ready || cue >= SG_CUE_COUNT || *played >= 10u) return;
    if (a->last_play[cue] > 0.0 && a->clock - a->last_play[cue] < sg_audio_min_gap(cue)) return;
    a->last_play[cue] = a->clock;
    (void)kilix_game_audio_play_pan(&a->audio, cue, is_ui(cue) ? KILIX_GAME_AUDIO_BUS_UI : KILIX_GAME_AUDIO_BUS_SFX,
                                    gain, 1.0f, pan * 0.6f);
    ++*played;
}

void sg_audio_frame(sg_audio *a, sg_app *app, double seconds)
{
    sg_cue_event e;
    unsigned cue, played = 0;
    bool demo = app->screen == SG_SCREEN_DEMO;
    a->clock += seconds;
    while (sg_app_pop_cue(app, &cue)) play(a, cue, 0.9f, 0.0f, &played);
    while (sg_game_pop_cue(&app->game, &e)) {
        /* the attract demo plays quietly */
        if (app->screen == SG_SCREEN_GAME || demo) play(a, e.cue, demo ? e.gain * 0.45f : e.gain, e.pan, &played);
    }
    if (!a->ready) return;
    sg_music_request(&a->music, (sg_song)sg_app_song(app));
    atomic_store(&a->music.duck_milli, app->overlay != SG_OVERLAY_NONE ? 350u : demo ? 600u : 1000u);
    kilix_game_audio_update(&a->audio, (float)seconds);
}

void sg_audio_asset_check(unsigned *found, unsigned *total)
{
    unsigned i;
    *found = 0;
    *total = SG_CUE_COUNT;
    for (i = 0; i < SG_CUE_COUNT; ++i) {
        char rel[64], path[4096];
        FILE *f;
        snprintf(rel, sizeof(rel), "assets/audio/%s.wav", sg_sfx_name(i));
        if (!sg_data_path(rel, path, sizeof(path))) continue;
        f = fopen(path, "rb");
        if (f) {
            ++*found;
            fclose(f);
        }
    }
}
