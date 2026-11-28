/* NYMA user interface: six voice pages and five effect pages of four values each, on K1..K4. One value large,
 * four small, the output's waveform dim behind them. Big type, few things on screen, one accent colour.
 *
 * Controls (matrix ids from felucca-bsp fm1_input.h):
 *   K1..K4      the page's four values (voice 1..4; NOISE: type, level, tone, motion)
 *               CROSS FM: K1 voice 2 modulates voice 1, K2 3 > 2, K3 4 > 3, K4 1 > 4
 *   ALGORITHM   ALL: the page's four values together (WAVE: all four to the same wave)
 *   SELECT      turns all the pages    HOME   the next voice page, round (from an FX page: back)
 *   FX          the effects: REVERB -> DELAY -> DRIVE -> FX CHAIN -> GRAINS, round (from a voice page: the last one)
 *               FX CHAIN: K1 the order; K2 K3 K4 the mix of the 1st, 2nd, 3rd effect in it
 *   PLAY        the drone on / off (fades in 0.5 s, out 1.5 s)
 *   PRESETS     the 20 presets, loaded as they come (MIDI program change too); EDITED once a value moves
 *   GLO         performance mode: the last touched value, huge
 *   MASTER pot  output level
 *   KEYS        each a granular layer (dsp/nyma_grain.c): held (or, KEYS LATCH, tapped on and off) it fades in, let
 *               go it fades out; lit while it sounds. MIDI notes F3..G5 play them too.
 *   OCT-/OCT+ and the other buttons do nothing yet. OCT- + OCT+ held at
 *   power-on: update mode; REC held at power-on: the boot log. */

/* ------------------------------------------------------------- palette --- */
#define C_BG RGB(0x12, 0x10, 0x0E)
#define C_INK RGB(0xF6, 0xF2, 0xEC)
#define C_DIM RGB(0x94, 0x8C, 0x82)
#define C_RULE RGB(0x3E, 0x38, 0x32)
#define C_ACC RGB(0xF2, 0xB2, 0x5C)       /* amber: the one accent */

#define MX 14                             /* side margin */

/* ------------------------------------------------------------- pages --- */
enum { PG_LEVEL, PG_TONE, PG_PITCH, PG_WAVE, PG_FM, PG_NOISE,      /* the voice pages (HOME) */
       PG_REVERB, PG_DELAY, PG_DRIVE, PG_CHAIN, PG_GRAINS, PG_COUNT };   /* the effects (FX) */
#define PG_NVOICE PG_REVERB
#define PG_IS_FX(p) ((p) >= PG_NVOICE)
typedef struct {
    const char *tag;                      /* the page's name, top right */
    int8_t slot[4];                       /* K1 K2 K3 K4 -> parameter */
    uint8_t voices;                       /* 1: the four slots are the voices (ALGORITHM moves them all) */
} page_t;
static const page_t PAGES[PG_COUNT] = {
    [PG_LEVEL] = {"LEVEL", {P_LVL1, P_LVL2, P_LVL3, P_LVL4}, 1},
    [PG_TONE] = {"TONE", {P_TONE1, P_TONE2, P_TONE3, P_TONE4}, 1},
    [PG_PITCH] = {"PITCH", {P_PIT1, P_PIT2, P_PIT3, P_PIT4}, 1},
    [PG_WAVE] = {"WAVE", {P_WAV1, P_WAV2, P_WAV3, P_WAV4}, 1},
    [PG_FM] = {"CROSS FM", {P_FM1, P_FM2, P_FM3, P_FM4}, 1},
    [PG_NOISE] = {"NOISE", {P_NTYPE, P_NLVL, P_NTONE, P_NMOT}, 0},
    [PG_REVERB] = {"REVERB", {P_RSIZE, P_RTONE, P_RMOD, P_RMIX}, 0},
    [PG_DELAY] = {"DELAY", {P_DTIME, P_DFB, P_DMOD, P_DMIX}, 0},
    [PG_DRIVE] = {"DRIVE", {P_XTYPE, P_XDRV, P_XTONE, P_XMIX}, 0},
    [PG_CHAIN] = {"FX CHAIN", {P_ORDER, P_XMIX, P_DMIX, P_RMIX}, 0},   /* (K2..K4 follow the order: slot_of) */
    [PG_GRAINS] = {"GRAINS", {P_GLVL, P_GIN, P_GOUT, P_GLATCH}, 0},
};
/* the parameter on knob i (0..3) of page pg: FX CHAIN's K2..K4 are the mixes of its effects in order */
static int32_t slot_of(uint32_t pg, uint32_t i)
{
    if (pg == PG_CHAIN && i)
        return NY_FX_MIX[NY_ORDER_FX[ny.p[P_ORDER]][i - 1u]];
    return PAGES[pg].slot[i];
}
#define FOCUS_ALL 100                     /* the large value: ALGORITHM was turned (all four voices) */
#define FOCUS_PRESET 101                  /* the large value: the preset's name (PRESETS was turned) */

/* store.c */
static void store_mark(void);

/* matrix button ids (Felucca panel.c PANEL_DEFAULT, measured on hardware) */
enum { BT_OCTDN = 0, BT_OCTUP = 1, BT_FX = 2, BT_SCL = 3, BT_ENV = 4, BT_LFO = 5, BT_EDIT = 6, BT_GLO = 7,
       BT_HOME = 8, BT_SAVE = 9, BT_ARP = 10, BT_SEQ = 11, BT_PLAY = 12, BT_REC = 13 };
/* matrix encoders: SELECT 0, ALGORITHM 1, K1..K4 2..5, PRESETS 6 */
enum { EN_SELECT = 0, EN_ALGO = 1, EN_K1 = 2, EN_PRESETS = 6 };

static struct {
    uint8_t page, perf;
    uint8_t last_v, last_fx;              /* the voice page and the effect page shown last (HOME, FX go back) */
    int8_t focus[PG_COUNT];               /* the parameter shown large on each page */
    uint32_t enc_ms[FM1_NENC];            /* last click: acceleration */
    uint32_t keys;                        /* the note keys as last seen */
    uint8_t full;                         /* redraw and send everything */
    char sig[3][48];                      /* what each band last showed */
    uint32_t frames;
    uint8_t pr_edited;                    /* a value moved since the preset loaded */
    uint8_t gname;                        /* the key pressed last: its name shows until gname_ms */
    uint32_t gname_ms;
    uint8_t live;                         /* the main loop runs: the keys are read */
    int32_t wave_gain;                    /* waveform display gain, Q8 */
} ui;

/* ------------------------------------------------------------- input --- */
static void param_set(int32_t pi, int32_t v)
{
    const ny_param_t *p = &NY_P[pi];
    v = v < p->min ? p->min : v > p->max ? p->max : v;
    if (v != ny.p[pi]) {
        ny.p[pi] = (int16_t)v;
        if (!ny_is_setting((uint32_t)pi))
            ui.pr_edited = 1;
        store_mark();                              /* (kept over a power-off, 3 s after the last change) */
    }
}

/* clicks s of a knob on parameter pi, turned dt ms after its last click: the step */
static int32_t accel(int32_t pi, int32_t s, uint32_t dt)
{
    const ny_param_t *p = &NY_P[pi];
    if (p->fine == 2u)                             /* PITCH: slow = 1/32 semitone, fast = semitones */
        return s * (dt < 25u ? 32 : dt < 50u ? 8 : dt < 90u ? 2 : 1);
    if (!p->fine && p->max - p->min > 40)
        return s * (dt < 30u ? 4 : dt < 70u ? 2 : 1);
    return s;
}

static void page_go(uint32_t pg)
{
    ui.page = (uint8_t)pg;
    if (PG_IS_FX(pg))
        ui.last_fx = (uint8_t)pg;
    else
        ui.last_v = (uint8_t)pg;
}

static void button(uint32_t b)
{
    switch (b) {
    case BT_HOME:                                  /* the next voice page, round; from an effect: back */
        page_go(PG_IS_FX(ui.page) ? ui.last_v : ui.page + 1u >= PG_NVOICE ? 0u : ui.page + 1u);
        break;
    case BT_FX:                                    /* the next effect page, round; from a voice page: back */
        page_go(!PG_IS_FX(ui.page) ? ui.last_fx : ui.page + 1u >= PG_COUNT ? PG_NVOICE : ui.page + 1u);
        break;
    case BT_GLO: ui.perf ^= 1u; ui.full = 1; break;
    case BT_PLAY: ny.drone ^= 1u; break;
    }
}

/* the keys: grain layers. HOLD: on while held; LATCH: a press turns it on or off */
static void key_down(uint32_t k)
{
    if (k >= GR_KEYS)
        return;
    if (ny.p[P_GLATCH])
        ny.gkeys ^= 1u << k;
    else
        ny.gkeys |= 1u << k;
    ui.gname = (uint8_t)k;
    ui.gname_ms = fm1_ms + 2500u;
}
static void key_up(uint32_t k)
{
    if (k < GR_KEYS && !ny.p[P_GLATCH])
        ny.gkeys &= ~(1u << k);
}

static void preset_go(int32_t k)
{
    k = k < 0 ? 0 : k >= (int32_t)NY_NPRESET ? (int32_t)NY_NPRESET - 1 : k;
    ny_preset_apply((uint32_t)k);
    ui.pr_edited = 0;
    store_mark();
}

/* a CC (0..127) onto parameter pi's whole range */
static void cc_set(int32_t pi, uint32_t v)
{
    const ny_param_t *p = &NY_P[pi];
    if (pi < 0)
        return;
    param_set(pi, p->min + ((int32_t)v * (p->max - p->min) + 63) / 127);
}

/* MIDI in, USB and the TRS jack alike (one queue, bsp usb.c), any channel. Notes do nothing (a drone).
 *   CC 16-19 the shown page's K1-K4, 20-23 LEVEL 1-4, 24-27 TONE 1-4, 28-31 PITCH 1-4, 102-105 WAVE 1-4,
 *   106-109 NOISE type, level, tone, motion, 110-113 CROSS FM 1-4, 70-73 DRIVE type, drive, tone, mix,
 *   75-78 DELAY time, feedback, mod, mix, 85-88 REVERB size, tone, mod, mix, 89 FX CHAIN order; START / STOP and CC 120 / 123: the drone on / off */
static void midi_poll(void)
{
    if (midi_in_overflow) {                        /* a broken stream: drop it */
        mi_r = mi_w;
        midi_in_overflow = 0;
        return;
    }
    while (mi_r != mi_w) {
        uint32_t pkt = midi_in_q[mi_r % MQ], st = (pkt >> 8) & 0xF0u, b0 = (pkt >> 8) & 0xFFu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24 & 0x7Fu;
        mi_r++;
        if (b0 == 0xFAu || b0 == 0xFBu) {          /* START, CONTINUE */
            ny.drone = 1;
            continue;
        }
        if (b0 == 0xFCu) {                         /* STOP */
            ny.drone = 0;
            continue;
        }
        if (st == 0xC0u) {                         /* program change: preset d1 + 1 */
            if (d1 < NY_NPRESET) {
                preset_go((int32_t)d1);
                ui.focus[ui.page] = FOCUS_PRESET;
            }
            continue;
        }
        if (st == 0x90u && d2 && d1 >= 53u) {      /* notes F3 .. G5: the keys' layers */
            key_down(d1 - 53u);
            continue;
        }
        if ((st == 0x80u || st == 0x90u) && d1 >= 53u) {
            key_up(d1 - 53u);
            continue;
        }
        if (st != 0xB0u)
            continue;
        if (d1 >= 16u && d1 <= 19u)
            cc_set(slot_of(ui.page, d1 - 16u), d2);
        else if (d1 >= 20u && d1 <= 31u)
            cc_set((int32_t)(P_LVL1 + d1 - 20u), d2);   /* (LEVEL, TONE, PITCH are in that order) */
        else if (d1 >= 102u && d1 <= 105u)
            cc_set((int32_t)(P_WAV1 + d1 - 102u), d2);
        else if (d1 >= 106u && d1 <= 109u)
            cc_set((int32_t)(P_NTYPE + d1 - 106u), d2);
        else if (d1 >= 110u && d1 <= 113u)
            cc_set((int32_t)(P_FM1 + d1 - 110u), d2);
        else if (d1 >= 70u && d1 <= 73u)
            cc_set((int32_t)(P_XTYPE + d1 - 70u), d2);
        else if (d1 >= 75u && d1 <= 78u)
            cc_set((int32_t)(P_DTIME + d1 - 75u), d2);
        else if (d1 >= 85u && d1 <= 88u)
            cc_set((int32_t)(P_RSIZE + d1 - 85u), d2);
        else if (d1 == 89u)
            cc_set(P_ORDER, d2);
        else if (d1 == 120u || d1 == 123u) {
            ny.drone = 0;
            ny.gkeys = 0;
        }
    }
}

static void ui_poll(void)                      /* buttons, knobs, MIDI: often, also while the screen sends */
{
    uint32_t i, rel = 0, pressed, keys = fm1_in.notes, d = keys ^ ui.keys;
    for (i = 0; d && i < GR_KEYS; i++)             /* the keys: grain layers */
        if ((d >> i) & 1u) {
            if ((keys >> i) & 1u)
                key_down(i);
            else
                key_up(i);
        }
    ui.keys = keys;
    pressed = fm1_input_edges(&rel);
    for (i = 0; i < 14u; i++)
        if ((pressed >> i) & 1u)
            button(i);
    for (i = 0; i < FM1_NENC; i++) {
        int32_t s = fm1_enc_take(i), pi, k;
        uint32_t now = fm1_ms, dt;
        const page_t *pg = &PAGES[ui.page];
        if (!s)
            continue;
        if (i == EN_SELECT) {                      /* SELECT: the pages, one a click */
            int32_t n = (int32_t)ui.page + (s > 0 ? 1 : -1);
            page_go((uint32_t)(n < 0 ? 0 : n >= PG_COUNT ? PG_COUNT - 1 : n));
            continue;
        }
        if (i == EN_PRESETS) {                     /* the presets, one a click, loaded as they come */
            if (ui.focus[ui.page] == FOCUS_PRESET || !ui.pr_edited)
                preset_go(ny.p[P_PRESET] + (s > 0 ? 1 : -1));
            else
                preset_go(ny.p[P_PRESET]);         /* (edited: the first click shows it and goes back to it) */
            ui.focus[ui.page] = FOCUS_PRESET;
            continue;
        }
        dt = now - ui.enc_ms[i];
        ui.enc_ms[i] = now;
        if (i == EN_ALGO) {                        /* ALL: the four voices together */
            if (!pg->voices)
                continue;
            if (ui.page == PG_WAVE) {              /* the next wave for all four */
                int32_t w = ny.p[P_WAV1] + (s > 0 ? 1 : -1);
                for (k = 0; k < 4; k++)
                    param_set(P_WAV1 + k, w);
            } else {
                int32_t d = accel(slot_of(ui.page, 0), s, dt);
                for (k = 0; k < 4; k++)
                    param_set(slot_of(ui.page, k), ny.p[slot_of(ui.page, k)] + d);
            }
            ui.focus[ui.page] = FOCUS_ALL;
            continue;
        }
        pi = slot_of(ui.page, i - EN_K1);
        param_set(pi, ny.p[pi] + accel(pi, s, dt));
        ui.focus[ui.page] = (int8_t)pi;
    }
    midi_poll();
}
static void gfx_poll(void)                     /* (not before the main loop: the splash is sent before the scan runs) */
{
    if (ui.live)
        ui_poll();
}

static void ui_leds(void)
{
    uint32_t i;
    for (i = 0; i < 14u; i++) {
        uint32_t on = (i == BT_HOME && !PG_IS_FX(ui.page)) || (i == BT_FX && PG_IS_FX(ui.page)) ||
                      (i == BT_PLAY && ny.drone) || (i == BT_GLO && ui.perf);
        fm1_led_key(i, (int)on);
    }
    for (i = 0; i < 27u; i++)                      /* a key lit while its layer sounds (fading out too) */
        fm1_led_key(14u + i, (int)(((ny.gkeys >> i) & 1u) || gr.fade[i] > 0));
}

/* ------------------------------------------------------------- values as text --- */
static char *put_u(char *b, uint32_t v)
{
    char t[10];
    uint32_t n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}
static char *put_s(char *b, const char *s) { while (*s) *b++ = *s++; *b = 0; return b; }
static char *put_fix(char *b, uint32_t v, uint32_t scale, uint32_t dec)   /* v / scale with dec decimals */
{
    uint32_t i, f, m = 1;
    for (i = 0; i < dec; i++)
        m *= 10u;
    v = (v * m + scale / 2u) / scale;
    b = put_u(b, v / m);
    if (dec) {
        *b++ = '.';
        f = v % m;
        for (i = dec; i--;) {
            uint32_t k = 1, j;
            for (j = 0; j < i; j++)
                k *= 10u;
            *b++ = (char)('0' + f / k % 10u);
        }
        *b = 0;
    }
    return b;
}
static void hz_text(char *num, char *unit, uint32_t hz10, uint32_t brief)
{
    if (hz10 >= 10000u) {                          /* kHz */
        uint32_t hz = hz10 / 10u;
        put_fix(num, hz, 1000u, hz >= 10000u ? 1u : 2u);
        put_s(unit, brief ? "kHz" : " kHz");
    } else {
        if (brief)
            put_u(num, (hz10 + 5u) / 10u);
        else
            put_fix(num, hz10, 10u, 1u);
        put_s(unit, brief ? "Hz" : " Hz");
    }
}
/* a pitch as the nearest note and its cents: "A2", "A2 +13" (spaced: the large label) */
static char *note_text(char *b, int32_t p, uint32_t spaced)
{
    static const char *const NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int32_t n = (p + NY_PIT_UNIT / 2) / NY_PIT_UNIT, c = (p - n * NY_PIT_UNIT) * 100 / NY_PIT_UNIT;
    b = put_s(b, NAME[n % 12]);
    b = put_u(b, (uint32_t)(n / 12 - 1));
    if (c) {
        if (spaced)
            *b++ = ' ';
        *b++ = c > 0 ? '+' : '-';
        b = put_u(b, (uint32_t)(c > 0 ? c : -c));
    }
    return b;
}
/* the value of parameter pi as a number and a unit; brief: the small columns */
static void value_text(int32_t pi, char *num, char *unit, uint32_t brief)
{
    int32_t v = ny.p[pi];
    num[0] = unit[0] = 0;
    switch (NY_P[pi].fmt) {
    case FMT_PCT: put_u(num, (uint32_t)v); put_s(unit, "%"); break;
    case FMT_CUT: hz_text(num, unit, NY_CUT_HZ10[v], brief); break;
    case FMT_PITCH:
        if (brief)
            note_text(num, v, 0);
        else
            hz_text(num, unit, dsp_hz10(v), 0);
        break;
    case FMT_WAVE: put_s(num, brief ? NY_WAVE_BRIEF[v] : NY_WAVE_NAME[v]); break;
    case FMT_NOISE: put_s(num, brief ? NY_NOISE_BRIEF[v] : NY_NOISE_NAME[v]); break;
    case FMT_RSIZE:
        if (v >= 100) { put_s(num, "FREEZE"); break; }
        if (NY_RV_RT10[v] >= 100u) put_u(num, (NY_RV_RT10[v] + 5u) / 10u);
        else put_fix(num, NY_RV_RT10[v], 10u, 1u);
        put_s(unit, brief ? "s" : " s");
        break;
    case FMT_RTONE:
        if (v >= 100) { put_s(num, "OPEN"); break; }
        hz_text(num, unit, NY_RV_DAMP_HZ[v] * 10u, brief);
        break;
    case FMT_XTONE: hz_text(num, unit, NY_XTONE_HZ[v] * 10u, brief); break;
    case FMT_DTIME: {
        uint32_t m10 = NY_DT_MS10[v];
        if (m10 >= 10000u) { put_fix(num, m10, 10000u, 2u); put_s(unit, brief ? "s" : " s"); }
        else { put_u(num, (m10 + 5u) / 10u); put_s(unit, brief ? "ms" : " ms"); }
        break;
    }
    case FMT_FADE: put_fix(num, NY_GFADE10[v], 10u, NY_GFADE10[v] >= 100u ? 0u : 1u); put_s(unit, brief ? "s" : " s"); break;
    case FMT_LATCH: put_s(num, v ? "LATCH" : "HOLD"); break;
    case FMT_XTYPE: put_s(num, brief ? NY_XTYPE_BRIEF[v] : NY_XTYPE_NAME[v]); break;
    case FMT_ORDER: {                              /* "DRV > DLY > REV" */
        uint32_t k;
        for (k = 0; k < 3u; k++) {
            num = put_s(num, NY_FX_BRIEF[NY_ORDER_FX[v][k]]);
            if (k < 2u)
                num = put_s(num, " > ");
        }
        break;
    }
    }
}

/* ------------------------------------------------------------- drawing --- */
/* Normal: HEAD (title, page) | VALUE (the last turned, large) | LOWER (the page's four knobs, two by two, the waveform
 * dim behind them). Performance: HEAD | VALUE (huge) | WAVE. A band is redrawn and sent when what it shows changes;
 * LOWER and WAVE also on a timer, for the waveform */
enum { B_HEAD, B_VALUE, B_LOWER, NBAND };
static const uint8_t BAND[NBAND][2] = {{0, 34}, {34, 98}, {98, 240}};
static const uint8_t BAND_P[NBAND][2] = {{0, 40}, {40, 150}, {150, 240}};
#define C_WAVE_BG RGB(0x5A, 0x44, 0x2A)           /* the waveform behind the values: the accent, dimmed */
#define WAVE_MS 90u                               /* the background waveform's refresh (its band is ~45 ms to send) */

static int32_t focus_of(uint32_t pg)
{
    int32_t f = ui.focus[pg];
    return f >= 0 ? f : slot_of(pg, 0);
}

static void draw_head(uint32_t y)
{
    const char *tag = PAGES[ui.page].tag;
    char n[8], *q;
    int32_t x = 240 - MX - gfx_text_w(&F_LABEL, tag);
    gfx_text(MX, (int32_t)y + 6, &F_TITLE, "NYMA", C_INK);
    gfx_text(x, (int32_t)y + 11, &F_LABEL, tag, C_INK);
    q = put_u(n, PG_IS_FX(ui.page) ? ui.page - PG_NVOICE + 1u : ui.page + 1u);   /* where in its round: "3/6" */
    *q++ = '/';
    put_u(q, PG_IS_FX(ui.page) ? PG_COUNT - PG_NVOICE : PG_NVOICE);
    gfx_text(x - 8 - gfx_text_w(&F_LABEL, n), (int32_t)y + 11, &F_LABEL, n, C_DIM);
    x = MX + gfx_text_w(&F_TITLE, "NYMA") + 10;    /* PLAY: a lit mark, else a hollow one */
    if (ny.drone)
        gfx_fill(x, (int32_t)y + 15, 8, 8, C_ACC);
    else {
        gfx_fill(x, (int32_t)y + 15, 8, 1, C_DIM);
        gfx_fill(x, (int32_t)y + 22, 8, 1, C_DIM);
        gfx_fill(x, (int32_t)y + 15, 1, 8, C_DIM);
        gfx_fill(x + 7, (int32_t)y + 15, 1, 8, C_DIM);
    }
}

static void draw_value(uint32_t y0)
{
    char num[16], unit[8], lab[40];
    int32_t pi = focus_of(ui.page), all = pi == FOCUS_ALL;
    const ny_font_t *f;
    int32_t x, y, fits;
    if (fm1_ms < ui.gname_ms) {                    /* a key was pressed: its layer's name */
        char t[24];
        uint32_t on = (ny.gkeys >> ui.gname) & 1u;
        put_s(put_u(put_s(t, "KEY "), ui.gname + 1u), on ? "  IN" : "  OUT");
        gfx_text(MX, (int32_t)y0 + 6, &F_LABEL, t, C_ACC);
        f = gfx_text_w(&F_BIG, NY_CLOUD[ui.gname].name) <= 240 - 2 * MX ? &F_BIG : &F_MID;
        gfx_text(MX - 1, (int32_t)y0 + (f == &F_BIG ? 18 : 28), f, NY_CLOUD[ui.gname].name, on ? C_INK : C_DIM);
        return;
    }
    if (pi == FOCUS_PRESET) {                      /* "PRESET 3/20  EDITED", the name */
        char t[32], *q = put_u(put_s(t, "PRESET "), (uint32_t)ny.p[P_PRESET] + 1u);
        const char *nm = NY_PRESETS[ny.p[P_PRESET]].name;
        *q++ = '/';
        q = put_u(q, NY_NPRESET);
        if (ui.pr_edited)
            put_s(q, "  EDITED");
        gfx_text(MX, (int32_t)y0 + 6, &F_LABEL, t, ui.pr_edited ? C_ACC : C_DIM);
        f = gfx_text_w(&F_BIG, nm) <= 240 - 2 * MX ? &F_BIG : &F_MID;
        gfx_text(MX - 1, (int32_t)y0 + (f == &F_BIG ? 18 : 28), f, nm, C_INK);
        return;
    }
    if (all)
        pi = slot_of(ui.page, 0);
    value_text(pi, num, unit, 0);
    put_s(lab, all ? (ui.page == PG_PITCH ? "ALL VOICES  (V1)" : "ALL VOICES") : NY_P[pi].label);
    x = gfx_text(MX, (int32_t)y0 + 6, &F_LABEL, lab, all ? C_ACC : C_DIM);
    if (NY_P[pi].fmt == FMT_PITCH) {               /* the note beside the label: "VOICE 1 PITCH   A2 +13 ct" */
        char nt[16];
        put_s(note_text(nt, ny.p[pi], 1), ny.p[pi] % NY_PIT_UNIT ? " ct" : "");
        gfx_text(x + 12, (int32_t)y0 + 6, &F_LABEL, nt, C_ACC);
    }
    if (ui.perf) {                                 /* the number huge, the unit beside it */
        const char *s;
        int32_t ok = 1;
        for (s = num; *s; s++)
            ok &= F_HUGE.g[(uint8_t)*s - 32u].adv != 0;
        if (ok && gfx_text_w(&F_HUGE, num) + gfx_text_w(&F_MID, unit) <= 240 - 2 * MX) {
            x = gfx_text(MX - 3, (int32_t)y0 + 14, &F_HUGE, num, C_INK);
            gfx_text(x + 3, (int32_t)y0 + 14 + F_HUGE.asc - F_MID.asc - 12, &F_MID, unit, C_ACC);
            return;
        }
        y0 += 16;
    }
    fits = gfx_text_w(&F_BIG, num) + gfx_text_w(&F_BIG, unit) <= 240 - 2 * MX;
    f = fits ? &F_BIG : &F_MID;
    y = (int32_t)y0 + (fits ? 18 : 28);
    x = gfx_text(MX - 1, y, f, num, C_INK);
    gfx_text(x, y, f, unit, C_INK);
}

/* the waveform: the output from its last rising zero crossing, a point every 6 px */
static void draw_wave(int32_t mid, int32_t amp, int32_t stroke, uint16_t c)
{
    enum { NPT = 36, STEP = 5 };
    int32_t pts[NPT + 1], i, peak = 0, g;
    uint32_t w = ny_scope_w, start = w - (uint32_t)(NPT * STEP) - 1u, k;
    for (k = 0; k < 200u; k++) {                   /* a rising zero crossing, for a still picture */
        uint32_t a = start - k;
        if (ny_scope[(a - 1u) & (NY_SCOPE_N - 1u)] < 0 && ny_scope[a & (NY_SCOPE_N - 1u)] >= 0) {
            start = a;
            break;
        }
    }
    for (i = 0; i <= NPT; i++) {
        int32_t v = ny_scope[(start + (uint32_t)(i * STEP)) & (NY_SCOPE_N - 1u)];
        pts[i] = v;
        if (v < 0) v = -v;
        if (v > peak) peak = v;
    }
    g = (amp << 15) / (peak > 3000 ? peak : 3000);  /* quiet sounds stay small, silence a flat line */
    ui.wave_gain += (g - ui.wave_gain) / 3;
    for (i = 0; i < NPT; i++) {
        int32_t xa = MX + i * 6, xb = MX + (i + 1) * 6;
        int32_t ya = mid - ny_clamp((pts[i] * ui.wave_gain) >> 15, -amp, amp);
        int32_t yb = mid - ny_clamp((pts[i + 1] * ui.wave_gain) >> 15, -amp, amp);
        gfx_line(xa, ya, xb > 240 - MX ? 240 - MX : xb, yb, stroke, c);
    }
}

/* a small picture of wave w, 28 x 14, at (x, y) */
static void draw_wave_icon(int32_t x, int32_t y, uint32_t w, uint16_t c)
{
    int32_t i, py = 0;
    for (i = 0; i <= 28; i++) {
        uint32_t ph = (uint32_t)i * (0xFFFFFFFFu / 28u);
        int32_t v = ny_clamp(ny_osc(w, ph, 1u, 1u), -32767, 32767), yy = y + 7 - v * 7 / 32767;
        if (i)
            gfx_line(x + i - 1, py, x + i, yy, 2, c);
        py = yy;
    }
}

/* one knob's label and value; the one turned last has its label in the accent */
static void draw_cell(int32_t x, int32_t y, int32_t pi, int32_t focus)
{
    char num[16], unit[8];
    uint32_t brief = NY_P[pi].fmt == FMT_PITCH;    /* (PITCH: the note in the column, the hertz above) */
    value_text(pi, num, unit, brief);
    if (gfx_text_w(&F_MID, num) + gfx_text_w(&F_LABEL, unit) > 100)
        value_text(pi, num, unit, 1);
    gfx_text(x, y, &F_LABEL, NY_P[pi].brief, pi == focus || focus == FOCUS_ALL ? C_ACC : C_DIM);
    if (NY_P[pi].fmt == FMT_WAVE)                  /* the wave's shape beside its label */
        draw_wave_icon(x + gfx_text_w(&F_LABEL, NY_P[pi].brief) + 10, y - 1, (uint32_t)ny.p[pi], C_DIM);
    x = gfx_text(x - 1, y + 14, &F_MID, num, C_INK);
    gfx_text(x + 2, y + 14 + F_MID.asc - F_LABEL.asc - 3, &F_LABEL, unit[0] == ' ' ? unit + 1 : unit, C_DIM);
}

/* the page's four knobs, two by two: K1 K2 above, K3 K4 below; the waveform dim beneath */
static void draw_lower(uint32_t y0)
{
    int32_t f = focus_of(ui.page), i, y = (int32_t)y0;
    draw_wave(y + 122, 15, 2, C_WAVE_BG);          /* decoration, behind and below */
    gfx_fill(MX, y + 3, 240 - 2 * MX, 1, C_RULE);
    if (ui.page == PG_CHAIN) {                     /* the chain: three boxes in their order, each with its mix */
        gfx_text(MX, y + 12, &F_LABEL, "SIGNAL  >", f == P_ORDER ? C_ACC : C_DIM);
        for (i = 0; i < 3; i++) {
            uint32_t fx = NY_ORDER_FX[ny.p[P_ORDER]][i];
            int32_t bx = MX + i * 74, pi = NY_FX_MIX[fx], on = ny.p[pi] > 0;
            uint16_t c = pi == f ? C_ACC : on ? C_DIM : C_RULE;
            char num[16], unit[8];
            gfx_fill(bx, y + 32, 64, 1, c);
            gfx_fill(bx, y + 87, 64, 1, c);
            gfx_fill(bx, y + 32, 1, 56, c);
            gfx_fill(bx + 63, y + 32, 1, 56, c);
            gfx_text(bx + (64 - gfx_text_w(&F_LABEL, NY_FX_NAME[fx])) / 2, y + 40, &F_LABEL, NY_FX_NAME[fx],
                     on ? C_INK : C_DIM);
            value_text(pi, num, unit, 1);
            {
                char *e = num;
                while (*e)
                    e++;
                put_s(e, unit);
            }
            gfx_text(bx + (64 - gfx_text_w(&F_MID, num)) / 2, y + 58, &F_MID, num, on ? C_INK : C_DIM);
            if (i < 2)
                gfx_text(bx + 66, y + 52, &F_LABEL, ">", C_DIM);
            gfx_text(bx + 2, y + 94, &F_LABEL, i == 0 ? "K2" : i == 1 ? "K3" : "K4", C_RULE);
        }
        return;
    }
    for (i = 0; i < 4; i++)
        draw_cell(MX + (i & 1) * 108, y + 12 + (i >> 1) * 50, slot_of(ui.page, (uint32_t)i), f);
}

/* a band's signature: what it shows; redrawn and sent only when that changes */
static void band_sig(uint32_t b, char *s)
{
    char *p = s, num[16], unit[8];
    int32_t f = focus_of(ui.page), i;
    *p++ = (char)('A' + ui.page);
    *p++ = (char)('0' + ui.perf);
    if (b == B_HEAD) {
        *p++ = (char)('0' + ny.drone);
    } else if (b == B_VALUE && fm1_ms < ui.gname_ms) {
        *p++ = 'G';
        *p++ = (char)('a' + ui.gname);
        *p++ = (char)('0' + ((ny.gkeys >> ui.gname) & 1u));
    } else if (b == B_VALUE && f == FOCUS_PRESET) {
        *p++ = 'P';
        *p++ = (char)('a' + ny.p[P_PRESET]);
        *p++ = (char)('0' + ui.pr_edited);
    } else if (b == B_VALUE) {
        int32_t pi = f == FOCUS_ALL ? slot_of(ui.page, 0) : f;
        *p++ = (char)('a' + (f == FOCUS_ALL ? 40 : f));
        value_text(pi, num, unit, 0);
        p = put_s(p, num);
        p = put_s(p, unit);
        if (NY_P[pi].fmt == FMT_PITCH) {
            *p++ = '|';
            p = note_text(p, ny.p[pi], 0);
        }
    } else if (b == B_LOWER && !ui.perf) {
        *p++ = (char)('a' + (f == FOCUS_ALL ? 40 : f));
        for (i = 0; i < 4; i++) {
            value_text(slot_of(ui.page, (uint32_t)i), num, unit, 1);
            p = put_s(p, num);
            *p++ = '|';
        }
    }
    *p = 0;
}

static void ui_frame(void)
{
    static uint32_t wave_ms;
    uint32_t b, now = fm1_ms, wave_due = now - wave_ms >= (ui.perf ? 33u : WAVE_MS);
    const uint8_t (*bands)[2] = ui.perf ? BAND_P : BAND;
    char sig[48];
    ui_leds();
    for (b = 0; b < NBAND; b++) {
        uint32_t y0 = bands[b][0], y1 = bands[b][1], i, same;
        band_sig(b, sig);
        same = !ui.full && !(b == B_LOWER && wave_due);
        for (i = 0; same && i < sizeof sig; i++) {
            if (sig[i] != ui.sig[b][i])
                same = 0;
            if (!sig[i])
                break;
        }
        if (same)
            continue;
        for (i = 0; i < sizeof sig; i++)
            ui.sig[b][i] = sig[i];
        gfx_fill(0, (int32_t)y0, 240, (int32_t)(y1 - y0), C_BG);
        switch (b) {
        case B_HEAD: draw_head(y0); break;
        case B_VALUE: draw_value(y0); break;
        case B_LOWER:
            wave_ms = now;
            if (ui.perf)
                draw_wave((int32_t)(y0 + y1) / 2, (int32_t)(y1 - y0) / 2 - 10, 3, C_ACC);
            else
                draw_lower(y0);
            break;
        }
        gfx_flush_rows(y0, y1);
    }
    ui.full = 0;
    ui.frames++;
}

static void ui_init(void)
{
    uint32_t i;
    for (i = 0; i < PG_COUNT; i++)
        ui.focus[i] = -1;
    ui.full = 1;
    ui.wave_gain = 0;
    ui.last_fx = PG_REVERB;
}
