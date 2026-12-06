/* NYMA effects: REVERB, DELAY, DRIVE, in the order FX CHAIN sets. Included by nyma_dsp.c (its helpers, its state).
 * Each works on a block of the stereo signal in place (Q15 in int32, |x| <= 65535).
 *
 * REVERB: a big modulated space. The input (mono) is smeared by four allpass diffusers (more as SIZE grows: the
 * "bloom"), then feeds an eight-line feedback delay network (Hadamard mixing, a damping low-pass in each line, four
 * lines' lengths slowly wobbling: MOD). SIZE sets the loop gains for a decay of 0.8 .. 60 s; at 100 it FREEZEs: no
 * loss, no damping, no new input, so what is in it rings on. Runs at half rate (FS / 2): dark, cheap, long.
 * DELAY: one line at half rate (1.48 s), two taps (L at TIME, R at 3/4 of it), feedback through a darkening
 * low-pass and a soft clip; TIME glides (a tape-like pitch bend); MOD: wow (a slow sine) and flutter (random).
 * DRIVE: soft, hard, fold, fuzz, crush, decimate; a tone low-pass after it; MIX. */

#ifndef NY_POOL
#define NY_POOL
#endif

/* ---------------------------------------------------------------- reverb --- */
#define RV_PAD 48u                                   /* room for the wobble in each line */
#define RV_AP_N 4u
static const uint16_t RV_AP[RV_AP_N] = {211, 331, 563, 797};
#define RV_LINES_N (1777u + 2129u + 2531u + 3011u + 3583u + 4271u + 5081u + 6037u + 8u * RV_PAD)
#define RV_MEM (RV_LINES_N + 211u + 331u + 563u + 797u)
static int16_t ny_rv_mem[RV_MEM] NY_POOL;

static struct {
    uint16_t off[8], size[8], wp[8];                 /* each line: where in ny_rv_mem, its size, its write point */
    uint16_t apoff[RV_AP_N], apw[RV_AP_N];
    int32_t lp[8];                                   /* the damping filters */
    ny_sm_t sdry, swet, sg[8], sapg, skd;            /* (smoothed: SIZE, TONE, MIX turned without a click) */
    int32_t dep;                                     /* MOD's depth, gliding (the lines' read points must not jump) */
    uint32_t lfo[4];
    int32_t m[4];                                    /* the wobble this block, Q8 samples */
    int32_t prev_l, prev_r;                          /* the last half-rate output (for the upsampling) */
    uint32_t sh_w, sh_p;                             /* SHIMMER: the octave-up shifter's write point, its phase */
    int32_t sh_lp, sh_dc;                            /* SHIMMER: its tone, its DC blocker */
} rv;
#define SH_N 2048u                                   /* SHIMMER: 93 ms at half rate, two taps crossfaded */
static int16_t ny_shim[SH_N] NY_POOL;

/* SHIMMER: the reverb's output an octave up (a delay line read at twice the speed, two taps half a line apart,
 * each faded in and out with a triangle so the jumps are never heard) */
static inline int32_t rv_shimmer(int32_t x)
{
    uint32_t p = rv.sh_p, p2 = (p + SH_N / 2u) & (SH_N - 1u), w = rv.sh_w;
    int32_t s1 = ny_shim[(w - (SH_N - p)) & (SH_N - 1u)], s2 = ny_shim[(w - (SH_N - p2)) & (SH_N - 1u)];
    int32_t w1 = (int32_t)(p < SH_N / 2u ? p : SH_N - p) * 32, w2 = (int32_t)(p2 < SH_N / 2u ? p2 : SH_N - p2) * 32;
    ny_shim[w & (SH_N - 1u)] = (int16_t)ny_clamp(x, -32767, 32767);
    rv.sh_w = w + 1u;
    rv.sh_p = (p + 1u) & (SH_N - 1u);
    rv.sh_lp += (((s1 * w1 + s2 * w2) >> 15) - rv.sh_lp) >> 1;   /* (w1 + w2 = 1: Q15 32768) */
    rv.sh_dc += (rv.sh_lp * 256 - rv.sh_dc) >> 8;                /* a DC blocker (~14 Hz; its state in Q8): the */
    return rv.sh_lp - (rv.sh_dc >> 8);                           /* loop must not pump up the rounding's offset */
}

static void fx_init(void)
{
    uint32_t i, o = 0;
    uint8_t *z = (uint8_t *)&rv;
    for (i = 0; i < sizeof rv; i++)
        z[i] = 0;
    for (i = 0; i < 8u; i++) {
        rv.off[i] = (uint16_t)o;
        rv.size[i] = (uint16_t)(NY_RV_LEN[i] + RV_PAD);
        o += rv.size[i];
    }
    for (i = 0; i < RV_AP_N; i++) {
        rv.apoff[i] = (uint16_t)o;
        o += RV_AP[i];
    }
    for (i = 0; i < RV_MEM; i++)
        ny_rv_mem[i] = 0;
    for (i = 0; i < SH_N; i++)
        ny_shim[i] = 0;
    for (i = 0; i < 4u; i++)
        rv.lfo[i] = i * 0x40000000u;
}

/* one half-rate sample: mono x in (|x| <= 65535), a stereo pair out */
static inline void rv_tick(int32_t x, int32_t apg, int32_t ing, int32_t kd, const int32_t *g, int32_t sh, int32_t *yl, int32_t *yr)
{
    int32_t v = ny_clamp(x >> 1, -32767, 32767), s[8], h[8], a, b;
    uint32_t j;
    for (j = 0; j < RV_AP_N; j++) {                  /* the diffusers */
        int16_t *buf = &ny_rv_mem[rv.apoff[j]];
        uint32_t w = rv.apw[j];
        int32_t z = buf[w], y = ny_clamp(z - ((apg * v) >> 15), -65535, 65535);
        buf[w] = (int16_t)ny_clamp(v + ((apg * y) >> 15), -32767, 32767);
        rv.apw[j] = (uint16_t)(w + 1u == RV_AP[j] ? 0u : w + 1u);
        v = y;
    }
    for (j = 0; j < 8u; j++) {                       /* the lines' outputs, damped */
        const int16_t *base = &ny_rv_mem[rv.off[j]];
        int32_t size = rv.size[j], w = rv.wp[j];
        if (j < 4u) {                                /* wobbling: a fractional read */
            int32_t r = w * 256 - ((int32_t)NY_RV_LEN[j] * 256 + rv.m[j]), i0, i1, fr;
            if (r < 0)
                r += size * 256;
            i0 = r >> 8;
            fr = r & 255;
            i1 = i0 + 1 == size ? 0 : i0 + 1;
            s[j] = base[i0] + (((base[i1] - base[i0]) * fr) >> 8);
        } else {
            int32_t r = w - (int32_t)NY_RV_LEN[j];
            if (r < 0)
                r += size;
            s[j] = base[r];
        }
        rv.lp[j] += ((s[j] - rv.lp[j]) * kd) >> 15;
        h[j] = rv.lp[j];
    }
    for (j = 0; j < 8u; j += 2u) { a = h[j]; b = h[j + 1u]; h[j] = a + b; h[j + 1u] = a - b; }   /* Hadamard 8 */
    for (j = 0; j < 8u; j += 4u) {
        a = h[j]; b = h[j + 2u]; h[j] = a + b; h[j + 2u] = a - b;
        a = h[j + 1u]; b = h[j + 3u]; h[j + 1u] = a + b; h[j + 3u] = a - b;
    }
    for (j = 0; j < 4u; j++) { a = h[j]; b = h[j + 4u]; h[j] = a + b; h[j + 4u] = a - b; }
    for (j = 0; j < 8u; j++) {                       /* / sqrt 8, the loop gain, the input; written */
        int16_t *base = &ny_rv_mem[rv.off[j]];
        uint32_t w = rv.wp[j];
        int32_t f = ny_clamp(((h[j] >> 2) * 11585) >> 13, -65535, 65535);
        f = ((f >> 1) * g[j]) >> 14;
        f += (j & 1u ? -v : v) * ing >> 15;
        f += j & 2u ? -sh : sh;                      /* SHIMMER: straight into the lines */
        base[w] = (int16_t)ny_clamp(f, -32767, 32767);
        rv.wp[j] = (uint16_t)(w + 1u == rv.size[j] ? 0u : w + 1u);
    }
    *yl = (s[0] - s[2] + s[4] - s[6]) >> 1;
    *yr = (s[1] - s[3] + s[5] - s[7]) >> 1;
}

static __attribute__((noinline)) void fx_reverb(int32_t *bl, int32_t *br, uint32_t n)
{
    static const uint32_t LFO_INC[4] = {1270000u, 1760000u, 2150000u, 2900000u};   /* ~0.1 .. 0.25 Hz a block */
    int32_t size = ny_clamp(ny.p[P_RSIZE], 0, 100), mix = ny_modv(ny.p[P_RMIX], T_RMIX, 50, 0, 100), freeze = size == 100;
    int32_t g[8], kd, apg, ing, dry, wet, depth, mk, shim = ny_clamp(ny.p[P_RSHIM], 0, 100) * 98;   /* 100 %: 0.3 into each line */
    uint32_t i, j;
    int32_t dry0, wet0, dry1, wet1, tmp;
    for (j = 0; j < 8u; j++)
        g[j] = ny_sm(&rv.sg[j], NY_RV_G[size * 8 + (int32_t)j], &tmp);
    kd = ny_sm(&rv.skd, freeze ? 32767 : NY_RV_DAMP[ny_clamp(ny.p[P_RTONE], 0, 100)], &tmp);
    apg = ny_sm(&rv.sapg, 16384 + size * 72, &tmp);  /* diffusion 0.5 .. 0.72: bigger blooms more */
    ing = freeze ? 0 : 9000;
    depth = ny_clamp(ny.p[P_RMOD], 0, 100) * 22 * 256 / 100;   /* up to +-22 samples (1 ms) */
    rv.dep += (depth - rv.dep) / 64;              /* (~45 ms) */
    if (rv.dep - depth < 64 && depth - rv.dep < 64)
        rv.dep = depth;
    for (j = 0; j < 4u; j++) {
        rv.lfo[j] += LFO_INC[j];
        rv.m[j] = (NY_SINE[rv.lfo[j] >> 22] * rv.dep) >> 15;
    }
    mk = 445 + (95 - (size < 95 ? size : 95)) * 8;   /* the wet's makeup, Q8: ~+5 dB (big) .. ~+10 dB (size 50) */
    dry = mix <= 50 ? 32767 : (100 - mix) * 32767 / 50;
    wet = mix >= 50 ? 32767 : mix * 32767 / 50;
    dry1 = ny_sm(&rv.sdry, dry, &dry0);
    wet1 = ny_sm(&rv.swet, (wet >> 4) * mk >> 4, &wet0);   /* (the wet with its makeup: Q15 x Q8 -> up to ~2.5) */
    for (i = 0; i < n; i += 2u) {
        int32_t yl, yr, x = (bl[i] + br[i] + bl[i + 1u] + br[i + 1u]) >> 2;
        int32_t sh = shim ? (rv_shimmer((rv.prev_l + rv.prev_r) >> 1) * shim) >> 15 : 0;   /* SHIMMER: the tail an octave up */
        rv_tick(x, apg, ing, kd, g, freeze ? 0 : sh, &yl, &yr);
        for (j = 0; j < 2u; j++) {                   /* back to full rate: halfway, then the new sample */
            int32_t wl = j ? yl : (rv.prev_l + yl) >> 1, wr = j ? yr : (rv.prev_r + yr) >> 1;
            int32_t dg = NY_SM_AT(dry0, dry1, i + j, n), wg = NY_SM_AT(wet0, wet1, i + j, n);   /* (wg up to ~82000) */
            wl = ny_clamp(((wl >> 1) * (wg >> 2)) >> 12, -65535, 65535);   /* (the wet as loud as the dry) */
            wr = ny_clamp(((wr >> 1) * (wg >> 2)) >> 12, -65535, 65535);
            bl[i + j] = ny_clamp(((bl[i + j] * dg) >> 15) + wl, -65535, 65535);
            br[i + j] = ny_clamp(((br[i + j] * dg) >> 15) + wr, -65535, 65535);
        }
        rv.prev_l = yl;
        rv.prev_r = yr;
    }
}

/* ---------------------------------------------------------------- delay --- */
#define DL_N 32768u
static int16_t ny_dl[DL_N] NY_POOL;
static struct {
    uint32_t wc;                                     /* half-rate samples written */
    uint32_t dcur;                                   /* the time now, half-rate samples Q16 (it glides) */
    uint32_t wph;
    int32_t wrnd, ftone, prev_l, prev_r;
    ny_sm_t sdry, swet, sfb;                         /* (smoothed: MIX, FEEDBACK) */
} dl;

static inline int32_t dl_read(uint32_t dist)         /* dist: half-rate samples Q16 back from the last written */
{
    uint32_t r = (dl.wc << 16) - dist, i0 = (r >> 16) & (DL_N - 1u);
    int32_t a = ny_dl[i0], b = ny_dl[(i0 + 1u) & (DL_N - 1u)];
    return a + (((b - a) * (int32_t)((r >> 1) & 0x7FFFu)) >> 15);
}

static __attribute__((noinline)) void fx_delay(int32_t *bl, int32_t *br, uint32_t n)
{
    int32_t mix = ny_modv(ny.p[P_DMIX], T_DMIX, 50, 0, 100), md = ny_clamp(ny.p[P_DMOD], 0, 100) * 220 / 100;   /* +-10 ms */
    int32_t fb = ny_clamp(ny.p[P_DFB], 0, 100) * 321, dry, wet, off;
    uint32_t i, j, tgt;
    dl.wph += 1500000u;                              /* wow ~0.5 Hz */
    dl.wrnd += (((int32_t)ny_rand() >> 16) - dl.wrnd) >> 3;   /* flutter */
    off = (NY_SINE[dl.wph >> 22] * md + ((dl.wrnd * md) >> 2)) * 2;   /* Q16 samples */
    {
        int32_t tk = ny_modv(ny.p[P_DTIME], T_DTIME, 40, 0, 127), base;
        if (ny_synced()) {                           /* MIDI CLOCK: a note division (half-rate samples, Q15) */
            uint32_t hs = ny.spq * NY_DDIV_U[(uint32_t)tk * NY_DDIV_N / 128u] / 192u;
            base = (int32_t)((hs > DL_N - 600u ? DL_N - 600u : hs) << 15);
        } else {
            base = (int32_t)(NY_DT_Q16[tk] >> 1);
        }
        tgt = (uint32_t)ny_clamp(base + (off >> 1), 2 << 15, (int32_t)((DL_N - 600u) << 15)) << 1;
    }
    dry = mix <= 50 ? 32767 : (100 - mix) * 32767 / 50;
    wet = mix >= 50 ? 32767 : mix * 32767 / 50;
    {
        int32_t dry0, wet0, dry1, wet1, tmp;
        dry1 = ny_sm(&dl.sdry, dry, &dry0);
        wet1 = ny_sm(&dl.swet, wet, &wet0);
        fb = ny_sm(&dl.sfb, fb, &tmp);
    for (i = 0; i < n; i += 2u) {
        int32_t x = (bl[i] + br[i] + bl[i + 1u] + br[i + 1u]) >> 3, yl, yr, v;   /* mono, halved */
        dl.dcur += (uint32_t)((int32_t)(tgt - dl.dcur) >> 11);   /* the time glides */
        yl = dl_read(dl.dcur);
        yr = dl_read(dl.dcur - (dl.dcur >> 2));
        v = ny_clamp(x + ((yl * fb) >> 15), -65535, 65535);
        dl.ftone += ((v - dl.ftone) * 12000) >> 15;  /* ~4 kHz: each repeat a little darker */
        ny_dl[dl.wc & (DL_N - 1u)] = (int16_t)ny_softclip(dl.ftone);
        dl.wc++;
        for (j = 0; j < 2u; j++) {
            int32_t wl = j ? yl : (dl.prev_l + yl) >> 1, wr = j ? yr : (dl.prev_r + yr) >> 1;
            int32_t dg = NY_SM_AT(dry0, dry1, i + j, n), wg = NY_SM_AT(wet0, wet1, i + j, n);
            bl[i + j] = ny_clamp(((bl[i + j] * dg) >> 15) + ((wl * wg) >> 14), -65535, 65535);
            br[i + j] = ny_clamp(((br[i + j] * dg) >> 15) + ((wr * wg) >> 14), -65535, 65535);
        }
        dl.prev_l = yl;
        dl.prev_r = yr;
    }
    }
}

/* ---------------------------------------------------------------- drive --- */
static struct { int32_t tone[2], hold[2]; uint32_t hold_n, tcur; int32_t tx; ny_sm_t sdry, swet; } xd = {.tx = 32767};

static __attribute__((noinline)) void fx_drive(int32_t *bl, int32_t *br, uint32_t n)
{
    int32_t mix = ny_clamp(ny.p[P_XMIX], 0, 100), d = ny_modv(ny.p[P_XDRV], T_XDRV, 50, 0, 100), dg = NY_DRIVE_G[d];
    int32_t tk = NY_XTONE_K[ny_clamp(ny.p[P_XTONE], 0, 100)] >> 1, dry, wet, sh = d * 14 / 100;
    uint32_t type, hold = 1u + (uint32_t)(d * d / 200), i, c;
    int32_t dry0, wet0, dry1, wet1;
    if ((uint32_t)ny.p[P_XTYPE] != xd.tcur) {         /* another TYPE: the drive's part dips (~10 ms), then it changes */
        xd.tx = xd.tx > 4096 ? xd.tx - 4096 : 0;
        if (!xd.tx && xd.swet.v < 200)             /* (switched once the drive's part is really out) */
            xd.tcur = (uint32_t)ny.p[P_XTYPE];
    } else if (xd.tx < 32767) {
        xd.tx = xd.tx + 4096 > 32767 ? 32767 : xd.tx + 4096;
    }
    type = xd.tcur;
    dry = (100 - mix) * 32767 / 100;
    wet = mix * 32767 / 100;
    if (type <= X_FUZZ)                              /* the clippers sit near full scale: back towards the level */
        wet = wet * 40 / (40 + d);                  /* (1 / (1 + d / 40): about the dry level) */
    dry += ((32767 - dry) >> 1) * (32767 - xd.tx) >> 14;   /* (dipping: the dry stands in for the drive) */
    dry = dry > 32767 ? 32767 : dry;
    wet = (wet >> 1) * (xd.tx >> 1) >> 13;
    if (!mix && !xd.swet.v) {                        /* off (and faded out): nothing to do */
        xd.sdry.v = 32767;
        xd.sdry.set = xd.swet.set = 1;
        return;
    }
    dry1 = ny_sm(&xd.sdry, dry, &dry0);
    wet1 = ny_sm(&xd.swet, wet, &wet0);
    for (i = 0; i < n; i++) {
        int32_t *b[2] = {&bl[i], &br[i]};
        uint32_t take = 0;
        if (type == X_DECIM && ++xd.hold_n >= hold) {
            xd.hold_n = 0;
            take = 1;
        }
        for (c = 0; c < 2u; c++) {
            int32_t x = ny_clamp(*b[c], -65535, 65535), v = ((x >> 1) * dg) >> 7, y;
            switch (type) {
            case X_SOFT: y = ny_softclip(v); break;
            case X_HARD: y = ny_clamp(v, -32767, 32767); break;
            case X_FOLD: {                           /* a triangle fold: over the top, back down */
                int32_t u = (ny_clamp(v, -1000000, 1000000) + 32768) & 0x1FFFF;
                y = u < 65536 ? u - 32768 : 98304 - u;
                break;
            }
            case X_FUZZ: y = v > 0 ? ny_softclip(v) : (v < -22000 ? -22000 : v); break;   /* asymmetric */
            case X_CRUSH: y = (ny_clamp(x, -32767, 32767) >> sh) * (1 << sh); break;
            default:                                 /* DECIMATE */
                if (take)
                    xd.hold[c] = x;
                y = xd.hold[c];
                break;
            }
            xd.tone[c] += ((ny_clamp(y, -65535, 65535) - xd.tone[c]) * tk) >> 14;
            *b[c] = ny_clamp(((x * NY_SM_AT(dry0, dry1, i, n)) >> 15) + ((xd.tone[c] * NY_SM_AT(wet0, wet1, i, n)) >> 15),
                             -65535, 65535);
        }
    }
}

/* FX CHAIN: a new order can't just jump in (a click): the effects' part dips out (~12 ms), the order changes, back in */
static struct { uint32_t o; int32_t g; } xc = {0, 32767};
static void fx_chain(int32_t *bl, int32_t *br, uint32_t n)
{
    uint32_t want = (uint32_t)ny_clamp(ny.p[P_ORDER], 0, O_COUNT - 1), o, s, i;
    int32_t g0 = xc.g, g1;
    static int32_t dl0[NY_BLOCK], dr0[NY_BLOCK];
    if (want != xc.o && xc.g <= 0)
        xc.o = want;
    g1 = ny_clamp(xc.g + (want != xc.o ? -2048 : 2048), 0, 32767);
    xc.g = g1;
    o = xc.o;
    if (g0 < 32767 || g1 < 32767)                    /* dipping: keep the dry to cross back to */
        for (i = 0; i < n; i++) {
            dl0[i] = bl[i];
            dr0[i] = br[i];
        }
    for (s = 0; s < 3u; s++)
        switch (NY_ORDER_FX[o][s]) {
        case FX_REV: fx_reverb(bl, br, n); break;
        case FX_DLY: fx_delay(bl, br, n); break;
        default: fx_drive(bl, br, n); break;
        }
    if (g0 < 32767 || g1 < 32767)                    /* (towards the dry and back) */
        for (i = 0; i < n; i++) {
            int32_t g = NY_SM_AT(g0, g1, i, n);
            bl[i] = dl0[i] + ((((bl[i] - dl0[i]) >> 1) * g) >> 14);
            br[i] = dr0[i] + ((((br[i] - dr0[i]) >> 1) * g) >> 14);
        }
}
