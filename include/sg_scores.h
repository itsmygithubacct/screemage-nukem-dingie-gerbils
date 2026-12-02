#ifndef SG_SCORES_H
#define SG_SCORES_H

/* High-score tables (story and horde) and story progress, with a bounded,
 * versioned little-endian codec. Kept in the game until the SDK's score
 * tables are published (see the SDK notes). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SG_SCORE_ENTRIES 10
#define SG_SAVE_MAX_BYTES 512

typedef struct sg_score_entry {
    char name[4];             /* 3 letters A-Z 0-9 space, NUL */
    uint32_t score;
    uint8_t hero;             /* sg_hero */
    uint8_t stage;            /* story: stages cleared; horde: waves / 256 clamp */
    uint8_t players;
    uint8_t difficulty;
} sg_score_entry;

typedef struct sg_score_table {
    sg_score_entry entries[SG_SCORE_ENTRIES];
    uint8_t count;
} sg_score_table;

typedef struct sg_save {
    sg_score_table story;
    sg_score_table horde;
    uint8_t unlocked;         /* highest stage reachable from the start menu, 1..4 */
    uint16_t wins;            /* story clears */
    uint16_t best_wave;
} sg_save;

void sg_save_default(sg_save *save);
/* 0-based rank the score would take, or -1 when it does not place. */
int sg_score_rank(const sg_score_table *t, uint32_t score);
/* Inserts (ties go after existing entries); returns its rank or -1. */
int sg_score_insert(sg_score_table *t, const sg_score_entry *e);
void sg_score_name_sanitize(char name[4]);
bool sg_save_encode(const sg_save *save, uint8_t *out, size_t capacity, size_t *size);
bool sg_save_decode(const uint8_t *in, size_t size, sg_save *save);

#endif
