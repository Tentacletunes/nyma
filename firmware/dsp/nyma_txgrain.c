/* NYMA TEXTURE GRAINS: rhythmic grains made of the texture alone (the keys' grains are the drone's). On the TEXTURE
 * page a key picks one of 27 patterns (one at a time; the same key again: off). Included by nyma_texture.c.
 *
 * The texture (after OCTAVE, before LEVEL) goes, mono, into a 0.74 s line at half rate, and a map of how loud each
 * 5.8 ms of it is. A pattern is a bar of steps on a steady clock (100 BPM): a step that plays starts a grain - read
 * from some way back (the loudest of a few places tried: a sparse texture still has something to cut), or from a
 * slice held for a few steps (a stutter, a loop), at one of its pitches (at random, or in turn: an arpeggio),
 * forwards or backwards, soft (sine squared) or gated (2 ms in, 4 ms out). Some patterns keep less of the texture
 * itself, so the grains chop it. The grains then go with the texture: its LEVEL, its FX SEND. */

#define TG_N 16384u                                  /* the line: half-rate samples (0.74 s) */
#define TG_CH 128u                                   /* the loudness map: a value every 128 line samples */
#define TG_MAX 8u                                    /* grains at once */
#define TG_KEYS 27u
#define TG_BEAT 26471u                               /* a beat at 100 BPM, full-rate samples */
static int16_t ny_tgline[TG_N] NY_POOL;

typedef struct {
    const char *name;
    uint8_t div;                                     /* steps a beat: 2 eighths, 3 triplets, 4 sixteenths, 8 ... */
    const char *pat;                                 /* the bar: 'X' a loud step, 'x' a step, '.' a rest */
    uint8_t len;                                     /* a grain, % of a step (over 100: they overlap) */
    int8_t semi[4];                                  /* its pitches (semitones) */
    uint8_t nsemi, seq;                              /* seq: 1 in turn (an arpeggio), 0 at random */
    uint8_t cents;                                   /* + random detune, +- cents */
    uint8_t rev;                                     /* % of grains backwards */
    uint16_t back, jit;                              /* ms back it reads, + up to (the loudest place of four) */
    uint8_t hold;                                    /* steps a slice is held (repeated); 0: always new */
    uint8_t prob;                                    /* % chance a step plays */
    uint8_t dry;                                     /* % of the texture itself kept */
    uint8_t gate;                                    /* 1: gated (sharp), 0: soft */
    uint8_t pan;                                     /* 0 at random, 1 left and right in turn, 2 the middle */
    uint8_t swing;                                   /* % of a step the off-steps come late */
    uint8_t lvl;                                     /* % */
} ny_tgpat_t;

/* key 0 (F3, the lowest) .. key 26 (G5): slow and low .. chopped .. pitched .. bright */
static const ny_tgpat_t NY_TGPAT[TG_KEYS] = {
    /* name          div pattern              len  semi            n seq ct rev back  jit hold prob dry gt pan sw lvl */
    {"SUB THUD",     2, "X..x....X.x.....",    90, {-12, -24},      2, 0,  0,  0,  40, 500, 0, 100, 80, 0, 2,  0, 100},
    {"SLOW MO",      2, "X.xxX.x.",           160, {-12},           1, 0,  6,  0,  60, 450, 0, 100, 60, 0, 0,  0,  95},
    {"BACKSPIN",     4, "X..xX..xX..xX.x.",    90, {-12, 0},        2, 1,  0, 100, 60, 400, 0, 100, 60, 1, 0,  0, 100},
    {"REVERSE",      2, "X.x.X.xx",            95, {0},             1, 0,  3, 100, 50, 400, 0, 100, 60, 0, 0,  0, 100},
    {"LOOP",         4, "XxxxXxxxXxxxXxxx",   110, {0},             1, 0,  0,  0,  20, 300, 2, 100, 25, 0, 2,  0, 100},
    {"STUTTER",      8, "XxxxXxxxXxxxXxxx",    90, {0},             1, 0,  0,  0,  10, 400, 4, 100, 40, 1, 2,  0, 100},
    {"GATE",         4, "XxxXxxXxXxxXxxXx",    80, {0},             1, 0,  0,  0,   0,   0, 0, 100,  0, 1, 2,  0, 110},
    {"HALF GATE",    4, "X.X.X.X.X.X.X.X.",    55, {0},             1, 0,  0,  0,   0,   0, 0, 100,  0, 1, 2,  0, 110},
    {"PULSE",        4, "X.x.X.x.X.x.X.x.",    50, {0},             1, 0,  0,  0,  20, 300, 0, 100, 60, 1, 2,  0, 100},
    {"GALLOP",       4, "X.xxX.xxX.xxX.xx",    55, {0},             1, 0,  0,  0,  20, 400, 0, 100, 60, 1, 2,  0, 100},
    {"TRIPLETS",     3, "XxxXxxXxxXxx",        70, {0},             1, 0,  0, 10,  20, 400, 0, 100, 60, 1, 0,  0, 100},
    {"SWING",        4, "X.xxX.x.X.xxX.xx",    55, {0},             1, 0,  0,  0,  20, 400, 0, 100, 60, 1, 0, 33, 100},
    {"BROKEN",       4, "X..x..x...X.x...",    60, {0, 12},         2, 0,  0, 20,  20, 500, 0, 100, 60, 1, 0,  0, 100},
    {"MORSE",        4, "XXX.X.XXX...X.X.",    90, {0},             1, 0,  0,  0,  10, 200, 0, 100, 20, 1, 2,  0, 100},
    {"SKIP",         4, "xxxxxxxxxxxxxxxx",    70, {0},             1, 0,  0,  0,  10, 500, 0,  45, 60, 1, 0,  0,  95},
    {"ROLL",         8, "X...X...X.x.xxxx",    80, {0},             1, 0,  0,  0,  10, 300, 8, 100, 50, 1, 2,  0, 100},
    {"PING PONG",    4, "X.x.X.x.X.x.X.x.",    50, {0},             1, 0,  0,  0,  30, 400, 0, 100, 50, 1, 1,  0, 100},
    {"WARBLE",       2, "XxXx",               150, {0},             1, 0, 40,  0,  40, 400, 0, 100, 60, 0, 0,  0,  90},
    {"OCT BOUNCE",   4, "XxXxXxXxXxXxXxXx",    60, {0, 12},         2, 1,  0,  0,  30, 400, 0, 100, 50, 1, 1,  0,  95},
    {"FIFTHS",       4, "X.x.x.X.x.x.X.x.",    60, {0, 7, 12},      3, 1,  0,  0,  30, 400, 0, 100, 60, 1, 0,  0,  95},
    {"ARP UP",       3, "XxxXxxXxxXxx",        70, {0, 3, 7, 12},   4, 1,  0,  0,  30, 400, 0, 100, 60, 1, 0,  0,  95},
    {"ARP DOWN",     3, "XxxXxxXxxXxx",        70, {12, 7, 3, 0},   4, 1,  0,  0,  30, 400, 0, 100, 60, 1, 0,  0,  95},
    {"SCATTER",      4, "xxxxxxxxxxxxxxxx",    60, {0, 12, -12},    3, 0,  0, 30,  20, 650, 0,  35, 70, 1, 0,  0, 100},
    {"SPRAY",        8, "xxxxxxxxxxxxxxxx",    70, {0, 12},         2, 0, 10, 20,  20, 650, 0,  50, 80, 0, 0,  0,  80},
    {"TICKS",        8, "XxxxXxxxXxxxXxxx",    18, {12},            1, 0,  0,  0,  10, 300, 0, 100, 80, 1, 0,  0,  85},
    {"CLOCKWORK",    8, "Xxx.Xxx.Xxx.Xxx.",    22, {12, 24},        2, 1,  0,  0,  10, 300, 0, 100, 70, 1, 2,  0,  85},
    {"CRYSTALS",     4, "x..x.x..x..x.x..",    35, {24, 19},        2, 0,  5,  0,  30, 500, 0, 100, 90, 0, 0,  0,  85},
};

typedef struct {
    uint32_t pos;                                    /* where it reads: line samples Q16 (absolute, wraps) */
    int32_t inc;                                     /* its step a full-rate sample, line samples Q16 (- backwards) */
    int32_t age, len, ain, aout;                     /* full-rate samples lived, its length; GATE: its ramps (Q15 a sample) */
    uint32_t eph, estep;                             /* SOFT: the window's phase (Q16 of 0..512 of NY_SINE), its step */
    int32_t wait;                                    /* samples before it starts (a step inside a block, swing) */
    int32_t g, gl, gr;                               /* its level (Q15) and pan */
    uint8_t on, gate;
} ny_tg_t;

static struct {
    ny_tg_t g[TG_MAX];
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

/* where to read from: back_ms + up to jit_ms, the loudest of four tries (line samples, absolute) */
static uint32_t tg_where(const ny_tgpat_t *p, uint32_t need)
{
    uint32_t best = 0, bl = 0, k, tries = p->jit ? 4u : 1u;
    for (k = 0; k < tries; k++) {
        uint32_t r = ny_rand(), b = (p->back + (p->jit ? (r >> 8) % (p->jit + 1u) : 0u)) * (NY_FS / 2000u) + need + 32u, w, l;
        if (b > TG_N - 2048u)
            b = TG_N - 2048u;
        w = tg.wc - b;
        l = tg_loud(w);
        if (!k || l > bl) {
            bl = l;
            best = w;
        }
    }
    return best;
}

/* one step plays: a grain, starting `at` samples into this block */
static void tg_start(const ny_tgpat_t *p, uint32_t si, int32_t loud, int32_t at)
{
    ny_tg_t *g = 0;
    uint32_t i, r = ny_rand(), len, need, w, slen = TG_BEAT / p->div;
    int32_t semi, inc, cents, pan, lvl;
    for (i = 0; i < TG_MAX && !g; i++)
        if (!tg.g[i].on)
            g = &tg.g[i];
    if (!g)
        return;                                      /* all busy: this one is skipped */
    len = slen * p->len / 100u;
    semi = p->semi[p->nsemi > 1u ? (p->seq ? si % p->nsemi : (r & 0xFFu) % p->nsemi) : 0u];
    inc = (int32_t)(NY_SEMI_Q16[ny_clamp(semi, -36, 36) + 36] >> 1);   /* line samples a full-rate sample, Q16 */
    cents = p->cents ? (int32_t)((r >> 8) % (2u * p->cents + 1u)) - (int32_t)p->cents : 0;
    inc += ((inc >> 10) * cents * 592) >> 10;
    /* (read faster than the line fills: far enough back not to catch up; backwards: its start is its end) */
    need = (uint32_t)(((inc >> 4) * (int32_t)(len >> 4)) >> 8) + (uint32_t)at / 2u;
    if (p->hold) {                                   /* a slice held: a new one every `hold` steps */
        if (si % p->hold == 0u || !tg.hold_at)
            tg.hold_at = tg_where(p, need);
        w = tg.hold_at;
        if (tg.wc - w > TG_N - 1024u)                /* (too old by now: a new one) */
            w = tg.hold_at = tg_where(p, need);
    } else {
        w = tg_where(p, need);
    }
    if (((r >> 16) % 100u) < p->rev) {               /* backwards: from the slice's end */
        w += need;
        inc = -inc;
    }
    g->pos = w << 16;
    g->inc = inc;
    g->age = 0;
    g->len = (int32_t)(len ? len : 1u);
    g->gate = p->gate;
    g->ain = 32767 / 88;                             /* 2 ms in */
    g->aout = 32767 / (len > 704u ? 176 : 88);       /* 4 ms out (2: a tick) */
    g->eph = 0;
    g->estep = (512u << 16) / (uint32_t)g->len;
    g->wait = at;
    lvl = p->lvl * 327 * loud / 100;                 /* (loud: 100 a loud step, 60 a soft one) */
    if (p->len > 100u)                               /* (overlapping: x 1 / sqrt(overlap)) */
        lvl = lvl * 100 / (int32_t)(100u + (p->len - 100u) / 2u);
    g->g = ny_clamp(lvl, 0, 32767);
    pan = p->pan == 2u ? 0 : p->pan == 1u ? ((tg.lr ^= 1u) ? 9000 : -9000) : (int32_t)((r >> 20) & 0x3FFu) * 16 - 8192;
    g->gl = 23170 - (pan * 3) / 4;                   /* (the middle: 0.71 each) */
    g->gr = 23170 + (pan * 3) / 4;
    g->on = 1;
}

/* a block: the texture (mono) into the line; the pattern's steps; the grains onto l / r; the texture kept (dry) */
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
        ny_tg_t *g = &tg.g[k];
        if (!g->on)
            continue;
        any = 1;
        for (i = 0; i < n; i++) {
            uint32_t i0;
            int32_t s0, s1, x, e;
            if (g->wait > 0) {
                g->wait--;
                continue;
            }
            if (g->age >= g->len) {
                g->on = 0;
                break;
            }
            i0 = (g->pos >> 16) & (TG_N - 1u);
            s0 = ny_tgline[i0];
            s1 = ny_tgline[(i0 + 1u) & (TG_N - 1u)];
            x = s0 + (((s1 - s0) * (int32_t)((g->pos >> 1) & 0x7FFFu)) >> 15);
            if (g->gate) {                           /* 2 ms in, the end out */
                int32_t a = g->age * g->ain, z = (g->len - g->age) * g->aout;
                e = a < z ? a : z;
                e = e > 32767 ? 32767 : e;
            } else {
                e = NY_SINE[(g->eph >> 16) & 511u];
                e = (e * e) >> 15;
                g->eph += g->estep;
            }
            x = (((x * e) >> 15) * g->g) >> 15;      /* (line units: the texture's / 64) */
            tg_l[i] += (x * g->gl) >> 9;            /* (back to the texture's units: x 64, the middle x 0.71) */
            tg_r[i] += (x * g->gr) >> 9;
            g->pos += (uint32_t)g->inc;
            g->age++;
        }
    }
    if (!any && d0 == 32768 && d1 == 32768)
        return;
    for (i = 0; i < n; i++) {
        int32_t d = NY_SM_AT(d0, d1, i, n) >> 1;     /* (Q14) */
        l[i] = ny_clamp(((ny_clamp(l[i], -1048575, 1048575) >> 4) * d >> 10) + tg_l[i], -1048575, 1048575);
        r[i] = ny_clamp(((ny_clamp(r[i], -1048575, 1048575) >> 4) * d >> 10) + tg_r[i], -1048575, 1048575);
    }
}
