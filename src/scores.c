#include "sg_scores.h"

#include <string.h>

#define SAVE_MAGIC 0x53474853u   /* "SHGS" */
#define SAVE_VERSION 1u

static void seed_table(sg_score_table *t, const char *const *names, uint32_t top, uint32_t step, uint8_t stage0)
{
    unsigned i;
    memset(t, 0, sizeof(*t));
    for (i = 0; i < SG_SCORE_ENTRIES; ++i) {
        sg_score_entry *e = &t->entries[i];
        memcpy(e->name, names[i], 3);
        e->name[3] = '\0';
        e->score = top - step * i;
        e->hero = (uint8_t)(i % 4u);
        e->stage = (uint8_t)(stage0 > i / 3u ? stage0 - i / 3u : 0u);
        e->players = 1;
        e->difficulty = 1;
    }
    t->count = SG_SCORE_ENTRIES;
}

void sg_save_default(sg_save *s)
{
    static const char *const story[SG_SCORE_ENTRIES] = {"BLP", "WDG", "MBL", "DDL", "CRM",
                                                        "GLO", "PUF", "SQK", "NUK", "ZAP"};
    static const char *const horde[SG_SCORE_ENTRIES] = {"FLF", "CHD", "DJS", "VAC", "MOP",
                                                        "PGN", "LID", "HOP", "DRT", "GRT"};
    memset(s, 0, sizeof(*s));
    seed_table(&s->story, story, 120000u, 11000u, 3u);
    seed_table(&s->horde, horde, 80000u, 7500u, 0u);
    s->unlocked = 1;
}

int sg_score_rank(const sg_score_table *t, uint32_t score)
{
    unsigned i;
    if (score == 0u) return -1;
    for (i = 0; i < t->count; ++i)
        if (score > t->entries[i].score) return (int)i;
    return t->count < SG_SCORE_ENTRIES ? (int)t->count : -1;
}

void sg_score_name_sanitize(char name[4])
{
    unsigned i;
    for (i = 0; i < 3; ++i) {
        char c = name[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ')) c = ' ';
        name[i] = c;
    }
    name[3] = '\0';
}

int sg_score_insert(sg_score_table *t, const sg_score_entry *e)
{
    int r = sg_score_rank(t, e->score);
    unsigned n;
    if (r < 0) return -1;
    n = t->count < SG_SCORE_ENTRIES ? t->count : SG_SCORE_ENTRIES - 1u;
    memmove(&t->entries[r + 1], &t->entries[r], (n - (unsigned)r) * sizeof(t->entries[0]));
    t->entries[r] = *e;
    sg_score_name_sanitize(t->entries[r].name);
    if (t->count < SG_SCORE_ENTRIES) t->count++;
    return r;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

#define ENTRY_BYTES 11u
#define TABLE_BYTES (1u + SG_SCORE_ENTRIES * ENTRY_BYTES)
#define SAVE_BYTES (8u + 2u * TABLE_BYTES + 5u)

static void put_table(uint8_t *p, const sg_score_table *t)
{
    unsigned i;
    p[0] = t->count;
    for (i = 0; i < SG_SCORE_ENTRIES; ++i) {
        const sg_score_entry *e = &t->entries[i];
        uint8_t *q = p + 1 + i * ENTRY_BYTES;
        memcpy(q, e->name, 3);
        put32(q + 3, e->score);
        q[7] = e->hero;
        q[8] = e->stage;
        q[9] = e->players;
        q[10] = e->difficulty;
    }
}

static bool get_table(const uint8_t *p, sg_score_table *t)
{
    unsigned i;
    memset(t, 0, sizeof(*t));
    if (p[0] > SG_SCORE_ENTRIES) return false;
    t->count = p[0];
    for (i = 0; i < t->count; ++i) {
        sg_score_entry *e = &t->entries[i];
        const uint8_t *q = p + 1 + i * ENTRY_BYTES;
        memcpy(e->name, q, 3);
        e->name[3] = '\0';
        sg_score_name_sanitize(e->name);
        e->score = get32(q + 3);
        e->hero = (uint8_t)(q[7] % 4u);
        e->stage = q[8];
        e->players = q[9];
        e->difficulty = q[10];
        if (i > 0 && e->score > t->entries[i - 1].score) return false;
    }
    return true;
}

bool sg_save_encode(const sg_save *s, uint8_t *out, size_t capacity, size_t *size)
{
    uint8_t *p = out;
    if (capacity < SAVE_BYTES) return false;
    put32(p, SAVE_MAGIC);
    put32(p + 4, SAVE_VERSION);
    put_table(p + 8, &s->story);
    put_table(p + 8 + TABLE_BYTES, &s->horde);
    p += 8 + 2 * TABLE_BYTES;
    p[0] = s->unlocked;
    p[1] = (uint8_t)s->wins;
    p[2] = (uint8_t)(s->wins >> 8);
    p[3] = (uint8_t)s->best_wave;
    p[4] = (uint8_t)(s->best_wave >> 8);
    *size = SAVE_BYTES;
    return true;
}

bool sg_save_decode(const uint8_t *in, size_t size, sg_save *s)
{
    sg_save tmp;
    const uint8_t *p;
    if (size != SAVE_BYTES || get32(in) != SAVE_MAGIC || get32(in + 4) != SAVE_VERSION) return false;
    if (!get_table(in + 8, &tmp.story) || !get_table(in + 8 + TABLE_BYTES, &tmp.horde)) return false;
    p = in + 8 + 2 * TABLE_BYTES;
    if (p[0] < 1u || p[0] > 4u) return false;
    tmp.unlocked = p[0];
    tmp.wins = (uint16_t)(p[1] | p[2] << 8);
    tmp.best_wave = (uint16_t)(p[3] | p[4] << 8);
    *s = tmp;
    return true;
}
