/* NYMA TEXTURE: a second source next to the noise, of little sounds that come and go at random: wind CHIMES, small
 * BELLS, GLASS (ice), water DROPS, RAIN, a FIRE, VINYL crackle, BAMBOO chimes, wood CREAKS, CHIRPS. Included by
 * nyma_dsp.c after nyma_phrase.c (the drone's harmony: the pitched ones take notes from its five-note scale).
 *
 * TYPE, LEVEL (0: off), DENSITY (how many: rare .. busy), TONE (darker and lower .. brighter and higher).
 *
 * Six voices, each one of: MODAL (up to three sine partials, each decaying on its own; a drop's pitch rises),
 * BURST (a noise burst through a resonant band-pass), CREAK (a pulse train slowing and speeding through a
 * resonance: stick and slip), CHIRP (a sine sweeping fast). FIRE, RAIN and VINYL are beds made sample by sample,
 * each side its own (tx_bed), matched against recordings of the real thing. Chimes, glass and bamboo come in
 * gusts: a slow random wind sets how often and how hard they ring. Events start only while PLAY is on; what rings
 * rings out. */

#define TX_V 6u
#define TX_DUST 40u
enum { TX_CHIMES, TX_BELLS, TX_GLASS, TX_DROPS, TX_RAIN, TX_FIRE, TX_VINYL, TX_BAMBOO, TX_CREAKS, TX_CHIRPS, TX_COUNT };
enum { TK_MODAL, TK_BURST, TK_CREAK, TK_CHIRP };

typedef struct {
    uint8_t on, kind;
    uint32_t ph[3], inc[3];
    int32_t amp[3], dec[3];                      /* Q15; the per-block decay factor, Q15 */
    int32_t prev[3];                             /* (last block's amp: a straight line through the block) */
    int32_t gl, gr;                              /* pan, Q15 */
    int32_t glide, glide_n;                      /* MODAL: the pitch rises (Q16 a block, for glide_n blocks) */
    int32_t f, lp, bp, damp;                     /* BURST / CREAK: the resonator (SVF, Q14 coefficients) */
    int32_t f2, lp2, bp2;                        /* CREAK: its low body (a second, wider SVF) */
    uint32_t pph, pinc;                          /* CREAK: its pulses' phase and rate */
    int32_t pinc_d, age, life;                   /* CREAK: the rate's slide; blocks lived, its length */
    uint32_t cinc_end;                           /* CHIRP: where its sweep goes */
    int32_t note;                                /* (for the screen: the pitch, MIDI) */
    uint8_t ty, fade;                            /* the type it was made as (its loudness); a ghost's fade (blocks left) */
} tx_v_t;

static struct {
    tx_v_t v[TX_V + 1u];                         /* (the last: a ghost, a stolen voice fading out) */
    uint32_t rng;
    int32_t gust, gust_t;                        /* the wind, Q15 */
    uint32_t gust_next;
    uint32_t burst_left, burst_next;             /* a gust's run of hits */
    int32_t bird;                                /* CHIRPS: the run's note (0: a new bird) */
    tx_v_t *evv;                                 /* (the screen: the voice an event took, its loudness, the bed's last) */
    int32_t evl;
    uint32_t evb;
    int32_t bed;                                 /* the steady bed's level (follows PLAY), Q15 */
    int32_t roar_lp, roar_lp2, roar_lp3, flick, flick_t;   /* FIRE: the roar, its slow flicker */
    int32_t lap, henv;                           /* FIRE: the flames' lapping, the hiss's gusts */
    int32_t sl[2], sb[2], sf;                    /* FIRE / RAIN: a band per side (SVF), FIRE: its pitch (each crackle) */
    int32_t hl[2], hl2[2], dk[2], xp[2], dc[2];  /* hiss lows, a dark path, the last impulse, the DC blockers */
    int32_t clus, ck[2], rhp;                    /* FIRE: a cluster (blocks left), the crackles' tails, the roar's low cut */
    uint32_t rot;                                /* VINYL: the record's turn (33 1/3) */
    uint32_t dpos[TX_DUST];                      /* VINYL: the dust on the groove: where on the turn (sorted), */
    int16_t damp[TX_DUST];                       /* how loud, */
    uint8_t dpan[TX_DUST], dn, di, turned;       /* where L .. R; how many, the next one, a turn done */
    uint32_t now;
    ny_sm_t sg;                                  /* LEVEL, gliding */
    uint8_t type, btype;                         /* (btype: the bed playing, it fades before another) */
} tx;
static int32_t ny_tx_l[NY_BLOCK], ny_tx_r[NY_BLOCK], ny_tx_m[NY_BLOCK];
static struct { uint32_t fn, fp, fany; int32_t pl, pr, xl, xr, og; int8_t oa; } txr;   /* (OCTAVE: the resampling; og/oa the fade) */
/* for the screen: what happened lately (where L .. R, how high, how loud: 0 .. 255; when, in tx.now) */
#define TX_EV 16u
static struct { uint32_t n, t[TX_EV]; uint8_t x[TX_EV], y[TX_EV], a[TX_EV]; } txe;
static void tx_event(int32_t x, int32_t y, int32_t a)
{
    uint32_t k = txe.n & (TX_EV - 1u);
    txe.t[k] = tx.now;
    txe.x[k] = (uint8_t)ny_clamp(x, 0, 255);
    txe.y[k] = (uint8_t)ny_clamp(y, 0, 255);
    txe.a[k] = (uint8_t)ny_clamp(a, 0, 255);
    txe.n++;
}

static uint32_t tx_rand(void)
{
    uint32_t x = tx.rng ? tx.rng : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return tx.rng = x;
}
static uint32_t tx_rnd(uint32_t n) { return n ? (tx_rand() >> 8) % n : 0u; }
static int32_t tx_noise(void) { return (int32_t)tx_rand() >> 16; }   /* -32768 .. 32767 */
static int32_t tx_dec(int32_t ms) { return 32767 - 23756 / (ms < 2 ? 2 : ms); }   /* a decay of ~ms (to 1/e), a block */
static uint32_t tx_minc(int32_t midi) { return ny_pitch_inc(midi * 64); }
static uint32_t tx_mul(uint32_t inc, int32_t q8) { return (inc >> 8) * (uint32_t)q8; }   /* x ratio (Q8) */

/* a note on the drone's five-note scale, around midi (TONE moves it), for the pitched ones */
static int32_t tx_note(int32_t lo, int32_t span)
{
    int32_t n = lo + (int32_t)tx_rnd((uint32_t)span) + (ny.p[P_TXTONE] - 50) * 18 / 50;
    ph_harmony();
    return ny_clamp(ph_snap(n, ph.pent), 24, 120);
}

static tx_v_t *tx_voice(void)                    /* a free voice, else the quietest */
{
    uint32_t i, best = 0;
    int32_t low = 0x7FFFFFFF;
    for (i = 0; i < TX_V; i++) {
        int32_t e = tx.v[i].on ? tx.v[i].amp[0] + tx.v[i].amp[1] : -1;
        if (e < low) {
            low = e;
            best = i;
        }
    }
    tx_v_t *v = &tx.v[best];
    uint32_t k;   /* (C99) */
    if (v->on && (v->kind != TK_MODAL || low > 64)) {   /* still sounding: it fades out as a ghost (no click) */
        tx.v[TX_V] = *v;
        tx.v[TX_V].fade = 8;
    }
    v->fade = 0;
    v->ty = tx.type;
    for (k = 0; k < 3u; k++)
        v->amp[k] = v->prev[k] = v->inc[k] = 0;
    v->glide_n = 0;
    v->age = 0;
    v->lp = v->bp = 0;
    {
        int32_t p = (int32_t)tx_rnd(32768u);     /* somewhere between the speakers */
        v->gl = 16384 + ((32767 - p) >> 1);
        v->gr = 16384 + (p >> 1);
    }
    v->on = 1;
    return v;
}

static tx_v_t *tx_modal(int32_t note, const int16_t *ratio, const int16_t *ampk, const int16_t *ms, int32_t loud)
{
    tx_v_t *v = tx_voice();
    int32_t k, br = 20 + ny.p[P_TXTONE];         /* TONE: the upper partials brighter */
    uint32_t base = tx_minc(note);
    v->kind = TK_MODAL;
    v->note = note;
    for (k = 0; k < 3; k++) {
        if (!ratio[k] || (base >> 8) > 1932735283u / (uint32_t)ratio[k])   /* (none over ~19.9 kHz: no aliasing) */
            continue;
        v->inc[k] = tx_mul(base, ratio[k]);
        v->ph[k] = 0;                            /* (from zero: a sharp strike, no step) */
        v->amp[k] = ny_clamp((ampk[k] * loud >> 15) * (k ? br : 70) / 70, 0, 32767);
        v->dec[k] = tx_dec(ms[k] * (int32_t)(80 + tx_rnd(41u)) / 100);
    }
    tx.evv = v;
    return v;
}

static tx_v_t *tx_burst(int32_t f_hz, int32_t q, int32_t ms, int32_t loud)
{
    tx_v_t *v = tx_voice();
    v->kind = TK_BURST;
    v->note = 0;
    v->f = ny_clamp(f_hz * 51472 / 22059, 40, 15000);   /* 2 sin(pi f / fs) ~ pi f / (fs / 2), Q14; <= 6.7 kHz */
    v->damp = ny_clamp(16384 / (q < 1 ? 1 : q), 400, 16384);   /* (both bounded: the filter stays stable) */
    v->amp[0] = loud;
    v->dec[0] = tx_dec(ms);
    return v;
}

static void tx_tick(int32_t f_hz, int32_t loud)  /* VINYL: one impulse into a wide band, a crisp tick */
{
    tx_burst(f_hz, 1, 2, ny_clamp(loud, 0, 32767))->note = 1;
}

static void tx_trigger1(uint32_t type, int32_t g)   /* one event of the type (g: the wind, Q15) */
{
    int32_t loud = 12000 + (int32_t)tx_rnd(14000u);
    loud = loud * (16384 + (g >> 1)) >> 15;
    tx.evl = loud;
    switch (type) {
    case TX_CHIMES: {                            /* metal tubes: free bar partials, long rings */
        static const int16_t R[3] = {256, 706, 1382}, A[3] = {26000, 11000, 5000}, M[3] = {3200, 1500, 600};
        tx_modal(tx_note(74, 14), R, A, M, loud);
        break;
    }
    case TX_BELLS: {                             /* small bells: a bright strike, a hum */
        static const int16_t R[3] = {256, 517, 1050}, A[3] = {24000, 14000, 7000}, M[3] = {2600, 1300, 380};
        tx_modal(tx_note(82, 12), R, A, M, loud);
        break;
    }
    case TX_GLASS: {                             /* ice, glass: high clinks */
        static const int16_t R[3] = {256, 742, 1280}, A[3] = {22000, 12000, 6000}, M[3] = {900, 380, 160};
        tx_modal(tx_note(88, 12), R, A, M, loud * 3 / 4);
        break;
    }
    case TX_DROPS: {                             /* a water drop (tuned against a recording of drips): */
        static const int16_t R[3] = {256, 0, 0}, A[3] = {30000, 0, 0}, M[3] = {18, 0, 0};
        int32_t q = (int32_t)tx_rnd(32768u), dl = (loud * (1200 + (((q * q) >> 15) * 31) / 32)) >> 15;   /* (~25 dB apart) */
        tx_v_t *v = tx_modal(tx_note(tx_rnd(16u) ? 80 : 88, 6), R, A, M, dl);   /* the bubble: an almost pure tone, */
        v->glide = 65536 + 1500 + (int32_t)tx_rnd(600u);   /* rising ~30 % in its first few ms, */
        v->glide_n = (int32_t)MS2B(5u + tx_rnd(5u));
        v->dec[0] = tx_dec(9 + (int32_t)tx_rnd(8u));    /* gone in ~30 ms */
        if (!tx_rnd(3u))                         /* (and now and then the splash: a faint hiss, not a click) */
            tx_burst(2500 + (int32_t)tx_rnd(1500u), 3, 2, dl / 12);
        break;
    }
    case TX_FIRE:                                /* a pop or a crackle: a short burst in a high band */
        tx_burst(1200 + (int32_t)tx_rnd(3500u) + ny.p[P_TXTONE] * 25, 3 + (int32_t)tx_rnd(5u), 4 + (int32_t)tx_rnd(20u),
                 loud);
        break;
    case TX_VINYL:                               /* crackle: mostly tiny ticks, now and then a pop */
        if (tx_rnd(8u))
            tx_tick(2000 + (int32_t)tx_rnd(4000u) + ny.p[P_TXTONE] * 20, loud * (2 + (int32_t)tx_rnd(6u)) / 6);
        else
            tx_burst(500 + (int32_t)tx_rnd(600u) + ny.p[P_TXTONE] * 8, 1, 5 + (int32_t)tx_rnd(6u), ny_clamp(loud * 3 / 2, 0, 32767));
        break;
    case TX_BAMBOO: {                            /* hollow wood: low, short, two partials */
        static const int16_t R[3] = {256, 640, 0}, A[3] = {30000, 9000, 0}, M[3] = {140, 60, 0};
        tx_modal(tx_note(58, 14), R, A, M, loud);
        break;
    }
    case TX_CREAKS: {                            /* wood under strain (tuned against a recording of a creak): */
        tx_v_t *v = tx_voice();                  /* stick and slip, 70 .. 340 times a second, wandering, */
        v->kind = TK_CREAK;                      /* through the wood's ring (1.7 .. 3.6 kHz) and a low body */
        v->note = 0;
        v->f = ny_clamp((1700 + (int32_t)tx_rnd(1100u) + ny.p[P_TXTONE] * 8) * 51472 / 22059, 40, 15000);
        v->f2 = ny_clamp((250 + (int32_t)tx_rnd(300u)) * 51472 / 22059, 40, 15000);
        v->damp = 5000;
        v->lp2 = v->bp2 = 0;
        v->pinc = (90u + tx_rnd(160u)) * 97352u;
        v->pinc_d = 0;
        v->ph[0] = tx_rand();                    /* (its swell: 0.4 .. 1.2 times a second) */
        v->inc[0] = (4u + tx_rnd(8u)) * 311524u;
        v->life = (int32_t)MS2B(1500u + tx_rnd(2500u));
        v->age = 0;
        v->amp[0] = loud;
        tx.evv = v;
        break;
    }
    default: {                                   /* CHIRPS (tuned against a recording of a small bird): a phrase */
        tx_v_t *v = tx_voice();
        if (!tx.bird)                            /* (one bird sings the whole run, on one note of the drone's scale) */
            tx.bird = tx_note(105, 4);
        v->kind = TK_CHIRP;
        v->note = tx.bird;
        v->cinc_end = tx_minc(tx.bird);
        v->inc[0] = tx_mul(v->cinc_end, 166 + (int32_t)tx_rnd(20u));   /* from ~2/3 of it, gliding up (~100 ms) */
        v->ph[0] = 0;
        v->pph = tx_rand();                      /* (its flutter: 28 .. 40 pulses a second) */
        v->pinc = (28u + tx_rnd(12u)) * 3115244u;
        v->life = (int32_t)MS2B(230u + tx_rnd(110u));
        v->age = 0;
        v->amp[0] = loud * 2 / 3;
        v->dec[0] = 32767;
        tx.evv = v;
        break;
    }
    }
}
static void tx_trigger(uint32_t type, int32_t g)
{
    tx.evv = 0;
    tx_trigger1(type, g);
    if (tx.evv)                                  /* (for the screen) */
        tx_event(tx.evv->gr >> 7, tx.evv->note * 2, tx.evl >> 7);
}

/* how often, events a second at DENSITY 50 (x (DENSITY / 50)^2), by type; a run: how many come together */
static const uint16_t TX_RATE10[TX_COUNT] = {14, 5, 18, 20, 0, 0, 0, 16, 2, 3};   /* x 0.1 a second */
static const uint8_t TX_RUN[TX_COUNT] = {4, 1, 4, 5, 1, 3, 3, 5, 1, 7};
static const uint16_t TX_GAIN[TX_COUNT] = {53, 124, 95, 840, 477, 223, 1000, 226, 278, 615};   /* Q8: each about as loud */

static void tx_init(void)
{
    uint8_t *z = (uint8_t *)&tx;
    uint32_t i;
    for (i = 0; i < sizeof tx; i++)
        z[i] = 0;
    tx.rng = 0x6C078965u;
    txr.fn = txr.fp = txr.fany = 0;
    txr.pl = txr.pr = txr.xl = txr.xr = 0;
    txr.og = 32767;
    txr.oa = 0;
    tx.gust = tx.gust_t = 16384;
}

/* ------------------------------------------------------------- the beds --- */
/* FIRE: a low roar that laps and flickers, a hiss in gusts (the sap), crackles (alone and in clusters, each its
 * own pitch). RAIN: a patter of countless drops (near ones bright, far ones dark), a soft wash. VINYL: dust (tiny
 * ticks, most very small), a scratch that pops once a turn (33 1/3), a faint hiss and rumble. */
#define TX_ROT_INC 54090u                        /* 0.5556 Hz: a turn of an LP */
static void tx_bed(uint32_t type, uint32_t n, int32_t b0, int32_t b1, int32_t gk, int32_t dens)
{
    uint32_t i, pt;
    int32_t c, swell = 20000 + (tx.gust >> 2);  /* (RAIN: it swells a little with the wind) */
    if (type == TX_FIRE) {
        tx.flick += (tx.flick_t - tx.flick) >> 9;   /* the fire swells and settles (every few seconds) */
        if (!tx_rnd(4000u))
            tx.flick_t = 5000 + (int32_t)tx_rnd(27000u);
        if (tx.clus > 0)
            tx.clus--;
        else if (!tx_rnd(700u - (uint32_t)dens * 5u))
            tx.clus = (int32_t)MS2B(40u + tx_rnd(260u));
        pt = (4u + (uint32_t)(dens * dens) / 100u) * (tx.clus ? 5u : 1u);  /* (50: ~20 a second, 100: ~70) */
    } else if (type == TX_RAIN)
        pt = 1500u + (uint32_t)(dens * dens) * 9u / 5u;                   /* (50: ~4000 a second, 100: ~13000) */
    else {                                       /* VINYL: random ticks, and the dust that comes round each turn */
        uint32_t want = 3u + (uint32_t)dens * (TX_DUST - 3u) / 100u, k, j;
        pt = 5u + (uint32_t)(dens * dens) / 30u;                          /* (50: ~60 a second, 100: ~220) */
        if (tx.turned || !tx.dn) {               /* (once a turn: a speck goes, another comes; as many as DENSITY) */
            tx.turned = 0;
            if (tx.dn > want || (tx.dn && tx.dn == want && tx_rnd(2u)))
                tx.dn--, k = tx_rnd(tx.dn + 1u), tx.dpos[k] = tx.dpos[tx.dn], tx.damp[k] = tx.damp[tx.dn], tx.dpan[k] = tx.dpan[tx.dn];
            while (tx.dn < want) {
                int32_t a = (int32_t)tx_rnd(32768u);
                tx.dpos[tx.dn] = tx_rand();
                tx.damp[tx.dn] = (int16_t)(1800 + ((((a * a) >> 15) * a) >> 15) * 2 / 3);   /* (most small, a few big) */
                tx.dpan[tx.dn++] = (uint8_t)(24 + tx_rnd(208u));
            }
            for (k = 1; k < tx.dn; k++)          /* in order round the turn */
                for (j = k; j > 0 && tx.dpos[j - 1] > tx.dpos[j]; j--) {
                    uint32_t tp = tx.dpos[j]; int16_t ta = tx.damp[j]; uint8_t tq = tx.dpan[j];
                    tx.dpos[j] = tx.dpos[j - 1], tx.damp[j] = tx.damp[j - 1], tx.dpan[j] = tx.dpan[j - 1];
                    tx.dpos[j - 1] = tp, tx.damp[j - 1] = ta, tx.dpan[j - 1] = tq;
                }
            tx.di = 0;
            while (tx.di < tx.dn && tx.dpos[tx.di] <= tx.rot)
                tx.di++;
        }
    }
    for (i = 0; i < n; i++) {
        uint32_t r = tx_rand(), r2 = tx_rand();
        int32_t nz[2], x[2] = {0, 0}, y[2] = {0, 0}, b = b0 + (((b1 - b0) * (int32_t)i) >> 5);
        nz[0] = (int32_t)(int16_t)(r & 0xFFFFu);
        nz[1] = (int32_t)r >> 16;
        if ((r2 & 0xFFFFu) < pt) {               /* an event: most tiny, a few big (a^3), somewhere L .. R */
            int32_t a = (int32_t)(r2 >> 17), pn = nz[0] & 0x7FFF;
            a = (a * a) >> 15;
            if (type != TX_RAIN)                 /* (rain: as many big as small) */
                a = (a * (int32_t)(r2 >> 17)) >> 15;
            else if (type == TX_RAIN)
                a = (int32_t)(r2 >> 17);
            if (r2 & 0x10000u)
                a = -a;
            if (type == TX_FIRE)                 /* (the fire: one place, narrower) */
                pn = 8192 + (pn >> 1);
            x[0] = (a * (32767 - pn)) >> 15;
            x[1] = (a * pn) >> 15;
            if (type == TX_FIRE)                 /* (each crackle its own pitch, 1.5 .. 6 kHz, TONE: higher) */
                tx.sf = 3500 + (((nz[1] & 0x7FFF) * 9000) >> 15) + ny.p[P_TXTONE] * 25;
            if (tx.now != tx.evb && (type == TX_FIRE ? (a > 5000 || a < -5000) : !(tx.now & 15u))) {
                tx.evb = tx.now;                 /* (for the screen: the bigger crackles, some of the rain) */
                tx_event(pn >> 7, (nz[1] & 0x7FFF) >> 7, (a < 0 ? -a : a) >> 7);
            }
        }
        if (type == TX_FIRE) {                   /* (tuned against a recording of a real fire) */
            int32_t roar, e, lap;
            tx.roar_lp += (nz[0] - tx.roar_lp) >> 5;    /* the roar: ~55 .. 220 Hz */
            tx.roar_lp2 += (tx.roar_lp - tx.roar_lp2) >> 5;
            tx.roar_lp3 += (tx.roar_lp2 - tx.roar_lp3) >> 5;
            tx.rhp += (tx.roar_lp3 - tx.rhp) >> 7;
            tx.lap += (nz[1] - tx.lap) >> 9;     /* (the flames lapping: several times a second) */
            lap = ny_clamp((tx.lap < 0 ? -tx.lap : tx.lap) * 70, 0, 32767);
            lap = 4000 + ((lap * lap) >> 15);
            roar = (((((tx.roar_lp3 - tx.rhp) * 10 * (tx.flick >> 1)) >> 14) * ny_clamp(lap, 0, 32767)) >> 15);
            tx.henv += (nz[0] - tx.henv) >> 11;  /* (the hiss comes and goes) */
            e = ny_clamp(tx.henv * 90, -32767, 32767);
            e = 7000 + ((e * e) >> 16);          /* (always a little, more in gusts) */
            for (c = 0; c < 2; c++) {
                int32_t h, hp, ax = x[c] < 0 ? -x[c] : x[c];
                tx.hl[c] += (nz[c] - tx.hl[c]) >> 2;
                h = nz[c] - tx.hl[c];            /* (bright noise, ~1.8 kHz up) */
                if (ax > tx.ck[c])               /* a crackle: a spike, a bright tail of ~2 ms */
                    tx.ck[c] = ax;
                tx.ck[c] = (tx.ck[c] * 32276) >> 15;
                tx.sl[c] += (tx.sf * tx.sb[c]) >> 14;   /* and a little ring of its own pitch */
                hp = ny_clamp(x[c] - tx.sl[c] - ((9000 * tx.sb[c]) >> 14), -131071, 131071);
                tx.sb[c] = ny_clamp(tx.sb[c] + ((tx.sf * hp) >> 14), -65535, 65535);
                y[c] = roar + ((h * e) >> 18) + x[c] * 2 + ((x[c] * ax) >> 13) + ((h * tx.ck[c]) >> 14) + (tx.sb[c] >> 1);   /* (big ones: more) */
            }
        } else if (type == TX_RAIN) {            /* (tuned against a recording of light rain) */
            tx.roar_lp += (nz[0] - tx.roar_lp) >> 6;    /* far off: a low hush (on roofs, the ground) */
            tx.roar_lp3 += (tx.roar_lp - tx.roar_lp3) >> 6;
            for (c = 0; c < 2; c++) {
                int32_t hp, near = (r >> (20 + c)) & 1u, w = (nz[0] * 3 + nz[c]) >> 2;
                tx.sl[c] += (3600 * tx.sb[c]) >> 14;    /* near drops: ~1.5 kHz, wide */
                hp = ny_clamp((near ? x[c] : 0) - tx.sl[c] - ((24000 * tx.sb[c]) >> 14), -131071, 131071);
                tx.sb[c] = ny_clamp(tx.sb[c] + ((3600 * hp) >> 14), -65535, 65535);
                tx.dk[c] += ((near ? 0 : x[c]) - tx.dk[c]) >> 3;   /* far ones: dark */
                tx.hl[c] += (w - tx.hl[c]) >> 1;        /* the wash: countless drops at once, pink, darker up high */
                tx.hl2[c] += (tx.hl[c] - tx.hl2[c]) >> 1;
                tx.xp[c] += ((((tx.sb[c] + tx.dk[c] * 2 + (tx.hl2[c] >> 2)) * swell) >> 15) - tx.xp[c]) >> 1;
                y[c] = tx.xp[c] + (tx.roar_lp3 * 2) / 3;
            }
        } else {                                 /* VINYL (tuned against a recording of an old record) */
            uint32_t o = tx.rot;
            int32_t t[2];
            t[0] = x[0] >> 1;                    /* (the random ticks: smaller) */
            t[1] = x[1] >> 1;
            tx.rot += TX_ROT_INC;
            if (tx.rot < o)                      /* (a turn: round again) */
                tx.di = 0, tx.turned = 1;
            while (tx.di < tx.dn && tx.rot >= tx.dpos[tx.di]) {   /* a speck of dust comes round */
                int32_t a = tx.damp[tx.di], pn = tx.dpan[tx.di] << 7;
                if ((nz[1] & 7) != 0) {          /* (now and then the needle skips it) */
                    a = (a * (24000 + (nz[1] & 0x1FFF))) >> 15;
                    t[0] += (a * (32767 - pn)) >> 15;
                    t[1] += (a * pn) >> 15;
                    if (a > 2500)
                        tx_event(pn >> 7, (int32_t)(tx.dpos[tx.di] >> 24), a >> 7);
                }
                tx.di++;
            }
            tx.roar_lp += (nz[0] - tx.roar_lp) >> 6;    /* the rumble: ~30 .. 110 Hz, steep */
            tx.roar_lp3 += (tx.roar_lp - tx.roar_lp3) >> 6;
            tx.roar_lp2 += (tx.roar_lp3 - tx.roar_lp2) >> 8;
            for (c = 0; c < 2; c++) {
                int32_t v;
                tx.sl[c] += (t[c] * 2 - tx.sl[c]) >> 1;   /* a tick: a click (< 5 kHz) */
                tx.dk[c] += (t[c] - tx.dk[c]) >> 5;       /* and its thump (low) */
                tx.hl[c] += (nz[c] - tx.hl[c]) >> 1;      /* the hiss: dull, faint */
                tx.hl2[c] += ((nz[c] - tx.hl[c]) - tx.hl2[c]) >> 1;
                v = tx.sl[c] + tx.dk[c] * 2 + ((tx.hl2[c] * 12) >> 9) + (tx.roar_lp3 - tx.roar_lp2) / 3;
                tx.xp[c] += (v - tx.xp[c]) >> 1;         /* (an old record: dark, nothing much above 6 kHz) */
                tx.sb[c] += (tx.xp[c] - tx.sb[c]) >> 1;
                y[c] = tx.sb[c] * 7 / 4;
            }
        }
        for (c = 0; c < 2; c++) {                /* no DC (~14 Hz), the bed's level */
            int32_t v = ny_clamp(y[c], -65535, 65535);
            tx.dc[c] += (v * 16 - tx.dc[c]) >> 9;
            v -= tx.dc[c] >> 4;
            v = (((ny_clamp(v, -65535, 65535) * (b >> 1)) >> 14) * gk) >> 8;
            if (c)
                ny_tx_r[i] += v;
            else
                ny_tx_l[i] += v;
        }
    }
}

/* one block of the texture at its own speed into ny_tx_l / _r; 0: nothing sounds */
static uint32_t tx_gen(void)
{
    uint32_t n = NY_BLOCK, type = (uint32_t)ny_clamp(ny.p[P_TXTYPE], 0, TX_COUNT - 1), i, k, any = 0;
    int32_t lvl = ny.p[P_TXLVL], dens = ny.p[P_TXDENS], bed0 = tx.bed, bed1;
    for (i = 0; i < n; i++)
        ny_tx_l[i] = ny_tx_r[i] = 0;
    tx.now++;
    if (type != tx.type) {                       /* another type: what rings fades (its voices stay), the bed resets */
        tx.type = (uint8_t)type;
        tx.burst_left = 0;
    }
    /* the wind (chimes, glass, bamboo): a new strength every 2 .. 6 s, gliding */
    if ((int32_t)(tx.now - tx.gust_next) >= 0) {
        tx.gust_next = tx.now + MS2B(2000u + tx_rnd(4000u));
        tx.gust_t = (int32_t)tx_rnd(32768u);
    }
    tx.gust += (tx.gust_t - tx.gust) >> 9;
    /* the steady bed follows PLAY */
    if (type == TX_FIRE || type == TX_RAIN || type == TX_VINYL) {
        if (!tx.bed || tx.btype == type)         /* (another bed: once the last one has faded) */
            tx.btype = (uint8_t)type;
    }
    bed1 = ny.drone && lvl && tx.btype == type && (type == TX_FIRE || type == TX_RAIN || type == TX_VINYL) ? 32767 : 0;
    if (!bed1 && !tx.bed && tx.btype != TX_FIRE && tx.btype != TX_RAIN)
        tx.btype = TX_VINYL;                     /* (no bed: btype never a type without one) */
    tx.bed += (bed1 - tx.bed) / 64;
    if (tx.bed - bed1 < 64 && bed1 - tx.bed < 64)
        tx.bed = bed1;
    bed1 = tx.bed;
    /* new events (PLAY on, LEVEL up) */
    if (ny.drone && lvl && dens) {
        int32_t windy = type == TX_CHIMES || type == TX_GLASS || type == TX_BAMBOO;
        uint32_t rate = (uint32_t)TX_RATE10[type] * (uint32_t)dens * (uint32_t)dens / 2500u;   /* x 0.1 a second */
        uint32_t p = rate * 47u / 10u;           /* a block's chance, of 65536 (rate x 0.000725 s x 65536) */
        if (windy)
            p = p * (uint32_t)((tx.gust >> 7) * (tx.gust >> 7)) / 16384u;   /* (x gust^2 x 4 / 4) */
        if (tx.burst_left && (int32_t)(tx.now - tx.burst_next) >= 0) {
            tx.burst_left--;
            tx_trigger(type, tx.gust);
            tx.burst_next = tx.now + (type == TX_DROPS ? MS2B(30u + tx_rnd(90u)) : type == TX_CHIRPS ? MS2B(560u + tx_rnd(180u)) :
                                       MS2B(60u + tx_rnd(windy ? 400u : 150u)));
        } else if (!tx.burst_left && (tx_rand() & 0xFFFFu) < p) {
            tx.bird = 0;
            tx_trigger(type, tx.gust);
            tx.burst_left = TX_RUN[type] > 1 ? tx_rnd(TX_RUN[type]) : 0u;
            tx.burst_next = tx.now + (type == TX_DROPS ? MS2B(30u + tx_rnd(90u)) : type == TX_CHIRPS ? MS2B(560u + tx_rnd(180u)) :
                                       MS2B(60u + tx_rnd(windy ? 400u : 150u)));
        }
    }
    /* the voices (and a ghost); each as loud as the type it was made as, whatever plays now */
    for (k = 0; k < TX_V + 1u; k++) {
        tx_v_t *v = &tx.v[k];
        int32_t a0, a1, gl, gr, dl = 0, dr = 0, last = 0;
        if (!v->on)
            continue;
        any = 1;
        gl = (v->gl * TX_GAIN[v->ty]) >> 8;     /* (its type's loudness: up to ~4 x, Q15) */
        gr = (v->gr * TX_GAIN[v->ty]) >> 8;
        if (v->fade) {                           /* (a ghost: down in 8 blocks, ~6 ms, a straight line sample by sample) */
            dl = -gl / 8 / 32;
            dr = -gr / 8 / 32;
            gl = gl * v->fade / 8;
            gr = gr * v->fade / 8;
            last = !--v->fade;
        }
        switch (v->kind) {
        case TK_MODAL: {
            int32_t live = 0, j, nl = 0;
            int32_t p0[3], dp[3], jl[3];
            for (j = 0; j < 3; j++) {
                int32_t a = v->prev[j];
                v->amp[j] = (v->amp[j] * v->dec[j]) >> 15;
                v->prev[j] = v->amp[j];
                if (!v->inc[j])
                    continue;
                if (a <= 24 && v->amp[j] <= 24) {   /* (a partial under -62 dB: down to 0 in a block, then it stops) */
                    if (!a) {
                        v->inc[j] = 0;
                        continue;
                    }
                    v->amp[j] = v->prev[j] = 0;
                }
                live = 1;
                p0[nl] = a;
                dp[nl] = v->amp[j] - a;
                jl[nl++] = j;
            }
            if (!live) {
                v->on = 0;
                break;
            }
            if (v->glide_n > 0) {                /* (a drop: its pitch rises) */
                v->glide_n--;
                v->inc[0] = (v->inc[0] >> 16) * (uint32_t)v->glide + (((v->inc[0] & 0xFFFFu) * (uint32_t)v->glide) >> 16);
            }
            for (j = 0; j < nl; j++) {           /* each live partial, its own pass, into a mono line */
                uint32_t ph = v->ph[jl[j]], inc = v->inc[jl[j]];
                int32_t a = p0[j], d = dp[j];
                for (i = 0; i < n; i++) {
                    ph += inc;
                    ny_tx_m[i] = (j ? ny_tx_m[i] : 0) + ((NY_SINE[ph >> 22] * (a + ((d * (int32_t)i) >> 5))) >> 15);
                }
                v->ph[jl[j]] = ph;
            }
            for (i = 0; i < n; i++) {
                ny_tx_l[i] += ((ny_tx_m[i] >> 3) * ((gl + dl * (int32_t)i) >> 3)) >> 9;
                ny_tx_r[i] += ((ny_tx_m[i] >> 3) * ((gr + dr * (int32_t)i) >> 3)) >> 9;
            }
            break;
        }
        case TK_BURST:
            a0 = v->amp[0];
            v->amp[0] = (v->amp[0] * v->dec[0]) >> 15;
            a1 = v->amp[0];
            for (i = 0; i < n; i++) {            /* noise x its decay, through the band (a tick: one impulse) */
                int32_t x = v->note ? (!v->age && !i ? a0 * 2 : 0) : (tx_noise() * (a0 + (((a1 - a0) * (int32_t)i) >> 5))) >> 15, hp;
                v->lp += (v->f * v->bp) >> 14;
                hp = ny_clamp(x - v->lp - ((v->damp * v->bp) >> 14), -65535, 65535);
                v->bp = ny_clamp(v->bp + ((v->f * hp) >> 14), -65535, 65535);
                ny_tx_l[i] += ((v->bp >> 3) * ((gl + dl * (int32_t)i) >> 3)) >> 9;
                ny_tx_r[i] += ((v->bp >> 3) * ((gr + dr * (int32_t)i) >> 3)) >> 9;
            }
            v->age++;
            if ((a1 < 16 && v->bp < 64 && v->bp > -64) || v->age > (int32_t)MS2B(400u))
                v->on = 0;                       /* (400 ms at most, whatever happens) */
            break;
        case TK_CREAK: {
            int32_t env, ph2 = v->age * 512 / (v->life ? v->life : 1);   /* a half sine over its life, swelling */
            env = (NY_SINE[(uint32_t)ny_clamp(ph2, 0, 511) & 1023u] * v->amp[0]) >> 15;
            env = (env * (20000 + ((NY_SINE[v->ph[0] >> 22] * 12767) >> 15))) >> 15;
            v->ph[0] += v->inc[0];
            v->age++;
            v->pinc_d += ((int32_t)tx_rnd(2001u) - 1000) * 24;   /* the rate wanders */
            v->pinc_d -= v->pinc_d >> 5;
            {
                int32_t pi = (int32_t)v->pinc + v->pinc_d;
                if (pi < 70 * 97352 || pi > 340 * 97352)
                    v->pinc_d = -v->pinc_d / 2;
                v->pinc = (uint32_t)ny_clamp(pi, 70 * 97352, 340 * 97352);
            }
            for (i = 0; i < n; i++) {
                uint32_t q = v->pph;
                int32_t x = 0, h, y;
                v->pph += v->pinc;
                if (v->pph < q) {                /* a slip: a click into the wood, never quite even */
                    x = env * (6 + (int32_t)tx_rnd(9u));
                    v->pph = tx_rand() >> 4;
                }
                v->lp += (v->f * v->bp) >> 14;
                h = ny_clamp(x - v->lp - ((v->damp * v->bp) >> 14), -131071, 131071);
                v->bp = ny_clamp(v->bp + ((v->f * h) >> 14), -65535, 65535);
                v->lp2 += (v->f2 * v->bp2) >> 14;
                h = ny_clamp(x - v->lp2 - ((16000 * v->bp2) >> 14), -131071, 131071);
                v->bp2 = ny_clamp(v->bp2 + ((v->f2 * h) >> 14), -65535, 65535);
                y = ny_clamp(v->bp + v->bp2 * 2, -65535, 65535);
                ny_tx_l[i] += ((y >> 3) * ((gl + dl * (int32_t)i) >> 3)) >> 9;
                ny_tx_r[i] += ((y >> 3) * ((gr + dr * (int32_t)i) >> 3)) >> 9;
            }
            if (v->age > v->life + (int32_t)MS2B(200u))
                v->on = 0;
            break;
        }
        default: {                               /* CHIRP: up to its note, swells, flutters, fades slowly */
            int32_t e0, e1, k2;
            for (k2 = 0; k2 < 2; k2++) {
                int32_t x = (v->age + k2) * 1024 / (v->life ? v->life : 1), e, tr;
                if (x < 410)
                    e = x * 32767 / 410;
                else {
                    e = ny_clamp(1024 - x, 0, 614) * 32767 / 614;
                    e = (e * e) >> 15;
                }
                tr = 13000 + ((NY_SINE[((v->pph + (uint32_t)k2 * v->pinc) >> 22) & 511u] * 19767) >> 15);
                e = (((e * tr) >> 15) * v->amp[0]) >> 15;
                if (k2)
                    e1 = e;
                else
                    e0 = e;
            }
            v->age++;
            v->pph += v->pinc;
            v->inc[0] = (uint32_t)((int32_t)v->inc[0] + (((int32_t)v->cinc_end - (int32_t)v->inc[0]) >> 6));
            for (i = 0; i < n; i++) {
                int32_t s;
                v->ph[0] += v->inc[0];
                s = NY_SINE[v->ph[0] >> 22] + NY_SINE[(v->ph[0] << 1) >> 22] / 5;   /* (and a faint overtone) */
                s = (s * (e0 + (((e1 - e0) * (int32_t)i) >> 5))) >> 15;
                ny_tx_l[i] += ((s >> 3) * ((gl + dl * (int32_t)i) >> 3)) >> 9;
                ny_tx_r[i] += ((s >> 3) * ((gr + dr * (int32_t)i) >> 3)) >> 9;
            }
            if (v->age >= v->life)
                v->on = 0;
            break;
        }
        }
        if (last)
            v->on = 0;
    }
    /* the steady bed (FIRE, RAIN, VINYL), each side its own */
    if (bed0 || bed1) {
        int32_t gk = TX_GAIN[tx.btype];         /* (its own type's loudness, Q8) */
        tx_bed(tx.btype, n, bed0, bed1, gk, dens);
        any = 1;
    }
    return any;
}

#include "nyma_txgrain.c"

/* OCTAVE, as a sample played slower or faster: the texture made at 1/4, 1/2 or 2 x its speed and resampled -
 * lower and slower (its rhythm, its rings, its crackle), or higher and quicker */
static int32_t tx_fl[4 * NY_BLOCK], tx_fr[4 * NY_BLOCK], tx_al[NY_BLOCK], tx_ar[NY_BLOCK];
static void texture_run(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, any;
    int32_t lvl = ny.p[P_TXLVL], oct = ny_clamp(ny.p[P_TXOCT], -2, 1), g0, g1, o0 = txr.og, o1;
    g1 = ny_sm(&tx.sg, lvl ? ny_level_q15(lvl) : 0, &g0);   /* (LEVEL only: each voice and bed carries its type's loudness) */
    if (oct != txr.oa) {                         /* another OCTAVE: out in ~6 ms, then the new speed, in again */
        txr.og = txr.og > 4096 ? txr.og - 4096 : 0;
        if (!o0) {
            txr.oa = (int8_t)oct;
            txr.fn = 0;
            txr.pl = txr.pr = txr.xl = txr.xr = 0;
        }
    } else
        txr.og = txr.og < 32767 - 4096 ? txr.og + 4096 : 32767;
    o1 = txr.og;
    oct = txr.oa;
    if (oct >= 0) {
        txr.fn = 0;
        any = tx_gen();
        if (oct) {                               /* twice as fast: two blocks, every other sample (1 2 1) */
            for (i = 0; i < n; i++) {
                tx_al[i] = ny_tx_l[i];
                tx_ar[i] = ny_tx_r[i];
            }
            any |= tx_gen();
            for (i = 0; i < n; i++) {
                int32_t j = (int32_t)i * 2, *sl = j < (int32_t)n ? tx_al : ny_tx_l, *sr = j < (int32_t)n ? tx_ar : ny_tx_r;
                int32_t a = j & (int32_t)(n - 1), cl = sl[a], cr = sr[a], nl = sl[a + 1], nr = sr[a + 1];
                tx_fl[i] = (txr.xl + cl * 2 + nl) >> 2;
                tx_fr[i] = (txr.xr + cr * 2 + nr) >> 2;
                txr.xl = nl;
                txr.xr = nr;
            }
            for (i = 0; i < n; i++) {
                ny_tx_l[i] = tx_fl[i];
                ny_tx_r[i] = tx_fr[i];
            }
        }
    } else {                                     /* slower: one block, stretched 2 or 4 x (in a line between) */
        uint32_t sh = (uint32_t)-oct, s = 1u << sh, m, f;
        if (txr.fn < n) {
            txr.fany = tx_gen();
            for (m = 0; m < n; m++) {
                int32_t pl = m ? ny_tx_l[m - 1] : txr.pl, pr = m ? ny_tx_r[m - 1] : txr.pr;
                for (f = 0; f < s; f++) {
                    tx_fl[m * s + f] = pl + (((ny_tx_l[m] - pl) * (int32_t)(f + 1)) >> sh);
                    tx_fr[m * s + f] = pr + (((ny_tx_r[m] - pr) * (int32_t)(f + 1)) >> sh);
                }
            }
            txr.pl = ny_tx_l[n - 1];
            txr.pr = ny_tx_r[n - 1];
            txr.fn = n * s;
            txr.fp = 0;
        }
        for (i = 0; i < n; i++) {
            ny_tx_l[i] = tx_fl[txr.fp + i];
            ny_tx_r[i] = tx_fr[txr.fp + i];
        }
        txr.fp += n;
        txr.fn -= n;
        any = txr.fany;
    }
    if (!any && !g0 && !g1)
        return;
    tg_run(ny_tx_l, ny_tx_r, n);                 /* the texture's grains (the keys, on its page) */
    for (i = 0; i < n; i++) {                    /* LEVEL (and the OCTAVE fade), onto the mix (before the effects) */
        int32_t g = (NY_SM_AT(g0, g1, i, n) >> 1) * (NY_SM_AT(o0, o1, i, n) >> 1) >> 13;
        l[i] = ny_clamp(l[i] + (((ny_clamp(ny_tx_l[i], -1048575, 1048575) >> 4) * (g >> 1)) >> 10), -65535, 65535);
        r[i] = ny_clamp(r[i] + (((ny_clamp(ny_tx_r[i], -1048575, 1048575) >> 4) * (g >> 1)) >> 10), -65535, 65535);
    }
}
