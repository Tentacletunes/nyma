/* NYMA presets: 20 moods and BLANK (the last: a start from zero). Each is the default sound with these values changed (units as in nyma_params.h: pitch as
 * PIT(MIDI note, 1/32 semitone), TONE 0..127 = 40 Hz .. 16 kHz (64 ~ 800 Hz, 90 ~ 2.8 kHz, 110 ~ 7 kHz), % ...).
 * Portable: the host test renders them all. KEYS (HOLD / LATCH) and PRESET are settings: a preset leaves them. */
#pragma once
#include "nyma_params.h"

typedef struct { int8_t p; int16_t v; } ny_set_t;
typedef struct { const char *name; ny_set_t set[64]; } ny_preset_t;
#define END {-1, 0}
/* LFO n (1..3): rate 0..127 (40 ~ 0.18 Hz, 70 ~ 0.9 Hz), depth %, wave, target */
#define LFO(n, r, d, w, t) {P_L1RATE + 4 * ((n) - 1), r}, {P_L1DEPTH + 4 * ((n) - 1), d}, {P_L1WAVE + 4 * ((n) - 1), w}, {P_L1DEST + 4 * ((n) - 1), t}
#define V4(base, a, b, c, d) {base, a}, {base + 1, b}, {base + 2, c}, {base + 3, d}

static const ny_preset_t NY_PRESETS[] = {
    {"ARCTIC SPRING", {                                  /* A major 9, high and glassy, wind, a big bright space */
        V4(P_PIT1, PIT(57, 0), PIT(64, 1), PIT(71, 0), PIT(73, -1)), V4(P_WAV1, W_SINE, W_TRI, W_SINE, W_TRI),
        V4(P_LVL1, 74, 58, 48, 42), V4(P_TONE1, 100, 95, 105, 100), V4(P_FM1, 6, 0, 4, 0),
        {P_NTYPE, N_WIND}, {P_NLVL, 15}, {P_NTONE, 100}, {P_NMOT, 70},
        {P_RSIZE, 85}, {P_RTONE, 80}, {P_RMOD, 50}, {P_RMIX, 85}, {P_DMIX, 15}, {P_DTIME, 95}, {P_DFB, 40}, LFO(1, 35, 25, LW_SINE, T_TONEALL), LFO(2, 60, 8, LW_TRI, T_PITALL), {P_RSHIM, 35}, 
        {P_TREC, 12}, {P_TWOB, 6}, {P_TAGE, 6}, END}},   /* (tape: cold and clean) */
    {"DEEP OCEAN", {                                     /* D minor, low and slow, brown noise swells */
        V4(P_PIT1, PIT(38, 0), PIT(45, 0), PIT(50, 1), PIT(41, 0)), V4(P_WAV1, W_TRI, W_SINE, W_TRI, W_SAW),
        V4(P_LVL1, 100, 100, 86, 45), V4(P_TONE1, 70, 65, 75, 60),
        {P_NTYPE, N_BROWN}, {P_NLVL, 22}, {P_NTONE, 60}, {P_NMOT, 80},
        {P_RSIZE, 92}, {P_RTONE, 25}, {P_RMOD, 40}, {P_RMIX, 90},
        {P_DMIX, 20}, {P_DTIME, 120}, {P_DFB, 50}, {P_DMOD, 40}, LFO(1, 22, 30, LW_SINE, T_LVLALL), LFO(2, 40, 30, LW_DRIFT, T_TONE1), {P_SUB1, 25}, 
        {P_TREC, 15}, {P_TWOB, 10}, {P_TAGE, 12}, END}},   /* (tape: soft and deep) */
    {"DESERT HEAT", {                                    /* E phrygian, hot saws, a little fold and grit */
        V4(P_PIT1, PIT(40, 0), PIT(47, 0), PIT(52, 0), PIT(53, 2)), V4(P_WAV1, W_SAW, W_NARROW, W_SAW, W_TRI),
        V4(P_LVL1, 68, 44, 49, 35), V4(P_TONE1, 80, 70, 85, 90), V4(P_FM1, 10, 0, 0, 8),
        {P_NTYPE, N_PINK}, {P_NLVL, 12}, {P_NTONE, 90}, {P_NMOT, 50},
        {P_XTYPE, X_SOFT}, {P_XDRV, 40}, {P_XMIX, 50}, {P_XTONE, 70},
        {P_DMIX, 25}, {P_DTIME, 80}, {P_DFB, 35}, {P_RSIZE, 70}, {P_RTONE, 70}, {P_RMIX, 75}, {P_ORDER, O_XDR}, LFO(1, 50, 10, LW_DRIFT, T_PITALL), LFO(2, 30, 20, LW_TRI, T_TONEALL), {P_DET1, 20}, {P_DET3, 20}, 
        {P_TREC, 18}, {P_TWOB, 8}, {P_TAGE, 14}, END}},   /* (tape: warm) */
    {"NORTHERN LIGHTS", {                                /* C add9, sines and folds shimmering in a near-endless hall */
        V4(P_PIT1, PIT(48, 0), PIT(55, 0), PIT(62, 1), PIT(64, -1)), V4(P_WAV1, W_SINE, W_FOLD, W_SINE, W_SINE),
        V4(P_LVL1, 81, 57, 57, 51), V4(P_TONE1, 95, 85, 100, 105), V4(P_FM1, 15, 0, 10, 0),
        {P_NLVL, 0}, {P_RSIZE, 97}, {P_RTONE, 65}, {P_RMOD, 80}, {P_RMIX, 92}, LFO(1, 45, 40, LW_DRIFT, T_TONEALL), LFO(2, 20, 25, LW_SINE, T_FMALL), {P_RSHIM, 45}, V4(P_DET1, 20, 20, 20, 20), 
        {P_TREC, 10}, {P_TWOB, 10}, {P_TAGE, 5}, END}},   /* (tape: a gentle drift) */
    {"IRON FOUNDRY", {                                   /* clashing low saws, cross FM, fuzz, digital hiss */
        V4(P_PIT1, PIT(33, 0), PIT(34, 0), PIT(40, 0), PIT(45, 3)), V4(P_WAV1, W_SAW, W_SQR, W_SAW, W_PULSE),
        V4(P_LVL1, 54, 42, 39, 31), V4(P_TONE1, 75, 65, 80, 70), V4(P_FM1, 40, 25, 0, 30),
        {P_NTYPE, N_DIGI}, {P_NLVL, 12}, {P_NTONE, 70}, {P_NMOT, 40},
        {P_XTYPE, X_FUZZ}, {P_XDRV, 70}, {P_XMIX, 60}, {P_XTONE, 60},
        {P_RSIZE, 60}, {P_RTONE, 35}, {P_RMIX, 75}, {P_ORDER, O_RXD}, {P_DMIX, 15}, {P_DTIME, 50}, LFO(1, 75, 30, LW_SQR, T_XDRV), LFO(2, 60, 40, LW_STEP, T_FMALL), 
        {P_TREC, 20}, {P_TWOB, 5}, {P_TAGE, 10}, {P_TWEAR, 5}, END}},   /* (tape: hot) */
    {"MONASTERY", {                                      /* open fifths, stone and candle light */
        V4(P_PIT1, PIT(38, 0), PIT(45, 0), PIT(50, 1), PIT(57, -1)), V4(P_WAV1, W_TRI, W_SINE, W_TRI, W_SINE),
        V4(P_LVL1, 100, 100, 100, 81), V4(P_TONE1, 70, 75, 80, 85),
        {P_NLVL, 0}, {P_RSIZE, 95}, {P_RTONE, 45}, {P_RMOD, 25}, {P_RMIX, 95}, LFO(1, 18, 35, LW_SINE, T_LVL3), LFO(2, 24, 35, LW_SINE, T_LVL4), V4(P_DET1, 25, 25, 25, 25), {P_SWDEPTH, 40}, {P_SWTIME, 80}, 
        {P_TREC, 10}, {P_TWOB, 4}, {P_TAGE, 10}, END}},   /* (tape: old stone) */
    {"RAIN FOREST", {                                    /* G major 7, crackling rain, echoes between the trees */
        V4(P_PIT1, PIT(43, 0), PIT(50, 0), PIT(59, 0), PIT(66, 1)), V4(P_WAV1, W_TRI, W_SINE, W_TRI, W_SINE),
        V4(P_LVL1, 90, 79, 58, 45), V4(P_TONE1, 80, 85, 95, 100),
        {P_NTYPE, N_CRACKLE}, {P_NLVL, 19}, {P_NTONE, 110}, {P_NMOT, 60},
        {P_DMIX, 30}, {P_DTIME, 75}, {P_DFB, 45}, {P_DMOD, 50}, {P_RSIZE, 70}, {P_RMIX, 80}, {P_ORDER, O_DRX}, LFO(1, 50, 40, LW_DRIFT, T_NLVL), LFO(2, 30, 15, LW_SINE, T_TONEALL), 
        {P_TREC, 12}, {P_TWOB, 6}, {P_TAGE, 8}, END}},   /* (tape: soft) */
    {"FOG HARBOR", {                                     /* B flat minor, low wind, distant horn */
        V4(P_PIT1, PIT(46, 0), PIT(41, 0), PIT(58, 0), PIT(49, 1)), V4(P_WAV1, W_SAW, W_TRI, W_SINE, W_TRI),
        V4(P_LVL1, 55, 51, 42, 34), V4(P_TONE1, 65, 75, 80, 85),
        {P_NTYPE, N_WIND}, {P_NLVL, 17}, {P_NTONE, 55}, {P_NMOT, 85},
        {P_RSIZE, 88}, {P_RTONE, 30}, {P_RMIX, 90}, {P_DMIX, 15}, {P_DTIME, 115}, {P_DFB, 55}, LFO(1, 25, 40, LW_SINE, T_NTONE), LFO(2, 15, 40, LW_SINE, T_LVL1), 
        {P_TREC, 15}, {P_TWOB, 12}, {P_TAGE, 18}, {P_TWEAR, 5}, END}},   /* (tape: misty, worn) */
    {"COSMIC DUST", {                                    /* E lydian sparkle, FM ring, an endless modulated space */
        V4(P_PIT1, PIT(52, 0), PIT(59, 0), PIT(66, 0), PIT(70, 2)), V4(P_WAV1, W_SINE, W_SINE, W_TRI, W_SINE),
        V4(P_LVL1, 78, 71, 59, 52), V4(P_TONE1, 105, 110, 100, 110), V4(P_FM1, 20, 15, 25, 10),
        {P_NTYPE, N_CRACKLE}, {P_NLVL, 21}, {P_NTONE, 120}, {P_NMOT, 50},
        {P_RSIZE, 99}, {P_RTONE, 75}, {P_RMOD, 100}, {P_RMIX, 95}, LFO(1, 55, 40, LW_STEP, T_FMALL), LFO(2, 45, 15, LW_SINE, T_PIT4), LFO(3, 20, 20, LW_SINE, T_RMIX), {P_RSHIM, 40}, 
        {P_TREC, 10}, {P_TWOB, 8}, {P_TAGE, 6}, END}},   /* (tape: a drift) */
    {"BROKEN RADIO", {                                   /* detuned F, crushed, wobbling echoes, static */
        V4(P_PIT1, PIT(41, 0), PIT(42, 6), PIT(48, 0), PIT(53, 0)), V4(P_WAV1, W_SQR, W_PULSE, W_SAW, W_NARROW),
        V4(P_LVL1, 58, 42, 48, 34), V4(P_TONE1, 85, 80, 90, 75), V4(P_FM1, 0, 20, 0, 0),
        {P_NTYPE, N_DIGI}, {P_NLVL, 19}, {P_NTONE, 95}, {P_NMOT, 70},
        {P_XTYPE, X_CRUSH}, {P_XDRV, 60}, {P_XMIX, 70},
        {P_DMIX, 40}, {P_DTIME, 70}, {P_DFB, 70}, {P_DMOD, 80}, {P_RSIZE, 55}, {P_RMIX, 75}, {P_ORDER, O_DXR}, LFO(1, 80, 50, LW_STEP, T_TONEALL), LFO(2, 90, 15, LW_DRIFT, T_PIT2), LFO(3, 50, 30, LW_STEP, T_DTIME),
        {P_TREC, 35}, {P_TWOB, 20}, {P_TAGE, 35}, {P_TWEAR, 20}, END}},          /* (on an old cassette) */
    {"GLACIER", {                                        /* F, a sub and a fifth, cold wind across a vast space */
        V4(P_PIT1, PIT(41, 0), PIT(36, 0), PIT(53, 1), PIT(43, -1)), V4(P_WAV1, W_SINE, W_TRI, W_SINE, W_TRI),
        V4(P_LVL1, 80, 71, 59, 42), V4(P_TONE1, 75, 80, 85, 90),
        {P_NTYPE, N_WIND}, {P_NLVL, 21}, {P_NTONE, 85}, {P_NMOT, 100},
        {P_RSIZE, 98}, {P_RTONE, 30}, {P_RMOD, 60}, {P_RMIX, 92}, LFO(1, 40, 50, LW_DRIFT, T_NLVL), LFO(2, 15, 25, LW_SINE, T_TONEALL), {P_SUB1, 30}, 
        {P_TREC, 8}, {P_TWOB, 5}, {P_TAGE, 4}, END}},   /* (tape: barely) */
    {"SUNRISE", {                                        /* D add9 opening up, warm saws, bright air */
        V4(P_PIT1, PIT(50, 0), PIT(54, 0), PIT(57, 1), PIT(64, 0)), V4(P_WAV1, W_SAW, W_SAW, W_TRI, W_SINE),
        V4(P_LVL1, 84, 70, 70, 63), V4(P_TONE1, 70, 75, 85, 100),
        {P_NTYPE, N_PINK}, {P_NLVL, 12}, {P_NTONE, 105}, {P_NMOT, 40},
        {P_DMIX, 20}, {P_DTIME, 90}, {P_DFB, 40}, {P_RSIZE, 80}, {P_RTONE, 85}, {P_RMIX, 82}, LFO(1, 10, 35, LW_SAWUP, T_TONEALL), LFO(2, 30, 25, LW_SINE, T_LVL4), {P_SWDEPTH, 70}, {P_SWTIME, 88}, {P_FADEIN, 70}, 
        {P_TREC, 14}, {P_TWOB, 8}, {P_TAGE, 8}, END}},   /* (tape: warm) */
    {"HAUNTED HOUSE", {                                  /* a tritone and a minor third, wobbling FM, long echoes */
        V4(P_PIT1, PIT(36, 0), PIT(42, 0), PIT(48, 1), PIT(51, -2)), V4(P_WAV1, W_PULSE, W_TRI, W_SINE, W_FOLD),
        V4(P_LVL1, 69, 64, 58, 46), V4(P_TONE1, 65, 70, 80, 75), V4(P_FM1, 0, 0, 30, 15),
        {P_NTYPE, N_WIND}, {P_NLVL, 20}, {P_NTONE, 70}, {P_NMOT, 90},
        {P_DMIX, 30}, {P_DTIME, 105}, {P_DFB, 80}, {P_DMOD, 60}, {P_RSIZE, 90}, {P_RMOD, 70}, {P_RMIX, 88}, LFO(1, 35, 25, LW_DRIFT, T_DTIME), LFO(2, 65, 12, LW_SINE, T_PIT3), LFO(3, 40, 50, LW_TRI, T_LVL4), 
        {P_TREC, 15}, {P_TWOB, 14}, {P_TAGE, 18}, {P_TWEAR, 8}, END}},   /* (tape: an old reel) */
    {"VOLCANO", {                                        /* low G against A flat, fuzz, rumbling brown noise */
        V4(P_PIT1, PIT(43, 0), PIT(38, 0), PIT(44, 0), PIT(55, 3)), V4(P_WAV1, W_SAW, W_SAW, W_SQR, W_SAW),
        V4(P_LVL1, 83, 61, 51, 43), V4(P_TONE1, 75, 70, 80, 65), V4(P_FM1, 0, 0, 0, 25),
        {P_NTYPE, N_BROWN}, {P_NLVL, 10}, {P_NTONE, 50}, {P_NMOT, 80},
        {P_XTYPE, X_FUZZ}, {P_XDRV, 85}, {P_XMIX, 55}, {P_XTONE, 45},
        {P_RSIZE, 75}, {P_RTONE, 20}, {P_RMIX, 78}, {P_ORDER, O_XRD}, LFO(1, 45, 40, LW_DRIFT, T_XDRV), LFO(2, 60, 35, LW_STEP, T_NLVL), 
        {P_TREC, 20}, {P_TWOB, 6}, {P_TAGE, 10}, END}},   /* (tape: hot) */
    {"MOONLIGHT", {                                      /* A minor 7, soft sines, a gentle echo */
        V4(P_PIT1, PIT(45, 0), PIT(52, 0), PIT(60, 1), PIT(67, 0)), V4(P_WAV1, W_SINE, W_TRI, W_SINE, W_SINE),
        V4(P_LVL1, 73, 58, 48, 36), V4(P_TONE1, 75, 80, 90, 95),
        {P_NLVL, 0}, {P_DMIX, 25}, {P_DTIME, 100}, {P_DFB, 45}, {P_DMOD, 30},
        {P_RSIZE, 85}, {P_RTONE, 60}, {P_RMIX, 85}, {P_ORDER, O_DRX}, LFO(1, 25, 20, LW_SINE, T_LVLALL), LFO(2, 18, 30, LW_SINE, T_DMIX), {P_DET1, 15}, {P_DET2, 15}, 
        {P_TREC, 12}, {P_TWOB, 10}, {P_TAGE, 12}, END}},   /* (tape: a soft waver) */
    {"STORM", {                                          /* E and F grinding, howling wind, drive */
        V4(P_PIT1, PIT(40, 0), PIT(47, 0), PIT(52, 0), PIT(41, 0)), V4(P_WAV1, W_SAW, W_SAW, W_NARROW, W_SAW),
        V4(P_LVL1, 73, 58, 47, 41), V4(P_TONE1, 85, 90, 95, 80), V4(P_FM1, 15, 0, 15, 0),
        {P_NTYPE, N_WIND}, {P_NLVL, 20}, {P_NTONE, 80}, {P_NMOT, 100},
        {P_XTYPE, X_SOFT}, {P_XDRV, 55}, {P_XMIX, 45},
        {P_RSIZE, 88}, {P_RTONE, 40}, {P_RMIX, 80}, LFO(1, 0, 25, LW_DRIFT, T_NLVL), LFO(2, 55, 40, LW_DRIFT, T_NTONE), LFO(3, 50, 10, LW_DRIFT, T_PITALL), {P_SUB1, 20}, 
        {P_TREC, 15}, {P_TWOB, 6}, {P_TAGE, 8}, END}},   /* (tape: pushed) */
    {"TEMPLE BELLS", {                                   /* C major, heavy cross FM: bell-like, ringing out */
        V4(P_PIT1, PIT(48, 0), PIT(55, 0), PIT(60, 0), PIT(64, 0)), V4(P_WAV1, W_SINE, W_SINE, W_SINE, W_SINE),
        V4(P_LVL1, 74, 63, 57, 52), V4(P_TONE1, 110, 110, 115, 115), V4(P_FM1, 55, 45, 60, 40),
        {P_NLVL, 0}, {P_RSIZE, 90}, {P_RTONE, 70}, {P_RMOD, 40}, {P_RMIX, 90}, {P_DMIX, 15}, {P_DTIME, 85}, LFO(1, 30, 40, LW_SINE, T_FMALL), LFO(2, 50, 20, LW_SINE, T_LVLALL), {P_RSHIM, 20}, 
        {P_TREC, 10}, {P_TWOB, 6}, {P_TAGE, 6}, END}},   /* (tape: barely) */
    {"SUBMARINE", {                                      /* dark pulses, a sonar of digital noise, long echoes */
        V4(P_PIT1, PIT(38, 0), PIT(45, 0), PIT(50, 0), PIT(57, 0)), V4(P_WAV1, W_NARROW, W_PULSE, W_TRI, W_SINE),
        V4(P_LVL1, 100, 84, 78, 39), V4(P_TONE1, 55, 60, 70, 85),
        {P_NTYPE, N_DIGI}, {P_NLVL, 20}, {P_NTONE, 40}, {P_NMOT, 60},
        {P_DMIX, 35}, {P_DTIME, 122}, {P_DFB, 65}, {P_DMOD, 20}, {P_RSIZE, 85}, {P_RTONE, 15}, {P_RMIX, 85}, LFO(1, 35, 60, LW_SAWDN, T_TONE4), LFO(2, 25, 20, LW_DRIFT, T_DTIME), 
        {P_TREC, 14}, {P_TWOB, 8}, {P_TAGE, 16}, END}},   /* (tape: muffled) */
    {"DREAM MACHINE", {                                  /* F major 7 folding over itself, chorused echoes */
        V4(P_PIT1, PIT(41, 0), PIT(48, 0), PIT(57, 0), PIT(64, 0)), V4(P_WAV1, W_FOLD, W_FOLD, W_TRI, W_SINE),
        V4(P_LVL1, 71, 59, 59, 53), V4(P_TONE1, 80, 85, 90, 95), V4(P_FM1, 8, 8, 0, 0),
        {P_NTYPE, N_PINK}, {P_NLVL, 9}, {P_NTONE, 90},
        {P_DMIX, 30}, {P_DTIME, 88}, {P_DFB, 50}, {P_DMOD, 85}, {P_RSIZE, 90}, {P_RMOD, 90}, {P_RMIX, 88}, LFO(1, 40, 30, LW_SINE, T_DTIME), LFO(2, 70, 8, LW_SINE, T_PITALL), LFO(3, 30, 25, LW_TRI, T_TONEALL), {P_DET1, 45}, {P_DET2, 45},
        {P_TREC, 25}, {P_TWOB, 25}, {P_TAGE, 15}, END}},                         /* (a little tape wobble) */
    {"VOID", {                                           /* almost nothing: C sub and a semitone, a black space */
        V4(P_PIT1, PIT(36, 0), PIT(37, 0), PIT(43, 0), PIT(48, 1)), V4(P_WAV1, W_SINE, W_TRI, W_SINE, W_TRI),
        V4(P_LVL1, 50, 89, 98, 98), V4(P_TONE1, 75, 80, 85, 80),
        {P_NTYPE, N_BROWN}, {P_NLVL, 24}, {P_NTONE, 45}, {P_NMOT, 100},
        {P_XTYPE, X_DECIM}, {P_XDRV, 25}, {P_XMIX, 30},
        {P_RSIZE, 99}, {P_RTONE, 18}, {P_RMOD, 60}, {P_RMIX, 95}, {P_ORDER, O_XRD}, LFO(1, 12, 40, LW_SINE, T_LVL1), LFO(2, 35, 40, LW_DRIFT, T_NTONE), LFO(3, 10, 20, LW_SINE, T_RMIX), {P_SUB1, 15}, 
        {P_TREC, 6}, {P_TWOB, 4}, {P_TAGE, 4}, END}},   /* (tape: almost nothing) */
    {"BLANK", {                                          /* a start from zero: C in four octaves, plain sines, nothing else */
        V4(P_PIT1, PIT(36, 0), PIT(48, 0), PIT(60, 0), PIT(72, 0)), V4(P_WAV1, W_SINE, W_SINE, W_SINE, W_SINE),
        V4(P_LVL1, 50, 50, 50, 50), V4(P_TONE1, 127, 127, 127, 127),
        {P_NLVL, 0}, {P_RMIX, 0}, {P_DMIX, 0}, {P_XMIX, 0}, {P_RSHIM, 0}, {P_SWDEPTH, 0}, END}},
};
#define NY_NPRESET ((uint32_t)(sizeof NY_PRESETS / sizeof NY_PRESETS[0]))
#define NY_BLANK (NY_NPRESET - 1u)                  /* the last factory preset: a start from zero */
typedef char ny_preset_count_check[(sizeof NY_PRESETS / sizeof NY_PRESETS[0]) == 21u ? 1 : -1];   /* = P_PRESET's max + 1 - 10 user slots */

static void ny_preset_values(uint32_t k, int16_t *p);
static void ny_preset_apply(uint32_t k);          /* (below) */

/* settings, not sound: a preset leaves them as they are */
static int ny_is_setting(uint32_t i)
{
    return i == P_GLATCH || i == P_PRESET || i == P_MORPH || i == P_SNAP || i == P_SYNC || i == P_CCOUT ||
           i == P_AUTO || i == P_ATIME || i == P_AKEYS || i == P_ACHORD;
}

static void ny_preset_values(uint32_t k, int16_t *p)   /* preset k as a full set of values */
{
    const ny_set_t *s;
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        p[i] = NY_P[i].def;
    for (s = NY_PRESETS[k].set; s->p >= 0; s++)
        p[s->p] = s->v;
    p[P_MOOD] = (int16_t)k;                      /* (its animation) */
}

static void ny_preset_apply(uint32_t k)            /* load preset k into the sound (the settings stay) */
{
    int16_t v[P_COUNT];
    uint32_t i;
    if (k >= NY_NPRESET)
        k = 0;
    ny_preset_values(k, v);
    for (i = 0; i < P_COUNT; i++)
        if (!ny_is_setting(i))
            ny.p[i] = v[i];
    ny.p[P_PRESET] = (int16_t)k;
}
