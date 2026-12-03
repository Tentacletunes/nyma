/* NYMA moods: a simple 3D-looking line animation for each preset, drawn between the top and bottom bars. They move
 * slowly and breathe with the sound (lvl: 256 = quiet .. ~420 = loud). Integer only; NY_SINE for the angles
 * (1024 = a full turn). Each scene draws into rows y0..y1-1 of the frame, already cleared. */

static inline int32_t sc_sin(int32_t a) { return NY_SINE[a & 1023]; }          /* Q15 */
static inline int32_t sc_cos(int32_t a) { return NY_SINE[(a + 256) & 1023]; }
static uint32_t sc_hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}

enum { S_WAVES, S_DUNES, S_AURORA, S_RIDGE, S_ARCH, S_RAIN, S_FOG, S_GALAXY, S_BARS, S_HOUSE, S_VOLCANO,
       S_MOON, S_STORM, S_RINGS, S_SONAR, S_DREAM, S_VOID, S_RAYS, S_BLANK };
typedef struct {
    uint8_t kind;
    uint16_t c1, c2;              /* the main colour, the second (depth, sparks, the sun) */
    uint8_t amp, speed, freq;     /* waves: height, how fast, how many crests (x 1/8) */
} sc_t;

#define SC(k, r1, g1, b1, r2, g2, b2, a, s, f) {k, RGB(r1, g1, b1), RGB(r2, g2, b2), a, s, f}
static const sc_t SCENES[21] = {
    SC(S_WAVES,   0xC8, 0xE8, 0xFF, 0x70, 0xA8, 0xE0, 16, 10, 12),   /* ARCTIC SPRING: icy waves */
    SC(S_RAYS,    0x30, 0xC8, 0xD8, 0x10, 0x60, 0x90, 18,  6, 10),   /* DEEP OCEAN: light rays over teal water */
    SC(S_DUNES,   0xF2, 0x9A, 0x3C, 0xFF, 0xC8, 0x70, 14,  5,  6),   /* DESERT HEAT */
    SC(S_AURORA,  0x40, 0xF0, 0x9C, 0x9C, 0x60, 0xF0, 10,  7,  9),   /* NORTHERN LIGHTS */
    SC(S_RIDGE,   0xF0, 0x70, 0x20, 0xFF, 0xC0, 0x50, 0,   9,  0),   /* IRON FOUNDRY: jagged ridges, sparks up */
    SC(S_ARCH,    0xF0, 0xC0, 0x78, 0x90, 0x70, 0x48, 0,   5,  0),   /* MONASTERY: a tunnel of arches */
    SC(S_RAIN,    0x60, 0xE0, 0x70, 0xA0, 0xF0, 0xB0, 12,  8,  9),   /* RAIN FOREST */
    SC(S_FOG,     0x90, 0xA8, 0xC0, 0xFF, 0xE8, 0xB0, 12,  4,  8),   /* FOG HARBOR: a lighthouse beam */
    SC(S_GALAXY,  0xFF, 0xA8, 0x60, 0xB0, 0x70, 0xFF, 0,   6,  0),   /* COSMIC DUST */
    SC(S_BARS,    0xD0, 0xF0, 0xFF, 0x50, 0x90, 0xFF, 0,  10,  0),   /* BROKEN RADIO */
    SC(S_RIDGE,   0xB8, 0xDC, 0xFF, 0xFF, 0xFF, 0xFF, 1,   3,  0),   /* GLACIER: snowy peaks (amp 1: snow down) */
    SC(S_DUNES,   0xFF, 0x90, 0x40, 0xFF, 0xD0, 0x60, 12,  4,  5),   /* SUNRISE (a sun) */
    SC(S_HOUSE,   0x98, 0xA8, 0xC8, 0xFF, 0xC0, 0x50, 16,  6, 10),   /* HAUNTED HOUSE */
    SC(S_VOLCANO, 0xFF, 0x50, 0x18, 0xFF, 0xB0, 0x40, 0,   8,  0),   /* VOLCANO */
    SC(S_MOON,    0xC0, 0xC8, 0xD8, 0xF0, 0xF0, 0xF8, 12,  5, 10),   /* MOONLIGHT */
    SC(S_STORM,   0x80, 0xA0, 0xE0, 0xE8, 0xF0, 0xFF, 26, 14, 11),   /* STORM */
    SC(S_RINGS,   0xFF, 0xC0, 0x60, 0xFF, 0xE0, 0xA0, 0,   6,  0),   /* TEMPLE BELLS */
    SC(S_SONAR,   0x30, 0xE0, 0xE0, 0x20, 0x80, 0x90, 0,   7,  0),   /* SUBMARINE */
    SC(S_DREAM,   0xF0, 0x60, 0xD0, 0x60, 0x80, 0xFF, 20,  8, 10),   /* DREAM MACHINE */
    SC(S_VOID,    0xD8, 0xD8, 0xE8, 0x80, 0x70, 0xB0, 0,   4,  0),   /* VOID: a black hole */
    SC(S_BLANK,   0xD0, 0xD0, 0xD0, 0x78, 0x78, 0x78, 10,  6, 10),   /* BLANK: four plain lines, one a voice */
};

/* what the sound is doing, for the moods (ui.c sets it each frame; neutral for the intro) */
static struct {
    int32_t vlvl[4];              /* each voice's level, 0..256 (its wave rows' height) */
    int32_t vbr[4];               /* each voice's brightness from level and TONE, 256 = as drawn */
    int32_t freqk[4];             /* crests from PITCH, 256 = as drawn */
    uint8_t shape[4];             /* each voice's WAVE: its rows' shape */
    int32_t wob[4];               /* CROSS FM: ripple, 0..256 */
    int32_t jag, jq;              /* DRIVE: jagged by, stepped into (px) */
    int32_t dust, ntype, nmot;    /* NOISE: level, type, motion */
    int32_t echo, echo_dt;        /* DELAY: mix 0..100, time (ms) */
} vis = {{256, 256, 256, 256}, {256, 256, 256, 256}, {256, 256, 256, 256}, {0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 0, 0, 0, 0};

static uint16_t sc_mix(uint16_t a, uint16_t b, int32_t k)   /* k 0..256: a -> b */
{
    int32_t ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    return (uint16_t)((ar + (((br - ar) * k) >> 8)) << 11 | (ag + (((bg - ag) * k) >> 8)) << 5 | (ab + (((bb - ab) * k) >> 8)));
}

/* N wave lines in perspective, from the horizon hz (far, dim) down to y1 (near, bright) */
static void sc_waves(const sc_t *s, int32_t hz, int32_t y1, int32_t t, int32_t lvl, int32_t n, int32_t ampk,
                     uint16_t cfar, uint16_t cnear, int32_t cyc)
{
    int32_t j, i, pass;
    for (j = 0; j < n; j++) {
        int32_t v = j & 3;                                     /* each row is a voice's */
        int32_t z = j * 256 / (n - 1);                         /* 0 far .. 256 near */
        int32_t base = hz + (((y1 - 8 - hz) * ((z * z) >> 8)) >> 8);
        int32_t amp = ((4 + ((s->amp * z) >> 8)) * lvl * ampk) >> 16;
        int32_t fq = s->freq * vis.freqk[v] >> 8, al = ((3 + ((z * 12) >> 8)) * vis.vbr[v]) >> 8;
        uint16_t c = cyc >= 0 ? sc_mix(cfar, cnear, (sc_sin(t / 8 + j * 60 + cyc) + 32768) >> 8) : sc_mix(cfar, cnear, z);
        amp = amp * (80 + vis.vlvl[v] * 13 / 10) / 256;        /* ~1 at 60 %; a silent voice: a low, flat row */
        for (pass = 0; pass < (vis.echo ? 2 : 1); pass++) {    /* DELAY: a ghost, its time behind */
            int32_t tt = pass ? t - vis.echo_dt * 3 : t, px = 0, py = 0, a = pass ? al * vis.echo / 160 : al;
            for (i = 0; i <= 40; i++) {
                int32_t x = i * 6, a1 = i * fq * 3 + tt * s->speed / 64 + j * 47, a2 = i * fq * 5 - tt * s->speed / 90 + j * 91;
                int32_t sh = ny_clamp(ny_osc(vis.shape[v], (uint32_t)a1 << 22, 1u, 1u), -32767, 32767);
                int32_t w = (sc_sin(i * 41 + tt / 3 + j * 13) * vis.wob[v]) >> 8;   /* CROSS FM: a ripple */
                int32_t y = base - ((((sh * 5 + sc_sin(a2) * 3 + w * 4) >> 3) * amp) >> 15) + pass * 3;
                if (vis.jag)                                   /* DRIVE: broken lines */
                    y += (((int32_t)(sc_hash((uint32_t)(i * 131 + j * 7 + tt / 70)) & 31u) - 16) * vis.jag) >> 7;
                if (vis.jq > 1)
                    y = y / vis.jq * vis.jq;
                if (i)
                    gfx_aline(px, py, x, y, c, (uint32_t)ny_clamp(a, 0, 15));
                px = x;
                py = y;
            }
        }
    }
}

/* particles: n points drifting up (dir -1) or down (+1), flickering */
static void sc_particles(int32_t y0, int32_t y1, int32_t t, int32_t n, int32_t dir, uint16_t c, uint32_t seed, int32_t x0, int32_t xw)
{
    int32_t i, h = y1 - y0;
    for (i = 0; i < n; i++) {
        uint32_t r = sc_hash((uint32_t)i * 7919u + seed);
        int32_t v = 10 + (int32_t)(r & 31), x = x0 + (int32_t)((r >> 8) % (uint32_t)xw);
        int32_t y = (int32_t)((r >> 16) % (uint32_t)h) + dir * (t * v / 400);
        y = y0 + ((y % h) + h) % h;
        x += (sc_sin(t / 3 + i * 97) * 3) >> 15;
        gfx_pix(x, y, c, 6u + ((r >> 4) & 7u));
        if ((r & 3u) == 0u)
            gfx_pix(x, y + dir, c, 4u);
    }
}

/* a ridge of peaks (control points every step px, heights from a hash), scrolled by off */
static void sc_ridge(int32_t base, int32_t height, int32_t step, int32_t off, uint32_t seed, uint16_t c, uint32_t a, int32_t jag)
{
    int32_t x, px = 0, py = 0;
    for (x = -step; x <= 240 + step; x += 4) {
        int32_t wx = x + off, k = wx >= 0 ? wx / step : (wx - step + 1) / step, fr = wx - k * step;
        int32_t h0 = (int32_t)(sc_hash((uint32_t)k + seed) % 1000u), h1 = (int32_t)(sc_hash((uint32_t)k + 1u + seed) % 1000u);
        int32_t h = h0 + ((h1 - h0) * fr) / step, y;
        if (jag)
            h += (int32_t)(sc_hash((uint32_t)wx / 8u + seed * 3u) % 80u) - 40;
        y = base - (height * h) / 1000;
        if (x > -step)
            gfx_aline(px, py, x, y, c, a);
        px = x;
        py = y;
    }
}

/* NOISE in the picture: dust, a behaviour for each type */
static void sc_dust(const sc_t *s, int32_t y0, int32_t y1, int32_t t)
{
    int32_t i, n = vis.dust * 7 / 10, h = y1 - y0;
    uint16_t c = sc_mix(s->c1, RGB(0xFF, 0xFF, 0xFF), 120);
    for (i = 0; i < n; i++) {
        uint32_t r = sc_hash((uint32_t)i * 977u + 5u), x = r % 240u;
        int32_t y = y0 + (int32_t)((r >> 9) % (uint32_t)h), sp = 8 + (int32_t)((r >> 20) & 15) + vis.nmot / 4;
        switch (vis.ntype) {
        case N_WHITE: {                                       /* twinkling at random */
            uint32_t q = sc_hash((uint32_t)i + (uint32_t)(t / 50) * 131u);
            gfx_pix((int32_t)(q % 240u), y0 + (int32_t)((q >> 9) % (uint32_t)h), c, 5u + (q >> 28));
            break;
        }
        case N_PINK:                                          /* drifting */
            gfx_pix(((int32_t)x + t * sp / 900) % 240, y, c, 6u);
            break;
        case N_BROWN:                                         /* slow, heavy, sinking */
            y = y0 + (y - y0 + t * sp / 1500) % h;
            gfx_pix((int32_t)x, y, c, 6u); gfx_pix((int32_t)x + 1, y, c, 5u); gfx_pix((int32_t)x, y + 1, c, 4u);
            break;
        case N_WIND: {                                        /* streaks blowing across */
            int32_t xx = ((int32_t)x + t * sp / 120) % 280 - 20, len = 6 + (int32_t)((r >> 4) & 15);
            gfx_aline(xx, y, xx + len, y + ((sc_sin(t / 7 + i * 50) * 2) >> 15), c, 5u);
            break;
        }
        case N_CRACKLE:                                       /* sparks, here and there */
            if (((r >> 3) + (uint32_t)t / 40u) % 23u == 0u) {
                gfx_pix((int32_t)x, y, c, 15u); gfx_pix((int32_t)x + 1, y, c, 9u); gfx_pix((int32_t)x - 1, y, c, 9u);
                gfx_pix((int32_t)x, y + 1, c, 9u); gfx_pix((int32_t)x, y - 1, c, 9u);
            }
            break;
        default: {                                            /* DIGITAL: blocks on a grid, flickering */
            uint32_t q = sc_hash((uint32_t)i * 31u + (uint32_t)(t / 90));
            if (q & 1u) {
                int32_t bx = (int32_t)(x & ~7u), by = y0 + ((y - y0) & ~7);
                gfx_aline(bx, by, bx + 3, by, c, 9u); gfx_aline(bx, by + 1, bx + 3, by + 1, c, 9u);
            }
            break;
        }
        }
    }
}

/* the keys' grain layers: sparks while each sounds; up for intervals up, down for down, sideways when reversed,
 * swirling in place for the textures */
static void sc_grains(int32_t y0, int32_t y1, int32_t t)
{
    uint32_t k;
    int32_t h = y1 - y0;
    for (k = 0; k < GR_KEYS; k++) {
        const ny_cloud_t *c = &NY_CLOUD[k];
        int32_t f = gr.fade[k], n, i, semi = 0;
        uint16_t col;
        if (!f)
            continue;
        for (i = 0; i < c->nsemi; i++)
            semi += c->semi[i];
        semi /= c->nsemi;
        col = sc_mix(RGB(0xF2, 0xB2, 0x5C), RGB(0xFF, 0xFF, 0xFF), ny_clamp(128 + semi * 8, 0, 256));
        n = 3 + ((f * 12) >> 15);
        for (i = 0; i < n; i++) {
            uint32_t r = sc_hash(k * 1000u + (uint32_t)i);
            int32_t x = (int32_t)(r % 240u), y = y0 + (int32_t)((r >> 9) % (uint32_t)h), v = 20 + (int32_t)((r >> 20) & 31);
            uint32_t a = (uint32_t)(f >> 11);
            if (c->rev >= 50)                                /* reversed: sideways */
                x = ((x - t * v / 200) % 240 + 240) % 240;
            else if (semi > 0)                               /* up */
                y = y0 + ((y - y0 - t * v * semi / 2400) % h + h) % h;
            else if (semi < 0)                               /* down */
                y = y0 + ((y - y0 - t * v * semi / 2400) % h + h) % h;
            else {                                           /* in place, swirling */
                int32_t ang = t * v / 60 + (int32_t)(r & 1023);
                x += (sc_cos(ang) * (6 + (int32_t)(r & 7))) >> 15;
                y += (sc_sin(ang) * (4 + (int32_t)((r >> 3) & 7))) >> 15;
            }
            gfx_pix(x, y, col, a);
            gfx_pix(x + 1, y, col, a / 2u); gfx_pix(x - 1, y, col, a / 2u);
            gfx_pix(x, y + 1, col, a / 2u); gfx_pix(x, y - 1, col, a / 2u);
        }
    }
}

static void scene_draw(uint32_t preset, int32_t y0, int32_t y1, int32_t t, int32_t lvl)
{
    const sc_t *s = &SCENES[preset < 21u ? preset : 0u];
    int32_t hz = y0 + (y1 - y0) * 38 / 100, i, k;
    gfx_clip_lo = y0;
    gfx_clip_hi = y1;
    switch (s->kind) {
    case S_WAVES:
        sc_waves(s, hz, y1, t, lvl, 14, 256, s->c2, s->c1, -1);
        sc_particles(y0, hz + 20, t, 18, 1, s->c1, 11u, 0, 240);   /* (a few ice crystals) */
        break;
    case S_BLANK:                                                    /* four lines, one a voice: level, pitch, wave, tone */
        sc_waves(s, y0 + (y1 - y0) * 30 / 100, y1 - 6, t, lvl, 4, 200, s->c2, s->c1, -1);
        break;
    case S_RAYS:
        for (i = 0; i < 9; i++) {                                    /* light from above, swaying */
            int32_t x = 30 + i * 24 + ((sc_sin(t / 9 + i * 120) * 10) >> 15);
            gfx_aline(x, y0, x - 30 + i * 6, hz + 30, s->c2, 3u + (uint32_t)((sc_sin(t / 5 + i * 200) + 32768) >> 14));
        }
        sc_waves(s, hz, y1, t, lvl, 12, 256, s->c2, s->c1, -1);
        break;
    case S_DUNES:
        if (s->freq == 5) {                                          /* SUNRISE: the sun on the horizon */
            int32_t r = 26, cy = hz + 6 - ((sc_sin(t / 40) * 4) >> 15);
            for (k = -r; k <= r; k += 2) {
                int32_t w = 0;
                while ((w + 1) * (w + 1) + k * k <= r * r)
                    w++;
                gfx_aline(120 - w, cy + k, 120 + w, cy + k, s->c2, (uint32_t)(11 - (k + r) / 8));
            }
        }
        sc_waves(s, hz + 10, y1, t, lvl, 13, 220, s->c2, s->c1, -1);
        sc_particles(y0, y1, t, 22, -1, s->c2, 5u, 0, 240);
        break;
    case S_AURORA:
        for (i = 0; i < 60; i++) {                                   /* the curtains */
            int32_t x = i * 4, top = y0 + 14 + ((sc_sin(i * 9 + t / 11) * 16 + sc_sin(i * 23 - t / 7) * 8) >> 15);
            int32_t len = 34 + (((sc_sin(i * 13 - t / 9) + 32768) * 38) >> 16) + ((lvl - 256) >> 3);
            gfx_aline(x, top, x, top + len / 3, s->c2, 4u);
            gfx_aline(x, top + len / 3, x, top + len, s->c1, 4u + (uint32_t)((sc_sin(i * 31 + t / 4) + 32768) >> 14));
        }
        sc_waves(s, hz + 30, y1, t, lvl, 8, 180, RGB(0x10, 0x50, 0x48), s->c1, -1);
        break;
    case S_RIDGE: {
        int32_t snow = s->amp == 1;
        for (k = 0; k < 4; k++) {                                    /* far .. near, parallax */
            int32_t base = hz + 10 + k * 22, off = (t * s->speed * (k + 1)) / 600;
            sc_ridge(base, 34 + k * 10, 34 - k * 4, off, (uint32_t)(k * 131 + 7), sc_mix(s->c1, s->c2, k * 40),
                     (uint32_t)(5 + k * 3), !snow);
            sc_ridge(base + 4, 30 + k * 10, 34 - k * 4, off, (uint32_t)(k * 131 + 7), sc_mix(s->c1, 0, 160), 3u, !snow);
        }
        sc_particles(y0, y1, t, snow ? 50 : 40, snow ? 1 : -1, s->c2, 21u, 0, 240);
        break;
    }
    case S_ARCH:
        for (k = 0; k < 8; k++) {                                    /* arches coming towards you */
            int32_t ph = ((t * s->speed / 40) + k * 128) & 1023, sc = 8 + ((ph * ph) >> 12);   /* 8 .. 264 */
            int32_t w = sc * 9 / 10, h = sc * 13 / 10, cx = 120, by = hz + 34 + sc / 6;
            uint32_t a = (uint32_t)(ph < 800 ? 2 + ph / 70 : 2 + (1023 - ph) / 20);
            gfx_aline(cx - w / 2, by, cx - w / 2, by - h + w / 2, s->c1, a);
            gfx_aline(cx + w / 2, by, cx + w / 2, by - h + w / 2, s->c1, a);
            gfx_ellipse(cx, by - h + w / 2, w / 2, w / 2, 0, 16, s->c1, a);
        }
        for (k = 0; k < 5; k++)                                      /* the floor */
            gfx_aline(0, hz + 40 + k * k * 4, 240, hz + 40 + k * k * 4, s->c2, (uint32_t)(2 + k));
        break;
    case S_RAIN:
    case S_STORM:
        if (s->kind == S_STORM) {                                    /* lightning, now and then */
            uint32_t slot = (uint32_t)t / 2600u, r = sc_hash(slot * 31u + 3u);
            if ((r & 3u) != 0u && (uint32_t)t % 2600u < 160u) {
                int32_t x = 40 + (int32_t)(r % 160u), y = y0;
                for (k = 0; k < 9; k++) {
                    int32_t nx = x + (int32_t)(sc_hash(r + (uint32_t)k) % 31u) - 15, ny = y + (hz + 20 - y0) / 9;
                    gfx_aline(x, y, nx, ny, s->c2, 15u);
                    gfx_aline(x + 1, y, nx + 1, ny, s->c1, 8u);
                    x = nx;
                    y = ny;
                }
            }
        }
        sc_waves(s, hz + 12, y1, t, lvl, 11, 256, s->c2, s->c1, -1);
        for (i = 0; i < 70; i++) {                                   /* rain */
            uint32_t r = sc_hash((uint32_t)i * 2654435761u);
            int32_t x = (int32_t)(r % 250u), v = 60 + (int32_t)((r >> 10) & 63), hgt = y1 - y0;
            int32_t y = y0 + ((int32_t)((r >> 16) % (uint32_t)hgt) + t * v / 100) % hgt;
            gfx_aline(x, y, x - 2, y + 7, s->kind == S_STORM ? s->c1 : s->c2, 5u);
        }
        break;
    case S_FOG: {
        int32_t lx = 190, ly = hz - 14, ang = (t / 6) & 1023, dx = sc_cos(ang), dy = sc_sin(ang);
        gfx_aline(lx - 4, hz + 22, lx - 2, ly, s->c1, 9u);           /* the lighthouse */
        gfx_aline(lx + 4, hz + 22, lx + 2, ly, s->c1, 9u);
        gfx_fill(lx - 2, ly - 3, 5, 4, s->c2);
        if (dx < 0)                                                  /* the beam, towards you when it sweeps left */
            for (k = -3; k <= 3; k++)
                gfx_aline(lx, ly - 1, lx + ((dx * 200) >> 15), ly - 1 + ((dy * 30) >> 15) + k * 4, s->c2,
                          (uint32_t)(6 - (k < 0 ? -k : k)));
        sc_waves(s, hz + 14, y1, t, lvl, 12, 220, RGB(0x30, 0x38, 0x48), s->c1, -1);
        for (i = 0; i < 6; i++)                                      /* drifting fog */
            gfx_aline(0, hz + 6 + i * 8 + ((sc_sin(t / 13 + i * 150) * 4) >> 15), 240,
                      hz + 10 + i * 8 + ((sc_sin(t / 17 + i * 90) * 4) >> 15), s->c1, 2u);
        break;
    }
    case S_GALAXY:
    case S_VOID: {
        int32_t cx = 120, cy = (y0 + y1) / 2, rot = t * s->speed / 30;
        for (i = 0; i < 240; i++) {                                  /* two arms of stars on a tilted disc */
            uint32_t r = sc_hash((uint32_t)i + 99u);
            int32_t rad = 4 + i * 74 / 240 + (int32_t)(r & 7), arm = (i & 1) * 512;
            int32_t a = arm + rad * 10 + rot + (int32_t)((r >> 8) & 63);
            int32_t x = cx + ((sc_cos(a) * rad * 16 / 10) >> 15), y = cy + ((sc_sin(a) * rad * 6 / 10) >> 15);
            uint32_t al = (uint32_t)(15 - rad / 8);
            if (s->kind == S_VOID && rad < 20)
                continue;
            gfx_pix(x, y, i & 3 ? s->c1 : s->c2, al);
            if (s->kind == S_GALAXY) {
                gfx_pix(x + 1, y, i & 3 ? s->c1 : s->c2, al / 2u);
                gfx_pix(x, y + 1, i & 3 ? s->c1 : s->c2, al / 3u);
            }
        }
        if (s->kind == S_GALAXY)                                     /* the bright core */
            for (k = 0; k < 4; k++)
                gfx_ellipse(cx, cy, 4 + k * 3, 2 + k, 0, 32, s->c1, (uint32_t)(14 - k * 3));
        if (s->kind == S_VOID) {                                     /* the event horizon: a bright ring, a black core */
            int32_t rr = 26 + ((lvl - 256) >> 4);
            for (k = 0; k < 3; k++)
                gfx_ellipse(cx, cy, rr * 16 / 10 + k * 3, rr / 2 + k, 0, 32, s->c1, (uint32_t)(12 - k * 4));
            gfx_ellipse(cx, cy, rr, rr, 0, 32, s->c2, 6u);
        }
        break;
    }
    case S_BARS: {                                                   /* the output as bars, glitching */
        uint32_t w = ny_scope_w;
        int32_t cy = (y0 + y1) / 2, glitch = (sc_hash((uint32_t)t / 180u) & 7u) == 0u;
        for (i = 0; i < 60; i++) {
            int32_t v = ny_scope[(w - 400u + (uint32_t)i * 6u) & (NY_SCOPE_N - 1u)], x = i * 4 + 2, hgt;
            v = v < 0 ? -v : v;
            hgt = 3 + ((v * (y1 - y0) / 2) >> 13) + (int32_t)(sc_hash((uint32_t)(i + t / 90)) % 9u);
            if (hgt > (y1 - y0) / 2 - 2)
                hgt = (y1 - y0) / 2 - 2;
            if (glitch)
                x += (int32_t)(sc_hash((uint32_t)i + (uint32_t)t) % 13u) - 6;
            gfx_aline(x, cy - hgt, x, cy + hgt, i % 7 == 3 ? s->c2 : s->c1, 6u + (uint32_t)(hgt > 30 ? 6 : hgt / 5));
        }
        gfx_aline(0, cy, 240, cy, s->c2, 5u);
        break;
    }
    case S_HOUSE: {
        int32_t hx = 150, hy = hz + 4;                               /* a house on the hill, a lit window */
        static const int8_t P[] = {-18, 0, -18, -16, 0, -30, 18, -16, 18, 0, -18, 0};
        for (k = 0; k + 3 < (int32_t)sizeof P; k += 2)
            gfx_aline(hx + P[k], hy + P[k + 1], hx + P[k + 2], hy + P[k + 3], s->c1, 11u);
        if ((sc_hash((uint32_t)t / 230u) & 15u) != 0u)
            gfx_fill(hx - 4, hy - 12, 7, 6, s->c2);
        sc_waves(s, hz + 10, y1, t, lvl, 12, 256, RGB(0x28, 0x30, 0x40), s->c1, -1);
        break;
    }
    case S_VOLCANO: {
        int32_t cx = 120, top = y0 + 50, base = y1 - 30;             /* the cone, lava down its sides, sparks */
        gfx_aline(cx - 16, top, cx - 110, base, s->c1, 12u);
        gfx_aline(cx + 16, top, cx + 110, base, s->c1, 12u);
        gfx_ellipse(cx, top, 16, 4, 0, 32, s->c2, 10u);
        for (k = 0; k < 5; k++) {
            int32_t ph = (t / 7 + k * 200) % 1000, len = ph * (base - top) / 1000, dx = (k - 2) * 14;
            gfx_aline(cx + dx / 3, top + 2, cx + dx / 3 + dx * len / (base - top), top + len, s->c2, 9u);
        }
        sc_ridge(base + 6, 20, 30, t / 50, 77u, RGB(0x70, 0x28, 0x10), 6u, 1);
        sc_particles(y0, top, t, 40, -1, s->c2, 33u, cx - 30, 60);
        break;
    }
    case S_MOON:
        gfx_ellipse(176, y0 + 34, 18, 18, 0, 32, s->c2, 12u);        /* the moon and its reflection */
        for (k = -14; k <= 14; k += 3)
            gfx_aline(176 - 13 + (k * k) / 30, y0 + 34 + k, 176 + 13 - (k * k) / 30, y0 + 34 + k, s->c1, 4u);
        sc_waves(s, hz + 16, y1, t, lvl, 12, 220, RGB(0x30, 0x34, 0x48), s->c1, -1);
        for (k = 0; k < 10; k++)
            gfx_aline(176 - 8 + ((sc_sin(t / 5 + k * 99) * 6) >> 15), hz + 24 + k * 7, 176 + 8 + ((sc_sin(t / 4 + k * 77) * 6) >> 15),
                      hz + 24 + k * 7, s->c2, (uint32_t)(9 - k / 2));
        break;
    case S_RINGS:
    case S_SONAR: {
        int32_t cx = 120, cy = s->kind == S_RINGS ? hz + 40 : hz + 30, rmax = 130;
        if (s->kind == S_SONAR) {                                    /* a dotted floor, a beam */
            for (k = 0; k < 8; k++)
                for (i = 0; i < 30; i++)
                    gfx_pix(i * 8 + (k & 1) * 4, hz + 6 + k * k * 2, s->c2, (uint32_t)(3 + k));
            gfx_aline(cx, y0 + 8, cx, cy, s->c1, 6u);
        } else {                                                     /* bells along the horizon */
            for (k = 0; k < 5; k++) {
                int32_t bx = 40 + k * 40, s2 = k == 2 ? 14 : 8, by = hz + (k == 2 ? 10 : 0);
                gfx_ellipse(bx, by - s2, s2 / 2, s2 / 2, 0, 16, s->c1, 9u);
                gfx_aline(bx - s2 / 2, by - s2, bx - s2 * 7 / 10, by, s->c1, 9u);
                gfx_aline(bx + s2 / 2, by - s2, bx + s2 * 7 / 10, by, s->c1, 9u);
                gfx_aline(bx - s2 * 7 / 10, by, bx + s2 * 7 / 10, by, s->c2, 9u);
            }
        }
        for (k = 0; k < 6; k++) {                                    /* the rings, spreading */
            int32_t r = ((t * s->speed / 40) + k * rmax / 6) % rmax;
            gfx_ellipse(cx, cy, r, r * 3 / 10, 0, 32, s->c1, (uint32_t)(13 - r * 12 / rmax));
        }
        break;
    }
    case S_DREAM:
        sc_waves(s, hz, y1, t, lvl, 14, 256, s->c2, s->c1, 0);       /* colours cycling through the lines */
        break;
    }
    if (vis.dust)
        sc_dust(s, y0, y1, t);
    sc_grains(y0, y1, t);
    gfx_clip_lo = 0;
    gfx_clip_hi = (int32_t)H;
}

/* the intro: a field of glowing wave lines sweeping towards you, N Y M A fading in, a progress line */
static void scene_intro(int32_t t, const char *build)
{
    static const sc_t S = SC(S_WAVES, 0xF2, 0xA0, 0x4C, 0x60, 0x30, 0x10, 30, 14, 9);
    int32_t k, x, a;
    gfx_fill(0, 0, 240, 240, RGB(0x05, 0x05, 0x07));
    gfx_clip_lo = 0;
    gfx_clip_hi = 240;
    a = t < 900 ? t * 256 / 900 : 256;                                   /* the waves rise */
    sc_waves(&S, 150 + (900 - (t < 900 ? t : 900)) / 10, 238, t, 160 + a / 2, 12, 256, RGB(0x30, 0x18, 0x08),
             sc_mix(RGB(0x30, 0x18, 0x08), S.c1, a), -1);
    for (k = 0; k < 14; k++)                                             /* and their glow, faint, behind the title */
        gfx_aline(0, 60 + k * 6 + ((sc_sin(t / 4 + k * 70) * 8) >> 15), 240, 64 + k * 6 + ((sc_sin(t / 5 + k * 50) * 10) >> 15),
                  RGB(0x60, 0x34, 0x14), (uint32_t)(a * 3 / 256));
    if (t > 800) {                                                       /* N Y M A, a letter at a time */
        static const char *L = "NYMA";
        int32_t w = gfx_text_w(&F_LOGO, "NYMA") - 16;
        x = (240 - w) / 2;
        for (k = 0; k < 4; k++) {
            char ch[2] = {L[k], 0};
            int32_t f = (t - 800 - k * 180) * 15 / 500;
            uint16_t c = RGB(0xF6, 0xF2, 0xEC);
            if (f > 0) {
                gfx_fill(x - 2, 68, gfx_text_w(&F_LOGO, ch) - 12, 48, RGB(0x05, 0x05, 0x07));   /* (no glow through it) */
                gfx_text(x, 70, &F_LOGO, ch, f >= 15 ? c : sc_mix(RGB(0x05, 0x05, 0x07), c, f * 17));
            }
            x += gfx_text_w(&F_LOGO, ch);
        }
    }
    if (t > 1500) {
        static const char *SUB = "FOUR VOICE DRONE SYNTHESIZER";
        int32_t f = (t - 1500) * 256 / 500;
        gfx_fill(0, 124, 240, 18, RGB(0x05, 0x05, 0x07));
        gfx_text((240 - gfx_text_w(&F_LABEL, SUB)) / 2, 127, &F_LABEL, SUB,
                 sc_mix(RGB(0x05, 0x05, 0x07), RGB(0xC8, 0xA8, 0x80), f > 256 ? 256 : f));
    }
    if (t > 1200) {                                                      /* the progress line */
        int32_t p = (t - 1200) * 80 / 1300;
        gfx_fill(80, 148, 80, 2, RGB(0x30, 0x2C, 0x28));
        gfx_fill(80, 148, p > 80 ? 80 : p, 2, RGB(0xF2, 0xB2, 0x5C));
    }
    gfx_text((240 - gfx_text_w(&F_LABEL, build)) / 2, 222, &F_LABEL, build, RGB(0x50, 0x48, 0x40));
}
