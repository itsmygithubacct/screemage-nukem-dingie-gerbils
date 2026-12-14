#define _POSIX_C_SOURCE 200809L
#include "sg_sprites.h"
#include "test_util.h"
#include <stdlib.h>

static struct sg_art art;

static void atlas_frames(void)
{
    CHECK(SG_FOOT_X >= 0 && SG_FOOT_X < SG_CELL && SG_FOOT_Y >= 0 && SG_FOOT_Y < SG_CELL);
    for (unsigned id = SG_ART_FIGHTER0; id < SG_ART_COUNT; ++id) {
        const sr_canvas *im = &art.img[id];
        CHECK(art.ok[id]);
        if (!art.ok[id]) continue;
        CHECK(im->w == SG_ATLAS_SIDE && im->h == SG_ATLAS_SIDE);
        for (unsigned f = 0; f < 16; ++f) {
            unsigned pixels = 0, clear = 0;
            for (unsigned y = 0; y < SG_CELL; ++y)
                for (unsigned x = 0; x < SG_CELL; ++x) {
                    uint32_t px = im->px[(f / 4 * SG_CELL + y) * (unsigned)im->w + f % 4 * SG_CELL + x];
                    if (px >> 24)
                        ++pixels;
                    else
                        ++clear;
                }
            CHECK(pixels > 100 && clear > 100);
        }
    }
}

static void animation_frames(void)
{
    sg_puppet_pose pose = {0};
    for (pose.state = 0; pose.state < SG_ST_COUNT; ++pose.state) {
        bool seen[16] = {false};
        for (pose.t = 0; pose.t < 100; ++pose.t) {
            unsigned f = sg_sprite_frame(&pose);
            CHECK(f < 16);
            if (f < 16) seen[f] = true;
        }
        int distinct = 0;
        for (int i = 0; i < 16; ++i) distinct += seen[i];
        CHECK(distinct >= 2);
    }
    pose.state = SG_ST_ATTACK;
    for (pose.move = SG_MV_JAB1; pose.move < SG_MV_COUNT; ++pose.move) {
        sg_actor a = {0};
        sg_move_def m = sg_move_info(&a, pose.move);
        pose.t = 0;
        unsigned start = sg_sprite_frame(&pose);
        pose.t = m.startup;
        CHECK(sg_sprite_frame(&pose) != start && sg_sprite_frame(&pose) < 24);
    }
}

static void mirrored_drawing(void)
{
    sg_puppet_pose p = {.kind = SG_K_HERO, .hero = SG_HERO_WEDGE, .face = 1};
    sr_canvas r, l;
    sg_view v = {.k = 1};
    CHECK(sr_canvas_init(&r, 256, 256));
    CHECK(sr_canvas_init(&l, 256, 256));
    /* Render at one output pixel per atlas pixel. */
    float scale = (float)SG_STANDING_HEIGHT / 52;
    sg_draw_fighter(&art, &r, &v, 128, 180, scale, &p);
    p.face = -1;
    sg_draw_fighter(&art, &l, &v, 128, 180, scale, &p);
    unsigned mismatch = 0, visible = 0;
    for (int y = 0; y < 256; ++y)
        for (int x = 1; x < 256; ++x) {
            uint32_t px = r.px[y * 256 + x];
            mismatch += px != l.px[y * 256 + 256 - x];
            visible += (px >> 24) > 0;
        }
    CHECK(visible > 500);
    CHECK_EQ_U(mismatch, 0);
    sr_canvas_free(&r);
    sr_canvas_free(&l);
}

int main(void)
{
    setenv("SCREEMAGE_DATA_DIR", ".", 0);
    CHECK(sg_art_load(&art));
    RUN(atlas_frames);
    RUN(animation_frames);
    RUN(mirrored_drawing);
    sg_art_free(&art);
    return test_summary("sprites");
}
