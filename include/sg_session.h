#ifndef SG_SESSION_H
#define SG_SESSION_H

/* Everything a front end needs: app, artwork, renderer, saved settings and
 * scores, and audio. Shared by the Kitty terminal and the GPU window. */

#include "sg_app.h"
#include "sg_audio.h"
#include "sg_render.h"
#include "kilix_state.h"

typedef struct sg_launch {
    unsigned renderer;        /* sg_renderer_choice */
    bool renderer_forced;     /* chosen on the command line */
    int difficulty;           /* -1: use settings */
    bool skip_intro;
} sg_launch;

typedef struct sg_session {
    sg_app app;
    struct sg_art art;
    struct sg_renderer renderer;
    sr_canvas canvas;
    kilixstate_store settings_store, scores_store;
    bool settings_ready, scores_ready;
    sg_audio audio;
    bool audio_ready;
} sg_session;

bool sg_session_open(sg_session *session, const sg_launch *launch);
void sg_session_close(sg_session *session);
/* Resizes the frame canvas; false on allocation failure. */
bool sg_session_resize(sg_session *session, int width, int height);
/* Renders the current app state into session->canvas. */
void sg_session_render(sg_session *session);
/* Feeds sound cues and music state to the mixer (call once per frame). */
void sg_session_audio(sg_session *session, double seconds);

/* Settings and save storage, usable on their own (tests). */
bool sg_persist_load_settings(kilixstate_store *store, sg_settings *settings);
bool sg_persist_save_settings(kilixstate_store *store, const sg_settings *settings);
bool sg_persist_load_save(kilixstate_store *store, sg_save *save);
bool sg_persist_save_save(kilixstate_store *store, const sg_save *save);
kilixstate_result sg_persist_open(kilixstate_store *store, const char *base, const char *filename, size_t max);

int sg_run(const sg_launch *launch);
int sg_terminal_run(sg_session *session);

#endif
