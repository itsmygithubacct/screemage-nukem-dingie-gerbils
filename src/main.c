#include "sg_app.h"
#include "sg_audio.h"
#include "sg_gpu.h"
#include "sg_paths.h"
#include "sg_render.h"
#include "sg_scenes.h"
#include "sg_selftest.h"
#include "sg_session.h"
#include "sg_sprites.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef SG_VERSION
#define SG_VERSION "dev"
#endif

static void usage(FILE *out)
{
    fputs("usage: screemage-nukem-dingie-gerbils [--renderer=auto|gl|scalar] [--difficulty=LEVEL] [--skip-intro]\n"
          "       screemage-nukem-dingie-gerbils --help | --version\n"
          "       screemage-nukem-dingie-gerbils --selftest [RUNS [SEED]]\n"
          "       screemage-nukem-dingie-gerbils --render-test OUTPUT SCENE [--size=WxH]\n"
          "       screemage-nukem-dingie-gerbils --list-scenes | --asset-check\n"
          "\n"
          "Screemage Nukem Dingie Gerbils: a comedy side-scrolling brawler. Four glowing\n"
          "mutant gerbils take back the strip mall's cheese puffs from Emperor Fluffington.\n"
          "\n"
          "  --renderer=auto    GPU window when a Wayland session allows it,\n"
          "                     otherwise Kitty graphics in this terminal (default)\n"
          "  --renderer=gl      require the native Wayland/EGL/GLES window\n"
          "  --renderer=scalar  draw in the terminal with the Kitty graphics protocol\n"
          "  --difficulty=L     easy, normal, hard or gnarly for this session\n"
          "  --skip-intro       start at the title menu\n"
          "  --selftest         play RUNS robot games headless (default 6) and check\n"
          "                     invariants, balance and replay determinism\n"
          "  --render-test      render SCENE to OUTPUT (.png, or .ppm) without a terminal\n"
          "  --sprite-preview DIR  write animation contact sheets to DIR\n"
          "  --list-scenes      list the render-test scenes\n"
          "  --asset-check      verify artwork and audio load from the data directory\n"
          "\n"
          "Controls (one player): arrows/WASD move, J/Z attack, K/X/Space jump,\n"
          "L/C special. Press 2 on character select for two players on one keyboard:\n"
          "P1 WASD + F/G/H, P2 arrows + J/K/L. Esc/P pause, F1 help, Q quit, Ctrl+C exit terminal game.\n"
          "Mouse works in menus; gamepads 1 and 2 drive players 1 and 2.\n"
          "\n"
          "Environment: SCREEMAGE_DATA_DIR overrides where artwork and audio load from;\n"
          "SCREEMAGE_MUTE=1 disables sound. Settings and high scores live in\n"
          "$XDG_DATA_HOME/screemage-nukem-dingie-gerbils.\n",
          out);
}

static bool parse_size(const char *s, int *w, int *h)
{
    char *end;
    long a = strtol(s, &end, 10), b;
    if (*end != 'x' && *end != 'X') return false;
    b = strtol(end + 1, &end, 10);
    if (*end || a < 64 || b < 64 || a > 8192 || b > 8192) return false;
    *w = (int)a;
    *h = (int)b;
    return true;
}

static int selftest(int argc, char **argv)
{
    sg_selftest_report r;
    unsigned runs = 6, i;
    uint32_t seed = 1;
    bool ok;
    if (argc > 2) runs = (unsigned)strtoul(argv[2], NULL, 10);
    if (argc > 3) seed = (uint32_t)strtoul(argv[3], NULL, 10);
    if (runs == 0 || runs > 1000) {
        fputs("screemage-nukem-dingie-gerbils: --selftest RUNS must be 1..1000\n", stderr);
        return 2;
    }
    ok = sg_selftest_run(runs, seed, &r, stdout);
    printf("selftest: %u runs from seed %u: %s\n", r.runs, seed, ok ? "PASS" : "FAIL");
    printf("  invariants: %u failures%s%s\n", r.failures, r.failures ? " - first: " : "", r.first_failure);
    printf("  replay determinism: %s\n", r.deterministic ? "identical" : "DIVERGED");
    printf("  story: %u wins, %u stages cleared, %.1f min played\n", r.victories, r.stages_cleared, r.minutes_total);
    for (i = 0; i < 4; ++i)
        printf("  stage %u: cleared %u of %u attempts, mean %.1f min\n", i + 1, r.stage_clears[i], r.stage_attempts[i],
               r.stage_minutes[i]);
    printf("  totals: %u KOs, %u throws, %u specials, %u deaths, %u continues, best combo %u\n", r.kos, r.throws,
           r.specials, r.deaths, r.continues, r.max_combo);
    printf("  horde: robots reached wave %u\n", r.horde_waves_best);
    return ok ? 0 : 1;
}

static int asset_check(void)
{
    struct sg_art art;
    unsigned audio_found = 0, audio_total = 0;
    bool ok;
    char root[1024];
    if (!sg_data_root(root, sizeof(root))) {
        fputs("screemage-nukem-dingie-gerbils: no data directory found (set SCREEMAGE_DATA_DIR)\n", stderr);
        return 1;
    }
    (void)sg_art_load(&art);
    sg_audio_asset_check(&audio_found, &audio_total);
    ok = art.missing == 0 && audio_found == audio_total;
    printf("data root: %s\nartwork: %u loaded, %u missing\naudio: %u of %u cues\n%s\n", root, art.loaded,
           art.missing, audio_found, audio_total, ok ? "assets ok" : "assets INCOMPLETE");
    sg_art_free(&art);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    sg_launch launch;
    int i;
    memset(&launch, 0, sizeof(launch));
    launch.renderer = SG_RENDERER_AUTO;
    launch.difficulty = -1;

    if (argc >= 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        usage(stdout);
        return 0;
    }
    if (argc >= 2 && strcmp(argv[1], "--version") == 0) {
        printf("screemage-nukem-dingie-gerbils %s\n", SG_VERSION);
        return 0;
    }
    if (argc >= 2 && strcmp(argv[1], "--selftest") == 0) return selftest(argc, argv);
    if (argc == 2 && strcmp(argv[1], "--list-scenes") == 0) {
        unsigned k;
        for (k = 0; k < sg_scene_count(); ++k) printf("%-13s %s\n", sg_scene_name(k), sg_scene_description(k));
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--sprite-preview") == 0) return sg_sprite_preview(argv[2]) ? 0 : 1;
    if (argc == 2 && strcmp(argv[1], "--asset-check") == 0) return asset_check();
    if (argc >= 2 && strcmp(argv[1], "--render-test") == 0) {
        int w = 0, h = 0;
        if (argc < 4 || argc > 5) {
            usage(stderr);
            return 2;
        }
        if (argc == 5 && (strncmp(argv[4], "--size=", 7) != 0 || !parse_size(argv[4] + 7, &w, &h))) {
            fprintf(stderr, "screemage-nukem-dingie-gerbils: bad option '%s'\n", argv[4]);
            return 2;
        }
        return sg_scene_render(argv[3], argv[2], w, h, stderr) ? 0 : 1;
    }
    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--renderer=auto") == 0) {
            launch.renderer = SG_RENDERER_AUTO;
            launch.renderer_forced = true;
        } else if (strcmp(argv[i], "--renderer=gl") == 0) {
            launch.renderer = SG_RENDERER_GL;
            launch.renderer_forced = true;
        } else if (strcmp(argv[i], "--renderer=scalar") == 0) {
            launch.renderer = SG_RENDERER_SCALAR;
            launch.renderer_forced = true;
        } else if (strncmp(argv[i], "--difficulty=", 13) == 0) {
            const char *d = argv[i] + 13;
            launch.difficulty = !strcmp(d, "easy") ? 0 : !strcmp(d, "normal") ? 1 : !strcmp(d, "hard") ? 2
                              : !strcmp(d, "gnarly") ? 3 : -2;
            if (launch.difficulty == -2) {
                fprintf(stderr, "screemage-nukem-dingie-gerbils: unknown difficulty '%s'\n", d);
                return 2;
            }
        } else if (strcmp(argv[i], "--skip-intro") == 0) {
            launch.skip_intro = true;
        } else {
            fprintf(stderr, "screemage-nukem-dingie-gerbils: unknown option '%s'\n\n", argv[i]);
            usage(stderr);
            return 2;
        }
    }
    return sg_run(&launch);
}
