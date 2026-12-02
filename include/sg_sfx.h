#ifndef SG_SFX_H
#define SG_SFX_H

/* Procedural sound design. Every cue is rendered from a small recipe of
 * tones, sweeps, ring-modulated metal and filtered noise using libm-free
 * maths, so tools/gen_audio reproduces the shipped WAVs bit for bit. */

#include "sg_game.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SG_SFX_RATE 44100u
#define SG_SFX_MAX_FRAMES (SG_SFX_RATE * 4u)

/* Kebab-case file stem for a cue ("hit-light"), or NULL. */
const char *sg_sfx_name(unsigned cue);
/* Renders cue into out (mono s16); returns frames written, 0 on error. */
size_t sg_sfx_render(unsigned cue, int16_t *out, size_t capacity);
/* Writes a mono 16-bit PCM WAV. */
bool sg_wav_write(const char *path, const int16_t *frames, size_t count, unsigned rate);

/* sin(2*pi*phase), deterministic and libm-free (shared with the music). */
double sg_sin01(double phase);

#endif
