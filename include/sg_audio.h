#ifndef SG_AUDIO_H
#define SG_AUDIO_H

/* Sound for the front ends: cue WAVs through kilix_game_audio plus the
 * procedural chiptune soundtrack generated on the mixer thread. */

#include "kilix_game_audio.h"
#include "sg_game.h"
#include "sg_music.h"

struct sg_app;
struct sg_settings;

typedef struct sg_audio {
    kilix_game_audio audio;
    sg_music music;
    bool ready;
    double last_play[SG_CUE_COUNT];
    double clock;
} sg_audio;

bool sg_audio_init(sg_audio *audio, const struct sg_settings *settings);
void sg_audio_shutdown(sg_audio *audio);
void sg_audio_set_volumes(sg_audio *audio, const struct sg_settings *settings);
/* Drains game and menu cues, picks the song and advances fades. */
void sg_audio_frame(sg_audio *audio, struct sg_app *app, double seconds);
/* Counts cue WAVs present under the data root. */
void sg_audio_asset_check(unsigned *found, unsigned *total);
/* Minimum seconds between two plays of the same cue (tests). */
double sg_audio_min_gap(unsigned cue);

#endif
