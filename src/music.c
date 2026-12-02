#include "sg_music.h"
#include "sg_sfx.h"

#include <string.h>

/*
 * Songs are written as text, one string per bar per channel, 16 sixteenth-
 * note steps separated by spaces:
 *   C5 F#4 Bb3   note on (A4 = 440 Hz); a trailing 'm' marks a minor chord
 *                for the arpeggiating harmony channel ("A3m")
 *   -            hold the previous note
 *   .            rest (release)
 * Drum steps combine letters: k kick, s snare, h closed hat, o open hat,
 * x crash, c clank (metal hit), t tom; "." is silence.
 * Every melody here is original to this game.
 */

#define R16 ". . . . . . . . . . . . . . . ."
#define HOLD(a) a " - - - - - - - - - - - - - - -"
#define HALF(a, b) a " - - - - - - - " b " - - - - - - -"
#define OCT(a, b) a " . " b " . " a " . " b " . " a " . " b " . " a " . " b " ."
#define OCT2(a, b, c, d) a " . " b " . " a " . " b " . " c " . " d " . " c " . " d " ."
#define PUMP(a, b) a " " a " " b " " a " " a " " a " " b " " a " " a " " a " " b " " a " " a " " a " " b " " a
#define FUNK(a, o, s) a " . . " a " " o " . " a " . . " a " . . " s " . " o " ."
#define STAB(a) ". . " a " . . . " a " . . . " a " . . . . ."

#define D_ROCK "k . h . s . h . k . h k s . h ."
#define D_DRIVE "k . h . s . h k k . h . s . h h"
#define D_DRIVE_X "kx . h . s . h k k . h . s . h h"
#define D_FILL "k . s . k . s . s s s s s s s s"
#define D_FUNK "k . h h s . h k . k h . s h . h"
#define D_FUNK_X "kx . h h s . h k . k h . s h . h"
#define D_FUNK_FILL "k . h h s . h k . k s . s s s s"
#define D_DISCO "k . o . ks . o . k . o . ks . o ."
#define D_DISCO_X "kx . o . ks . o . k . o . ks . o ."
#define D_DISCO_FILL "k . o . ks . o . k s s s ks s s s"
#define D_IND "kc . h c s . c h k c h . s c h c"
#define D_IND_X "kx . h c s . c h k c h . s c h c"
#define D_IND_FILL "kc . h c s . c h kt . t . t t t t"
#define D_EPIC "k . h . s . h . k . h k s . h ."
#define D_EPIC_X "kx . h . s . h . k . h k s . h ."
#define D_BOSS "k . h k s . h . k . h k s . h s"
#define D_BOSS_X "kx . h k s . h . k . h k s . h s"
#define D_BOSS_FILL "k . h k s . h . s s s s t t t t"
#define D_HORDE "k h s h k h s h k h s h k k s h"
#define D_HORDE_X "kx h s h k h s h k h s h k k s h"
#define D_SELECT "k . h . s . h . k . h k s . h ."

/* ---- TITLE: C major, heroic ------------------------------------------- */
#define T1 "C5 - . G4 C5 - E5 - G5 - - - E5 - C5 -"
#define T2 "D5 - - - B4 - G4 - D5 - . D5 E5 - D5 -"
#define T3 "C5 - . A4 C5 - E5 - A5 - - - G5 - E5 -"
#define T4 "F5 - - - E5 - D5 - C5 - - - A4 - - -"
#define T6 "D5 - - - B4 - G4 - D5 - . D5 G5 - F5 -"
#define T7 "E5 - D5 - C5 - A4 - B4 - C5 - D5 - - -"
#define T8 "C5 - - - - - - - . . G4 - C5 - E5 -"
#define U1 "A5 - - - - - G5 - E5 - - - C5 - E5 -"
#define U2 "F5 - - - - - E5 - C5 - - - A4 - C5 -"
#define U3 "G5 - - - - - E5 - G5 - C6 - B5 - G5 -"
#define U4 "D5 - - - - - - - . . B4 - D5 - G5 -"
#define U5 "A5 - - - - - G5 - A5 - B5 - C6 - - -"
#define U6 "A5 - - - F5 - - - C5 - F5 - A5 - - -"
#define U7 "F#5 - - - D5 - - - A5 - - - F#5 - D5 -"
#define U8 "G5 - - - - - - - D5 - B4 - G4 - - -"
static const char *const title_lead[] = {T1, T2, T3, T4, T1, T6, T7, T8, U1, U2, U3, U4, U5, U6, U7, U8};
static const char *const title_harm[] = {
    HOLD("C4"), HOLD("G3"), HOLD("A3m"), HOLD("F3"), HOLD("C4"), HOLD("G3"), HALF("F3", "G3"), HOLD("C4"),
    HOLD("A3m"), HOLD("F3"), HOLD("C4"), HOLD("G3"), HOLD("A3m"), HOLD("F3"), HOLD("D4"), HOLD("G3")};
static const char *const title_bass[] = {
    OCT("C2", "C3"), OCT("G1", "G2"), OCT("A1", "A2"), OCT("F1", "F2"),
    OCT("C2", "C3"), OCT("G1", "G2"), OCT2("F1", "F2", "G1", "G2"), OCT("C2", "C3"),
    OCT("A1", "A2"), OCT("F1", "F2"), OCT("C2", "C3"), OCT("G1", "G2"),
    OCT("A1", "A2"), OCT("F1", "F2"), OCT("D2", "D3"), OCT("G1", "G2")};
static const char *const title_drum[] = {D_DRIVE_X, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_FILL,
                                         D_DRIVE_X, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_FILL};

/* ---- INTRO: D major roll call, call and response ---------------------- */
#define N1L "D5 . D5 . F#5 - A5 - . . . . . . . ."
#define N1H ". . . . . . . . A4 - B4 - A4 - F#4 -"
#define N2L "D5 . D5 . F#5 - B5 - . . . . . . . ."
#define N2H ". . . . . . . . A4 - B4 - D5 - - -"
#define N3L "G5 . G5 . B5 - D6 - . . . . . . . ."
#define N3H ". . . . . . . . D5 - B4 - G4 - B4 -"
#define N4L "A5 - - - G5 - F#5 - E5 - - - C#5 - E5 -"
#define N4H "C#5 - - - B4 - A4 - G4 - - - E4 - G4 -"
#define N8L "A5 - - - B5 - C#6 - D6 - - - - - - -"
#define N8H "E5 - - - G5 - G5 - F#5 - - - - - - -"
static const char *const intro_lead[] = {
    N1L, N2L, N3L, N4L, N1L, N2L, N3L, N8L,
    "B5 - - - A5 - F#5 - D5 - - - F#5 - - -", "G5 - - - F#5 - D5 - B4 - - - D5 - - -",
    "A5 - - - F#5 - A5 - D6 - - - A5 - - -", "E5 - - - F#5 - G5 - A5 - - - - - - -",
    "G5 - - - F#5 - E5 - B4 - - - E5 - - -", "B5 - - - A5 - G5 - D5 - - - G5 - - -",
    "A5 - - - - - - - C#6 - - - E6 - - -", "A5 . A5 . A5 . A5 . B5 . B5 . C#6 . C#6 ."};
static const char *const intro_harm[] = {
    N1H, N2H, N3H, N4H, N1H, N2H, N3H, N8H,
    HALF("D5", "B4"), HALF("B4", "G4"), HALF("F#5", "D5"), "C#5 - - - D5 - E5 - C#5 - - - - - - -",
    HALF("E5", "B4"), HALF("D5", "B4"), "E5 - - - - - - - A5 - - - C#6 - - -",
    "E5 . E5 . E5 . E5 . G5 . G5 . A5 . A5 ."};
static const char *const intro_bass[] = {
    OCT("D2", "D3"), OCT("D2", "D3"), OCT("G1", "G2"), OCT("A1", "A2"),
    OCT("D2", "D3"), OCT("D2", "D3"), OCT("G1", "G2"), OCT("A1", "A2"),
    OCT("B1", "B2"), OCT("G1", "G2"), OCT("D2", "D3"), OCT("A1", "A2"),
    OCT("E2", "E3"), OCT("G1", "G2"), OCT("A1", "A2"), "A1 . A1 . A1 . A1 . A1 . A1 . A1 . A1 ."};
static const char *const intro_drum[] = {D_DRIVE_X, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_FILL,
                                         D_DRIVE_X, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE, D_DRIVE,
                                         "s . s . s . s . s s s s x . . ."};

/* ---- SELECT: F major light groove -------------------------------------- */
#define S1 "F5 - . A5 . C6 - . A5 - G5 - F5 - . ."
static const char *const select_lead[] = {
    S1, "D5 - . F5 . A5 - . G5 - F5 - D5 - . .", "D5 - . F5 . Bb5 - . A5 - G5 - F5 - . .",
    "E5 - - - G5 - - - C6 - - - Bb5 - . .", S1, "D5 - . F5 . A5 - . C6 - Bb5 - A5 - . .",
    "Bb5 - A5 - G5 - - - E5 - F5 - G5 - - -", "F5 - - - - - - - . . . . C5 - E5 -"};
static const char *const select_harm[] = {HOLD("F4"), HOLD("D4m"), HOLD("Bb3"), HOLD("C4"),
                                          HOLD("F4"), HOLD("D4m"), HALF("G3m", "C4"), HOLD("F4")};
static const char *const select_bass[] = {OCT("F2", "F3"), OCT("D2", "D3"), OCT("Bb1", "Bb2"), OCT("C2", "C3"),
                                          OCT("F2", "F3"), OCT("D2", "D3"), OCT2("G1", "G2", "C2", "C3"),
                                          OCT("F2", "F3")};
static const char *const select_drum[] = {D_SELECT, D_SELECT, D_SELECT, D_SELECT,
                                          D_SELECT, D_SELECT, D_SELECT, "k . h . s . h . k . s . s s s s"};

/* ---- STAGE 1: strip mall at night, E minor funk ------------------------ */
#define F1 "E5 . . G5 . A5 . B5 . . A5 G5 . E5 . ."
#define F2 ". . D5 E5 . . G5 . E5 . D5 . B4 - . ."
#define G1 "C6 - - - B5 - A5 - G5 - E5 - . . A5 ."
static const char *const stage1_lead[] = {
    F1, F2, "A5 . . C#6 . B5 . A5 . . G5 A5 . E5 . .", ". . G5 A5 . . B5 . A5 . G5 . E5 - . .",
    F1, F2, "C6 - . B5 . G5 . E5 D#5 - . F#5 . A5 . .", "E5 - - - - - . . . . . . B4 . D5 .",
    G1, "F#5 - - - E5 - D5 - C5 - A4 - . . D5 .", "B5 - - - A5 - G5 - D5 - B4 - . . G5 .",
    "E5 - - - G5 - C6 - B5 - G5 - E5 - . .", G1, "A5 - - - F#5 - D5 - F#5 - A5 - C6 - . .",
    "A5 - G5 - F#5 - E5 - D#5 - F#5 - B5 - - -", "E5 - - - - - - - . . . . . . . ."};
static const char *const stage1_harm[] = {
    STAB("E4m"), STAB("E4m"), STAB("A3"), STAB("A3"), STAB("E4m"), STAB("E4m"),
    ". . C4 . . . C4 . . . B3 . . . . .", STAB("E4m"),
    STAB("A3m"), STAB("D4"), STAB("G3"), STAB("C4"), STAB("A3m"), STAB("D4"),
    ". . F#3m . . . F#3m . . . B3 . . . . .", STAB("E4m")};
static const char *const stage1_bass[] = {
    FUNK("E2", "E3", "D3"), FUNK("E2", "E3", "D3"), FUNK("A1", "A2", "G2"), FUNK("A1", "A2", "G2"),
    FUNK("E2", "E3", "D3"), FUNK("E2", "E3", "D3"), OCT2("C2", "C3", "B1", "B2"), FUNK("E2", "E3", "D3"),
    FUNK("A1", "A2", "G2"), FUNK("D2", "D3", "C3"), FUNK("G1", "G2", "F2"), FUNK("C2", "C3", "Bb2"),
    FUNK("A1", "A2", "G2"), FUNK("D2", "D3", "C3"), OCT2("F#1", "F#2", "B1", "B2"), FUNK("E2", "E3", "D3")};
static const char *const stage1_drum[] = {D_FUNK_X, D_FUNK, D_FUNK, D_FUNK, D_FUNK, D_FUNK, D_FUNK, D_FUNK_FILL,
                                          D_FUNK_X, D_FUNK, D_FUNK, D_FUNK, D_FUNK, D_FUNK, D_FUNK, D_FUNK_FILL};

/* ---- STAGE 2: roller rink, A minor disco ------------------------------- */
#define E1 "A5 - - - C6 - - - F6 - - - E6 - C6 -"
#define E2 "D6 - - - B5 - - - G5 - - - B5 - D6 -"
static const char *const stage2_lead[] = {
    "A5 - . A5 C6 - . A5 E6 - . D6 C6 - A5 -", "D6 - . C6 A5 - . F5 A5 - . G5 F5 - D5 -",
    "B5 - . B5 D6 - . B5 G5 - . A5 B5 - G5 -", "C6 - - - E6 - - - G6 - - - E6 - - -",
    "C6 - . A5 F5 - . A5 C6 - . D6 C6 - A5 -", "F5 - . A5 D6 - . C6 A5 - . F5 D5 - F5 -",
    "E5 - G#5 - B5 - E6 - D6 - B5 - G#5 - B5 -", "A5 - - - - - - - . . . . E5 - G#5 -",
    E1, E2, "E6 - - - B5 - - - G5 - - - E5 - G5 -", "A5 - - - - - . C6 E6 - - - A6 - - -",
    E1, E2, "G#5 - - - B5 - - - E6 - - - D6 - B5 -", "E6 - - - - - - - . . . . . . . ."};
static const char *const stage2_harm[] = {
    HOLD("A3m"), HOLD("D4m"), HOLD("G3"), HOLD("C4"), HOLD("F3"), HOLD("D4m"), HOLD("E3"), HOLD("E3"),
    HOLD("F3"), HOLD("G3"), HOLD("E3m"), HOLD("A3m"), HOLD("F3"), HOLD("G3"), HOLD("E3"), HOLD("E3")};
static const char *const stage2_bass[] = {
    OCT("A1", "A2"), OCT("D2", "D3"), OCT("G1", "G2"), OCT("C2", "C3"),
    OCT("F1", "F2"), OCT("D2", "D3"), OCT("E1", "E2"), OCT("E1", "E2"),
    OCT("F1", "F2"), OCT("G1", "G2"), OCT("E1", "E2"), OCT("A1", "A2"),
    OCT("F1", "F2"), OCT("G1", "G2"), OCT("E1", "E2"), OCT("E1", "E2")};
static const char *const stage2_drum[] = {D_DISCO_X, D_DISCO, D_DISCO, D_DISCO, D_DISCO, D_DISCO, D_DISCO,
                                          D_DISCO_FILL, D_DISCO_X, D_DISCO, D_DISCO, D_DISCO, D_DISCO, D_DISCO,
                                          D_DISCO, D_DISCO_FILL};

/* ---- STAGE 3: bottling plant, D minor industrial ----------------------- */
static const char *const stage3_lead[] = {
    "D5 - - - - - - - . . . . A4 - - -", "D5 - - - F5 - - - E5 - - - . . . .",
    "Eb5 - - - - - - - D5 - - - Bb4 - - -", "A4 - - - - - - - - - - - . . . .",
    "D6 - - - C6 - - - A5 - - - F5 - - -", "G5 - - - F5 - - - E5 - - - D5 - - -",
    "Bb5 - - - A5 - - - F5 - - - D5 - - -", "C#5 - - - E5 - - - A5 - - - - - - -"};
static const char *const stage3_harm[] = {
    STAB("D4m"), STAB("D4m"), STAB("Eb4"), STAB("D4m"), HOLD("D4m"), HOLD("G3m"), HOLD("Bb3"), HOLD("A3")};
static const char *const stage3_bass[] = {PUMP("D2", "D3"), PUMP("D2", "D3"), PUMP("Eb2", "Eb3"), PUMP("D2", "D3"),
                                          PUMP("D2", "D3"), PUMP("G1", "G2"), PUMP("Bb1", "Bb2"), PUMP("A1", "A2")};
static const char *const stage3_drum[] = {D_IND_X, D_IND, D_IND, D_IND_FILL, D_IND_X, D_IND, D_IND, D_IND_FILL};

/* ---- STAGE 4: the Doom Ball, C minor dramatic -------------------------- */
#define J1 "F5 - - - Ab5 - - - C6 - - - Ab5 - - -"
#define J2 "G5 - - - Eb5 - - - C5 - - - Eb5 - G5 -"
static const char *const stage4_lead[] = {
    "C5 - - - G5 - - - Eb5 - - - C5 - D5 -", "Eb5 - - - C6 - - - Ab5 - - - G5 - F5 -",
    "D5 - - - F5 - - - Bb5 - - - D6 - - -", "B5 - - - - - - - G5 - - - D5 - B4 -",
    "C6 - - - G5 - - - Eb6 - - - D6 - C6 -", "Ab5 - - - C6 - - - Eb6 - - - D6 - C6 -",
    "D6 - - - Bb5 - - - F6 - - - D6 - Bb5 -", "B5 - - - - - - - D6 - - - F6 - - -",
    J1, J2, "Ab5 - - - C6 - - - Eb6 - - - C6 - Ab5 -", "G5 - - - B5 - - - D6 - - - F6 - - -",
    J1, J2, "F#5 - - - A5 - - - D6 - - - C6 - A5 -", "G5 - - - - - - - - - - - . . . ."};
static const char *const stage4_harm[] = {
    HOLD("C4m"), HOLD("Ab3"), HOLD("Bb3"), HOLD("G3"), HOLD("C4m"), HOLD("Ab3"), HOLD("Bb3"), HOLD("G3"),
    HOLD("F3m"), HOLD("C4m"), HOLD("Ab3"), HOLD("G3"), HOLD("F3m"), HOLD("C4m"), HOLD("D4"), HOLD("G3")};
static const char *const stage4_bass[] = {
    OCT("C2", "C3"), OCT("Ab1", "Ab2"), OCT("Bb1", "Bb2"), OCT("G1", "G2"),
    OCT("C2", "C3"), OCT("Ab1", "Ab2"), OCT("Bb1", "Bb2"), OCT("G1", "G2"),
    OCT("F1", "F2"), OCT("C2", "C3"), OCT("Ab1", "Ab2"), OCT("G1", "G2"),
    OCT("F1", "F2"), OCT("C2", "C3"), OCT("D2", "D3"), OCT("G1", "G2")};
static const char *const stage4_drum[] = {D_EPIC_X, D_EPIC, D_EPIC, D_EPIC, D_EPIC, D_EPIC, D_EPIC, D_FILL,
                                          D_EPIC_X, D_EPIC, D_EPIC, D_EPIC, D_EPIC, D_EPIC, D_EPIC, D_FILL};

/* ---- BOSS: E minor, fast and tense ------------------------------------- */
static const char *const boss_lead[] = {
    "E5 . E5 . G5 . E5 . F5 - - - E5 . . .", "F5 . F5 . A5 . F5 . G5 - - - F5 . . .",
    "E5 . G5 . B5 . E6 . D6 - C6 - B5 - G5 -", "A5 - - - C6 - - - B5 - - - A5 - F5 -",
    "E6 . E6 . D6 . B5 . C6 - - - B5 . . .", "C6 . C6 . E6 . C6 . G5 - - - E5 . . .",
    "D#5 - F#5 - A5 - B5 - D#6 - - - B5 - - -", "B5 - A5 - G5 - F#5 - D#5 - F#5 - B4 - - -"};
static const char *const boss_harm[] = {HOLD("E3m"), HOLD("F3"), HOLD("E3m"), HOLD("F3"),
                                        HOLD("E3m"), HOLD("C4"), HOLD("B3"), HOLD("B3")};
static const char *const boss_bass[] = {PUMP("E2", "E3"), PUMP("F2", "F3"), PUMP("E2", "E3"), PUMP("F2", "F3"),
                                        PUMP("E2", "E3"), PUMP("C2", "C3"), PUMP("B1", "B2"), PUMP("B1", "B2")};
static const char *const boss_drum[] = {D_BOSS_X, D_BOSS, D_BOSS, D_BOSS, D_BOSS_X, D_BOSS, D_BOSS, D_BOSS_FILL};

/* ---- FINAL BOSS: F# minor ---------------------------------------------- */
static const char *const final_lead[] = {
    "F#5 - - - C#6 - - - A5 - - - F#5 - G#5 -", "A5 - - - F#6 - - - D6 - - - A5 - B5 -",
    "B5 - - - G#5 - - - E5 - - - B5 - C#6 -", "F5 - - - G#5 - - - C#6 - - - B5 - G#5 -",
    "F#6 - E6 - C#6 - A5 - F#5 - A5 - C#6 - - -", "D6 - C#6 - A5 - F#5 - D5 - F#5 - A5 - - -",
    "B5 - A5 - F#5 - D#5 - B4 - D#5 - F#5 - - -", "F5 - - - G#5 - - - C#6 - - - - - - -"};
static const char *const final_harm[] = {HOLD("F#3m"), HOLD("D4"), HOLD("E3"), HOLD("C#4"),
                                         HOLD("F#3m"), HOLD("D4"), HOLD("B3"), HOLD("C#4")};
static const char *const final_bass[] = {PUMP("F#1", "F#2"), PUMP("D2", "D3"), PUMP("E2", "E3"),
                                         PUMP("C#2", "C#3"), PUMP("F#1", "F#2"), PUMP("D2", "D3"),
                                         PUMP("B1", "B2"), PUMP("C#2", "C#3")};
static const char *const final_drum[] = {D_BOSS_X, D_BOSS, D_BOSS, D_BOSS, D_BOSS_X, D_BOSS, D_BOSS, D_BOSS_FILL};

/* ---- HORDE: A minor, relentless ---------------------------------------- */
static const char *const horde_lead[] = {
    "A5 . A5 . C6 . A5 . E6 - D6 - C6 - B5 -", "G5 . G5 . B5 . G5 . D6 - C6 - B5 - A5 -",
    "F5 . F5 . A5 . F5 . C6 - B5 - A5 - G5 -", "E5 . G#5 . B5 . E6 . D6 - B5 - G#5 - E5 -",
    "A6 - - - E6 - - - C6 - - - A5 - - -", "G6 - - - D6 - - - B5 - - - G5 - - -",
    "F6 - - - C6 - - - A5 - - - F5 - - -", "E6 - - - D6 - - - B5 - - - G#5 - - -"};
static const char *const horde_harm[] = {HOLD("A3m"), HOLD("G3"), HOLD("F3"), HOLD("E3"),
                                         HOLD("A3m"), HOLD("G3"), HOLD("F3"), HOLD("E3")};
static const char *const horde_bass[] = {PUMP("A1", "A2"), PUMP("G1", "G2"), PUMP("F1", "F2"), PUMP("E1", "E2"),
                                         PUMP("A1", "A2"), PUMP("G1", "G2"), PUMP("F1", "F2"), PUMP("E1", "E2")};
static const char *const horde_drum[] = {D_HORDE_X, D_HORDE, D_HORDE, D_HORDE, D_HORDE_X, D_HORDE, D_HORDE, D_FILL};

/* ---- jingles ------------------------------------------------------------ */
static const char *const clear_lead[] = {"C5 . E5 . G5 . C6 - - - G5 . C6 - - -",
                                         "D6 - - - E6 - - - G6 - - - - - - -", R16};
static const char *const clear_harm[] = {HOLD("C4"), HALF("G3", "C4"), R16};
static const char *const clear_bass[] = {"C2 . C2 . C2 . C2 . E2 . E2 . G2 . G2 .",
                                         "G2 . G2 . G2 . G2 . C3 - - - - - - -", R16};
static const char *const clear_drum[] = {"k . s . k . s . k . s . k k s s", "x . . . s . . . x . . . . . . .",
                                         R16};

static const char *const over_lead[] = {"E5 - - - D5 - - - C5 - - - B4 - - -",
                                        "A4 - - - - - - - - - - - . . . .", R16};
static const char *const over_harm[] = {"C5 - - - B4 - - - A4 - - - G#4 - - -",
                                        "E4 - - - - - - - - - - - . . . .", R16};
static const char *const over_bass[] = {"A2 - - - G2 - - - F2 - - - E2 - - -",
                                        "A1 - - - - - - - - - - - . . . .", R16};
static const char *const over_drum[] = {"k . . . . . . . k . . . . . . .", "x . . . . . . . . . . . . . . .", R16};

static const char *const victory_lead[] = {
    "G4 . C5 . E5 . G5 - - - E5 . G5 - - -", "A5 - - - F5 - - - A5 - C6 - - - - -",
    "B5 - - - G5 - - - D6 - - - B5 - - -", "C6 - - - - - - - - - - - - - - -", R16};
static const char *const victory_harm[] = {HOLD("C4"), HOLD("F3"), HOLD("G3"), HOLD("C4"), R16};
static const char *const victory_bass[] = {OCT("C2", "C3"), OCT("F1", "F2"), OCT("G1", "G2"),
                                           "C2 - - - - - - - - - - - - - - -", R16};
static const char *const victory_drum[] = {D_ROCK, D_ROCK, D_FILL, "x . . . . . . . . . . . . . . .", R16};

typedef struct song_def {
    const char *name;
    double bpm, swing;
    double duty1, duty2;
    double g_lead, g_harm, g_bass, g_drum;
    bool arp, loops;
    unsigned bars;
    const char *const *lead, *const *harm, *const *bass, *const *drum;
} song_def;

#define SONG(name, bpm, swing, d1, d2, gl, gh, gb, gd, arp, loops, prefix)                                    \
    {name, bpm, swing, d1, d2, gl, gh, gb, gd, arp, loops, (unsigned)(sizeof(prefix##_lead) / sizeof(char *)), \
     prefix##_lead, prefix##_harm, prefix##_bass, prefix##_drum}

static const song_def songs[SG_SONG_COUNT] = {
    {"silent", 120, 0, 0.5, 0.5, 0, 0, 0, 0, false, true, 0, NULL, NULL, NULL, NULL},
    SONG("title", 150, 0.0, 0.5, 0.25, 0.20, 0.09, 0.30, 0.32, true, true, title),
    SONG("intro", 132, 0.0, 0.25, 0.5, 0.20, 0.13, 0.30, 0.32, false, true, intro),
    SONG("select", 112, 0.08, 0.25, 0.125, 0.17, 0.08, 0.27, 0.24, true, true, select),
    SONG("stage1", 100, 0.14, 0.25, 0.125, 0.19, 0.09, 0.32, 0.32, true, true, stage1),
    SONG("stage2", 124, 0.0, 0.5, 0.25, 0.18, 0.08, 0.30, 0.32, true, true, stage2),
    SONG("stage3", 118, 0.0, 0.125, 0.25, 0.18, 0.08, 0.30, 0.34, true, true, stage3),
    SONG("stage4", 136, 0.0, 0.5, 0.25, 0.20, 0.09, 0.30, 0.32, true, true, stage4),
    SONG("boss", 162, 0.0, 0.25, 0.125, 0.19, 0.08, 0.30, 0.34, true, true, boss),
    SONG("final-boss", 170, 0.0, 0.5, 0.125, 0.20, 0.09, 0.31, 0.35, true, true, final),
    SONG("horde", 150, 0.0, 0.25, 0.125, 0.18, 0.08, 0.31, 0.34, true, true, horde),
    SONG("clear", 150, 0.0, 0.5, 0.25, 0.22, 0.10, 0.30, 0.30, true, false, clear),
    SONG("gameover", 80, 0.0, 0.25, 0.5, 0.20, 0.12, 0.30, 0.28, false, false, over),
    SONG("victory", 140, 0.0, 0.5, 0.25, 0.22, 0.10, 0.30, 0.30, true, false, victory),
};

#define MAX_BARS 16
/* Per step: 0 rest, 1 hold, else MIDI note | 0x80 for a minor arpeggio. */
static uint8_t g_notes[SG_SONG_COUNT][MAX_BARS][3][16];
static uint8_t g_drums[SG_SONG_COUNT][MAX_BARS][16];
static unsigned g_bad_bars;
static bool g_parsed;

enum { DR_KICK = 1, DR_SNARE = 2, DR_HAT = 4, DR_OPEN = 8, DR_CRASH = 16, DR_CLANK = 32, DR_TOM = 64 };

static const char *next_token(const char *s, char *tok, size_t cap)
{
    size_t n = 0;
    while (*s == ' ') ++s;
    while (*s && *s != ' ') {
        if (n + 1 < cap) tok[n++] = *s;
        ++s;
    }
    tok[n] = '\0';
    return s;
}

static int parse_note(const char *t)
{
    static const int pcs[7] = {9, 11, 0, 2, 4, 5, 7};   /* A..G */
    int pc, oct, n;
    bool minor = false;
    if (t[0] == '-') return 1;
    if (t[0] == '.') return 0;
    if (t[0] < 'A' || t[0] > 'G') return -1;
    pc = pcs[t[0] - 'A'];
    ++t;
    if (*t == '#') { ++pc; ++t; }
    else if (*t == 'b') { --pc; ++t; }
    if (*t < '0' || *t > '8') return -1;
    oct = *t - '0';
    ++t;
    if (*t == 'm') { minor = true; ++t; }
    if (*t) return -1;
    n = 12 * (oct + 1) + pc;
    if (n < 2 || n > 127) return -1;
    return minor ? (n | 0x80) : n;
}

static int parse_drum(const char *t)
{
    int bits = 0;
    if (t[0] == '.' && t[1] == '\0') return 0;
    for (; *t; ++t) {
        switch (*t) {
        case 'k': bits |= DR_KICK; break;
        case 's': bits |= DR_SNARE; break;
        case 'h': bits |= DR_HAT; break;
        case 'o': bits |= DR_OPEN; break;
        case 'x': bits |= DR_CRASH; break;
        case 'c': bits |= DR_CLANK; break;
        case 't': bits |= DR_TOM; break;
        default: return -1;
        }
    }
    return bits;
}

/* Parses one bar into out[16]; returns false if it is not 16 valid steps. */
static bool parse_bar(const char *bar, uint8_t *out, bool drums)
{
    char tok[16];
    unsigned i = 0;
    bool ok = true;
    memset(out, 0, 16);
    if (!bar) return true;
    for (;;) {
        int v;
        bar = next_token(bar, tok, sizeof(tok));
        if (!tok[0]) break;
        v = drums ? parse_drum(tok) : parse_note(tok);
        if (v < 0) ok = false;
        if (i < 16) out[i] = (uint8_t)(v < 0 ? 0 : v);
        ++i;
    }
    return ok && i == 16;
}

static void parse_all(void)
{
    unsigned s, b;
    if (g_parsed) return;
    g_bad_bars = 0;
    for (s = 0; s < SG_SONG_COUNT; ++s) {
        const song_def *d = &songs[s];
        for (b = 0; b < d->bars && b < MAX_BARS; ++b) {
            if (!parse_bar(d->lead[b], g_notes[s][b][0], false)) ++g_bad_bars;
            if (!parse_bar(d->harm[b], g_notes[s][b][1], false)) ++g_bad_bars;
            if (!parse_bar(d->bass[b], g_notes[s][b][2], false)) ++g_bad_bars;
            if (!parse_bar(d->drum[b], g_drums[s][b], true)) ++g_bad_bars;
        }
        if (d->bars > MAX_BARS) ++g_bad_bars;
    }
    g_parsed = true;
}

unsigned sg_music_validate(void)
{
    parse_all();
    return g_bad_bars;
}

unsigned sg_song_bars(sg_song song)
{
    return (unsigned)song < SG_SONG_COUNT ? songs[song].bars : 0u;
}

const char *sg_song_name(sg_song song)
{
    return (unsigned)song < SG_SONG_COUNT ? songs[song].name : NULL;
}

bool sg_song_loops(sg_song song)
{
    return (unsigned)song < SG_SONG_COUNT ? songs[song].loops : false;
}

static double midi_freq(int n)
{
    static const double r[12] = {1.0, 1.0594630943592953, 1.122462048309373, 1.189207115002721,
                                 1.2599210498948732, 1.3348398541700344, 1.4142135623730951,
                                 1.4983070768766815, 1.5874010519681994, 1.6817928305074290,
                                 1.7817974362806785, 1.8877486253633868};
    double f = 440.0;
    int d = n - 69;
    while (d < 0) { d += 12; f *= 0.5; }
    while (d >= 12) { d -= 12; f *= 2.0; }
    return f * r[d];
}

void sg_music_init(sg_music *m)
{
    parse_all();
    memset(m, 0, sizeof(*m));
    atomic_store(&m->requested, (unsigned)SG_SONG_SILENT);
    atomic_store(&m->gain_milli, 600u);
    atomic_store(&m->duck_milli, 1000u);
    m->noise = 0x2545f491u;
    m->song = SG_SONG_SILENT;
    m->done = true;
}

void sg_music_request(sg_music *m, sg_song song)
{
    if ((unsigned)song >= SG_SONG_COUNT) song = SG_SONG_SILENT;
    atomic_store_explicit(&m->requested, (unsigned)song, memory_order_relaxed);
}

static void trigger_step(sg_music *m)
{
    const song_def *d = &songs[m->song];
    unsigned ch, bits;
    if (m->done || d->bars == 0) return;
    for (ch = 0; ch < 3; ++ch) {
        uint8_t b = g_notes[m->song][m->bar][ch][m->step];
        sg_voice *v = &m->voice[ch];
        if (b == 0) {
            v->gate = false;
        } else if (b >= 2) {
            v->note = b & 0x7f;
            v->minor = (b & 0x80) != 0;
            v->freq = midi_freq(v->note);
            v->gate = true;
            v->t = 0.0;
        }
    }
    bits = g_drums[m->song][m->bar][m->step];
    if (bits & DR_KICK) { m->kick_amp = 1.0; m->kick_sweep = 1.0; m->kick_phase = 0.0; }
    if (bits & DR_SNARE) { m->snare_amp = 1.0; m->snare_tone = 1.0; }
    if (bits & DR_HAT) m->hat_amp = 1.0;
    if (bits & DR_OPEN) m->open_amp = 1.0;
    if (bits & DR_CRASH) m->crash_amp = 1.0;
    if (bits & DR_CLANK) m->clank_amp = 1.0;
    if (bits & DR_TOM) { m->tom_amp = 1.0; m->tom_sweep = 1.0; }
}

static void reset_song(sg_music *m, unsigned song)
{
    unsigned i;
    m->song = song;
    m->bar = 0;
    m->step = 0;
    m->step_pos = 0.0;
    m->done = songs[song].bars == 0;
    for (i = 0; i < 3; ++i) {
        m->voice[i].gate = false;
        m->voice[i].env = 0.0;
        m->voice[i].phase = 0.0;
    }
    m->kick_amp = m->snare_amp = m->snare_tone = m->hat_amp = m->open_amp = 0.0;
    m->crash_amp = m->clank_amp = m->tom_amp = 0.0;
    trigger_step(m);
}

static double step_samples(const song_def *d, unsigned step, unsigned rate)
{
    double base = (double)rate * 60.0 / d->bpm / 4.0;
    return (step & 1u) ? base * (1.0 - d->swing) : base * (1.0 + d->swing);
}

static void advance(sg_music *m, unsigned rate)
{
    const song_def *d = &songs[m->song];
    if (m->done || d->bars == 0) return;
    m->step_pos += 1.0;
    if (m->step_pos < step_samples(d, m->step, rate)) return;
    m->step_pos -= step_samples(d, m->step, rate);
    if (++m->step >= 16u) {
        m->step = 0;
        if (++m->bar >= d->bars) {
            if (d->loops) {
                m->bar = 0;
            } else {
                unsigned i;
                m->done = true;
                for (i = 0; i < 3; ++i) m->voice[i].gate = false;
                return;
            }
        }
    }
    trigger_step(m);
}

static double env_step(sg_voice *v, double sustain, double release_s, unsigned rate)
{
    double target, k;
    if (v->gate) {
        if (v->t < 0.012) {
            target = 1.0;
            k = 1.0 / (0.002 * rate);
        } else {
            target = sustain;
            k = 1.0 / (0.18 * rate);
        }
    } else {
        target = 0.0;
        k = 1.0 / (release_s * rate);
    }
    if (k > 1.0) k = 1.0;
    v->env += (target - v->env) * k;
    v->t += 1.0 / rate;
    return v->env;
}

static double white(sg_music *m)
{
    m->noise ^= m->noise << 13;
    m->noise ^= m->noise >> 17;
    m->noise ^= m->noise << 5;
    return (double)(m->noise >> 8) / 8388608.0 - 1.0;
}

static double soft_clip(double x)
{
    if (x > 3.0) return 1.0;
    if (x < -3.0) return -1.0;
    return x * (27.0 + x * x) / (27.0 + 9.0 * x * x);
}

void sg_music_render(sg_music *m, float *dst, size_t frames, unsigned rate)
{
    unsigned want = atomic_load_explicit(&m->requested, memory_order_relaxed);
    double target = (double)atomic_load_explicit(&m->gain_milli, memory_order_relaxed) / 1000.0 *
                    (double)atomic_load_explicit(&m->duck_milli, memory_order_relaxed) / 1000.0;
    double inv = 1.0 / (double)rate;
    double kdec = 1.0 / (double)rate;
    size_t i;
    if (rate == 0 || !dst) return;
    if (want >= SG_SONG_COUNT) want = SG_SONG_SILENT;
    for (i = 0; i < frames; ++i) {
        const song_def *d;
        double v = 0.0, x, n;
        sg_voice *lead = &m->voice[0], *harm = &m->voice[1], *bass = &m->voice[2];
        if (want != m->song) {
            m->fade -= 1.0 / (0.3 * rate);
            if (m->fade <= 0.0) {
                m->fade = 0.0;
                reset_song(m, want);
            }
        } else if (m->fade < 1.0) {
            m->fade += 1.0 / (0.03 * rate);
            if (m->fade > 1.0) m->fade = 1.0;
        }
        m->gain += (target - m->gain) * (6.0 * inv);
        d = &songs[m->song];
        if (m->song == SG_SONG_SILENT) continue;
        advance(m, rate);

        /* lead pulse with delayed vibrato */
        x = env_step(lead, 0.62, 0.05, rate);
        if (x > 1e-5) {
            double f = lead->freq;
            if (lead->t > 0.18) f *= 1.0 + 0.007 * sg_sin01(lead->t * 5.5);
            lead->phase += f * inv;
            lead->phase -= (double)(long long)lead->phase;
            v += d->g_lead * x * (lead->phase < d->duty1 ? 1.0 : -1.0);
        }
        /* harmony: pulse, or a fast triad arpeggio */
        x = env_step(harm, 0.55, 0.04, rate);
        if (x > 1e-5) {
            double f = harm->freq;
            if (d->arp) {
                static const double third_min = 1.189207115002721, third_maj = 1.2599210498948732,
                                    fifth = 1.4983070768766815;
                int k = (int)(harm->t / 0.045) % 3;
                f *= k == 0 ? 1.0 : k == 1 ? (harm->minor ? third_min : third_maj) : fifth;
            }
            harm->phase += f * inv;
            harm->phase -= (double)(long long)harm->phase;
            v += d->g_harm * x * (harm->phase < d->duty2 ? 1.0 : -1.0);
        }
        /* bass: stepped triangle */
        x = env_step(bass, 0.85, 0.03, rate);
        if (x > 1e-5) {
            double p, tri;
            bass->phase += bass->freq * inv;
            bass->phase -= (double)(long long)bass->phase;
            p = bass->phase;
            tri = p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p;
            tri = (double)(int)(tri * 8.0) / 8.0;
            v += d->g_bass * x * tri * 1.6;
        }
        /* drums */
        if (m->kick_amp > 1e-4 || m->snare_amp > 1e-4 || m->hat_amp > 1e-4 || m->open_amp > 1e-4 ||
            m->crash_amp > 1e-4 || m->clank_amp > 1e-4 || m->tom_amp > 1e-4) {
            double dr = 0.0, hp;
            n = white(m);
            m->lp += (n - m->lp) * 0.35;
            hp = n - m->lp;
            if (m->kick_amp > 1e-4) {
                m->kick_phase += (48.0 + 120.0 * m->kick_sweep) * inv;
                m->kick_phase -= (double)(long long)m->kick_phase;
                dr += 1.5 * m->kick_amp * sg_sin01(m->kick_phase);
                m->kick_amp *= 1.0 - kdec / 0.11;
                m->kick_sweep *= 1.0 - kdec / 0.025;
            }
            if (m->snare_amp > 1e-4) {
                m->snare_phase += 190.0 * inv;
                m->snare_phase -= (double)(long long)m->snare_phase;
                dr += 0.75 * m->snare_amp * n + 0.5 * m->snare_tone * sg_sin01(m->snare_phase);
                m->snare_amp *= 1.0 - kdec / 0.09;
                m->snare_tone *= 1.0 - kdec / 0.035;
            }
            if (m->hat_amp > 1e-4) {
                dr += 0.45 * m->hat_amp * hp;
                m->hat_amp *= 1.0 - kdec / 0.022;
            }
            if (m->open_amp > 1e-4) {
                dr += 0.35 * m->open_amp * hp;
                m->open_amp *= 1.0 - kdec / 0.12;
            }
            if (m->crash_amp > 1e-4) {
                dr += 0.4 * m->crash_amp * (hp * 0.8 + n * 0.2);
                m->crash_amp *= 1.0 - kdec / 0.45;
            }
            if (m->clank_amp > 1e-4) {
                m->clank_phase += 930.0 * inv;
                m->clank_phase -= (double)(long long)m->clank_phase;
                m->clank_phase2 += 1313.0 * inv;
                m->clank_phase2 -= (double)(long long)m->clank_phase2;
                dr += 0.4 * m->clank_amp * ((m->clank_phase < 0.5) == (m->clank_phase2 < 0.5) ? 1.0 : -1.0);
                m->clank_amp *= 1.0 - kdec / 0.05;
            }
            if (m->tom_amp > 1e-4) {
                m->tom_phase += (85.0 + 70.0 * m->tom_sweep) * inv;
                m->tom_phase -= (double)(long long)m->tom_phase;
                dr += 0.9 * m->tom_amp * sg_sin01(m->tom_phase);
                m->tom_amp *= 1.0 - kdec / 0.15;
                m->tom_sweep *= 1.0 - kdec / 0.06;
            }
            v += d->g_drum * dr;
        }
        dst[i] += (float)(soft_clip(v) * m->gain * m->fade);
    }
}
