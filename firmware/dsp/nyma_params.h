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
    P_RSIZE, P_RTONE, P_RMOD, P_RMIX,        /* REVERB */
    P_DTIME, P_DFB, P_DMOD, P_DMIX,          /* DELAY */
    P_XTYPE, P_XDRV, P_XTONE, P_XMIX,        /* DRIVE */
    P_ORDER,                                 /* FX CHAIN: the effects' order */
    P_GLVL, P_GIN, P_GOUT, P_GLATCH,         /* GRAINS: the keys' granular layers */
    P_PRESET,                                /* the preset last loaded (on no page; the PRESETS knob) */
    P_L1RATE, P_L1DEPTH, P_L1WAVE, P_L1DEST, /* LFO 1..3 */
    P_L2RATE, P_L2DEPTH, P_L2WAVE, P_L2DEST,
    P_L3RATE, P_L3DEPTH, P_L3WAVE, P_L3DEST,
    P_SUB1, P_SUB2, P_SUB3, P_SUB4,          /* SUB: a sine an octave below each voice */
    P_DET1, P_DET2, P_DET3, P_DET4,          /* DETUNE: a second oscillator per voice, detuned */
    P_SWTIME, P_SWDEPTH, P_FADEIN, P_FADEOUT,/* SWELL (ENV): the tone opening with PLAY; PLAY's fades */
    P_RSHIM,                                 /* REVERB shimmer (ALGORITHM on the REVERB page) */
    P_TRANS,                                 /* transpose (OCT- / OCT+), semitones */
    P_MUTE1, P_MUTE2, P_MUTE3, P_MUTE4,      /* voice mutes (REC + K1..K4) */
    P_MORPH, P_SNAP, P_SYNC, P_CCOUT,        /* SETUP (EDIT): settings */
    P_MOOD,                                  /* the mood (animation) of the sound: the factory preset it came from */
    P_CHORD,                                 /* CHORD (ALGORITHM on PITCH): voices 2..4 at its intervals over voice 1 */
    P_AUTO, P_ATIME, P_AKEYS, P_ACHORD,      /* AUTO (EDIT): the endless player, settings */
    P_INSTR, P_FIT, P_VAR, P_MCHANCE,        /* MUSIC BOX (ENV): the music box's instrument (1 of the mood's 3; BLANK: any of all 10), how much
                                              * the idea is corrected, how far each pass strays (and how unevenly the
                                              * crank turns), how often it plays */
    P_PAD, P_PCHANCE, P_PSWELL, P_PTONE,     /* AUTO PAD (ENV): off / the mood's pad 1..3, how often, its swell, tone */
    P_MDRONE, P_MBOX, P_MPAD,                /* MIX: the drone, BOX (the music box and the pad), the pad within it */
    P_TREC, P_TWOB, P_TAGE, P_TWEAR,         /* MASTER TAPE (FX): everything onto a cassette at the end; all 0: off */
    P_TXTYPE, P_TXLVL, P_TXDENS, P_TXTONE,   /* TEXTURE (HOME): chimes, drops, fire ... (nyma_texture.c); LEVEL 0: off */
    P_TXOCT,                                 /* TEXTURE's octave (its ALGORITHM), as a sample: -2 (1/4 speed) .. +1 */
    P_SDRONE, P_SNOISE, P_STX, P_SBOX,       /* MIX, FX held: how much of each channel goes through the effects */
    P_TXGR,                                  /* TEXTURE's grains (its page, the keys): a pattern 1..27, 0 off */
    P_COUNT
};

enum { W_SINE, W_TRI, W_SAW, W_SQR, W_PULSE, W_NARROW, W_FOLD, W_COUNT };
enum { N_WHITE, N_PINK, N_BROWN, N_WIND, N_CRACKLE, N_DIGI, N_COUNT };
enum { X_SOFT, X_HARD, X_FOLD, X_FUZZ, X_CRUSH, X_DECIM, X_COUNT };   /* drive types */
enum { FX_REV, FX_DLY, FX_DRV };
enum { SN_FREE, SN_SEMI, SN_JUST, SN_COUNT };                          /* TUNING */
enum { LW_SINE, LW_TRI, LW_SAWUP, LW_SAWDN, LW_SQR, LW_STEP, LW_DRIFT, LW_COUNT };   /* LFO waves */
enum { T_PITALL, T_PIT1, T_PIT2, T_PIT3, T_PIT4, T_LVLALL, T_LVL1, T_LVL2, T_LVL3, T_LVL4,   /* LFO targets */
       T_TONEALL, T_TONE1, T_TONE2, T_TONE3, T_TONE4, T_FMALL, T_NLVL, T_NTONE, T_RMIX, T_DTIME, T_DMIX, T_XDRV,
       T_COUNT };
enum { O_XDR, O_XRD, O_DXR, O_DRX, O_RXD, O_RDX, O_COUNT };           /* the chain: X drive, D delay, R reverb */

#define NY_PIT_UNIT 32                       /* pitch steps a semitone */
#define NY_PIT_MIN (24 * NY_PIT_UNIT)        /* C1, 32.7 Hz */
#define NY_PIT_MAX (96 * NY_PIT_UNIT)        /* C7, 2093 Hz */

enum {                       /* how a value reads on the screen */
    FMT_PCT,                 /* 0..100 -> "68%" */
    FMT_CUT,                 /* 0..127 -> "1.20 kHz" */
    FMT_PITCH,               /* "110.0 Hz"; brief: "A2 +12" */
    FMT_WAVE, FMT_NOISE,     /* names */
    FMT_RSIZE,               /* 0..100 -> the reverb's decay "12 s"; 100 "FREEZE" */
    FMT_RTONE,               /* 0..100 -> the reverb's damping "3.2 kHz"; 100 "OPEN" */
    FMT_DTIME,               /* 0..127 -> "250 ms", "1.20 s" */
    FMT_XTYPE, FMT_ORDER,    /* names */
    FMT_XTONE,               /* 0..100 -> "3.2 kHz" */
    FMT_FADE,                /* 0..100 -> "2.5 s" */
    FMT_LATCH,               /* 0 HOLD, 1 LATCH */
    FMT_LRATE,               /* 0..127 -> "0.18 Hz" */
    FMT_LWAVE, FMT_LDEST,    /* names */
    FMT_SEMI,                /* -24..24 -> "+3 st" */
    FMT_MUTE,                /* 0 ON, 1 MUTED */
    FMT_SNAP,                /* FREE, SEMITONES, JUST */
    FMT_ONOFF,               /* 0 OFF, 1 ON */
    FMT_CHORD,               /* names */
    FMT_MIN,                 /* minutes */
    FMT_INSTR,               /* the mood's instrument 1..3, by name */
    FMT_PAD,                 /* OFF, the mood's pad 1..3, by name */
    FMT_TXTYPE,              /* TEXTURE's types, by name */
    FMT_OCT,                 /* -2..2 -> "+1 OCT" */
    FMT_TXGR,                /* TEXTURE's grains: OFF, a pattern by name */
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
    [P_RSIZE] = {"REVERB SIZE", "SIZE", 0, 100, 70, FMT_RSIZE, 0},
    [P_RTONE] = {"REVERB TONE", "TONE", 0, 100, 55, FMT_RTONE, 0},
    [P_RMOD] = {"REVERB MOD", "MOD", 0, 100, 30, FMT_PCT, 0},
    [P_RMIX] = {"REVERB MIX", "REV MIX", 0, 100, 30, FMT_PCT, 0},
    [P_DTIME] = {"DELAY TIME", "TIME", 0, 127, 85, FMT_DTIME, 0},
    [P_DFB] = {"DELAY FEEDBACK", "FEEDBACK", 0, 100, 45, FMT_PCT, 0},
    [P_DMOD] = {"DELAY MOD", "MOD", 0, 100, 25, FMT_PCT, 0},
    [P_DMIX] = {"DELAY MIX", "DLY MIX", 0, 100, 0, FMT_PCT, 0},
    [P_XTYPE] = {"DRIVE TYPE", "TYPE", 0, X_COUNT - 1, X_SOFT, FMT_XTYPE, 1},
    [P_XDRV] = {"DRIVE", "DRIVE", 0, 100, 30, FMT_PCT, 0},
    [P_XTONE] = {"DRIVE TONE", "TONE", 0, 100, 80, FMT_XTONE, 0},
    [P_XMIX] = {"DRIVE MIX", "DRV MIX", 0, 100, 0, FMT_PCT, 0},
    [P_ORDER] = {"FX CHAIN", "ORDER", 0, O_COUNT - 1, O_XDR, FMT_ORDER, 1},
    [P_GLVL] = {"GRAINS LEVEL", "LEVEL", 0, 100, 50, FMT_PCT, 0},
    [P_GIN] = {"GRAINS FADE IN", "FADE IN", 0, 100, 64, FMT_FADE, 0},
    [P_GOUT] = {"GRAINS FADE OUT", "FADE OUT", 0, 100, 74, FMT_FADE, 0},
    [P_GLATCH] = {"KEYS", "KEYS", 0, 1, 0, FMT_LATCH, 1},
    [P_PRESET] = {"PRESET", "PRESET", 0, 30, 0, FMT_PCT, 1},   /* 0..20 factory (20: BLANK), 21..30 user slot 1..10 */
    [P_L1RATE] = {"LFO 1 RATE", "RATE", 0, 127, 40, FMT_LRATE, 0},
    [P_L1DEPTH] = {"LFO 1 DEPTH", "DEPTH", 0, 100, 0, FMT_PCT, 0},
    [P_L1WAVE] = {"LFO 1 WAVE", "WAVE", 0, LW_COUNT - 1, LW_SINE, FMT_LWAVE, 1},
    [P_L1DEST] = {"LFO 1 TARGET", "TARGET", 0, T_COUNT - 1, T_TONEALL, FMT_LDEST, 1},
    [P_L2RATE] = {"LFO 2 RATE", "RATE", 0, 127, 70, FMT_LRATE, 0},
    [P_L2DEPTH] = {"LFO 2 DEPTH", "DEPTH", 0, 100, 0, FMT_PCT, 0},
    [P_L2WAVE] = {"LFO 2 WAVE", "WAVE", 0, LW_COUNT - 1, LW_TRI, FMT_LWAVE, 1},
    [P_L2DEST] = {"LFO 2 TARGET", "TARGET", 0, T_COUNT - 1, T_PITALL, FMT_LDEST, 1},
    [P_L3RATE] = {"LFO 3 RATE", "RATE", 0, 127, 25, FMT_LRATE, 0},
    [P_L3DEPTH] = {"LFO 3 DEPTH", "DEPTH", 0, 100, 0, FMT_PCT, 0},
    [P_L3WAVE] = {"LFO 3 WAVE", "WAVE", 0, LW_COUNT - 1, LW_DRIFT, FMT_LWAVE, 1},
    [P_L3DEST] = {"LFO 3 TARGET", "TARGET", 0, T_COUNT - 1, T_LVLALL, FMT_LDEST, 1},
    [P_SUB1] = {"VOICE 1 SUB", "VOICE 1", 0, 100, 0, FMT_PCT, 0},
    [P_SUB2] = {"VOICE 2 SUB", "VOICE 2", 0, 100, 0, FMT_PCT, 0},
    [P_SUB3] = {"VOICE 3 SUB", "VOICE 3", 0, 100, 0, FMT_PCT, 0},
    [P_SUB4] = {"VOICE 4 SUB", "VOICE 4", 0, 100, 0, FMT_PCT, 0},
    [P_DET1] = {"VOICE 1 DETUNE", "VOICE 1", 0, 100, 0, FMT_PCT, 0},
    [P_DET2] = {"VOICE 2 DETUNE", "VOICE 2", 0, 100, 0, FMT_PCT, 0},
    [P_DET3] = {"VOICE 3 DETUNE", "VOICE 3", 0, 100, 0, FMT_PCT, 0},
    [P_DET4] = {"VOICE 4 DETUNE", "VOICE 4", 0, 100, 0, FMT_PCT, 0},
    [P_SWTIME] = {"DRONE SWELL TIME", "TIME", 0, 100, 74, FMT_FADE, 0},
    [P_SWDEPTH] = {"DRONE SWELL DEPTH", "DEPTH", 0, 100, 0, FMT_PCT, 0},
    [P_FADEIN] = {"DRONE FADE IN", "FADE IN", 0, 100, 32, FMT_FADE, 0},
    [P_FADEOUT] = {"DRONE FADE OUT", "FADE OUT", 0, 100, 54, FMT_FADE, 0},
    [P_RSHIM] = {"REVERB SHIMMER", "SHIMMER", 0, 100, 0, FMT_PCT, 0},
    [P_TRANS] = {"TRANSPOSE", "TRANSPOSE", -24, 24, 0, FMT_SEMI, 1},
    [P_MUTE1] = {"VOICE 1 MUTE", "V1 MUTE", 0, 1, 0, FMT_MUTE, 1},
    [P_MUTE2] = {"VOICE 2 MUTE", "V2 MUTE", 0, 1, 0, FMT_MUTE, 1},
    [P_MUTE3] = {"VOICE 3 MUTE", "V3 MUTE", 0, 1, 0, FMT_MUTE, 1},
    [P_MUTE4] = {"VOICE 4 MUTE", "V4 MUTE", 0, 1, 0, FMT_MUTE, 1},
    [P_MORPH] = {"MORPH TIME", "MORPH", 0, 100, 60, FMT_FADE, 0},
    [P_SNAP] = {"TUNING", "TUNING", 0, SN_COUNT - 1, SN_FREE, FMT_SNAP, 1},
    [P_SYNC] = {"MIDI CLOCK SYNC", "SYNC", 0, 1, 0, FMT_ONOFF, 1},
    [P_CCOUT] = {"MIDI CC OUT", "CC OUT", 0, 1, 0, FMT_ONOFF, 1},
    [P_MOOD] = {"MOOD", "MOOD", 0, 20, 0, FMT_PCT, 1},
    [P_CHORD] = {"CHORD", "CHORD", 0, 24, 0, FMT_CHORD, 1},
    [P_AUTO] = {"AUTOPLAY", "AUTO", 0, 1, 0, FMT_ONOFF, 1},
    [P_ATIME] = {"AUTO TIME", "TIME", 1, 15, 5, FMT_MIN, 1},
    [P_AKEYS] = {"AUTO KEY FX", "KEY FX", 0, 100, 30, FMT_PCT, 0},
    [P_ACHORD] = {"AUTO CHORDS", "CHORDS", 0, 1, 0, FMT_ONOFF, 1},
    [P_INSTR] = {"MUSIC BOX INSTRUMENT", "INSTR", 0, 9, 0, FMT_INSTR, 1},
    [P_FIT] = {"MUSIC BOX FIT", "FIT", 0, 100, 75, FMT_PCT, 0},
    [P_VAR] = {"MUSIC BOX VARIATION", "VARY", 0, 100, 40, FMT_PCT, 0},
    [P_MCHANCE] = {"MUSIC BOX CHANCE", "CHANCE", 0, 100, 70, FMT_PCT, 0},
    [P_PAD] = {"AUTO PAD", "PAD", 0, 8, 1, FMT_PAD, 1},   /* off, the mood's 3 (BLANK: all 8) */
    [P_PCHANCE] = {"AUTO PAD CHANCE", "CHANCE", 0, 100, 60, FMT_PCT, 0},
    [P_PSWELL] = {"AUTO PAD SWELL", "SWELL", 0, 100, 50, FMT_PCT, 0},
    [P_PTONE] = {"AUTO PAD TONE", "TONE", 0, 100, 50, FMT_PCT, 0},
    [P_MDRONE] = {"DRONE LEVEL", "DRONE", 0, 100, 100, FMT_PCT, 0},
    [P_MBOX] = {"MUSIC BOX LEVEL", "BOX", 0, 100, 70, FMT_PCT, 0},   /* (the music box and the pad together) */
    [P_MPAD] = {"AUTO PAD LEVEL", "PAD", 0, 100, 60, FMT_PCT, 0},   /* (the pad within the music box's channel) */
    [P_TREC] = {"MASTER REC LEVEL", "REC", 0, 100, 0, FMT_PCT, 0},
    [P_TWOB] = {"MASTER WOBBLE", "WOBBLE", 0, 100, 0, FMT_PCT, 0},
    [P_TAGE] = {"MASTER AGE", "AGE", 0, 100, 0, FMT_PCT, 0},
    [P_TWEAR] = {"MASTER WEAR", "WEAR", 0, 100, 0, FMT_PCT, 0},
    [P_TXTYPE] = {"TEXTURE TYPE", "TYPE", 0, 9, 0, FMT_TXTYPE, 1},
    [P_TXLVL] = {"TEXTURE LEVEL", "LEVEL", 0, 100, 0, FMT_PCT, 0},
    [P_TXDENS] = {"TEXTURE DENSITY", "DENSITY", 0, 100, 40, FMT_PCT, 0},
    [P_TXTONE] = {"TEXTURE TONE", "TONE", 0, 100, 50, FMT_PCT, 0},
    [P_TXOCT] = {"TEXTURE OCTAVE", "OCTAVE", -2, 1, 0, FMT_OCT, 1},
    [P_SDRONE] = {"DRONE FX SEND", "SEND", 0, 100, 100, FMT_PCT, 0},   /* (the grains go with the drone) */
    [P_SNOISE] = {"NOISE FX SEND", "SEND", 0, 100, 100, FMT_PCT, 0},
    [P_STX] = {"TEXTURE FX SEND", "SEND", 0, 100, 100, FMT_PCT, 0},
    [P_SBOX] = {"MUSIC BOX FX SEND", "SEND", 0, 100, 100, FMT_PCT, 0},   /* (the music box and the pad) */
    [P_TXGR] = {"TEXTURE GRAINS", "GRAINS", 0, 27, 0, FMT_TXGR, 1},
};

/* CHORD: voices 2, 3, 4 over voice 1, in 1/64 semitone (64 = a semitone), from plain to weird to dissonant */
#define NY_NCHORD 25
static const int16_t NY_CHORD_IV[NY_NCHORD][3] = {
    {0, 0, 0},                                   /* PRESET: as the voices are tuned */
    {768, 1536, -768}, {448, 768, 1216}, {448, 768, 1536},                  /* OCTAVES FIFTHS POWER */
    {256, 448, 768}, {192, 448, 768}, {128, 448, 768}, {320, 448, 768},     /* MAJOR MINOR SUS2 SUS4 */
    {448, 896, 1024}, {256, 448, 704}, {192, 448, 640}, {448, 640, 896},    /* ADD9 MAJ7 MIN7 MIN9 */
    {320, 640, 960}, {448, 896, 1152}, {768, 1217, 1536},                   /* QUARTAL LYDIAN HARMONIC */
    {64, 448, 768}, {128, 256, 384}, {256, 512, 768}, {192, 384, 576},      /* PHRYGIAN WHOLE TONE AUG DIM */
    {384, 768, 1152}, {6, -6, 768}, {32, 96, 160},                          /* TRITONE BEATING MICROTONAL */
    {64, 128, 192}, {64, 384, 704}, {64, 864, 1104},                        /* CLUSTER DISSONANT ALIEN */
};
static const char *const NY_CHORD_NAME[NY_NCHORD] = {"PRESET", "OCTAVES", "FIFTHS", "POWER", "MAJOR", "MINOR",
    "SUS2", "SUS4", "ADD9", "MAJ7", "MIN7", "MIN9", "QUARTAL", "LYDIAN", "HARMONIC", "PHRYGIAN", "WHOLE TONE",
    "AUGMENTED", "DIMINISHED", "TRITONE", "BEATING", "MICROTONAL", "CLUSTER", "DISSONANT", "ALIEN"};

static const char *const NY_SNAP_NAME[SN_COUNT] = {"FREE", "SEMITONES", "JUST"};
static const char *const NY_SNAP_BRIEF[SN_COUNT] = {"FREE", "SEMI", "JUST"};

/* MIDI CLOCK SYNC: LFO rates (slow .. fast, RATE / 8) and delay times (short .. long), in 1/96 of a quarter note */
#define NY_LDIV_N 16u
static const uint16_t NY_LDIV_U[NY_LDIV_N] = {3072, 1536, 768, 384, 288, 192, 144, 128, 96, 72, 64, 48, 32, 24, 16, 12};
static const char *const NY_LDIV_NAME[NY_LDIV_N] = {"8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2.", "1/2", "1/4.",
                                                    "1/2T", "1/4", "1/8.", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
#define NY_DDIV_N 13u
static const uint16_t NY_DDIV_U[NY_DDIV_N] = {12, 16, 24, 32, 36, 48, 64, 72, 96, 128, 144, 192, 384};
static const char *const NY_DDIV_NAME[NY_DDIV_N] = {"1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.",
                                                    "1/4", "1/2T", "1/4.", "1/2", "1/1"};

static const char *const NY_LWAVE_NAME[LW_COUNT] = {"SINE", "TRIANGLE", "SAW UP", "SAW DOWN", "SQUARE", "STEPS", "DRIFT"};
static const char *const NY_LWAVE_BRIEF[LW_COUNT] = {"SINE", "TRI", "SAW+", "SAW-", "SQR", "STEPS", "DRIFT"};
static const char *const NY_LDEST_NAME[T_COUNT] = {"PITCH ALL", "PITCH V1", "PITCH V2", "PITCH V3", "PITCH V4",
    "LEVEL ALL", "LEVEL V1", "LEVEL V2", "LEVEL V3", "LEVEL V4", "TONE ALL", "TONE V1", "TONE V2", "TONE V3", "TONE V4",
    "CROSS FM", "NOISE LEVEL", "NOISE TONE", "REVERB MIX", "DELAY TIME", "DELAY MIX", "DRIVE"};
static const char *const NY_LDEST_BRIEF[T_COUNT] = {"PIT ALL", "PIT V1", "PIT V2", "PIT V3", "PIT V4",
    "LVL ALL", "LVL V1", "LVL V2", "LVL V3", "LVL V4", "TN ALL", "TN V1", "TN V2", "TN V3", "TN V4",
    "FM", "NOISE", "N TONE", "REV", "DLY T", "DLY", "DRIVE"};

static const char *const NY_TX_NAME[10] = {"CHIMES", "BELLS", "GLASS", "DROPS", "RAIN", "FIRE", "VINYL", "BAMBOO",
                                           "CREAKS", "CHIRPS"};
static const char *const NY_TX_BRIEF[10] = {"CHIMES", "BELLS", "GLASS", "DROPS", "RAIN", "FIRE", "VINYL", "BAMB", "CREAKS", "CHIRPS"};
static const char *const NY_XTYPE_NAME[X_COUNT] = {"SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "DECIMATE"};
static const char *const NY_XTYPE_BRIEF[X_COUNT] = {"SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "DECIM"};
/* the chain: each order's three effects, first to last */
static const uint8_t NY_ORDER_FX[O_COUNT][3] = {{FX_DRV, FX_DLY, FX_REV}, {FX_DRV, FX_REV, FX_DLY},
                                                {FX_DLY, FX_DRV, FX_REV}, {FX_DLY, FX_REV, FX_DRV},
                                                {FX_REV, FX_DRV, FX_DLY}, {FX_REV, FX_DLY, FX_DRV}};
static const char *const NY_FX_NAME[3] = {"REVERB", "DELAY", "DRIVE"};
static const char *const NY_FX_BRIEF[3] = {"REV", "DLY", "DRV"};
static const uint8_t NY_FX_MIX[3] = {P_RMIX, P_DMIX, P_XMIX};

static const char *const NY_WAVE_NAME[W_COUNT] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "PULSE", "NARROW", "FOLD"};
static const char *const NY_WAVE_BRIEF[W_COUNT] = {"SINE", "TRI", "SAW", "SQR", "PULSE", "NARR", "FOLD"};
static const char *const NY_NOISE_NAME[N_COUNT] = {"WHITE", "PINK", "BROWN", "WIND", "CRACKLE", "DIGITAL"};
static const char *const NY_NOISE_BRIEF[N_COUNT] = {"WHITE", "PINK", "BROWN", "WIND", "CRACK", "DIGI"};
