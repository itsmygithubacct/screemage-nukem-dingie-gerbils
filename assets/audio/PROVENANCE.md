# Audio provenance

Every sound in this directory is original to Screemage Nukem Dingie Gerbils.
No samples, recordings or third-party sound libraries were used.

| Files | How they were made |
| --- | --- |
| `*.wav` (50 cues) | Procedurally synthesized by `src/sfx.c` and written by `tools/gen_audio` (`make generate-audio`). Each cue is a recipe of oscillator layers (sine, triangle, pulse, saw, ring-modulated metal) and filtered noise with pitch glides, vibrato, tremolo and envelopes, then loudness-matched. The maths is libm-free and deterministic, so `make test` checks that the shipped files match the generator byte for byte. |
| Music | Not stored as files. `src/music.c` is a four-voice chiptune sequencer (two pulse voices, a stepped triangle bass and noise/kick drums) that plays songs written as note tables in the source, live on the mixer thread. All melodies, bass lines and drum patterns were composed for this game. |

Format: mono, 16-bit PCM, 44.1 kHz.

License: the same as the project (MIT, see `LICENSE`). The sounds and music
were made for this game and may be reused under that license.
