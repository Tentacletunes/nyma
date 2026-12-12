/* NYMA sound engine: four free-running drone voices and a noise source. Portable C, 32-bit fixed point only (no
 * FPU on the AC79, and no 64-bit multiplies in the per-sample loops). Built into the firmware's translation unit and
 * into the host test (host/render.c): every symbol is static.
 *
 *   VOICE 1..4: oscillator (WAVE, PITCH, CROSS FM) ─ 2-pole low-pass (TONE, a little resonance) ─ LEVEL ─ pan ┐
 *   NOISE: white / pink / brown / wind / crackle / digital ─ TONE ─ LEVEL x MOTION ─────────────────┼─ PLAY fade
 *   MIX DRONE on the voices; the TAPE (melody) and the PAD (nyma_phrase.c) join after PLAY's fade ┘
 *                                    ─ + GRAINS (the keys) ─ FX CHAIN (REVERB, DELAY, DRIVE in any order) ─ + the melody's
 *                                      dry part ─ MASTER TAPE ─ soft clip ─ MASTER
 * CROSS FM: each oscillator's phase is moved by the next one's output (1 by 2, 2 by 3, 3 by 4, 4 by 1), the raw
 * oscillator before its TONE and LEVEL (a silent voice can still be a modulator). 100 % = an index of 2 pi.
 * PLAY fades everything in (0.5 s) and out (1.5 s). The oscillators never restart: like an analog drone, their
 * phases run on whether you hear them or not.
 * Samples are Q15 (32768 = full scale) in int32. Control values are recomputed once per block of NY_BLOCK. */
#include "nyma_params.h"

#define NY_BLOCK 32u
#define NY_SCOPE_N 512u
#define NY_NV 4u

typedef struct {
    int16_t p[P_COUNT];          /* written by the UI */
    volatile uint8_t drone;      /* PLAY: the four voices sound */
    volatile int16_t master;     /* Q15 output level (the MASTER pot) */
    volatile uint32_t gkeys;     /* GRAINS: bit k, key k's layer is on (held or latched) */
    volatile uint32_t spq;       /* MIDI clock: samples a quarter note (0: no clock) */
    volatile uint8_t clk_start;  /* counts MIDI START: the LFOs restart on the beat */
} ny_ctl_t;

static ny_ctl_t ny;

typedef struct {
    uint32_t ph;                 /* oscillator phase */
    int32_t lp, bp;              /* filter state */
    int32_t f_cur;               /* filter coefficient, Q14, smoothed */
    int32_t g;                   /* level, Q15, at the end of the last block */
    int32_t o;                   /* the oscillator's last output (CROSS FM's modulator) */
    uint32_t ph2, sph;           /* DETUNE's second oscillator, SUB's sine */
    int32_t sg, dg;              /* SUB and DETUNE levels, Q15, smoothed */
} ny_voice_t;

static struct {
    ny_voice_t v[NY_NV];
    uint32_t rng;
    int32_t amp;                 /* PLAY fade, Q15 linear; heard as amp^2 */
    int32_t pk0, pk1, pk2;       /* pink noise poles */
    int32_t brown;               /* brown noise integrator */
    int32_t crk;                 /* CRACKLE: the decaying click */
    uint32_t nph, lfsr;          /* DIGITAL: the register's clock and the register */
    int32_t nlp, nbp, nf_cur;    /* the noise's filter */
    int32_t ng;                  /* noise level at the end of the last block, Q15 */
    int32_t nlev;                /* (the screen: how loud the noise was, the last block) */
    uint32_t mot_ph;             /* MOTION: a slow random wander, smoothed twice */
    int32_t mot_tgt, mot_a, mot_b;
    int32_t swell;               /* SWELL: 0 closed .. 32767 open (rises while PLAY is on) */
    uint8_t clk_seen;            /* the MIDI START count last acted on */
} st;

static int32_t ny_sum_l[NY_BLOCK], ny_sum_r[NY_BLOCK];
static int32_t ny_dry_l[NY_BLOCK], ny_dry_r[NY_BLOCK];   /* (what goes past the effects: each channel's 100 - FX SEND) */
static int32_t ny_tmp_l[NY_BLOCK];                          /* (the noise apart, mono) */
static uint8_t ny_send_dry;                                 /* (a send below 100 %: the dry bus is in use) */
static int32_t ny_osc_buf[NY_NV][NY_BLOCK];   /* the four oscillators of one block */
static int32_t ny_mod[T_COUNT];               /* the LFOs this block, for each target: Q15 x depth, bipolar */
static struct { uint32_t ph; int32_t hold, sm; } ny_lfo[3];


static int16_t ny_scope[NY_SCOPE_N];   /* the output, every other sample: the UI's waveform */
static volatile uint32_t ny_scope_w;

/* ---------------------------------------------------------------- helpers --- */
static inline int32_t ny_clamp(int32_t x, int32_t lo, int32_t hi) { return x < lo ? lo : x > hi ? hi : x; }
/* a parameter's value moved by its LFO target: +- range at full depth, kept in lo..hi */
static inline int32_t ny_modv(int32_t v, uint32_t t, int32_t range, int32_t lo, int32_t hi)
{
    return ny_clamp(v + ((ny_mod[t] >> 4) * range >> 11), lo, hi);
}

static uint32_t ny_pitch_inc(int32_t p)          /* 1/64 semitone from MIDI 0 -> phase increment */
{
    int32_t sh = 0;
    p = ny_clamp(p, 0, NY_PITCH_TOP + 767);
    while (p < NY_PITCH_TOP) {
        p += 768;
        sh++;
    }
    return NY_OCT_INC[p - NY_PITCH_TOP] >> sh;
}

/* PolyBLEP residual at a discontinuity at phase 0, Q15 */
static inline int32_t ny_blep(uint32_t ph, uint32_t inc, uint32_t div)
{
    int32_t t;
    uint32_t q;
    if (ph < inc) {
        q = ph / div;
        t = q > 32767u ? 32767 : (int32_t)q;
        return 2 * t - ((t * t) >> 15) - 32768;
    }
    if (ph > 0u - inc) {
        q = (0u - ph) / div;
        t = q > 32767u ? 32767 : (int32_t)q;
        return ((t * t) >> 15) - 2 * t + 32768;
    }
    return 0;
}

static inline int32_t ny_tri(uint32_t ph)
{
    return ph < 0x80000000u ? (int32_t)(ph >> 15) - 32768 : 32767 - (int32_t)((ph - 0x80000000u) >> 15);
}

static inline int32_t ny_osc(uint32_t w, uint32_t ph, uint32_t inc, uint32_t div)
{
    uint32_t pw;
    switch (w) {
    case W_SINE: {
        uint32_t i = ph >> 22, fr = (ph >> 6) & 0xFFFFu;
        int32_t a = NY_SINE[i], b = NY_SINE[i + 1u];
        return a + (((b - a) * (int32_t)fr) >> 16);
    }
    case W_TRI:
        return ny_tri(ph);
    case W_SAW:
        return (int32_t)(ph >> 16) - 32768 - ny_blep(ph, inc, div);
    case W_FOLD: {                               /* a triangle driven 2.5x and folded back: hollow, buzzy */
        int32_t v = ny_tri(ph) * 5 / 2, u = (v + 32768) & 0x1FFFF;
        return u < 65536 ? u - 32768 : 98304 - u;
    }
    default:                                     /* square / pulse 25 % / narrow 12.5 % */
        pw = w == W_SQR ? 0x80000000u : w == W_PULSE ? 0x40000000u : 0x20000000u;   /* (minus its DC: centred) */
        return (ph < pw ? 30000 : -30000) + (w == W_SQR ? 0 : w == W_PULSE ? 15000 : 22500) + ny_blep(ph, inc, div) -
               ny_blep(ph - pw, inc, div);
    }
}

static inline uint32_t ny_rand(void)
{
    uint32_t x = st.rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return st.rng = x;
}

/* cubic soft clip: linear-ish to 0.5, 1.0 at 1.5 and above. Q15 in, Q15 out */
static inline int32_t ny_softclip(int32_t x)
{
    int32_t q = ny_clamp(x, -49152, 49152) >> 1;  /* Q14, |q| <= 1.5 */
    int32_t x2 = (q * q) >> 14;
    int32_t x3 = (x2 * q) >> 14;
    return (q - ((x3 * 4855) >> 15)) * 2;
}

static int32_t ny_cut_f(int32_t cut)             /* TONE in 1/256 knob steps -> filter coefficient, Q14 */
{
    int32_t k, fr;
    cut = ny_clamp(cut, 0, 127 * 256);
    k = cut >> 8;
    fr = cut & 255;
    return NY_CUT_F[k] + (((NY_CUT_F[k + 1] - NY_CUT_F[k]) * fr) >> 8);
}

static int32_t ny_level_q15(int32_t pct) { return pct * pct * 32767 / 10000; }   /* 0..100 % -> an audio taper */
/* a gain that must not jump (a click): it moves an eighth of the way to its target each block (~6 ms) and the block
 * goes from where it was to there in a straight line: g(i) = from + (to - from) * i / NY_BLOCK. The first call takes
 * the target at once. */
typedef struct { int32_t v; uint8_t set; } ny_sm_t;
static inline int32_t ny_sm(ny_sm_t *s, int32_t tgt, int32_t *from)
{
    if (!s->set) {
        s->v = tgt;
        s->set = 1;
    }
    *from = s->v;
    s->v += (tgt - s->v) / 8;
    if (s->v - tgt < 8 && tgt - s->v < 8)
        s->v = tgt;
    return s->v;
}
#define NY_SM_AT(from, to, i, n) ((from) + (((to) - (from)) * (int32_t)(i)) / (int32_t)(n))

/* MIDI CLOCK SYNC on, and a clock coming in */
static uint32_t ny_synced(void) { return ny.p[P_SYNC] && ny.spq; }
#include "nyma_fx.c"
#include "nyma_grain.c"
static int32_t ny_base_pitch(uint32_t k);
#include "nyma_phrase.c"
#include "nyma_texture.c"

/* ---------------------------------------------------------------- engine --- */
static void dsp_init(void)
{
    uint32_t i;
    uint8_t *z = (uint8_t *)&st;
    for (i = 0; i < sizeof st; i++)
        z[i] = 0;
    for (i = 0; i < P_COUNT; i++)
        ny.p[i] = NY_P[i].def;
    ny.drone = 0;
    ny.master = 26000;
    for (i = 0; i < NY_NV; i++) {
        st.v[i].ph = i * 0x3C6EF372u;            /* the voices do not start in phase */
        st.v[i].f_cur = NY_CUT_F[NY_P[P_TONE1 + i].def];
    }
    st.nf_cur = NY_CUT_F[NY_P[P_NTONE].def];
    st.rng = 0x2545F491u;
    st.lfsr = 1u;
    fx_init();
    grain_init();
    phrase_init();
    tx_init();
    tg_init();
    ny.gkeys = 0;
}

/* the frequency voice k plays, in 0.1 Hz (the screen) */
static __attribute__((noinline)) uint32_t dsp_hz10(int32_t pitch)
{
    uint32_t inc = ny_pitch_inc(pitch * (64 / NY_PIT_UNIT));
    return (inc + 4868u) / 9735u;                /* 2^32 / (FS x 10): no 64-bit multiply */
}

#define NY_DAMP 24767            /* the voices' filter: Q14 1.5, a little resonance (Q ~0.66) */
#define NY_MIX 18000             /* the voices' and noise's sum into the soft clip, Q15 */

/* the four oscillators of a block into ny_osc_buf, each phase-modulated by the next one's last output: d[k] is the
 * depth (65535 = an index of 2 pi). (m * d) stays below 2^31; the doubling is an unsigned wrap of the phase */
static __attribute__((noinline)) void ny_osc_run(const uint32_t *w, const uint32_t *inc, const int32_t *d,
                                                 const uint32_t *inc2, uint32_t n)
{
    uint32_t i, k, div[NY_NV], div2[NY_NV];
    int32_t o[NY_NV], m[NY_NV];
    for (k = 0; k < NY_NV; k++) {
        div[k] = (inc[k] >> 15) | 1u;
        div2[k] = (inc2[k] >> 15) | 1u;
        o[k] = st.v[k].o;
    }
    for (i = 0; i < n; i++) {
        for (k = 0; k < NY_NV; k++)
            m[k] = o[(k + 1u) & (NY_NV - 1u)];
        for (k = 0; k < NY_NV; k++) {
            uint32_t ph = st.v[k].ph;
            if (d[k])
                ph += (uint32_t)(m[k] * d[k]) * 2u;
            ny_voice_t *v = &st.v[k];
            int32_t x = ny_osc(w[k], ph, inc[k], div[k]);
            o[k] = ny_clamp(x, -32767, 32767);
            if (v->dg) {                         /* DETUNE: a second oscillator, mixed in (equal power at 100 %) */
                int32_t x2 = ny_osc(w[k], v->ph2, inc2[k], div2[k]);
                x = ((x * (32767 - (v->dg >> 1))) >> 15) + ((x2 * (v->dg >> 1)) >> 15);
                x += (x * (v->dg >> 2)) >> 15;
                v->ph2 += inc2[k];
            }
            if (v->sg) {                         /* SUB: a sine an octave below */
                x += (NY_SINE[v->sph >> 22] * v->sg) >> 15;
                v->sph += inc[k] >> 1;
            }
            ny_osc_buf[k][i] = ny_clamp(x, -60000, 60000);
            v->ph += inc[k];
        }
    }
    for (k = 0; k < NY_NV; k++)
        st.v[k].o = o[k];
}

/* one voice's block, its oscillator in ny_osc_buf[k], into ny_sum_l / ny_sum_r */
static __attribute__((noinline)) void ny_voice_run(ny_voice_t *v, const int32_t *xo, int32_t g0, int32_t g1,
                                                   int32_t gl, int32_t gr, uint32_t n)
{
    uint32_t i;
    int32_t f = v->f_cur;
    for (i = 0; i < n; i++) {
        int32_t x = xo[i], hp, k, g, y;
        for (k = 0; k < 2; k++) {                /* 2x oversampled state-variable low-pass */
            v->lp += (f * v->bp) >> 14;
            hp = ny_clamp(x - v->lp - ((NY_DAMP * v->bp) >> 14), -131071, 131071);
            v->bp += (f * hp) >> 14;
            v->bp = ny_clamp(v->bp, -65535, 65535);
            v->lp = ny_clamp(v->lp, -65535, 65535);
        }
        g = g0 + (((g1 - g0) * (int32_t)i) >> 5);     /* the level ramped over the block */
        y = ((v->lp >> 1) * g) >> 14;
        ny_sum_l[i] += (y * gl) >> 15;
        ny_sum_r[i] += (y * gr) >> 15;
    }
}


/* an LFO RATE -> its phase step a block: Hz, or with the clock a note division */
static uint32_t ny_lfo_inc(uint32_t rate)
{
    uint32_t blocks;
    if (!ny_synced())
        return NY_LFO_INC[rate];
    blocks = ny.spq * NY_LDIV_U[rate >> 3] / (96u * NY_BLOCK);
    return 0xFFFFFFFFu / (blocks ? blocks : 1u);
}

/* each voice's pitch this block, 1/64 semitone: PITCH, TRANSPOSE, TUNING (SEMITONES: the nearest semitone; JUST:
 * voices 2..4 at the nearest pure interval above or below voice 1), then the LFOs */
/* voice k's pitch as tuned, 1/64 semitone: its PITCH, or with a CHORD voice 1's and the chord's interval */
static int32_t ny_base_pitch(uint32_t k)
{
    int32_t c = ny_clamp(ny.p[P_CHORD], 0, NY_NCHORD - 1);
    if (c && k)
        return ny.p[P_PIT1] * (64 / NY_PIT_UNIT) + NY_CHORD_IV[c][k - 1u];
    return ny.p[P_PIT1 + k] * (64 / NY_PIT_UNIT);
}

static void ny_pitches(int32_t *pit)
{
    static const int16_t JUST[13] = {0, 72, 131, 202, 247, 319, 378, 449, 520, 566, 651, 697, 768};   /* in 1/64 st */
    int32_t k, snap = ny.p[P_SNAP], tr = ny.p[P_TRANS] * 64;
    for (k = 0; k < (int32_t)NY_NV; k++)
        pit[k] = ny_base_pitch((uint32_t)k);
    if (snap == SN_SEMI)
        for (k = 0; k < (int32_t)NY_NV; k++)
            pit[k] = (pit[k] + 32) / 64 * 64;
    else if (snap == SN_JUST)
        for (k = 1; k < (int32_t)NY_NV; k++) {
            int32_t d = pit[k] - pit[0], oct = d >= 0 ? d / 768 : -((-d + 767) / 768), r = d - oct * 768, j, best = 0;
            for (j = 1; j < 13; j++)
                if ((r > JUST[j] ? r - JUST[j] : JUST[j] - r) < (r > JUST[best] ? r - JUST[best] : JUST[best] - r))
                    best = j;
            pit[k] = pit[0] + oct * 768 + JUST[best];
        }
    for (k = 0; k < (int32_t)NY_NV; k++)          /* (LFO: +-12 semitones at full depth) */
        pit[k] += tr + (((ny_mod[T_PITALL] + ny_mod[T_PIT1 + k]) >> 4) * 768 >> 11);
}

/* LFO 1..3, once a block: each adds its wave x DEPTH to its TARGET (pitch: DEPTH squared, a fine vibrato low down) */
static void ny_lfo_run(void)
{
    uint32_t k;
    for (k = 0; k < T_COUNT; k++)
        ny_mod[k] = 0;
    if (ny.clk_start != st.clk_seen) {         /* MIDI START: the LFOs from the top, on the beat */
        st.clk_seen = ny.clk_start;
        ny_lfo[0].ph = ny_lfo[1].ph = ny_lfo[2].ph = 0;
    }
    for (k = 0; k < 3u; k++) {
        const int16_t *q = &ny.p[P_L1RATE + 4u * k];
        uint32_t ph = ny_lfo[k].ph, t = (uint32_t)ny_clamp(q[3], 0, T_COUNT - 1);
        int32_t d = ny_clamp(q[1], 0, 100), v;
        ny_lfo[k].ph += ny_lfo_inc((uint32_t)ny_clamp(q[0], 0, 127));
        if (ny_lfo[k].ph < ph)                       /* a new cycle: STEPS and DRIFT take a new value */
            ny_lfo[k].hold = (int32_t)ny_rand() >> 16;
        ny_lfo[k].sm += (ny_lfo[k].hold - ny_lfo[k].sm) >> 6;
        if (!d)
            continue;
        switch (q[2]) {
        case LW_SINE: v = NY_SINE[ph >> 22]; break;
        case LW_TRI: v = ph < 0x80000000u ? (int32_t)(ph >> 15) - 32768 : 32767 - (int32_t)((ph - 0x80000000u) >> 15); break;
        case LW_SAWUP: v = (int32_t)(ph >> 16) - 32768; break;
        case LW_SAWDN: v = 32767 - (int32_t)(ph >> 16); break;
        case LW_SQR: v = ph < 0x80000000u ? 32767 : -32767; break;
        case LW_STEP: v = ny_lfo[k].hold; break;
        default: v = ny_lfo[k].sm; break;
        }
        d = t <= T_PIT4 ? d * d * 32767 / 10000 : d * 32767 / 100;
        ny_mod[t] = ny_clamp(ny_mod[t] + ((v * d) >> 15), -65535, 65535);
    }
}

/* a channel's part of a block x into the effects' bus (fx) and past them (dry), by its send (smoothed, Q15) */
static void ny_send(const int32_t *xl, const int32_t *xr, int32_t s0, int32_t s1, uint32_t n)
{
    uint32_t i;
    if (s0 == s1 && (s1 == 32768 || !s1)) {      /* (all through the effects, or all past them: as they are) */
        int32_t *dl = s1 ? ny_sum_l : ny_dry_l, *dr = s1 ? ny_sum_r : ny_dry_r;
        for (i = 0; i < n; i++) {
            dl[i] += xl[i];
            dr[i] += xr[i];
        }
        return;
    }
    for (i = 0; i < n; i++) {                    /* (n is NY_BLOCK, 32: a shift, no division) */
        int32_t g = s0 + (((s1 - s0) * (int32_t)i) >> 5), wl = ((xl[i] >> 1) * (g >> 1)) >> 13, wr = ((xr[i] >> 1) * (g >> 1)) >> 13;
        ny_sum_l[i] += wl;
        ny_sum_r[i] += wr;
        ny_dry_l[i] += xl[i] - wl;
        ny_dry_r[i] += xr[i] - wr;
    }
}

static void dsp_render(int32_t *out, uint32_t n)        /* n == NY_BLOCK; out: L, R interleaved, Q15 */
{
    static const int16_t PAN_L[NY_NV] = {24576, 16384, 22938, 18022}, PAN_R[NY_NV] = {16384, 24576, 18022, 22938};
    uint32_t i, k, nt = (uint32_t)ny.p[P_NTYPE], ninc = 0;
    int32_t a0, a1, master = ny.master, mot, m, ng0, ng1, ncut, nf, ndamp;

    /* ---- PLAY: the fade, as amp^2 ---- */
    a0 = (st.amp * st.amp) >> 15;
    st.amp = ny_clamp(st.amp + (ny.drone ? NY_GFADE[ny_clamp(ny.p[P_FADEIN], 0, 100)]
                                         : -NY_GFADE[ny_clamp(ny.p[P_FADEOUT], 0, 100)]), 0, 32767);   /* FADE IN / OUT */
    st.swell = ny_clamp(st.swell + (ny.drone ? 1 : -1) * NY_GFADE[ny_clamp(ny.p[P_SWTIME], 0, 100)], 0, 32767);
    a1 = (st.amp * st.amp) >> 15;

    for (i = 0; i < n; i++)
        ny_sum_l[i] = ny_sum_r[i] = 0;

    ny_lfo_run();

    /* ---- the voices ---- */
    {
        uint32_t w[NY_NV], inc[NY_NV], inc2[NY_NV];
        int32_t g0[NY_NV], d[NY_NV], pit[NY_NV], sw = ((32767 - st.swell) * (ny_clamp(ny.p[P_SWDEPTH], 0, 100) * 9 / 10)) >> 15;
        ny_pitches(pit);                        /* TRANSPOSE, TUNING, the LFOs */
        for (k = 0; k < NY_NV; k++) {
            ny_voice_t *v = &st.v[k];
            int32_t tone = ny_modv(ny_modv(ny.p[P_TONE1 + k], T_TONEALL, 64, 0, 127), T_TONE1 + k, 64, 0, 127);
            int32_t f_t, fm = ny_modv(ny.p[P_FM1 + k], T_FMALL, 50, 0, 100);
            int32_t lvl = ny_modv(ny_modv(ny.p[P_LVL1 + k], T_LVLALL, 50, 0, 100), T_LVL1 + k, 50, 0, 100);
            int32_t det = ny_clamp(ny.p[P_DET1 + k], 0, 100);
            tone = ny_clamp(tone - sw, 0, 127);   /* SWELL: closed, opening as PLAY goes on */
            f_t = NY_CUT_F[tone];
            if (ny.p[P_MUTE1 + k])
                lvl = 0;
            w[k] = (uint32_t)ny.p[P_WAV1 + k];
            inc[k] = ny_pitch_inc(pit[k]);
            inc2[k] = inc[k] + (((inc[k] >> 12) * (uint32_t)(det * 38)) >> 6);   /* DETUNE: up to ~25 cents */
            v->sg += ((ny_clamp(ny.p[P_SUB1 + k], 0, 100) * 300) - v->sg) >> 2;
            v->dg += ((det ? 13000 + det * 197 : 0) - v->dg) >> 2;
            d[k] = fm * fm * 65535 / 10000;      /* (squared: fine control of a little FM) */
            g0[k] = v->g;
            v->g += (ny_level_q15(lvl) - v->g) >> 2;
            v->f_cur += (f_t - v->f_cur) >> 1;
        }
        if (!a0 && !a1) {                         /* silent: only the phases run on */
            for (k = 0; k < NY_NV; k++) {
                st.v[k].ph += inc[k] * n;
                st.v[k].ph2 += inc2[k] * n;
                st.v[k].sph += (inc[k] >> 1) * n;
            }
        } else {
            ny_osc_run(w, inc, d, inc2, n);
            for (k = 0; k < NY_NV; k++) {
                ny_voice_t *v = &st.v[k];
                if (g0[k] || v->g || v->lp || v->bp)
                    ny_voice_run(v, ny_osc_buf[k], g0[k], v->g, PAN_L[k], PAN_R[k], n);
            }
        }
    }

    /* ---- MOTION: a random wander, new target ~0.4 times a second, smoothed twice ---- */
    {
        uint32_t ph = st.mot_ph;
        st.mot_ph += 1246000u;
        if (st.mot_ph < ph)
            st.mot_tgt = (int32_t)ny_rand() >> 16;
        st.mot_a += (st.mot_tgt - st.mot_a) >> 8;
        st.mot_b += (st.mot_a - st.mot_b) >> 8;
    }
    mot = ny.p[P_NMOT];
    m = st.mot_b;                                 /* Q15 bipolar */
    {   /* level: from 1 down to (1 - MOTION) as it wanders; each type brought to about the same loudness */
        static const uint16_t NG[N_COUNT] = {768, 448, 448, 768, 1024, 256};   /* Q8 */
        int32_t u = (m + 32768) >> 1, fac = 32767 - (((mot * 327) * (32767 - u)) >> 15);
        int32_t g = ny_clamp((ny_level_q15(ny_modv(ny.p[P_NLVL], T_NLVL, 50, 0, 100)) * NG[nt < N_COUNT ? nt : 0]) >> 8, 0, 98301);
        ng0 = st.ng;
        st.ng = (g * (fac >> 1)) >> 14;
        ng1 = st.ng;
    }
    ncut = ny_modv(ny.p[P_NTONE], T_NTONE, 64, 0, 127) * 256 + (((m >> 7) * mot * 40) / 100);   /* MOTION: +-40 steps */
    nf = ny_cut_f(ncut);
    st.nf_cur += (nf - st.nf_cur) >> 1;
    ndamp = nt == N_WIND ? 2600 : 23000;          /* WIND: a narrow resonant band; the rest: a plain low-pass */
    if (nt == N_DIGI) {                           /* DIGITAL: TONE is the register's clock, ~65 Hz .. 16 kHz */
        ninc = ny_pitch_inc(36 * 64 + ny_clamp(ncut, 0, 127 * 256) * 48 / 256);
    }

    /* ---- MIX: DRONE, the four voices' fader ---- */
    {
        static ny_sm_t sdr;
        int32_t gd0, gd1 = ny_sm(&sdr, ny_level_q15(ny.p[P_MDRONE]), &gd0);
        if (gd0 < 32767 || gd1 < 32767)
            for (i = 0; i < n; i++) {
                int32_t gd = NY_SM_AT(gd0, gd1, i, n);
                ny_sum_l[i] = ((ny_sum_l[i] >> 2) * gd) >> 13;
                ny_sum_r[i] = ((ny_sum_r[i] >> 2) * gd) >> 13;
            }
    }

    /* ---- the noise, the mix, PLAY, the soft clip, MASTER ---- */
    st.nlev = 0;
    for (i = 0; i < n; i++) {
        uint32_t r = ny_rand();
        int32_t nz = (int32_t)r >> 16, L, R, x, g, a, hp, j;
        if (ng0 || ng1) {
            switch (nt) {
            case N_PINK:                         /* Kellet's economy pink: three poles, -3 dB / octave */
                st.pk0 += ((nz * 3245) >> 15) - ((st.pk0 * 77) >> 15);
                st.pk1 += ((nz * 9716) >> 15) - ((st.pk1 * 1212) >> 15);
                st.pk2 += ((nz * 34494) >> 15) - ((st.pk2 * 14090) >> 15);
                nz = (st.pk0 + st.pk1 + st.pk2 + ((nz * 6056) >> 15)) >> 2;
                break;
            case N_BROWN:                        /* leaky integration: -6 dB / octave above ~20 Hz */
                st.brown += (nz >> 4) - (st.brown >> 7);
                st.brown = ny_clamp(st.brown, -98304, 98304);
                nz = st.brown;
                break;
            case N_CRACKLE:                      /* sparse clicks, each a short decay: vinyl, embers */
                if ((r & 0x3FFu) < 3u)
                    st.crk = (int32_t)(r & 0x80000000u ? -30000 : 30000);
                st.crk -= st.crk >> 4;
                nz = st.crk;
                break;
            case N_DIGI: {                       /* a 15-bit register, sampled and held */
                uint32_t q = st.nph;
                st.nph += ninc;
                if (st.nph < q) {
                    uint32_t b = (st.lfsr ^ (st.lfsr >> 1)) & 1u;
                    st.lfsr = (st.lfsr >> 1) | (b << 14);
                }
                nz = st.lfsr & 1u ? 12000 : -12000;
                break;
            }
            }
            if (nt != N_DIGI) {
                x = nt == N_WIND ? nz >> 1 : nz;
                for (j = 0; j < 2; j++) {
                    st.nlp += (st.nf_cur * st.nbp) >> 14;
                    hp = ny_clamp(x - st.nlp - ((ndamp * st.nbp) >> 14), -131071, 131071);
                    st.nbp += (st.nf_cur * hp) >> 14;
                    st.nbp = ny_clamp(st.nbp, -65535, 65535);
                    st.nlp = ny_clamp(st.nlp, -65535, 65535);
                }
                nz = nt == N_WIND ? st.nbp : st.nlp;
            }
            g = ng0 + (((ng1 - ng0) * (int32_t)i) >> 5);
            nz = ((nz >> 1) * (g >> 1)) >> 13;   /* (g <= 98301: the product stays below 2^31) */
            st.nlev += (nz < 0 ? -nz : nz) >> 5;
        } else {
            nz = 0;
        }
        a = a0 + (((a1 - a0) * (int32_t)i) >> 5);
        L = ((ny_clamp(ny_sum_l[i], -262143, 262143) >> 2) * NY_MIX) >> 13;   /* the drone */
        R = ((ny_clamp(ny_sum_r[i], -262143, 262143) >> 2) * NY_MIX) >> 13;
        ny_sum_l[i] = (ny_clamp(L, -65535, 65535) * (a >> 1)) >> 14;
        ny_sum_r[i] = (ny_clamp(R, -65535, 65535) * (a >> 1)) >> 14;
        x = (((ny_clamp(nz, -262143, 262143) >> 2) * NY_MIX) >> 13);   /* the noise, apart (its own FX SEND) */
        ny_tmp_l[i] = (ny_clamp(x, -65535, 65535) * (a >> 1)) >> 14;
    }

    /* ---- the tape (the melody) and the pad, the keys' grain layers, TEXTURE; each channel then into the effects or
     * past them by its FX SEND (MIX, FX held; 100 %: all through them, as before 2.2) ---- */
    {
        static int32_t dl[NY_BLOCK], dr[NY_BLOCK], bl[NY_BLOCK], br[NY_BLOCK];
        static ny_sm_t ssd, ssn, sst, ssb;
        int32_t sd0, sd1, sn0, sn1, st0, st1, sb0, sb1;
        sd1 = ny_sm(&ssd, ny.p[P_SDRONE] * 32768 / 100, &sd0);
        sn1 = ny_sm(&ssn, ny.p[P_SNOISE] * 32768 / 100, &sn0);
        st1 = ny_sm(&sst, ny.p[P_STX] * 32768 / 100, &st0);
        sb1 = ny_sm(&ssb, ny.p[P_SBOX] * 32768 / 100, &sb0);
        if (sd0 == 32768 && sd1 == 32768 && sn0 == 32768 && sn1 == 32768 && st0 == 32768 && st1 == 32768 &&
            sb0 == 32768 && sb1 == 32768) {      /* all 100 % (the usual): everything into the effects, as in 2.1 */
            for (i = 0; i < n; i++) {
                ny_sum_l[i] += ny_tmp_l[i];
                ny_sum_r[i] += ny_tmp_l[i];
            }
            phrase_run(ny_sum_l, ny_sum_r, n);
            for (i = 0; i < n; i++) {
                ny_sum_l[i] = ny_clamp(ny_sum_l[i], -65535, 65535);
                ny_sum_r[i] = ny_clamp(ny_sum_r[i], -65535, 65535);
            }
            grain_run(ny_sum_l, ny_sum_r, n);
            for (i = 0; i < n; i++) {
                ny_sum_l[i] = ny_clamp(ny_sum_l[i] + ny_grain_l[i], -65535, 65535);
                ny_sum_r[i] = ny_clamp(ny_sum_r[i] + ny_grain_r[i], -65535, 65535);
            }
            texture_run(ny_sum_l, ny_sum_r, n);
            ny_send_dry = 0;
            goto fx;
        }
        ny_send_dry = 1;
        for (i = 0; i < n; i++) {                /* the drone kept; the music box and the pad from zero */
            dl[i] = ny_sum_l[i];
            dr[i] = ny_sum_r[i];
            bl[i] = br[i] = 0;
        }
        phrase_run(bl, br, n);
        for (i = 0; i < n; i++) {                /* the grains hear all of it, as before (drone, noise, box, pad) */
            bl[i] = ny_clamp(bl[i], -65535, 65535);
            br[i] = ny_clamp(br[i], -65535, 65535);
            ny_sum_l[i] = ny_clamp(dl[i] + ny_tmp_l[i] + bl[i], -65535, 65535);
            ny_sum_r[i] = ny_clamp(dr[i] + ny_tmp_l[i] + br[i], -65535, 65535);
        }
        grain_run(ny_sum_l, ny_sum_r, n);
        for (i = 0; i < n; i++) {
            ny_sum_l[i] = ny_sum_r[i] = ny_dry_l[i] = ny_dry_r[i] = 0;
            dl[i] = ny_clamp(dl[i] + ny_grain_l[i], -65535, 65535);   /* (the grains: with the drone) */
            dr[i] = ny_clamp(dr[i] + ny_grain_r[i], -65535, 65535);
        }
        ny_send(dl, dr, sd0, sd1, n);
        ny_send(ny_tmp_l, ny_tmp_l, sn0, sn1, n);
        ny_send(bl, br, sb0, sb1, n);
        for (i = 0; i < n; i++)
            dl[i] = dr[i] = 0;
        texture_run(dl, dr, n);
        ny_send(dl, dr, st0, st1, n);
        for (i = 0; i < n; i++) {
            ny_sum_l[i] = ny_clamp(ny_sum_l[i], -65535, 65535);
            ny_sum_r[i] = ny_clamp(ny_sum_r[i], -65535, 65535);
        }
    }

    /* ---- the effects (after the fade: their tails ring on when PLAY stops), what went past them, the soft clip ---- */
fx:
    fx_chain(ny_sum_l, ny_sum_r, n);
    for (i = 0; ny_send_dry && i < n; i++) {
        ny_sum_l[i] = ny_clamp(ny_sum_l[i] + ny_dry_l[i], -65535, 65535);
        ny_sum_r[i] = ny_clamp(ny_sum_r[i] + ny_dry_r[i], -65535, 65535);
    }
    master_tape_run(ny_sum_l, ny_sum_r, n);      /* MASTER TAPE (off: nothing) */
    for (i = 0; i < n; i++) {
        int32_t L = (ny_softclip(ny_sum_l[i]) * master) >> 15, R = (ny_softclip(ny_sum_r[i]) * master) >> 15;
        out[2u * i] = L;
        out[2u * i + 1u] = R;
        if (i & 1u)
            ny_scope[ny_scope_w++ & (NY_SCOPE_N - 1u)] = (int16_t)((L + R) >> 1);
    }
}
