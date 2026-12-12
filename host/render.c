/* NYMA host test: render the engine to WAV files, check levels and stability.
 *   cc -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -Ibuild/gen -Ifirmware/dsp host/render.c -o build/render && build/render build/wav */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "nyma_tables.h"
#include "../firmware/dsp/nyma_dsp.c"
#include "../firmware/dsp/nyma_presets.h"

static FILE *wav_open(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 44, SEEK_SET);
    return f;
}
static void wav_close(FILE *f)
{
    uint32_t n = (uint32_t)ftell(f) - 44u, fs = NY_FS;
    uint8_t h[44];
    memcpy(h, "RIFF", 4); *(uint32_t *)(h + 4) = 36 + n; memcpy(h + 8, "WAVEfmt ", 8);
    *(uint32_t *)(h + 16) = 16; *(uint16_t *)(h + 20) = 1; *(uint16_t *)(h + 22) = 2;
    *(uint32_t *)(h + 24) = fs; *(uint32_t *)(h + 28) = fs * 4; *(uint16_t *)(h + 32) = 4; *(uint16_t *)(h + 34) = 16;
    memcpy(h + 36, "data", 4); *(uint32_t *)(h + 40) = n;
    fseek(f, 0, SEEK_SET); fwrite(h, 1, 44, f); fclose(f);
}

static int32_t peak_all;
static double sumsq; static long nsamp;
static int measure = 1;
static void run(FILE *f, double sec)
{
    int32_t buf[2 * NY_BLOCK];
    long blocks = (long)(sec * NY_FS / NY_BLOCK), b;
    for (b = 0; b < blocks; b++) {
        uint32_t i;
        dsp_render(buf, NY_BLOCK);
        for (i = 0; i < 2 * NY_BLOCK; i++) {
            int32_t v = buf[i];
            int16_t s = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
            if (v > 32767 || v < -32768) { fprintf(stderr, "overflow %d\n", v); exit(1); }
            if (measure) {
                if (abs(v) > peak_all) peak_all = abs(v);
                sumsq += (double)v * v; nsamp++;
            }
            if (f) fwrite(&s, 2, 1, f);
        }
    }
}
static void report(const char *name)
{
    printf("%-26s peak %6d (%5.1f dBFS)  rms %5.1f dBFS\n", name, peak_all, 20 * __builtin_log10(peak_all / 32768.0 + 1e-9),
           10 * __builtin_log10(sumsq / (nsamp ? nsamp : 1) / (32768.0 * 32768.0) + 1e-12));
    peak_all = 0; sumsq = 0; nsamp = 0;
}
static void set(int p, int v) { ny.p[p] = (int16_t)v; }
static void start(void) { dsp_init(); ny.drone = 1; measure = 0; run(NULL, 0.6); measure = 1; }

int main(int argc, char **argv)
{
    char p[512];
    const char *dir = argc > 1 ? argv[1] : ".";
    FILE *f;
    int i, k;

    /* 1: the default drone, faded in and out with PLAY */
    dsp_init();
    snprintf(p, sizeof p, "%s/01_default.wav", dir); f = wav_open(p);
    ny.drone = 1; run(f, 6.0); ny.drone = 0; run(f, 2.0); wav_close(f); report("01 default (PLAY on/off)");

    /* 2: each wave alone on voice 1 at A2, tone open */
    for (k = 0; k < W_COUNT; k++) {
        char nm[64];
        start();
        set(P_LVL2, 0); set(P_LVL3, 0); set(P_LVL4, 0); set(P_LVL1, 100); set(P_TONE1, 127);
        set(P_PIT1, 45 * NY_PIT_UNIT); set(P_WAV1, k);
        snprintf(p, sizeof p, "%s/02_wave_%s.wav", dir, NY_WAVE_NAME[k]); f = wav_open(p);
        run(f, 2.0); wav_close(f);
        snprintf(nm, sizeof nm, "02 wave %s", NY_WAVE_NAME[k]); report(nm);
    }

    /* 3: all four at max, saws, tones open, unison-ish: the loudest it gets */
    start();
    for (k = 0; k < 4; k++) { set(P_LVL1 + k, 100); set(P_TONE1 + k, 127); set(P_WAV1 + k, W_SAW); set(P_PIT1 + k, 45 * NY_PIT_UNIT + k); }
    set(P_NLVL, 100); set(P_NTYPE, N_WHITE); set(P_NTONE, 127);
    snprintf(p, sizeof p, "%s/03_all_max.wav", dir); f = wav_open(p);
    run(f, 4.0); wav_close(f); report("03 all max + white");

    /* 4: each noise type alone, level 100, motion 60 */
    for (k = 0; k < N_COUNT; k++) {
        char nm[64];
        start();
        for (i = 0; i < 4; i++) set(P_LVL1 + i, 0);
        set(P_NTYPE, k); set(P_NLVL, 100); set(P_NMOT, 60);
        snprintf(p, sizeof p, "%s/04_noise_%s.wav", dir, NY_NOISE_NAME[k]); f = wav_open(p);
        run(f, 4.0); wav_close(f);
        snprintf(nm, sizeof nm, "04 noise %s", NY_NOISE_NAME[k]); report(nm);
    }

    /* 5: a dark beating drone: sines/triangles a few cents apart, wind */
    start();
    set(P_PIT1, 33 * NY_PIT_UNIT); set(P_PIT2, 33 * NY_PIT_UNIT + 2); set(P_PIT3, 40 * NY_PIT_UNIT); set(P_PIT4, 45 * NY_PIT_UNIT - 1);
    set(P_WAV1, W_TRI); set(P_WAV2, W_SINE); set(P_WAV3, W_FOLD); set(P_WAV4, W_NARROW);
    set(P_TONE3, 60); set(P_TONE4, 50); set(P_NLVL, 45); set(P_NTYPE, N_WIND); set(P_NMOT, 70);
    snprintf(p, sizeof p, "%s/05_beating.wav", dir); f = wav_open(p);
    run(f, 10.0); wav_close(f); report("05 beating + wind");

    /* 6: a tone sweep and a pitch sweep while playing (knob turns), and every extreme */
    start();
    snprintf(p, sizeof p, "%s/06_sweeps.wav", dir); f = wav_open(p);
    for (i = 0; i <= 127; i++) { for (k = 0; k < 4; k++) set(P_TONE1 + k, i); run(f, 0.02); }
    for (i = NY_PIT_MIN; i <= NY_PIT_MAX; i += 8) { set(P_PIT1, i); run(f, 0.005); }
    for (k = 0; k < 4; k++) { set(P_PIT1 + k, k & 1 ? NY_PIT_MAX : NY_PIT_MIN); set(P_LVL1 + k, 100); set(P_TONE1 + k, 127); set(P_WAV1 + k, W_NARROW); }
    run(f, 2.0); wav_close(f); report("06 sweeps, extremes");

    /* 8: CROSS FM: sines in a ring, each depth swept 0 -> 100 % in turn, then all at 100 % (the loudest / wildest) */
    start();
    for (k = 0; k < 4; k++) { set(P_WAV1 + k, W_SINE); set(P_LVL1 + k, 80); set(P_TONE1 + k, 110); }
    set(P_PIT1, 33 * NY_PIT_UNIT); set(P_PIT2, 45 * NY_PIT_UNIT); set(P_PIT3, 52 * NY_PIT_UNIT + 3); set(P_PIT4, 40 * NY_PIT_UNIT);
    snprintf(p, sizeof p, "%s/08_cross_fm.wav", dir); f = wav_open(p);
    for (k = 0; k < 4; k++) for (i = 0; i <= 100; i += 2) { set(P_FM1 + k, i); run(f, 0.04); }
    for (k = 0; k < 4; k++) { set(P_WAV1 + k, W_NARROW); set(P_TONE1 + k, 127); set(P_LVL1 + k, 100); }
    run(f, 2.0); wav_close(f); report("08 cross fm sweep, max");

    /* 9: REVERB: the default drone, a big reverb, PLAY off at 4 s: the tail; then FREEZE */
    start();
    set(P_RSIZE, 90); set(P_RMIX, 60); set(P_RMOD, 60); set(P_RTONE, 60);
    snprintf(p, sizeof p, "%s/09_reverb.wav", dir); f = wav_open(p);
    run(f, 4.0); ny.drone = 0; run(f, 6.0); report("09 reverb, tail");
    ny.drone = 1; run(f, 3.0); set(P_RSIZE, 100); run(f, 0.5); ny.drone = 0; run(f, 6.0); wav_close(f); report("09 reverb freeze");
    /* 10: DELAY: a short sound, feedback 90 %, time swept, mod up */
    start();
    set(P_DMIX, 50); set(P_DFB, 90); set(P_DMOD, 60); set(P_RMIX, 0); set(P_DTIME, 60);
    snprintf(p, sizeof p, "%s/10_delay.wav", dir); f = wav_open(p);
    run(f, 0.7); ny.drone = 0; run(f, 3.0);
    for (i = 60; i <= 127; i++) { set(P_DTIME, i); run(f, 0.03); }
    run(f, 3.0); set(P_DFB, 100); run(f, 4.0); wav_close(f); report("10 delay (fb 90..100)");
    /* 11: DRIVE: each type at 70 %, mix 100 */
    for (k = 0; k < X_COUNT; k++) {
        char nm[64];
        start();
        set(P_XMIX, 100); set(P_XDRV, 70); set(P_XTYPE, k); set(P_RMIX, 0);
        snprintf(p, sizeof p, "%s/11_drive_%s.wav", dir, NY_XTYPE_NAME[k]); f = wav_open(p);
        run(f, 2.0); wav_close(f);
        snprintf(nm, sizeof nm, "11 drive %s", NY_XTYPE_NAME[k]); report(nm);
    }
    /* 12: every chain order, everything at max (the worst case) */
    for (k = 0; k < O_COUNT; k++) {
        char nm[64];
        start();
        for (i = 0; i < 4; i++) { set(P_LVL1 + i, 100); set(P_TONE1 + i, 127); set(P_WAV1 + i, W_NARROW); set(P_FM1 + i, 100); }
        set(P_NLVL, 100); set(P_XMIX, 100); set(P_XDRV, 100); set(P_XTYPE, X_FOLD); set(P_DMIX, 100); set(P_DFB, 100);
        set(P_DMOD, 100); set(P_RMIX, 100); set(P_RSIZE, 99); set(P_RTONE, 100); set(P_RMOD, 100); set(P_ORDER, k);
        snprintf(p, sizeof p, "%s/12_chain_%d.wav", dir, k); f = wav_open(p);
        run(f, 5.0); wav_close(f);
        snprintf(nm, sizeof nm, "12 chain %d all max", k); report(nm);
    }

    /* 13: GRAINS: each key alone for 4 s (2.5 s in, then let go), dry (no reverb) */
    for (k = 0; k < (int)GR_KEYS; k++) {
        char nm[64];
        start();
        set(P_RMIX, 0); set(P_GIN, 40); set(P_GOUT, 40);
        ny.gkeys = 1u << k;
        snprintf(p, sizeof p, "%s/13_key%02d_%s.wav", dir, k, NY_CLOUD[k].name); f = wav_open(p);
        for (i = 0; p[i]; i++) if (p[i] == ' ' || p[i] == '+') p[i] = '_';
        run(f, 3.0); ny.gkeys = 0; run(f, 2.0); wav_close(f);
        snprintf(nm, sizeof nm, "13 key %2d %s", k, NY_CLOUD[k].name); report(nm);
    }
    /* 14: all 27 keys at once, everything at max (the worst case for the grains) */
    start();
    set(P_GLVL, 100); set(P_GIN, 0); set(P_RMIX, 100); set(P_RSIZE, 99); set(P_DMIX, 100); set(P_DFB, 100);
    for (k = 0; k < 4; k++) { set(P_LVL1 + k, 100); set(P_TONE1 + k, 127); set(P_WAV1 + k, W_NARROW); }
    ny.gkeys = (1u << GR_KEYS) - 1u;
    snprintf(p, sizeof p, "%s/14_all_keys.wav", dir); f = wav_open(p);
    run(f, 5.0); wav_close(f); report("14 all keys, all max");
    ny.gkeys = 0;

    /* 15: every preset: 8 s of drone, then 4 s of its tail */
    for (k = 0; k < (int)NY_NPRESET; k++) {
        char nm[64];
        dsp_init(); ny_preset_apply((uint32_t)k); ny.drone = 1; measure = 0; run(NULL, 1.0); measure = 1;
        snprintf(p, sizeof p, "%s/15_preset%02d_%s.wav", dir, k + 1, NY_PRESETS[k].name);
        for (i = 0; p[i]; i++) if (p[i] == ' ') p[i] = '_';
        f = wav_open(p);
        run(f, 8.0);
        snprintf(nm, sizeof nm, "15 %2d %s", k + 1, NY_PRESETS[k].name); report(nm);
        ny.drone = 0; measure = 0; run(f, 4.0); measure = 1; wav_close(f);
    }

    /* 16: LFOs: every target at full depth, fastest, square (the hardest jumps); all three on one at the end */
    start();
    snprintf(p, sizeof p, "%s/16_lfo_targets.wav", dir); f = wav_open(p);
    for (k = 0; k < T_COUNT; k++) {
        set(P_L1DEST, k); set(P_L1DEPTH, 100); set(P_L1RATE, 127); set(P_L1WAVE, LW_SQR); run(f, 0.4);
        set(P_L1RATE, 40); set(P_L1WAVE, LW_SINE); run(f, 0.4);
    }
    for (k = 0; k < 3; k++) { set(P_L1DEST + 4 * k, T_PITALL); set(P_L1DEPTH + 4 * k, 100); set(P_L1RATE + 4 * k, 100 + k * 10); set(P_L1WAVE + 4 * k, LW_STEP); }
    run(f, 2.0); wav_close(f); report("16 lfo every target");

    /* 17: the new sound features: SUB, DETUNE, TRANSPOSE, TUNING, SHIMMER, SWELL, clock sync, mutes */
    start();
    snprintf(p, sizeof p, "%s/17_sub_detune.wav", dir); f = wav_open(p);
    run(f, 1.5);
    for (k = 0; k < 4; k++) set(P_SUB1 + k, 100);
    run(f, 2.0);
    for (k = 0; k < 4; k++) set(P_DET1 + k, 100);
    run(f, 2.0);
    for (k = 0; k < 4; k++) { set(P_LVL1 + k, 100); set(P_TONE1 + k, 127); set(P_WAV1 + k, W_NARROW); }
    run(f, 2.0); wav_close(f); report("17 sub + detune (max)");
    start();
    snprintf(p, sizeof p, "%s/18_transpose_tuning.wav", dir); f = wav_open(p);
    set(P_PIT2, 40 * NY_PIT_UNIT + 5); set(P_PIT3, 44 * NY_PIT_UNIT + 9); set(P_PIT4, 52 * NY_PIT_UNIT - 7);
    run(f, 1.5); set(P_SNAP, SN_SEMI); run(f, 1.5); set(P_SNAP, SN_JUST); run(f, 1.5);
    set(P_TRANS, 24); run(f, 1.0); set(P_TRANS, -24); run(f, 1.0); set(P_TRANS, 0);
    wav_close(f); report("18 transpose + tuning");
    start();
    snprintf(p, sizeof p, "%s/19_shimmer.wav", dir); f = wav_open(p);
    set(P_RSHIM, 70); set(P_RSIZE, 90); set(P_RMIX, 60); run(f, 4.0); ny.drone = 0; run(f, 6.0);
    ny.drone = 1; set(P_RSHIM, 100); set(P_RSIZE, 99); set(P_RMIX, 100); set(P_RTONE, 100); run(f, 6.0);
    wav_close(f); report("19 shimmer (max)");
    dsp_init();
    snprintf(p, sizeof p, "%s/20_swell.wav", dir); f = wav_open(p);
    set(P_SWDEPTH, 100); set(P_SWTIME, 70); set(P_FADEIN, 60); set(P_FADEOUT, 70);
    ny.drone = 1; run(f, 5.0); ny.drone = 0; run(f, 4.0); wav_close(f); report("20 swell + fades");
    start();
    snprintf(p, sizeof p, "%s/21_sync_mute.wav", dir); f = wav_open(p);
    ny.spq = NY_FS / 2u; set(P_SYNC, 1);                         /* 120 BPM */
    set(P_L1DEPTH, 80); set(P_L1WAVE, LW_SQR); set(P_L1DEST, T_LVLALL); set(P_DMIX, 50); set(P_DTIME, 60);
    for (k = 0; k < 128; k += 16) { set(P_L1RATE, k); run(f, 0.5); }
    for (k = 0; k < 4; k++) { set(P_MUTE1 + k, 1); run(f, 0.5); }
    ny.spq = 1u; set(P_L1RATE, 127); run(f, 0.5);                /* (absurd clock: no division by zero) */
    ny.spq = 0; wav_close(f); report("21 clock sync, mutes");

    /* 22: every CHORD over A2, then JUST on top */
    start();
    snprintf(p, sizeof p, "%s/22_chords.wav", dir); f = wav_open(p);
    set(P_PIT1, 45 * NY_PIT_UNIT);
    for (k = 0; k < NY_NCHORD; k++) { set(P_CHORD, k); run(f, 0.8); }
    set(P_SNAP, SN_JUST); set(P_CHORD, 5); run(f, 1.5);
    set(P_PIT1, NY_PIT_MAX); set(P_CHORD, 1); run(f, 1.0);                       /* (top: clamped) */
    wav_close(f); report("22 chords");

    /* 23: the tape: an idea over ARCTIC SPRING, then over VOID (refitted), 40 s each */
    {
        static const uint8_t NT[8] = {69, 72, 76, 74, 72, 69, 67, 69};
        static const uint16_t TT[8] = {0, 45, 90, 140, 190, 230, 280, 330}, DD[8] = {40, 40, 45, 40, 35, 45, 40, 90};
        dsp_init(); ny_preset_apply(0); ny.drone = 1; measure = 0; run(NULL, 1.0); measure = 1;
        snprintf(p, sizeof p, "%s/23_tape.wav", dir); f = wav_open(p);
        ny_phr.n = 8;
        for (k = 0; k < 8; k++) { ny_phr.e[k].note = NT[k]; ny_phr.e[k].vel = 100; ny_phr.e[k].t = TT[k]; ny_phr.e[k].d = DD[k]; }
        run(f, 40.0); report("23 music box over ARCTIC");
        ny_preset_apply(19); run(f, 40.0); wav_close(f); report("23 music box over VOID");
    }
    /* 24: REC: rehearsal, a few notes played (one wrong, one slip), REC again: the idea, then 25 s of it */
    {
        static const uint8_t NT[6] = {60, 62, 61, 67, 65, 64};
        dsp_init(); ny_preset_apply(14); ny.drone = 1; measure = 0; run(NULL, 1.0); measure = 1;
        snprintf(p, sizeof p, "%s/24_rec.wav", dir); f = wav_open(p);
        phrase_send(PE_REHEARSE, 0, 0); run(f, 0.5);
        for (k = 0; k < 6; k++) { phrase_send(PE_ON, NT[k], 90); run(f, k == 2 ? 0.02 : 0.35); phrase_send(PE_OFF, NT[k], 0); run(f, 0.15); }
        run(f, 12.5);                                                  /* a pause (> 12 s): the next notes are the idea */
        for (k = 0; k < 6; k++) { phrase_send(PE_ON, NT[5 - k], 90); run(f, 0.3); phrase_send(PE_OFF, NT[5 - k], 0); run(f, 0.1); }
        phrase_send(PE_COMMIT, 0, 0); run(f, 25.0); wav_close(f);
        printf("24 the idea: %u notes (6 expected) first %u last %u\n", ny_phr.n, ny_phr.n ? ny_phr.e[0].note : 0, ny_phr.n ? ny_phr.e[ny_phr.n - 1].note : 0);
        report("24 rec, then the music box");
        phrase_send(PE_ERASE, 0, 0); run(NULL, 3.0); printf("24 erased: %u notes\n", ny_phr.n);
    }
    /* 25: every mood's kit: its 3 instruments and 3 pads, 4 s each */
    {
        static const uint8_t NT[5] = {64, 67, 71, 69, 72};
        for (k = 0; k < (int)NY_NPRESET; k++) {
            int j;
            char nm[64];
            dsp_init(); ny_preset_apply((uint32_t)k); ny.drone = 1; measure = 0; run(NULL, 0.5); measure = 1;
            ny_phr.n = 5;
            for (j = 0; j < 5; j++) { ny_phr.e[j].note = NT[j]; ny_phr.e[j].vel = 110; ny_phr.e[j].t = (uint16_t)(j * 50); ny_phr.e[j].d = 45; }
            set(P_MCHANCE, 100); set(P_PCHANCE, 100); set(P_VAR, 0);
            for (j = 0; j < 3; j++) { set(P_INSTR, j); set(P_PAD, j + 1); run(NULL, 4.0); }
            snprintf(nm, sizeof nm, "25 %2d kit", k + 1); report(nm);
        }
    }
    /* 26: everything at its limit: the master tape full, all faders up, the drone down, a fast pad, max variation */
    dsp_init(); ny_preset_apply(15); ny.drone = 1;
    snprintf(p, sizeof p, "%s/26_limits.wav", dir); f = wav_open(p);
    ny_phr.n = 24;
    for (k = 0; k < 24; k++) { ny_phr.e[k].note = (uint8_t)(48 + (k * 7) % 40); ny_phr.e[k].vel = 127; ny_phr.e[k].t = (uint16_t)(k * 12); ny_phr.e[k].d = 30; }
    set(P_TREC, 100); set(P_TWOB, 100); set(P_TAGE, 100); set(P_TWEAR, 100); set(P_MBOX, 100); set(P_MPAD, 100);
    set(P_MDRONE, 0); set(P_PSWELL, 0); set(P_VAR, 100); set(P_MCHANCE, 100); set(P_PCHANCE, 100); set(P_FIT, 0);
    run(f, 20.0); set(P_FIT, 100); set(P_MDRONE, 100); run(f, 20.0); wav_close(f); report("26 limits");

    /* 28: the MASTER TAPE over a mood with its tape: off, on (moderate), off again, full */
    {
        static const uint8_t NT[6] = {64, 67, 71, 69, 72, 67};
        dsp_init(); ny_preset_apply(8); ny.drone = 1; measure = 0; run(NULL, 1.0); measure = 1;
        snprintf(p, sizeof p, "%s/28_master_tape.wav", dir); f = wav_open(p);
        ny_phr.n = 6;
        for (k = 0; k < 6; k++) { ny_phr.e[k].note = NT[k]; ny_phr.e[k].vel = 100; ny_phr.e[k].t = (uint16_t)(k * 55); ny_phr.e[k].d = 50; }
        run(f, 8.0); report("28 master tape off");
        set(P_TREC, 40); set(P_TWOB, 40); set(P_TAGE, 40); set(P_TWEAR, 30); run(f, 12.0); report("28 master tape on");
        for (k = 0; k < 6; k++) { set(P_TREC, k & 1 ? 40 : 0); set(P_TWOB, k & 1 ? 40 : 0); set(P_TAGE, k & 1 ? 40 : 0); set(P_TWEAR, k & 1 ? 30 : 0); run(f, 0.3); }
        set(P_TREC, 100); set(P_TWOB, 100); set(P_TAGE, 100); set(P_TWEAR, 100); run(f, 12.0); wav_close(f); report("28 master tape full");
    }

    /* 29: TEXTURE: each type 6 s over ARCTIC SPRING, at its limits (level, density, tone 100) */
    {
        snprintf(p, sizeof p, "%s/29_texture.wav", dir); f = wav_open(p);
        dsp_init(); ny_preset_apply(0); ny.drone = 1; measure = 0; run(NULL, 0.5); measure = 1;
        for (k = 0; k < 10; k++) { set(P_TXTYPE, k); set(P_TXLVL, 70); set(P_TXDENS, 60); set(P_TXTONE, 50); run(f, 6.0); }
        report("29 texture, 10 types");
        for (k = 0; k < 10; k++) { set(P_TXTYPE, k); set(P_TXLVL, 100); set(P_TXDENS, 100); set(P_TXTONE, k & 1 ? 100 : 0); run(f, 3.0); }
        wav_close(f); report("29 texture at its limits");
    }

    /* 30: FX SEND: ARCTIC with a long reverb; all sends 100 (as before), then 0 (dry): after PLAY stops, a tail or none */
    {
        int sv;
        for (sv = 100; sv >= 0; sv -= 100) {
            snprintf(p, sizeof p, "%s/30_send_%d.wav", dir, sv); f = wav_open(p);
            dsp_init(); ny_preset_apply(0); set(P_RMIX, 80); set(P_RSIZE, 80); set(P_TXLVL, 70);
            set(P_SDRONE, sv); set(P_SNOISE, sv); set(P_STX, sv); set(P_SBOX, sv);
            ny.drone = 1; measure = 0; run(NULL, 0.5); measure = 1;
            run(f, 6.0); report(sv ? "30 sends 100, playing" : "30 sends 0, playing");
            ny.drone = 0; run(NULL, 1.5); run(f, 3.0); wav_close(f);
            report(sv ? "30 sends 100, the tail" : "30 sends 0, the tail");
        }
    }

    /* 31: TEXTURE GRAINS: each of the 27 patterns on a texture (drops, rain, chimes ... in turn), then at every OCTAVE */
    start();
    for (i = 0; i < 4; i++) set(P_LVL1 + i, 0);
    set(P_TXLVL, 100); set(P_TXDENS, 70);
    snprintf(p, sizeof p, "%s/31_texture_grains.wav", dir); f = wav_open(p);
    for (k = 1; k <= 27; k++) { set(P_TXTYPE, k % 10); set(P_TXGR, k); run(f, 1.5); }
    for (k = -2; k <= 1; k++) { set(P_TXOCT, k); run(f, 1.5); }
    set(P_TXGR, 0); run(f, 1.0); wav_close(f); report("31 texture grains, all 27");

    /* 7: fuzz: random parameters every 50 ms for 60 s, PLAY toggled now and then */
    start();
    srand(1);
    for (i = 0; i < 1200; i++) {
        k = rand() % P_COUNT;
        ny.p[k] = (int16_t)(NY_P[k].min + rand() % (NY_P[k].max - NY_P[k].min + 1));
        if (rand() % 40 == 0) ny.drone ^= 1;
        run(NULL, 0.05);
    }
    report("07 fuzz 60 s");
    /* 27: fuzz with a tape in and rehearsals now and then */
    start();
    srand(2);
    ny_phr.n = 6;
    for (k = 0; k < 6; k++) { ny_phr.e[k].note = (uint8_t)(55 + k * 3); ny_phr.e[k].vel = 90; ny_phr.e[k].t = (uint16_t)(k * 30); ny_phr.e[k].d = 25; }
    for (i = 0; i < 1200; i++) {
        k = rand() % P_COUNT;
        ny.p[k] = (int16_t)(NY_P[k].min + rand() % (NY_P[k].max - NY_P[k].min + 1));
        if (rand() % 40 == 0) ny.drone ^= 1;
        switch (rand() % 60) {
        case 0: phrase_send(PE_REHEARSE, 0, 0); break;
        case 1: phrase_send(PE_COMMIT, 0, 0); break;
        case 2: phrase_send(PE_ON, (uint32_t)(36 + rand() % 60), (uint32_t)(rand() % 128)); break;
        case 3: phrase_send(PE_OFF, (uint32_t)(36 + rand() % 60), 0); break;
        case 4: if (rand() % 10 == 0) phrase_send(PE_ERASE, 0, 0); break;
        }
        run(NULL, 0.05);
    }
    report("27 fuzz with a melody 60 s");
    return 0;
}
