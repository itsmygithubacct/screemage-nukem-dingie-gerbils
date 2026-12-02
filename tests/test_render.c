/* Rendering: every scene renders, at several sizes, to a non-trivial image;
 * scene names are unique; the view fit keeps the 16:9 stage centred. */
#define _POSIX_C_SOURCE 200809L
#include "sg_render.h"
#include "sg_scenes.h"
#include "test_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char dir[64];

static long file_size(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fclose(f);
    return n;
}

/* Distinct colours in a PPM, sampled, as a cheap "something was drawn" check. */
static unsigned ppm_colours(const char *path)
{
    FILE *f = fopen(path, "rb");
    int w = 0, h = 0, maxv = 0, i;
    unsigned seen[64], n = 0;
    if (!f) return 0;
    if (fscanf(f, "P6 %d %d %d", &w, &h, &maxv) != 3 || w <= 0 || h <= 0) {
        fclose(f);
        return 0;
    }
    fgetc(f);
    for (i = 0; i < w * h && n < 64; i += 97) {
        unsigned char px[3];
        unsigned c, k;
        if (fseek(f, 0, SEEK_CUR) != 0 || fread(px, 1, 3, f) != 3) break;
        fseek(f, 96L * 3L, SEEK_CUR);
        c = (unsigned)px[0] << 16 | (unsigned)px[1] << 8 | px[2];
        for (k = 0; k < n && seen[k] != c; ++k) {
        }
        if (k == n) seen[n++] = c;
    }
    fclose(f);
    return n;
}

static void test_scene_names(void)
{
    unsigned i, j, n = sg_scene_count();
    CHECK(n >= 30u);
    for (i = 0; i < n; ++i) {
        CHECK(sg_scene_name(i) && sg_scene_name(i)[0]);
        CHECK(sg_scene_description(i) && sg_scene_description(i)[0]);
        for (j = 0; j < i; ++j) CHECK(strcmp(sg_scene_name(i), sg_scene_name(j)) != 0);
    }
    CHECK(sg_scene_name(n) == NULL);
}

static void test_every_scene_renders(void)
{
    unsigned i, n = sg_scene_count();
    char path[128];
    for (i = 0; i < n; ++i) {
        const char *name = sg_scene_name(i);
        bool ok;
        snprintf(path, sizeof(path), "%s/%s.ppm", dir, name);
        ok = sg_scene_render(name, path, 320, 180, stderr);
        if (!ok) printf("  scene %s failed\n", name);
        CHECK(ok);
        CHECK(file_size(path) == 15L + 320L * 180L * 3L);
        CHECK(ppm_colours(path) >= 8u);
        unlink(path);
    }
}

static void test_odd_sizes(void)
{
    static const int sizes[][2] = {{1, 1}, {97, 431}, {1000, 900}, {1920, 1080}};
    unsigned i;
    char path[128];
    snprintf(path, sizeof(path), "%s/odd.ppm", dir);
    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        CHECK(sg_scene_render("stage1", path, sizes[i][0], sizes[i][1], stderr));
        CHECK(file_size(path) > 0);
        unlink(path);
    }
    CHECK(!sg_scene_render("no-such-scene", path, 64, 36, NULL));
}

static void test_view_fit(void)
{
    sg_view v;
    sg_view_fit(&v, 1920, 1080);
    CHECK(v.k > 3.9f && v.k < 4.1f);
    CHECK(v.ox < 1.0f && v.oy < 1.0f);
    sg_view_fit(&v, 1000, 900);
    CHECK(v.ox < 1.0f);
    CHECK(v.oy > 0.0f);   /* letterboxed top and bottom */
    sg_view_fit(&v, 3000, 900);
    CHECK(v.ox > 0.0f);   /* pillarboxed */
}

int main(void)
{
    char tmpl[] = "/tmp/sg-render-XXXXXX";
    char *d = mkdtemp(tmpl);
    int rc;
    if (!d) return 2;
    snprintf(dir, sizeof(dir), "%s", d);
    setenv("SCREEMAGE_DATA_DIR", ".", 0);
    setenv("SCREEMAGE_MUTE", "1", 1);
    RUN(test_scene_names);
    RUN(test_view_fit);
    RUN(test_every_scene_renders);
    RUN(test_odd_sizes);
    rc = test_summary("render");
    rmdir(dir);
    return rc;
}
