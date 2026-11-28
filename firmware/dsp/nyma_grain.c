/* NYMA GRAINS: each of the 27 keys is its own granular layer over the last ~1.5 s of the drone. A held key (or a
 * latched one) fades its layer in over FADE IN, and out over FADE OUT when let go; several stack. The grains go
 * into the FX CHAIN with the drone, so the reverb and the delay smear them too. Included by nyma_dsp.c.
 *
 * The drone (after the PLAY fade, before the effects) is written, mono, into a 1.48 s line at half rate. A key's
 * layer starts grains at its own rate: each reads the line from a point some way back (BACK + random JITTER), at one
 * of its pitch ratios (+ random cents), forwards or (sometimes) backwards, under a sine-squared window, panned at
 * random. Twelve grains at most, shared by the keys: a busy moment just skips a grain. */

#define GR_N 32768u                                  /* the line: half-rate samples */
#define GR_MAX 12u                                   /* grains at once */
#define GR_KEYS 27u
static int16_t ny_gline[GR_N] NY_POOL;

typedef struct {
    const char *name;
    int8_t semi[3];                                  /* pitch ratios (semitones), one picked a grain */
    uint8_t nsemi;
    uint8_t cents;                                   /* + random detune, +- cents */
    uint16_t len_ms;                                 /* grain length */
    uint8_t rate;                                    /* grains a second */
    uint16_t back_ms, jit_ms;                        /* how far back it reads, + random up to */
    uint8_t rev;                                     /* % of grains played backwards */
    uint8_t lvl;                                     /* level, % */
} ny_cloud_t;

/* key 0 (F3, the lowest) .. key 26 (G5) */
static const ny_cloud_t NY_CLOUD[GR_KEYS] = {
    {"OCTAVE DOWN",  {-12},          1,  3, 260,  8, 200,  500,   0, 100},
    {"SUB DRONE",    {-24, -12},     2,  0, 450,  5, 300,  400,   0,  90},
    {"DEEP WASH",    {-12, 0},       2, 30, 600,  5, 200,  900,  50,  90},
    {"FOURTH DOWN",  {-5, -12},      2,  4, 280,  8, 100,  600,   0,  90},
    {"FREEZE",       {0},            1,  2, 520,  7, 900,  120,   0, 100},
    {"REVERSE",      {0},            1,  3, 320,  7, 100,  700, 100, 100},
    {"MICRO CHORUS", {0},            1, 25, 400, 10,  50,  400,   0,  90},
    {"STUTTER",      {0},            1,  0,  90, 11, 140,    0,   0,  90},
    {"SWARM",        {0},            1, 60,  60, 40,  20,  900,   0,  80},
    {"CLOUD",        {-12, 0, 12},   3, 15, 300, 14,  50, 1200,  20,  90},
    {"FIFTH",        {7},            1,  5, 220, 10,  60,  500,   0, 100},
    {"FIFTH + OCT",  {7, 12},        2,  5, 200, 12,  60,  600,   0,  90},
    {"SHIMMER",      {12},           1,  5, 180, 12,  60,  400,   0, 100},
    {"REVERSE OCT",  {12},           1,  4, 260,  9, 100,  600, 100,  90},
    {"MAJOR",        {4, 7, 12},     3,  6, 240, 12,  60,  600,   0,  90},
    {"MINOR",        {3, 7, 12},     3,  6, 240, 12,  60,  600,   0,  90},
    {"SUS",          {5, 7, 12},     3,  6, 240, 12,  60,  600,   0,  90},
    {"MINOR 7",      {3, 10},        2,  8, 260, 10,  60,  700,  20,  90},
    {"NINTH",        {14},           1,  6, 200, 10,  60,  500,   0,  90},
    {"TRITONE",      {6},            1, 10, 300,  8, 100,  700,  30,  85},
    {"OCTAVES",      {-12, 12, 24},  3,  6, 220, 14,  60,  800,   0,  90},
    {"HIGH SHIMMER", {12, 19, 24},   3,  8, 120, 18,  40,  500,   0,  85},
    {"DUST",         {0, 12},        2, 10,  15, 60,  20, 1000,  30,  80},
    {"GLITCH",       {0, 24, -12},   3,  0,  30, 25,  10,  800,  50,  85},
    {"SCATTER",      {0},            1,  0,  50, 30,  10, 1300,  30,  85},
    {"BELLS",        {24, 31},       2,  5,  70,  7,  40,  700,   0,  90},
    {"SPARKLE",      {24, 36},       2, 10,  40, 20,  30,  900,  20,  80},
};

typedef struct {
    uint32_t pos;                                    /* where it reads: line samples Q16 (absolute, wraps) */
    int32_t inc;                                     /* its step a full-rate sample, line samples Q16 (- backwards) */
    uint32_t eph, estep;                             /* the window's phase (Q16 of 0..512 of NY_SINE), its step */
    int32_t g, gl, gr;                               /* its level (Q15) and pan */
    uint8_t key, on;
} ny_grain_t;

static struct {
    ny_grain_t g[GR_MAX];
    uint32_t wc;                                     /* line samples written */
    int32_t acc;                                     /* the pair being averaged into one */
    int32_t fade[GR_KEYS];                           /* each key's layer, Q15 */
    uint32_t spawn[GR_KEYS];                         /* each key's grain clock */
} gr;

static int32_t ny_grain_l[NY_BLOCK], ny_grain_r[NY_BLOCK];

static void grain_init(void)
{
    uint32_t i;
    uint8_t *z = (uint8_t *)&gr;
    for (i = 0; i < sizeof gr; i++)
        z[i] = 0;
    for (i = 0; i < GR_N; i++)
        ny_gline[i] = 0;
}

static uint32_t gr_isqrt(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    while (b) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return r;
}

static void grain_start(uint32_t k)
{
    const ny_cloud_t *c = &NY_CLOUD[k];
    ny_grain_t *g = 0;
    uint32_t i, r = ny_rand(), len, back, need, ov;
    int32_t semi, inc, cents, pan, lvl;
    for (i = 0; i < GR_MAX && !g; i++)
        if (!gr.g[i].on)
            g = &gr.g[i];
    if (!g)
        return;                                      /* all busy: this one is skipped */
    len = c->len_ms * (NY_FS / 1000u);               /* full-rate samples */
    semi = ny_clamp(c->semi[c->nsemi > 1u ? (r & 0xFFu) % c->nsemi : 0u], -36, 36);
    inc = (int32_t)(NY_SEMI_Q16[semi + 36] >> 1);    /* line samples (half rate) a full-rate sample, Q16 */
    cents = c->cents ? (int32_t)((r >> 8) % (2u * c->cents + 1u)) - (int32_t)c->cents : 0;
    inc += ((inc >> 10) * cents * 592) >> 10;        /* (1 cent ~ 592 / 2^20) */
    /* how far back: BACK + JITTER, and for a grain read faster than the line fills, enough not to catch up */
    back = (c->back_ms + (c->jit_ms ? (r >> 4) % (c->jit_ms + 1u) : 0u)) * (NY_FS / 2000u);
    need = inc > 32768 ? (uint32_t)(((inc - 32768) >> 4) * (int32_t)(len >> 4)) >> 8 : 0u;   /* (r - 1) x len / 2 */
    back = back + need + 64u;
    if (back > GR_N - 2048u)
        back = GR_N - 2048u;
    if (((r >> 16) % 100u) < c->rev)
        inc = -inc;
    g->pos = (gr.wc - back) << 16;
    g->inc = inc;
    g->eph = 0;
    g->estep = (512u << 16) / (len ? len : 1u);
    ov = c->rate * c->len_ms / 10u;                  /* how many overlap, x 100 */
    lvl = (int32_t)(c->lvl * 327u * 10u / gr_isqrt(ov > 100u ? ov : 100u));   /* x 1 / sqrt(overlap) */
    g->g = ny_clamp(lvl, 0, 32767);
    pan = (int32_t)((r >> 20) & 0x3FFu) * 22 - 11264;   /* +- 0.69 */
    g->gl = 16384 - (pan >> 1) + 4096;
    g->gr = 16384 + (pan >> 1) + 4096;
    g->key = (uint8_t)k;
    g->on = 1;
}

/* a block: the keys' fades, new grains, the grains into ny_grain_l / r; the drone x (mono) into the line */
static __attribute__((noinline)) void grain_run(const int32_t *bl, const int32_t *br, uint32_t n)
{
    uint32_t keys = ny.gkeys, k, i, any = 0;
    int32_t up = NY_GFADE[ny_clamp(ny.p[P_GIN], 0, 100)], down = NY_GFADE[ny_clamp(ny.p[P_GOUT], 0, 100)];
    int32_t master = ny_level_q15(ny_clamp(ny.p[P_GLVL], 0, 100)), kg[GR_KEYS];
    for (i = 0; i < n; i++) {                        /* the line, at half rate */
        gr.acc += (bl[i] + br[i]) >> 2;
        if (i & 1u) {
            ny_gline[gr.wc & (GR_N - 1u)] = (int16_t)ny_clamp(gr.acc, -32767, 32767);   /* (L + R) / 2 */
            gr.wc++;
            gr.acc = 0;
        }
    }
    for (k = 0; k < GR_KEYS; k++) {
        gr.fade[k] = ny_clamp(gr.fade[k] + ((keys >> k) & 1u ? up : -down), 0, 32767);
        kg[k] = (((gr.fade[k] * gr.fade[k]) >> 15) * (master >> 1)) >> 14;   /* (heard as fade^2) */
        if (gr.fade[k]) {
            uint32_t ph = gr.spawn[k];
            gr.spawn[k] += NY_CLOUD[k].rate * 3115299u;  /* (2^32 x 32 / FS: one a second) */
            if (gr.spawn[k] < ph || !ph)
                grain_start(k);
            if (!gr.spawn[k])
                gr.spawn[k] = 1u;
        } else {
            gr.spawn[k] = 0;
        }
    }
    for (i = 0; i < n; i++)
        ny_grain_l[i] = ny_grain_r[i] = 0;
    for (k = 0; k < GR_MAX; k++) {
        ny_grain_t *g = &gr.g[k];
        int32_t a;
        if (!g->on)
            continue;
        any = 1;
        a = (g->g * (kg[g->key] >> 1)) >> 14;
        for (i = 0; i < n; i++) {
            uint32_t i0 = (g->pos >> 16) & (GR_N - 1u), ei = g->eph >> 16;
            int32_t s0 = ny_gline[i0], s1 = ny_gline[(i0 + 1u) & (GR_N - 1u)], x, e;
            if (ei >= 512u) {                        /* the window's end */
                g->on = 0;
                break;
            }
            x = s0 + (((s1 - s0) * (int32_t)((g->pos >> 1) & 0x7FFFu)) >> 15);
            e = NY_SINE[ei];
            e = (e * e) >> 15;
            x = (((x * e) >> 15) * a) >> 15;
            ny_grain_l[i] += (x * g->gl) >> 13;      /* (x 4: a layer about as loud as the drone) */
            ny_grain_r[i] += (x * g->gr) >> 13;
            g->pos += (uint32_t)g->inc;
            g->eph += g->estep;
        }
    }
    (void)any;
}
