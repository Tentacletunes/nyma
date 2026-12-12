/* NYMA TEXTURE GRAINS: the texture woven into blooms, on a rhythm (the keys' grains are the drone's). On the TEXTURE
 * page a key picks one of 27 patterns (one at a time; the same key again: off). Included by nyma_texture.c.
 *
 * The texture (after OCTAVE, before LEVEL) goes, mono, into a 0.74 s line at half rate, and a map of how loud each
 * 5.8 ms of it is. A pattern is a bar of steps on a steady clock (100 BPM). A step that plays starts a BLOOM: the
 * loudest moment of the last ~0.7 s (weighed by a dice: not always the same one; or one held for a few steps) is
 * copied (81 ms), and two reading heads weave it: each plays it again and again in overlapping micro-grains (sine
 * squared, half a grain apart: they add up to a steady sound), so a click becomes a tone that swells and fades.
 * Micro-grains of ~60 ms make a soft, fluttering cloud; short ones (MG 0) are tuned to a note of the drone's scale:
 * the slice, played at that rate, buzzes and rings at that pitch. Each bloom has its pitch (at random, or in turn: an
 * arpeggio) and its shape: a swell (ATT: how much of it rises), a strike (ATT 0: it rings out) or reversed (ATT ~95:
 * it rises, then stops). Some patterns keep less of the texture itself. The blooms go with the texture: its LEVEL, its
 * FX SEND. (Made to sound like granular "weaving" of field recordings: a click into a swelling, pitched cloud.) */

#define TG_N 16384u                                  /* the line: half-rate samples (0.74 s) */
#define TG_CH 128u                                   /* the loudness map: a value every 128 line samples */
#define TG_MAX 5u                                    /* blooms at once */
#define TG_CAP 1792u                                 /* a bloom's own copy of its slice: half-rate samples (81 ms) */
#define TG_KEYS 27u
#define TG_BEAT 26471u                               /* a beat at 100 BPM, full-rate samples */
static int16_t ny_tgline[TG_N] NY_POOL;
static int16_t ny_tgcap[TG_MAX][TG_CAP] NY_POOL;

typedef struct {
    const char *name;
    uint8_t div;                                     /* steps a beat: 1 quarters, 2 eighths, 3 triplets, 4 sixteenths */
    const char *pat;                                 /* the bar: 'X' a loud step, 'x' a step, '.' a rest */
    uint16_t len;                                    /* a bloom, % of a step (over 100: they overlap) */
    uint8_t att;                                     /* % of it rising (0: a strike, ~95: reversed) */
    int8_t semi[4];                                  /* its pitches (semitones) */
    uint8_t nsemi, seq;                              /* seq: 1 in turn (an arpeggio), 0 at random */
    uint8_t mg;                                      /* micro-grain, ms (0: tuned to a note of the drone's scale) */
    uint8_t spray;                                   /* ms each micro-grain may start later in the slice, at random */
    uint16_t back, jit;                              /* ms back it reads, + up to (the loudest place of four) */
    uint8_t hold;                                    /* steps a slice is held (repeated); 0: always new */
    uint8_t prob;                                    /* % chance a step plays */
    uint8_t dry;                                     /* % of the texture itself kept */
    uint8_t pan;                                     /* 0 at random, 1 left and right in turn, 2 the middle */
    uint8_t swing;                                   /* % of a step the off-steps come late */
    uint8_t lvl;                                     /* level (each about as loud as the texture without them) */
} ny_tgpat_t;

/* key 0 (F3, the lowest) .. key 26 (G5): slow, low swells .. rhythms .. rings .. arpeggios .. high and loose */
static const ny_tgpat_t NY_TGPAT[TG_KEYS] = {
    /* name          div pattern             len att semi            n seq mg spr back jit hold prob dry pan sw lvl */
    {"DEEP BLOOM",   1, "X.x.",             160, 45, {-24, -12},     2, 0, 70, 15,  40, 500, 0, 100,  0, 0,  0,  94},
    {"TIDE",         1, "X...",             380, 50, {-12},          1, 0, 65, 20,  40, 500, 0, 100,  0, 0,  0, 147},
    {"BACKWASH",     2, "X...X.x.",         150, 94, {-12},          1, 0, 60, 10,  30, 400, 0, 100, 10, 0,  0,  98},
    {"WEAVE LOW",    2, "XxXxXxXx",         260, 50, {-12, 0},       2, 0, 60, 20,  30, 500, 0, 100,  0, 0,  0, 103},
    {"BLOOM LOW",    2, "X.x...X.x...",     160, 40, {-12},          1, 0, 65, 10,  30, 500, 0, 100,  5, 0,  0,  94},
    {"KNOCK",        4, "X..x..X...x.X...", 140,  0, {-12},          1, 0,  0,  0,  20, 400, 0, 100, 20, 0,  0,  79},
    {"BLOOM",        2, "X.x...X.x...",     160, 40, {0},            1, 0, 65, 10,  30, 500, 0, 100,  5, 0,  0, 136},
    {"BREATH",       1, "XxXx",             190, 50, {0, 12},        2, 1, 70, 25,  30, 500, 0, 100,  0, 0,  0, 102},
    {"REVERSE",      2, "X.x.X..x",         170, 92, {0},            1, 0, 50,  8,  30, 400, 0, 100, 15, 0,  0, 115},
    {"WEAVE",        2, "XxXxXxXx",         260, 50, {0, 12, 7},     3, 0, 60, 20,  30, 500, 0, 100,  0, 0,  0,  93},
    {"PULSE",        4, "X.x.X.x.X.x.X.x.", 120, 15, {0},            1, 0, 40,  5,  20, 300, 0, 100, 25, 2,  0, 107},
    {"GALLOP",       4, "X.xxX.xxX.xxX.xx", 100, 10, {0},            1, 0, 35,  5,  20, 400, 0, 100, 25, 2,  0,  86},
    {"TRIPLETS",     3, "XxxXxxXxxXxx",     110, 20, {0},            1, 0, 45,  8,  20, 400, 0, 100, 25, 0,  0,  92},
    {"SWING",        4, "X.xxX.x.X.xxX.xx", 110, 10, {0},            1, 0, 40,  5,  20, 400, 0, 100, 25, 0, 33,  94},
    {"BROKEN",       4, "X..x..x...X.x...", 180,  0, {0, 12},        2, 0,  0,  5,  20, 500, 0, 100, 25, 0,  0,  98},
    {"STUTTER",      8, "XxxxXxxxXxxxXxxx", 100,  5, {0},            1, 0, 25,  0,  10, 300, 4, 100, 20, 2,  0,  63},
    {"ROLL",         8, "X...X...X.x.xxxx", 120,  0, {0},            1, 0,  0,  0,  10, 300, 8, 100, 25, 2,  0,  90},
    {"RING",         2, "X..xX.x.",         200,  0, {0, 7},         2, 0,  0,  0,  20, 400, 0, 100, 20, 0,  0,  97},
    {"RATCHET",      8, "XxxxXxxxXxx.Xxxx", 140,  0, {12},           1, 0,  0,  0,  10, 300, 0, 100, 20, 0,  0,  78},
    {"PING PONG",    4, "X.x.X.x.X.x.X.x.", 130, 20, {0},            1, 0, 45,  5,  30, 400, 0, 100, 25, 1,  0,  87},
    {"OCT BOUNCE",   4, "XxXxXxXxXxXxXxXx", 120, 20, {0, 12},        2, 1, 45,  5,  30, 400, 0, 100, 25, 1,  0,  73},
    {"FIFTHS",       4, "X.x.x.X.x.x.X.x.", 150, 25, {0, 7, 12},     3, 1, 50,  8,  30, 400, 0, 100, 20, 0,  0, 120},
    {"ARP UP",       3, "XxxXxxXxxXxx",     140, 25, {0, 3, 7, 12},  4, 1, 50,  8,  30, 400, 0, 100, 20, 0,  0,  96},
    {"ARP DOWN",     3, "XxxXxxXxxXxx",     140, 25, {12, 7, 3, 0},  4, 1, 50,  8,  30, 400, 0, 100, 20, 0,  0, 101},
    {"HALO",         2, "XxXxXxXx",         280, 50, {12, 19},       2, 0, 60, 20,  30, 500, 0, 100, 10, 0,  0,  96},
    {"SCATTER",      4, "xxxxxxxxxxxxxxxx", 160, 30, {0, 12, -12},   3, 0, 40, 20,  20, 650, 0,  35, 25, 0,  0, 136},
    {"SPARK",        8, "x.xx.x.xx..x.x.x", 160,  0, {12, 24},       2, 0,  0,  0,  20, 500, 0,  70, 40, 0,  0,  71},
};

typedef struct {
    uint32_t pos;                                    /* where it reads: line samples Q16 (absolute, wraps) */
    uint32_t eph;                                    /* its window's phase, Q16 of 0..512 of NY_SINE */
} ny_tgh_t;

typedef struct {
    ny_tgh_t h[2];                                   /* the two heads, half a micro-grain apart (in its copy, Q16) */
    int32_t inc;                                     /* the heads' step a full-rate sample, line samples Q16 */
    uint32_t estep;                                  /* the micro-grain window's step, Q16 */
    int32_t spray;                                   /* line samples: how much later a micro-grain may start */
    int32_t age, len, att, rel;                      /* full-rate samples: lived, its length, its rise, its fall */
    int32_t wait;                                    /* samples before it starts (a step inside a block, swing) */
    int32_t g, gl, gr;                               /* its level (Q15) and pan */
    uint8_t on;
} ny_tgb_t;

static struct {
    ny_tgb_t b[TG_MAX];
    uint32_t wc;                                     /* line samples written */
    int32_t acc, pk;                                 /* the pair being averaged; this chunk's peak */
    uint8_t map[TG_N / TG_CH];                       /* each chunk's peak (>> 7) */
    uint32_t t;                                      /* full-rate samples, the clock */
    uint8_t pat;                                     /* the pattern on (1..27; 0 none) */
    uint32_t step;                                   /* steps played since it came on */
    uint32_t hold_at;                                /* the held slice: where (line samples) */
    int32_t dry;                                     /* the texture itself kept, Q15 (gliding) */
    uint32_t blk, hit_blk;                           /* blocks; the block the last step played (the key's light) */
    uint8_t lr;                                      /* PING PONG: which side next */
} tg;

static int32_t tg_l[NY_BLOCK], tg_r[NY_BLOCK];

static void tg_init(void)
{
    uint32_t i;
    uint8_t *z = (uint8_t *)&tg;
    for (i = 0; i < sizeof tg; i++)
        z[i] = 0;
    for (i = 0; i < TG_N; i++)
        ny_tgline[i] = 0;
    tg.dry = 32768;
}

/* how loud the line is around line sample w (absolute), 0..255 */
static uint32_t tg_loud(uint32_t w)
{
    uint32_t c = (w / TG_CH) & (TG_N / TG_CH - 1u);
    return (uint32_t)tg.map[c] + tg.map[(c + 1u) & (TG_N / TG_CH - 1u)];
}

/* where to read from: between back_ms and back_ms + jit_ms, the loudest moment (each chunk weighed by a dice, so not
 * always the same one), a little before it (line samples, absolute) */
static uint32_t tg_where(const ny_tgpat_t *p, uint32_t need, uint32_t most)
{
    uint32_t b0 = p->back * (NY_FS / 2000u) + need, b1 = b0 + p->jit * (NY_FS / 2000u), c0, c1, c, best, bs = 0, r = ny_rand();
    if (b1 > most)                                   /* (old enough to last the bloom out, no older) */
        b1 = most;
    if (b0 > b1)
        b0 = b1;
    c0 = (tg.wc - b1) / TG_CH + 1u;                  /* (whole chunks only, written already) */
    c1 = (tg.wc - b0) / TG_CH;
    best = tg.wc - b0;
    for (c = c0; c < c1; c++) {
        uint32_t sc = (uint32_t)tg.map[c & (TG_N / TG_CH - 1u)] * (64u + ((r >> ((c * 5u) & 15u)) & 63u));
        r = r * 1664525u + 1013904223u;
        if (sc > bs) {
            bs = sc;
            best = c * TG_CH;
        }
    }
    best -= NY_FS / 1000u;                           /* (~2 ms before: its start whole) */
    if ((int32_t)(tg.wc - best) < (int32_t)need)
        best = tg.wc - need;
    return best;
}

/* the envelope at sample a of a bloom, Q15: up (squared) over att, then down (squared) over rel */
static int32_t tg_env(const ny_tgb_t *b, int32_t a)
{
    int32_t x;
    if (a <= 0 || a >= b->len)
        return 0;
    if (a < b->att) {
        x = (int32_t)(((int64_t)a << 15) / b->att);
    } else {
        x = (int32_t)(((int64_t)(b->len - a) << 15) / b->rel);
        x = x > 32767 ? 32767 : x;
    }
    return (x * x) >> 15;
}

/* one step plays: a bloom, starting `at` samples into this block: its slice copied, its heads set */
static void tg_start(const ny_tgpat_t *p, uint32_t si, int32_t loud, int32_t at)
{
    ny_tgb_t *b = 0;
    uint32_t i, r = ny_rand(), slen = TG_BEAT / p->div, len, mgl, w, rl, k = 0;
    int32_t semi, inc, pan, lvl;
    int16_t *cap;
    for (i = 0; i < TG_MAX && !b; i++)
        if (!tg.b[i].on)
            b = &tg.b[k = i];
    if (!b)
        return;                                      /* all busy: this one is skipped (none cut short) */
    cap = ny_tgcap[k];
    len = slen * p->len / 100u;
    semi = p->semi[p->nsemi > 1u ? (p->seq ? si % p->nsemi : (r & 0xFFu) % p->nsemi) : 0u];
    inc = (int32_t)(NY_SEMI_Q16[ny_clamp(semi, -36, 36) + 36] >> 1);   /* line samples a full-rate sample, Q16 */
    if (p->mg) {
        mgl = p->mg * (NY_FS / 1000u);
    } else {                                         /* tuned: a micro-grain every period of a note of the drone's scale */
        uint32_t ninc = tx_minc(ny_clamp(tx_note(43, 7) + semi, 24, 96));   /* (2^32 x f / FS) */
        mgl = (uint32_t)(0xFFFFFFFFu / (ninc >> 1));   /* two periods: the heads half a grain apart, one a period */
    }
    b->spray = (int32_t)(p->spray * (NY_FS / 2000u));
    if (b->spray > (int32_t)TG_CAP / 3)
        b->spray = (int32_t)TG_CAP / 3;
    rl = (TG_CAP - 4u - (uint32_t)b->spray) * 65536u / (uint32_t)inc;   /* (the longest micro-grain the copy holds) */
    mgl = mgl > rl ? rl : mgl < 64u ? 64u : mgl;
    b->estep = (512u << 16) / mgl;
    b->inc = inc;
    if (p->hold) {                                   /* a slice held: a new one every `hold` steps */
        if (si % p->hold == 0u || !tg.hold_at || tg.wc - tg.hold_at > TG_N - 1024u)
            tg.hold_at = tg_where(p, TG_CAP, TG_N - 1024u);
        w = tg.hold_at;
    } else {
        w = tg_where(p, TG_CAP, TG_N - 1024u);
    }
    for (i = 0; i < TG_CAP; i++)                     /* its own copy (the line moves on; the bloom stays) */
        cap[i] = ny_tgline[(w + i) & (TG_N - 1u)];
    b->h[0].pos = b->h[1].pos = 0;
    b->h[0].eph = 0;
    b->h[1].eph = 256u << 16;
    b->age = 0;
    b->len = (int32_t)(len > 256u ? len : 256u);
    b->att = p->att ? b->len * p->att / 100 : (int32_t)(NY_FS / 400u);   /* (a strike: 2.5 ms up) */
    b->att = b->att < 64 ? 64 : b->att > b->len - 64 ? b->len - 64 : b->att;
    b->rel = b->len - b->att;
    b->wait = at;
    lvl = p->lvl * 163 * loud / 100;                 /* (LVL up to 200; loud: 100 a loud step, 60 a soft one) */
    if (p->len > 100u)                               /* (overlapping: less each) */
        lvl = lvl * 100 / (int32_t)(100u + (p->len - 100u) / 2u);
    b->g = ny_clamp(lvl, 0, 32767);
    pan = p->pan == 2u ? 0 : p->pan == 1u ? ((tg.lr ^= 1u) ? 9000 : -9000) : (int32_t)((r >> 20) & 0x3FFu) * 12 - 6144;
    b->gl = 23170 - (pan * 3) / 4;                   /* (the middle: 0.71 each) */
    b->gr = 23170 + (pan * 3) / 4;
    b->on = 1;
}

/* a block: the texture (mono) into the line; the pattern's steps; the blooms onto l / r; the texture kept (dry) */
static void tg_run(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, k, sel = (uint32_t)ny_clamp(ny.p[P_TXGR], 0, (int32_t)TG_KEYS);
    int32_t d0 = tg.dry, d1, any = 0;
    const ny_tgpat_t *p = sel ? &NY_TGPAT[sel - 1u] : 0;
    tg.blk++;
    for (i = 0; i < n; i++) {                        /* the line, at half rate, and its loudness */
        tg.acc += (ny_clamp(l[i], -1048575, 1048575) + ny_clamp(r[i], -1048575, 1048575)) >> 7;
        if (i & 1u) {
            int32_t s = ny_clamp(tg.acc, -32767, 32767), a = s < 0 ? -s : s;
            ny_tgline[tg.wc & (TG_N - 1u)] = (int16_t)s;
            tg.pk = a > tg.pk ? a : tg.pk;
            tg.wc++;
            tg.acc = 0;
            if (!(tg.wc & (TG_CH - 1u))) {
                tg.map[((tg.wc - 1u) / TG_CH) & (TG_N / TG_CH - 1u)] = (uint8_t)(tg.pk >> 7);
                tg.pk = 0;
            }
        }
    }
    if (sel != tg.pat) {                             /* another pattern (or none): from its first step */
        tg.pat = (uint8_t)sel;
        tg.step = 0;
        tg.hold_at = 0;
    }
    if (p) {                                         /* the steps falling in this block (on the beat's grid) */
        uint32_t sl = TG_BEAT / p->div, nb = 0, b = (tg.t + sl - 1u) / sl * sl;
        while (p->pat[nb])
            nb++;
        for (; b < tg.t + n; b += sl) {
            uint32_t si = tg.step++, c = (uint8_t)p->pat[si % nb];
            int32_t at = (int32_t)(b - tg.t) + ((si & 1u) ? (int32_t)(sl * p->swing / 100u) : 0);
            if (c == '.' || (p->prob < 100u && ny_rand() % 100u >= p->prob))
                continue;
            tg_start(p, si, c == 'X' ? 100 : 60, at);
            tg.hit_blk = tg.blk;
        }
    }
    tg.t += n;
    d1 = p ? p->dry * 32768 / 100 : 32768;           /* the texture kept: a glide (~25 ms end to end) */
    d1 = d0 + ny_clamp(d1 - d0, -1024, 1024);
    tg.dry = d1;
    for (i = 0; i < n; i++)
        tg_l[i] = tg_r[i] = 0;
    for (k = 0; k < TG_MAX; k++) {
        ny_tgb_t *b = &tg.b[k];
        const int16_t *cap = ny_tgcap[k];
        int32_t e0, e1, de, gl, gr, j, i0 = 0;
        if (!b->on)
            continue;
        any = 1;
        if (b->wait >= (int32_t)n) {                 /* (not yet) */
            b->wait -= (int32_t)n;
            continue;
        }
        if (b->wait > 0) {
            i0 = b->wait;
            b->wait = 0;
        }
        e0 = tg_env(b, b->age);
        e1 = tg_env(b, b->age + (int32_t)n - i0);
        de = (e1 - e0) / ((int32_t)n - i0);
        gl = (int32_t)(((int64_t)b->g * b->gl) >> 15);
        gr = (int32_t)(((int64_t)b->g * b->gr) >> 15);
        for (j = 0; j < 2; j++) {                    /* each head: micro-grains of the slice, one after another */
            ny_tgh_t *h = &b->h[j];
            uint32_t pos = h->pos, eph = h->eph;
            for (i = (uint32_t)i0; i < n; i++) {
                uint32_t ia;
                int32_t s0, s1, x, w, e;
                if (eph >= (512u << 16)) {           /* a new micro-grain: from the slice's start (sprayed a little) */
                    eph -= 512u << 16;
                    pos = (b->spray ? ny_rand() % (uint32_t)(b->spray + 1) : 0u) << 16;
                }
                ia = pos >> 16;
                ia = ia < TG_CAP - 2u ? ia : TG_CAP - 2u;   /* (never past the copy) */
                s0 = cap[ia];
                s1 = cap[ia + 1u];
                x = s0 + (((s1 - s0) * (int32_t)((pos >> 1) & 0x7FFFu)) >> 15);
                w = NY_SINE[(eph >> 16) & 511u];
                w = (w * w) >> 15;
                e = e0 + de * (int32_t)(i - (uint32_t)i0);
                x = (((x * w) >> 15) * e) >> 15;     /* (line units: the texture's / 64) */
                tg_l[i] += (x * gl) >> 7;            /* (back to the texture's units: x 64; a bloom x 4, the middle x 0.71) */
                tg_r[i] += (x * gr) >> 7;
                pos += (uint32_t)b->inc;
                eph += b->estep;
            }
            h->pos = pos;
            h->eph = eph;
        }
        b->age += (int32_t)n - i0;
        if (b->age >= b->len)
            b->on = 0;
    }
    if (!any && d0 == 32768 && d1 == 32768)
        return;
    for (i = 0; i < n; i++) {
        int32_t d = NY_SM_AT(d0, d1, i, n) >> 1;     /* (Q14) */
        l[i] = ny_clamp(((ny_clamp(l[i], -1048575, 1048575) >> 4) * d >> 10) + tg_l[i], -1048575, 1048575);
        r[i] = ny_clamp(((ny_clamp(r[i], -1048575, 1048575) >> 4) * d >> 10) + tg_r[i], -1048575, 1048575);
    }
}
