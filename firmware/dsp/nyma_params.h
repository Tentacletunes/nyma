/* NYMA: the sound's parameters. Shared by the DSP (read once per block) and the UI (the only writer).
 * Every value is an int16 in its own range (min..max); the descriptor says how the UI shows it.
 * APPEND ONLY: the sound memory stores the values by index, so a new parameter goes at the end (effects later). */
#pragma once
#include <stdint.h>

enum {
    P_LVL1, P_LVL2, P_LVL3, P_LVL4,          /* LEVEL page */
    P_TONE1, P_TONE2, P_TONE3, P_TONE4,      /* TONE page: each voice's low-pass */
    P_PIT1, P_PIT2, P_PIT3, P_PIT4,          /* PITCH page: free, 1/32 semitone from MIDI 0 */
    P_WAV1, P_WAV2, P_WAV3, P_WAV4,          /* WAVE page */
    P_NTYPE, P_NLVL, P_NTONE, P_NMOT,        /* NOISE page */
    P_FM1, P_FM2, P_FM3, P_FM4,              /* CROSS FM page: voice k phase-modulated by voice k+1 (4 by 1) */
    P_COUNT
};

enum { W_SINE, W_TRI, W_SAW, W_SQR, W_PULSE, W_NARROW, W_FOLD, W_COUNT };
enum { N_WHITE, N_PINK, N_BROWN, N_WIND, N_CRACKLE, N_DIGI, N_COUNT };

#define NY_PIT_UNIT 32                       /* pitch steps a semitone */
#define NY_PIT_MIN (24 * NY_PIT_UNIT)        /* C1, 32.7 Hz */
#define NY_PIT_MAX (96 * NY_PIT_UNIT)        /* C7, 2093 Hz */

enum {                       /* how a value reads on the screen */
    FMT_PCT,                 /* 0..100 -> "68%" */
    FMT_CUT,                 /* 0..127 -> "1.20 kHz" */
    FMT_PITCH,               /* "110.0 Hz"; brief: "A2 +12" */
    FMT_WAVE, FMT_NOISE,     /* names */
};

typedef struct {
    const char *label;       /* small caps over the large value */
    const char *brief;       /* the same in a small column */
    int16_t min, max, def;
    uint8_t fmt;
    uint8_t fine;            /* 0: turned fast = bigger steps; 1: one click one step; 2: pitch acceleration */
} ny_param_t;

#define PIT(n, c) ((n) * NY_PIT_UNIT + (c))
static const ny_param_t NY_P[P_COUNT] = {
    [P_LVL1] = {"VOICE 1 LEVEL", "VOICE 1", 0, 100, 70, FMT_PCT, 0},
    [P_LVL2] = {"VOICE 2 LEVEL", "VOICE 2", 0, 100, 60, FMT_PCT, 0},
    [P_LVL3] = {"VOICE 3 LEVEL", "VOICE 3", 0, 100, 50, FMT_PCT, 0},
    [P_LVL4] = {"VOICE 4 LEVEL", "VOICE 4", 0, 100, 40, FMT_PCT, 0},
    [P_TONE1] = {"VOICE 1 TONE", "VOICE 1", 0, 127, 70, FMT_CUT, 0},
    [P_TONE2] = {"VOICE 2 TONE", "VOICE 2", 0, 127, 80, FMT_CUT, 0},
    [P_TONE3] = {"VOICE 3 TONE", "VOICE 3", 0, 127, 90, FMT_CUT, 0},
    [P_TONE4] = {"VOICE 4 TONE", "VOICE 4", 0, 127, 85, FMT_CUT, 0},
    [P_PIT1] = {"VOICE 1 PITCH", "VOICE 1", NY_PIT_MIN, NY_PIT_MAX, PIT(33, 0), FMT_PITCH, 2},    /* A1 */
    [P_PIT2] = {"VOICE 2 PITCH", "VOICE 2", NY_PIT_MIN, NY_PIT_MAX, PIT(40, 0), FMT_PITCH, 2},    /* E2 */
    [P_PIT3] = {"VOICE 3 PITCH", "VOICE 3", NY_PIT_MIN, NY_PIT_MAX, PIT(45, 1), FMT_PITCH, 2},    /* A2, a hair sharp */
    [P_PIT4] = {"VOICE 4 PITCH", "VOICE 4", NY_PIT_MIN, NY_PIT_MAX, PIT(52, 0), FMT_PITCH, 2},    /* E3 */
    [P_WAV1] = {"VOICE 1 WAVE", "VOICE 1", 0, W_COUNT - 1, W_SAW, FMT_WAVE, 1},
    [P_WAV2] = {"VOICE 2 WAVE", "VOICE 2", 0, W_COUNT - 1, W_TRI, FMT_WAVE, 1},
    [P_WAV3] = {"VOICE 3 WAVE", "VOICE 3", 0, W_COUNT - 1, W_SQR, FMT_WAVE, 1},
    [P_WAV4] = {"VOICE 4 WAVE", "VOICE 4", 0, W_COUNT - 1, W_SINE, FMT_WAVE, 1},
    [P_NTYPE] = {"NOISE TYPE", "TYPE", 0, N_COUNT - 1, N_WIND, FMT_NOISE, 1},
    [P_NLVL] = {"NOISE LEVEL", "LEVEL", 0, 100, 0, FMT_PCT, 0},
    [P_NTONE] = {"NOISE TONE", "TONE", 0, 127, 75, FMT_CUT, 0},
    [P_NMOT] = {"NOISE MOTION", "MOTION", 0, 100, 30, FMT_PCT, 0},
    [P_FM1] = {"FM  VOICE 2 > 1", "FM 2 > 1", 0, 100, 0, FMT_PCT, 0},
    [P_FM2] = {"FM  VOICE 3 > 2", "FM 3 > 2", 0, 100, 0, FMT_PCT, 0},
    [P_FM3] = {"FM  VOICE 4 > 3", "FM 4 > 3", 0, 100, 0, FMT_PCT, 0},
    [P_FM4] = {"FM  VOICE 1 > 4", "FM 1 > 4", 0, 100, 0, FMT_PCT, 0},
};

static const char *const NY_WAVE_NAME[W_COUNT] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "PULSE", "NARROW", "FOLD"};
static const char *const NY_WAVE_BRIEF[W_COUNT] = {"SINE", "TRI", "SAW", "SQUARE", "PULSE", "NARROW", "FOLD"};
static const char *const NY_NOISE_NAME[N_COUNT] = {"WHITE", "PINK", "BROWN", "WIND", "CRACKLE", "DIGITAL"};
static const char *const NY_NOISE_BRIEF[N_COUNT] = {"WHITE", "PINK", "BROWN", "WIND", "CRACKLE", "DIGITAL"};
