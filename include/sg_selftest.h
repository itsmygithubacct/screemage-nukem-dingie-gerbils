#ifndef SG_SELFTEST_H
#define SG_SELFTEST_H

/* Headless robot play-throughs: invariants, balance numbers and replay
 * determinism. */

#include "sg_game.h"

#include <stdbool.h>
#include <stdio.h>

typedef struct sg_selftest_report {
    unsigned runs;
    unsigned failures;            /* invariant violations */
    bool deterministic;
    unsigned victories;
    unsigned stages_cleared;      /* total over runs */
    unsigned stage_clears[4];     /* how many runs cleared each stage */
    unsigned stage_attempts[4];
    double stage_minutes[4];      /* mean minutes to clear */
    unsigned deaths, continues, kos, specials, throws, max_combo;
    unsigned horde_waves_best;
    double minutes_total;
    char first_failure[160];
} sg_selftest_report;

/* Plays runs story games (and one horde game) from seed. */
bool sg_selftest_run(unsigned runs, uint32_t seed, sg_selftest_report *report, FILE *log);

#endif
