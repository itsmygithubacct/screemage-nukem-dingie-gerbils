#ifndef SG_MUSIC_H
#define SG_MUSIC_H

/* Live chiptune soundtrack: a four-voice sequencer (lead pulse, harmony
 * pulse with optional chord arpeggios, triangle bass, noise/kick drums)
 * playing original songs authored as text tables in src/music.c. It runs
 * on the mixer thread; the game thread only writes the atomics. */

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum sg_song {
    SG_SONG_SILENT = 0,
    SG_SONG_TITLE,
    SG_SONG_INTRO,
    SG_SONG_SELECT,
    SG_SONG_STAGE1,
    SG_SONG_STAGE2,
    SG_SONG_STAGE3,
    SG_SONG_STAGE4,
    SG_SONG_BOSS,
    SG_SONG_FINAL_BOSS,
    SG_SONG_HORDE,
    SG_SONG_CLEAR,
    SG_SONG_GAMEOVER,
    SG_SONG_VICTORY,
    SG_SONG_COUNT
} sg_song;

typedef struct sg_voice {
    double phase;
    double freq;
    double env;
    double t;                 /* seconds since note on */
    int note;                 /* MIDI note, 0 = none */
    bool gate;
    bool minor;               /* arpeggio quality */
} sg_voice;

typedef struct sg_music {
    _Atomic unsigned requested;   /* sg_song */
    _Atomic unsigned gain_milli;  /* 0..1000 */
    _Atomic unsigned duck_milli;  /* 0..1000, pause/menus */
    /* mixer-thread state */
    unsigned song;
    unsigned bar, step;
    double step_pos;          /* samples into the current step */
    bool done;                /* one-shot jingle finished */
    double gain;
    double fade;              /* 0..1 crossfade */
    sg_voice voice[3];        /* lead, harmony, bass */
    double kick_amp, kick_sweep, kick_phase;
    double snare_amp, snare_tone, snare_phase;
    double hat_amp, open_amp, crash_amp;
    double clank_amp, clank_phase, clank_phase2;
    double tom_amp, tom_sweep, tom_phase;
    uint32_t noise;
    double lp;
} sg_music;

void sg_music_init(sg_music *music);
void sg_music_request(sg_music *music, sg_song song);
/* Adds frames mono samples to dst. Deterministic for a given request
 * sequence, so tests can compare renders. */
void sg_music_render(sg_music *music, float *dst, size_t frames, unsigned rate);
/* False for one-shot jingles (CLEAR, GAMEOVER, VICTORY). */
bool sg_song_loops(sg_song song);
const char *sg_song_name(sg_song song);
/* Number of authored bars that do not parse to exactly 16 steps (tests). */
unsigned sg_music_validate(void);
/* Bars in a song (tests). */
unsigned sg_song_bars(sg_song song);

#endif
