/* Sound effects and soundtrack: names, levels, determinism, crossfades. */
#define _POSIX_C_SOURCE 200809L
#include "sg_music.h"
#include "sg_sfx.h"
#include "test_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int16_t buf_a[SG_SFX_MAX_FRAMES], buf_b[SG_SFX_MAX_FRAMES];

static void test_cue_names(void)
{
    unsigned i, j;
    for (i = 0; i < SG_CUE_COUNT; ++i) {
        const char *n = sg_sfx_name(i);
        CHECK(n != NULL && n[0] != '\0');
        if (!n) continue;
        for (j = 0; n[j]; ++j) CHECK((n[j] >= 'a' && n[j] <= 'z') || n[j] == '-');
        for (j = 0; j < i; ++j) CHECK(sg_sfx_name(j) == NULL || strcmp(sg_sfx_name(j), n) != 0);
    }
    CHECK(sg_sfx_name(SG_CUE_COUNT) == NULL);
}

static void test_cue_levels(void)
{
    unsigned cue;
    for (cue = 0; cue < SG_CUE_COUNT; ++cue) {
        size_t n = sg_sfx_render(cue, buf_a, SG_SFX_MAX_FRAMES), i;
        int peak = 0;
        CHECK(n > 0 && n <= SG_SFX_MAX_FRAMES);
        if (n == 0) continue;
        for (i = 0; i < n; ++i) {
            int a = abs((int)buf_a[i]);
            if (a > peak) peak = a;
        }
        if (peak >= 32000 || peak <= 2000) fprintf(stderr, "  cue %s peak %d\n", sg_sfx_name(cue), peak);
        CHECK(peak < 32000);
        CHECK(peak > 2000);
        CHECK(abs((int)buf_a[0]) < 200);
        CHECK(abs((int)buf_a[n - 1]) < 200);
        CHECK(sg_sfx_render(cue, buf_b, SG_SFX_MAX_FRAMES) == n);
        CHECK(memcmp(buf_a, buf_b, n * sizeof(int16_t)) == 0);
    }
    CHECK(sg_sfx_render(SG_CUE_COUNT, buf_a, SG_SFX_MAX_FRAMES) == 0);
    CHECK(sg_sfx_render(SG_CUE_HIT_LIGHT, buf_a, 10) == 0);
}

static void test_wav_header(void)
{
    char dir[] = "/tmp/sg-audio-XXXXXX", path[64];
    uint8_t h[44];
    FILE *f;
    size_t n = sg_sfx_render(SG_CUE_JUMP, buf_a, SG_SFX_MAX_FRAMES);
    CHECK(mkdtemp(dir) != NULL);
    snprintf(path, sizeof(path), "%s/x.wav", dir);
    CHECK(sg_wav_write(path, buf_a, n, SG_SFX_RATE));
    f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f) {
        long size;
        CHECK(fread(h, 1, 44, f) == 44);
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fclose(f);
        CHECK(memcmp(h, "RIFF", 4) == 0 && memcmp(h + 8, "WAVEfmt ", 8) == 0 && memcmp(h + 36, "data", 4) == 0);
        CHECK(h[22] == 1 && h[34] == 16);
        CHECK((uint32_t)(h[24] | h[25] << 8 | h[26] << 16) == SG_SFX_RATE);
        CHECK(size == (long)(44 + n * 2));
    }
    remove(path);
    remove(dir);
    CHECK(!sg_wav_write("/nonexistent-dir/x.wav", buf_a, n, SG_SFX_RATE));
}

#define RATE 22050u

static float *render_song(sg_song song, double seconds)
{
    static sg_music m;
    size_t frames = (size_t)(seconds * RATE), done = 0;
    float *out = calloc(frames, sizeof(float));
    if (!out) return NULL;
    sg_music_init(&m);
    atomic_store(&m.gain_milli, 1000u);
    sg_music_request(&m, song);
    while (done < frames) {
        size_t n = frames - done < 512u ? frames - done : 512u;
        sg_music_render(&m, out + done, n, RATE);
        done += n;
    }
    return out;
}

static void test_songs(void)
{
    unsigned s;
    CHECK_EQ_U(sg_music_validate(), 0);
    for (s = 1; s < SG_SONG_COUNT; ++s) {
        double secs = sg_song_loops((sg_song)s) ? 4.0 : 9.0;
        float *a = render_song((sg_song)s, secs), *b = render_song((sg_song)s, secs);
        size_t frames = (size_t)(secs * RATE), i;
        double energy = 0.0, tail = 0.0, peak = 0.0;
        CHECK(a && b);
        CHECK(sg_song_name((sg_song)s) != NULL);
        if (sg_song_loops((sg_song)s)) CHECK(sg_song_bars((sg_song)s) >= 8u);
        if (a && b) {
            CHECK(memcmp(a, b, frames * sizeof(float)) == 0);
            for (i = 0; i < frames; ++i) {
                double x = a[i] < 0 ? -a[i] : a[i];
                energy += x * x;
                if (x > peak) peak = x;
                if (i > frames - RATE) tail += x;
            }
            CHECK(energy / (double)frames > 1e-4);
            CHECK(peak <= 1.0);
            if (!sg_song_loops((sg_song)s)) CHECK(tail / RATE < 1e-3);
            else CHECK(tail / RATE > 1e-3);
        }
        free(a);
        free(b);
    }
    CHECK(sg_song_loops(SG_SONG_TITLE));
    CHECK(!sg_song_loops(SG_SONG_CLEAR) && !sg_song_loops(SG_SONG_GAMEOVER) && !sg_song_loops(SG_SONG_VICTORY));
}

static void test_crossfade(void)
{
    static sg_music m;
    static float buf[RATE * 4];
    size_t i, half = RATE * 2;
    float steady = 0.0f, change = 0.0f;
    sg_music_init(&m);
    atomic_store(&m.gain_milli, 1000u);
    sg_music_request(&m, SG_SONG_STAGE1);
    memset(buf, 0, sizeof(buf));
    sg_music_render(&m, buf, half, RATE);
    sg_music_request(&m, SG_SONG_BOSS);
    sg_music_render(&m, buf + half, RATE * 4 - half, RATE);
    for (i = 1; i < RATE * 4; ++i) {
        float d = buf[i] - buf[i - 1];
        if (d < 0) d = -d;
        if (i > RATE / 2 && i < half) {
            if (d > steady) steady = d;
        } else if (i >= half && i < half + RATE / 2) {
            if (d > change) change = d;
        }
    }
    CHECK(steady > 0.0f);
    CHECK(change <= steady * 1.6f + 0.05f);
    /* the new song is audible after the fade */
    {
        double e = 0.0;
        for (i = half + RATE; i < RATE * 4; ++i) e += (double)buf[i] * buf[i];
        CHECK(e > 1.0);
    }
    /* ducking lowers the level smoothly */
    atomic_store(&m.duck_milli, 300u);
    memset(buf, 0, sizeof(buf));
    sg_music_render(&m, buf, RATE * 2, RATE);
    {
        double early = 0.0, late = 0.0;
        for (i = 0; i < RATE / 4; ++i) early += (double)buf[i] * buf[i];
        for (i = RATE * 2 - RATE / 4; i < RATE * 2; ++i) late += (double)buf[i] * buf[i];
        CHECK(late < early);
    }
}

int main(void)
{
    RUN(test_cue_names);
    RUN(test_cue_levels);
    RUN(test_wav_header);
    RUN(test_songs);
    RUN(test_crossfade);
    return test_summary("audio");
}
