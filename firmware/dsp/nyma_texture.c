/* NYMA TEXTURE: a second source next to the noise, of little sounds that come and go at random: wind CHIMES, small
 * BELLS, GLASS (ice), water DROPS, RAIN, a FIRE, VINYL crackle, BAMBOO chimes, wood CREAKS, CHIRPS. Included by
 * nyma_dsp.c after nyma_phrase.c (the drone's harmony: the pitched ones take notes from its five-note scale).
 *
 * TYPE, LEVEL (0: off), DENSITY (how many: rare .. busy), TONE (darker and lower .. brighter and higher).
 *
 * Eight voices, each one of: MODAL (up to three sine partials, each decaying on its own; a drop's pitch rises),
 * BURST (a noise burst through a resonant band-pass: a crackle, a pop, a tick), CREAK (a pulse train slowing and
 * speeding through a resonance: stick and slip), CHIRP (a sine sweeping fast). FIRE, RAIN and VINYL also have a
 * steady bed (a low roar, a hiss of tiny drops, a faint hiss). Chimes, glass and bamboo come in gusts: a slow random
 * wind sets how often and how hard they ring. Events start only while PLAY is on; what rings rings out. */

#define TX_V 6u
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
    uint32_t pph, pinc;                          /* CREAK: its pulses' phase and rate */
    int32_t pinc_d, age, life;                   /* CREAK: the rate's slide; blocks lived, its length */
    uint32_t cinc_end;                           /* CHIRP: where its sweep goes */
    int32_t note;                                /* (for the screen: the pitch, MIDI) */
} tx_v_t;

static struct {
    tx_v_t v[TX_V];
    uint32_t rng;
    int32_t gust, gust_t;                        /* the wind, Q15 */
    uint32_t gust_next;
    uint32_t burst_left, burst_next;             /* a gust's run of hits */
    int32_t bed;                                 /* the steady bed's level (follows PLAY), Q15 */
    int32_t roar_lp, roar_lp2, flick, flick_t;   /* FIRE: the roar */
    int32_t hs_lp, hs_bp;                        /* RAIN / VINYL: the bed's band */
    uint32_t now;
    ny_sm_t sg;                                  /* LEVEL, gliding */
    uint8_t type, btype;                         /* (btype: the bed playing, it fades before another) */
} tx;
static int32_t ny_tx_l[NY_BLOCK], ny_tx_r[NY_BLOCK], ny_tx_m[NY_BLOCK];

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
        if (!ratio[k])
            continue;
        v->inc[k] = tx_mul(base, ratio[k]);
        v->ph[k] = tx_rand();
        v->amp[k] = ny_clamp((ampk[k] * loud >> 15) * (k ? br : 70) / 70, 0, 32767);
        v->dec[k] = tx_dec(ms[k] * (int32_t)(80 + tx_rnd(41u)) / 100);
    }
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

static void tx_trigger(uint32_t type, int32_t g)  /* one event of the type (g: the wind, Q15) */
{
    int32_t loud = 12000 + (int32_t)tx_rnd(14000u);
    loud = loud * (16384 + (g >> 1)) >> 15;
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
    case TX_DROPS: case TX_RAIN: {               /* a water drop: a sine whose pitch rises (the bubble) */
        static const int16_t R[3] = {256, 0, 0}, A[3] = {30000, 0, 0}, M[3] = {160, 0, 0};
        tx_v_t *v = tx_modal(tx_note(type == TX_RAIN ? 84 : 74, 14), R, A, M, type == TX_RAIN ? loud / 3 : loud);
        v->glide = 65536 + 1200 + (int32_t)tx_rnd(900u);   /* ~+1.7 % a block: an octave in ~40 ms */
        v->glide_n = (int32_t)MS2B(25u + tx_rnd(30u));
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
    case TX_CREAKS: {                            /* wood under strain: pulses slowing or speeding through a body */
        tx_v_t *v = tx_voice();
        v->kind = TK_CREAK;
        v->note = 0;
        v->f = ny_clamp((300 + (int32_t)tx_rnd(600u) + ny.p[P_TXTONE] * 6) * 2 * 3217 / 1000 * 16384 / 22059, 40, 20000);
        v->damp = 1400;                          /* (a narrow body) */
        v->pinc = (uint32_t)(15 + tx_rnd(30u)) * (4294967295u / NY_FS);
        v->pinc_d = (int32_t)(tx_rnd(2u) ? 1 : -1) * (int32_t)(4294967295u / NY_FS / 60u);
        v->life = (int32_t)MS2B(400u + tx_rnd(900u));
        v->age = 0;
        v->amp[0] = loud;
        break;
    }
    default: {                                   /* CHIRPS: a quick sweep */
        tx_v_t *v = tx_voice();
        int32_t n = tx_note(96, 10);
        v->kind = TK_CHIRP;
        v->note = n;
        v->inc[0] = tx_minc(n);
        v->cinc_end = tx_minc(n + (tx_rnd(3u) ? -7 - (int32_t)tx_rnd(8u) : 5 + (int32_t)tx_rnd(5u)));
        v->ph[0] = 0;
        v->life = (int32_t)MS2B(50u + tx_rnd(90u));
        v->age = 0;
        v->amp[0] = loud * 2 / 3;
        v->dec[0] = 32767;
        break;
    }
    }
}

/* how often, events a second at DENSITY 50 (x (DENSITY / 50)^2), by type; a run: how many come together */
static const uint16_t TX_RATE10[TX_COUNT] = {14, 5, 18, 10, 30, 40, 250, 16, 2, 3};   /* x 0.1 a second */
static const uint8_t TX_RUN[TX_COUNT] = {4, 1, 4, 2, 1, 3, 3, 5, 1, 4};
static const uint16_t TX_GAIN[TX_COUNT] = {53, 124, 95, 274, 228, 315, 1000, 226, 643, 477};   /* Q8: each about as loud */

static void tx_init(void)
{
    uint8_t *z = (uint8_t *)&tx;
    uint32_t i;
    for (i = 0; i < sizeof tx; i++)
        z[i] = 0;
    tx.rng = 0x6C078965u;
    tx.gust = tx.gust_t = 16384;
}

static void texture_run(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t type = (uint32_t)ny_clamp(ny.p[P_TXTYPE], 0, TX_COUNT - 1), i, k, any = 0;
    int32_t lvl = ny.p[P_TXLVL], dens = ny.p[P_TXDENS], g0, g1, bed0 = tx.bed, bed1;
    for (i = 0; i < n; i++)
        ny_tx_l[i] = ny_tx_r[i] = 0;
    tx.now++;
    g1 = ny_sm(&tx.sg, lvl ? ny_level_q15(lvl) * TX_GAIN[type] >> 8 : 0, &g0);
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
    bed1 = ny.drone && lvl && tx.btype == type ? 32767 : 0;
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
            tx.burst_next = tx.now + MS2B(60u + tx_rnd(windy ? 400u : 150u));
        } else if (!tx.burst_left && (tx_rand() & 0xFFFFu) < p) {
            tx_trigger(type, tx.gust);
            tx.burst_left = TX_RUN[type] > 1 ? tx_rnd(TX_RUN[type]) : 0u;
            tx.burst_next = tx.now + MS2B(60u + tx_rnd(windy ? 400u : 150u));
        }
    }
    /* the voices */
    for (k = 0; k < TX_V; k++) {
        tx_v_t *v = &tx.v[k];
        int32_t a0, a1;
        if (!v->on)
            continue;
        any = 1;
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
                if (a <= 24 && v->amp[j] <= 24) {   /* (a partial under -62 dB: it stops) */
                    v->inc[j] = 0;
                    continue;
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
                ny_tx_l[i] += (ny_tx_m[i] * v->gl) >> 15;
                ny_tx_r[i] += (ny_tx_m[i] * v->gr) >> 15;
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
                ny_tx_l[i] += (v->bp * v->gl) >> 15;
                ny_tx_r[i] += (v->bp * v->gr) >> 15;
            }
            v->age++;
            if ((a1 < 16 && v->bp < 64 && v->bp > -64) || v->age > (int32_t)MS2B(400u))
                v->on = 0;                       /* (400 ms at most, whatever happens) */
            break;
        case TK_CREAK: {
            int32_t env, ph2 = v->age * 512 / (v->life ? v->life : 1);   /* a half sine over its life */
            env = (NY_SINE[(uint32_t)ny_clamp(ph2, 0, 511) & 1023u] * v->amp[0]) >> 15;
            v->age++;
            v->pinc = (uint32_t)ny_clamp((int32_t)v->pinc + v->pinc_d, (int32_t)(4294967295u / NY_FS * 8u),
                                         (int32_t)(4294967295u / NY_FS * 90u));
            for (i = 0; i < n; i++) {
                uint32_t q = v->pph;
                int32_t x = 0, h;
                v->pph += v->pinc;
                if (v->pph < q)                  /* a slip: a click into the body */
                    x = env * 12;
                v->lp += (v->f * v->bp) >> 14;
                h = ny_clamp(x - v->lp - ((v->damp * v->bp) >> 14), -65535, 65535);
                v->bp = ny_clamp(v->bp + ((v->f * h) >> 14), -65535, 65535);
                ny_tx_l[i] += (v->bp * v->gl) >> 15;
                ny_tx_r[i] += (v->bp * v->gr) >> 15;
            }
            if (v->age > v->life + (int32_t)MS2B(200u))
                v->on = 0;
            break;
        }
        default: {                               /* CHIRP: up or down, a quick rise and fall */
            int32_t e0, e1, ph2;
            ph2 = v->age * 512 / (v->life ? v->life : 1);
            e0 = (NY_SINE[(uint32_t)ny_clamp(ph2, 0, 511) & 1023u] * v->amp[0]) >> 15;
            v->age++;
            ph2 = v->age * 512 / (v->life ? v->life : 1);
            e1 = (NY_SINE[(uint32_t)ny_clamp(ph2, 0, 511) & 1023u] * v->amp[0]) >> 15;
            v->inc[0] = (uint32_t)((int32_t)v->inc[0] + (((int32_t)v->cinc_end - (int32_t)v->inc[0]) >> 4));
            for (i = 0; i < n; i++) {
                int32_t s;
                v->ph[0] += v->inc[0];
                s = (NY_SINE[v->ph[0] >> 22] * (e0 + (((e1 - e0) * (int32_t)i) >> 5))) >> 15;
                ny_tx_l[i] += (s * v->gl) >> 15;
                ny_tx_r[i] += (s * v->gr) >> 15;
            }
            if (v->age >= v->life)
                v->on = 0;
            break;
        }
        }
    }
    /* the steady bed: FIRE a low roar, flickering; RAIN a hiss of tiny drops; VINYL a faint hiss */
    if (bed0 || bed1) {
        int32_t gk = TX_GAIN[tx.btype] * 256 / TX_GAIN[type];   /* (a fading bed keeps its own level) */
        int32_t dn = 10 + dens, rk = dn * 410;   /* (busier: more of it; rk: dn / 160 in Q16) */
        type = tx.btype;                         /* (from here on: the bed's own type) */
        any = 1;
        if (type == TX_FIRE) {
            tx.flick += (tx.flick_t - tx.flick) >> 4;
            if (!tx_rnd(24u))
                tx.flick_t = 8000 + (int32_t)tx_rnd(24000u);
        }
        for (i = 0; i < n; i++) {
            int32_t nz = tx_noise(), b = bed0 + (((bed1 - bed0) * (int32_t)i) >> 5), y, hp;
            if (type == TX_FIRE) {               /* brown, darkened twice: a roar */
                tx.roar_lp += (nz - tx.roar_lp) >> 5;
                tx.roar_lp2 += (tx.roar_lp - tx.roar_lp2) >> 4;
                y = (tx.roar_lp2 * 3 * (tx.flick >> 1)) >> 14;
            } else if (type == TX_VINYL) {       /* surface noise: a soft high hiss and a low rumble */
                tx.hs_lp += (nz - tx.hs_lp) >> 1;
                tx.roar_lp += (nz - tx.roar_lp) >> 6;    /* (the rumble: ~15 .. 110 Hz) */
                tx.roar_lp2 += (tx.roar_lp - tx.roar_lp2) >> 9;
                y = (((nz - tx.hs_lp) * 3) >> 10) + (((tx.roar_lp - tx.roar_lp2) * 3) >> 6);   /* (far under the crackle) */
            } else {                             /* a band of high hiss (RAIN: in grains) */
                if (type == TX_RAIN && (tx_rand() & 1023u) < (uint32_t)dn * 3u)
                    nz *= 4;
                tx.hs_lp += (3600 * tx.hs_bp) >> 14;
                hp = ny_clamp(nz - tx.hs_lp - ((20000 * tx.hs_bp) >> 14), -131071, 131071);
                tx.hs_bp = ny_clamp(tx.hs_bp + ((3600 * hp) >> 14), -65535, 65535);
                y = type == TX_RAIN ? (tx.hs_bp * (rk >> 4)) >> 12 : (tx.hs_bp * 2341) >> 15;
            }
            y = (((ny_clamp(y, -65535, 65535) * (b >> 1)) >> 14) * gk) >> 8;
            ny_tx_l[i] += y;
            ny_tx_r[i] += y;
        }
    }
    if (!any && !g0 && !g1)
        return;
    for (i = 0; i < n; i++) {                    /* LEVEL, onto the mix (before the effects) */
        int32_t g = NY_SM_AT(g0, g1, i, n);
        l[i] = ny_clamp(l[i] + (((ny_clamp(ny_tx_l[i], -131071, 131071) >> 2) * (g >> 1)) >> 12), -65535, 65535);
        r[i] = ny_clamp(r[i] + (((ny_clamp(ny_tx_r[i], -131071, 131071) >> 2) * (g >> 1)) >> 12), -65535, 65535);
    }
}
