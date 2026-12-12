/* NYMA user interface. Five groups of pages of four values on K1..K4, one button each; one value large, four small.
 *
 *   Each button does what it says (the screen names the section of the page: DRONE, MUSIC BOX, MIXER, ...):
 *   HOME        the drone: LEVEL, TONE, PITCH, WAVE, SUB, DETUNE, CROSS FM, NOISE (ALGORITHM moves all four);
 *               the music box: MUSIC BOX (INSTRUMENT, FIT, VARIATION (also the crank's hand), CHANCE), AUTO PAD (PAD,
 *               SWELL, TONE, CHANCE) (nyma_phrase.c); the mixer: MIX (DRONE, MUSIC BOX, PAD, NOISE: faders), MASTER
 *               TAPE (REC LEVEL, WOBBLE, AGE, WEAR: everything onto a cassette at the end; all 0: off)
 *   FX          REVERB (ALGORITHM: SHIMMER), DELAY, DRIVE, FX CHAIN (K1 the order; K2..K4 the mixes in it), GRAINS;
 *               each drawn as what it does (not the mood)
 *   LFO         LFO 1, 2, 3 (RATE, DEPTH, WAVE, TARGET)
 *   ENV         DRONE SWELL (the tone opening with PLAY, FADE IN / OUT)
 *   EDIT        SETUP: MORPH TIME, TUNING (FREE / SEMITONES / JUST), MIDI CLOCK SYNC, CC OUT (settings);
 *               AUTO: the endless player (on / off, time a preset, key effects now and then, random chords)
 *   PITCH       ALGORITHM: CHORD (PRESET, then plain to weird to dissonant); voice 1 the root
 *   SELECT      turns all the pages; a group's button again: its next page
 *   PRESETS     the 20 moods, then the user presets: they glide in over MORPH TIME
 *   SAVE        a user preset: K1 (or PRESETS) the slot, SAVE again stores, any other button cancels
 *   SEL ARP SEQ scenes A B C: a tap recalls (MORPH), held 1 s stores the sound
 *   OCT- OCT+   TRANSPOSE a semitone; both: 0
 *   REC         tap: the keys play the mood's instrument (a music box on the screen; K1..K4 INSTRUMENT, FIT, BOX,
 *               DRONE); tap again: the last phrase played goes into the music box, the keys are grains again; held 2 s:
 *               the melody erased
 *   REC + K1..K4  mute (left) / unmute (right) a voice
 *   PLAY        the drone on / off          GLO   tap: CLEAN (the mood alone); held 1 s: AUTO on / off
 *   KEYS        granular layers (HOLD or LATCH, GRAINS page); MIDI notes F3..G5 too
 *   Screen: a thin top bar (NYMA, PLAY, the preset), the preset's mood animation (scenes.c), a thin bottom bar (the
 *   page's four values). Turning a knob shows its value full screen for 1.6 s.
 *   OCT- + OCT+ held at power-on: update mode; REC held at power-on: the boot log;
 *   SAVE held at power-on: erase the memory (asks first). */

/* ------------------------------------------------------------- palette --- */
#define C_BG RGB(0x06, 0x06, 0x08)
#define C_INK RGB(0xF6, 0xF2, 0xEC)
#define C_DIM RGB(0x94, 0x8C, 0x82)
#define C_RULE RGB(0x3E, 0x38, 0x32)
#define C_ACC RGB(0xF2, 0xB2, 0x5C)       /* amber: the one accent */

#define MX 14                             /* side margin */

/* ------------------------------------------------------------- pages --- */
enum { PG_LEVEL, PG_TONE, PG_PITCH, PG_WAVE, PG_SUB, PG_DET, PG_FM, PG_NOISE,   /* HOME: the drone's voice pages, */
       PG_TEXTURE,                                                             /* the texture, */
       PG_MELODY, PG_PAD,                                                      /* the music box, */
       PG_MIX, PG_MTAPE,                                                       /* the mixer */
       PG_REVERB, PG_DELAY, PG_DRIVE, PG_CHAIN, PG_GRAINS,                     /* FX */
       PG_LFO1, PG_LFO2, PG_LFO3,                                              /* LFO */
       PG_SWELL,                                                               /* ENV: the drone's swell and fades */
       PG_SETUP, PG_AUTO,                                                      /* EDIT */
       PG_REC,                                                                 /* (REC's play mode: on no button) */
       PG_COUNT };
#define PG_NVOICE PG_NOISE
/* the buttons, each its pages: HOME, FX, LFO, ENV, EDIT (each button does what it says) */
enum { GP_VOICE, GP_FX, GP_LFO, GP_ENV, GP_SETUP, GP_N };
static const uint8_t GP_FIRST[GP_N + 1] = {0, PG_REVERB, PG_LFO1, PG_SWELL, PG_SETUP, PG_REC};
/* the section a page belongs to, named on its bottom bar ("MUSIC BOX 9/12"; not when the page's own name says it) */
static const char *pg_section(uint32_t p)
{
    return p == PG_TEXTURE ? "TEXTURE" : p == PG_NOISE ? "NOISE" : p < PG_MELODY ? "DRONE" : p < PG_MIX ? "MUSIC BOX" : p < PG_REVERB ? "MIXER" : p < PG_LFO1 ? "FX" :
           p < PG_SETUP ? "DRONE" : "SETUP";        /* (the LFOs and the swell move the drone) */
}
static uint32_t pg_group(uint32_t p)
{
    uint32_t g = 0;
    while (g + 1u < GP_N && p >= GP_FIRST[g + 1u])
        g++;
    return g;
}
typedef struct {
    const char *tag;                      /* the page's name */
    int8_t slot[4];                       /* K1 K2 K3 K4 -> parameter */
    uint8_t voices;                       /* 1: the four slots are the voices (ALGORITHM moves them all) */
    int8_t alg;                           /* else: the parameter on ALGORITHM (-1: none) */
} page_t;
static const page_t PAGES[PG_COUNT] = {
    [PG_LEVEL] = {"LEVEL", {P_LVL1, P_LVL2, P_LVL3, P_LVL4}, 1, -1},   /* (ALGORITHM: all four voices; the fader on MIX) */
    [PG_TONE] = {"TONE", {P_TONE1, P_TONE2, P_TONE3, P_TONE4}, 1, -1},
    [PG_PITCH] = {"PITCH", {P_PIT1, P_PIT2, P_PIT3, P_PIT4}, 1, P_CHORD},   /* (ALGORITHM: CHORD) */
    [PG_WAVE] = {"WAVE", {P_WAV1, P_WAV2, P_WAV3, P_WAV4}, 1, -1},
    [PG_SUB] = {"SUB", {P_SUB1, P_SUB2, P_SUB3, P_SUB4}, 1, -1},
    [PG_DET] = {"DETUNE", {P_DET1, P_DET2, P_DET3, P_DET4}, 1, -1},
    [PG_FM] = {"CROSS FM", {P_FM1, P_FM2, P_FM3, P_FM4}, 1, -1},
    [PG_NOISE] = {"NOISE", {P_NTYPE, P_NMOT, P_NTONE, P_NLVL}, 0, -1},   /* (TONE on K3, the level on K4: everywhere) */
    [PG_TEXTURE] = {"TEXTURE", {P_TXTYPE, P_TXDENS, P_TXTONE, P_TXLVL}, 0, P_TXOCT},   /* (ALGORITHM: OCTAVE) */
    [PG_REVERB] = {"REVERB", {P_RSIZE, P_RMOD, P_RTONE, P_RMIX}, 0, P_RSHIM},
    [PG_DELAY] = {"DELAY", {P_DTIME, P_DFB, P_DMOD, P_DMIX}, 0, -1},
    [PG_DRIVE] = {"DRIVE", {P_XTYPE, P_XDRV, P_XTONE, P_XMIX}, 0, -1},
    [PG_CHAIN] = {"FX CHAIN", {P_ORDER, P_XMIX, P_DMIX, P_RMIX}, 0, -1},   /* (K2..K4 follow the order: slot_of) */
    [PG_GRAINS] = {"GRAINS", {P_GLATCH, P_GIN, P_GOUT, P_GLVL}, 0, -1},
    [PG_MTAPE] = {"MASTER TAPE", {P_TREC, P_TWOB, P_TAGE, P_TWEAR}, 0, -1},
    [PG_LFO1] = {"LFO 1", {P_L1RATE, P_L1DEPTH, P_L1WAVE, P_L1DEST}, 0, -1},
    [PG_LFO2] = {"LFO 2", {P_L2RATE, P_L2DEPTH, P_L2WAVE, P_L2DEST}, 0, -1},
    [PG_LFO3] = {"LFO 3", {P_L3RATE, P_L3DEPTH, P_L3WAVE, P_L3DEST}, 0, -1},
    [PG_SWELL] = {"DRONE SWELL", {P_SWTIME, P_SWDEPTH, P_FADEIN, P_FADEOUT}, 0, -1},
    [PG_MIX] = {"MIX", {P_MDRONE, P_NLVL, P_TXLVL, P_MBOX}, 0, -1},   /* (four channels: BOX the music box and the pad) */
    [PG_MELODY] = {"MUSIC BOX", {P_INSTR, P_FIT, P_VAR, P_MCHANCE}, 0, P_MBOX},   /* (ALGORITHM: its channel's level) */
    [PG_PAD] = {"AUTO PAD", {P_PAD, P_PSWELL, P_PTONE, P_PCHANCE}, 0, P_MPAD},   /* (CHANCE on K4, as on MUSIC BOX) */
    [PG_SETUP] = {"SETUP", {P_MORPH, P_SNAP, P_SYNC, P_CCOUT}, 0, -1},
    [PG_AUTO] = {"AUTO", {P_AUTO, P_ATIME, P_AKEYS, P_ACHORD}, 0, -1},
    [PG_REC] = {"MUSIC BOX", {P_INSTR, P_FIT, P_MBOX, P_MDRONE}, 0, -1},
};
/* MIX, FX held: K1..K4 the channels' FX SENDs */
static const int8_t MIX_SEND[4] = {P_SDRONE, P_SNOISE, P_STX, P_SBOX};   /* (FX held: K1..K4) */
static int32_t is_send(int32_t pi) { return pi >= P_SDRONE && pi <= P_SBOX; }
/* the parameter on knob i (0..3) of page pg: FX CHAIN's K2..K4 are the mixes of its effects in order */
static int32_t slot_of(uint32_t pg, uint32_t i)
{
    if (pg == PG_CHAIN && i)
        return NY_FX_MIX[NY_ORDER_FX[ny.p[P_ORDER]][i - 1u]];
    return PAGES[pg].slot[i];
}
#define FOCUS_ALL 255                     /* the large value: ALGORITHM was turned (all four voices) */
_Static_assert(P_COUNT < FOCUS_ALL, "FOCUS_ALL must not be a parameter");

/* store.c */
#define NY_USER 10u                       /* user presets: slots 0..9 */
#define NY_SCENE0 10u                     /* scenes A B C: slots 10..12 */
static void store_mark(void);
static uint32_t pr_used(uint32_t k);
static const int16_t *pr_slot(uint32_t k);
static void pr_melody_recall(uint32_t k);
static int32_t param_max(int32_t pi);
static int pr_save(uint32_t k);

/* matrix button ids (Felucca panel.c PANEL_DEFAULT, measured on hardware) */
enum { BT_OCTDN = 0, BT_OCTUP = 1, BT_FX = 2, BT_SEL = 3, BT_ENV = 4, BT_LFO = 5, BT_EDIT = 6, BT_GLO = 7,
       BT_HOME = 8, BT_SAVE = 9, BT_ARP = 10, BT_SEQ = 11, BT_PLAY = 12, BT_REC = 13 };
static const uint8_t SCENE_BT[3] = {BT_SEL, BT_ARP, BT_SEQ};
/* matrix encoders: SELECT 0, ALGORITHM 1, K1..K4 2..5, PRESETS 6 */
enum { EN_SELECT = 0, EN_ALGO = 1, EN_K1 = 2, EN_PRESETS = 6 };

static struct {
    uint8_t page, perf;
    uint8_t last[GP_N];                   /* each group's page shown last (its button goes back there) */
    uint32_t enc_ms[FM1_NENC];            /* last click: acceleration */
    uint32_t keys;                        /* the note keys as last seen */
    uint8_t full;                         /* redraw and send everything */
    char sig[3][48];                      /* what each band last showed */
    uint32_t frames;
    uint8_t pr_edited;                    /* a value moved since the preset loaded */
    int32_t edit_pi;                      /* the value shown full screen (or FOCUS_ALL), until edit_ms */
    uint32_t edit_ms, pr_ms;              /* the edit view until; the preset's name over the mood until */
    int32_t lvl;                          /* the output level, smoothed (the moods breathe with it), 256 = quiet */
    uint8_t was_edit;                     /* the last frame was the edit view */
    uint32_t vt, vt_ms;                   /* the moods' own time (it slows, stops on FREEZE), its last step */
    int32_t vspeed, vbright, kick;        /* 256 = as drawn; kick: a knob was turned */
    uint32_t trail;                       /* the reverb's light trails: what stays of the last frame, /256 */
    char msg[40];                         /* a line over the mood (a key's layer, a scene) until msg_ms */
    uint32_t msg_ms;
    uint8_t msg_hot;                      /* the line in the accent */
    uint8_t save, save_slot;              /* SAVE: choosing a user slot */
    uint32_t sc_down[3];                  /* SEL ARP SEQ: when pressed (0: not held) */
    int8_t sc_on;                         /* the scene recalled last (-1: none) */
    uint32_t ck_ms[32], ck_n, ck_last;    /* MIDI clock: the last ticks' times */
    uint32_t glo_down;                    /* GLO: when pressed (held 1 s: AUTO on / off) */
    uint32_t au_next, au_key_next, au_key_end, au_rng, au_paused;   /* AUTO: its clocks, its dice */
    int8_t au_key;                        /* AUTO: the key layer it turned on (-1: none) */
    uint32_t au_on_ms;                    /* AUTO: when it came on (its sign bright for 2.5 s) */
    uint8_t live;                         /* the main loop runs: the keys are read */
    int32_t wave_gain;                    /* waveform display gain, Q8 */
    uint8_t rehearse;                     /* REC: the keys play the instrument */
    uint32_t rkeys;                       /* REC: the keys held (lit instead of the grain layers) */
    uint32_t tgkeys;                      /* TEXTURE: the keys pressed there (they pick its grains, not the drone's) */
    uint8_t rec_used;                     /* REC held: a knob turned (a mute, not a tap or an erase) */
    uint8_t fx_used;                      /* MIX, FX held: a send turned (not a tap: no FX pages on release) */
    uint32_t fx_down;                     /* MIX: FX pressed (0: not held) */
    uint32_t rec_down;                    /* REC: when pressed (0: not held) */
    uint8_t touched;                      /* a button or knob used since the start (the first-run hint goes) */
    uint32_t home_down;                   /* HOME: when pressed (held 0.6 s: the MUSIC BOX page) */
    int32_t mix_pi;                       /* MIX: the fader just moved (lit until mix_ms) */
    uint32_t glatch;                      /* HOLD: the keys latched by a double tap (bit k) */
    uint32_t key_t[32];                   /* each key's last press (a double tap: two within 0.35 s) */
    uint32_t mix_ms;
} ui;
static uint32_t vpage(void) { return ui.rehearse ? PG_REC : ui.page; }   /* the page the knobs and the bottom bar are on */

static char *put_u(char *b, uint32_t v);
static char *put_s(char *b, const char *s);
/* a time stamp for "since when", never 0 (0 = not running) and never in the future: (t | 1) was 1 ms ahead on an
 * even ms, and the elapsed time then wrapped to ~49 days: a scene press stored at once, a GLO tap switched AUTO */
static uint32_t stamp(uint32_t t) { return t ? t : 1u; }
static void say(const char *a, const char *b, uint32_t hot)   /* a line over the mood for 2.5 s */
{
    put_s(put_s(ui.msg, a), b);
    ui.msg_ms = fm1_ms + 2500u;
    ui.msg_hot = (uint8_t)hot;
}

/* ------------------------------------------------------------- MIDI CC map (in and out) --- */
static const uint8_t CCMAP[][3] = {      /* first CC, first parameter, how many */
    {20, P_LVL1, 12}, {102, P_WAV1, 4}, {106, P_NTYPE, 4}, {110, P_FM1, 4}, {70, P_XTYPE, 4}, {75, P_DTIME, 4},
    {85, P_RSIZE, 4}, {89, P_ORDER, 1}, {90, P_RSHIM, 1}, {40, P_SUB1, 4}, {44, P_DET1, 4}, {48, P_SWTIME, 4},
    {52, P_L1RATE, 12}, {14, P_TRANS, 1}, {80, P_MUTE1, 4}, {9, P_GLVL, 1},
    {91, P_INSTR, 4}, {95, P_PAD, 4}, {36, P_MDRONE, 3}, {115, P_TREC, 4},
    {33, P_TXTYPE, 1}, {34, P_TXDENS, 2}, {39, P_TXLVL, 1}, {79, P_TXOCT, 1},
    {3, P_TXGR, 1}, {12, P_GIN, 2}, {15, P_GLATCH, 1}, {65, P_SDRONE, 4}};   /* (2.2.1; 64, the sustain pedal, left alone) */
static int32_t cc_param(uint32_t cc)
{
    uint32_t i;
    for (i = 0; i < sizeof CCMAP / sizeof CCMAP[0]; i++)
        if (cc >= CCMAP[i][0] && cc < (uint32_t)CCMAP[i][0] + CCMAP[i][2])
            return CCMAP[i][1] + (int32_t)(cc - CCMAP[i][0]);
    return -1;
}
static int32_t param_cc(int32_t pi)
{
    uint32_t i;
    for (i = 0; i < sizeof CCMAP / sizeof CCMAP[0]; i++)
        if (pi >= CCMAP[i][1] && pi < CCMAP[i][1] + CCMAP[i][2])
            return CCMAP[i][0] + (pi - CCMAP[i][1]);
    return -1;
}
static void cc_out(int32_t pi)                 /* CC OUT: a knob turned sends its CC (USB, channel 1) */
{
    const ny_param_t *p = &NY_P[pi];
    int32_t cc = param_cc(pi), v;
    if (!ny.p[P_CCOUT] || cc < 0)
        return;
    v = (ny_clamp(ny.p[pi], p->min, param_max(pi)) - p->min) * 127 / (param_max(pi) - p->min);
    midi_out_event(0x0Bu | 0xB0u << 8 | (uint32_t)cc << 16 | (uint32_t)v << 24);
}

/* ------------------------------------------------------------- MORPH --- */
/* a new sound (a preset, a scene) glides in over MORPH TIME: amounts, tones, pitches, times slide; choices (waves,
 * types, targets) change half way. A knob turned meanwhile takes its value out of the glide */
static struct { int16_t from[P_COUNT], to[P_COUNT]; uint32_t t0, dur, done[(P_COUNT + 31) / 32]; uint8_t on; } mo;
static int morph_slides(uint32_t i)
{
    switch (NY_P[i].fmt) {
    case FMT_PCT: case FMT_CUT: case FMT_PITCH: case FMT_RSIZE: case FMT_RTONE: case FMT_XTONE: case FMT_DTIME:
    case FMT_FADE: case FMT_LRATE: case FMT_SEMI:
        return 1;
    }
    return 0;
}
static void morph_step(void)
{
    uint32_t i, k, el;
    if (!mo.on)
        return;
    el = fm1_ms - mo.t0;
    k = el >= mo.dur ? 256u : el * 256u / mo.dur;
    for (i = 0; i < P_COUNT; i++) {
        if (ny_is_setting(i) || i == P_MOOD || ((mo.done[i >> 5] >> (i & 31u)) & 1u))
            continue;                              /* (the mood changed at once: never one in between) */
        ny.p[i] = morph_slides(i) ? (int16_t)(mo.from[i] + (mo.to[i] - mo.from[i]) * (int32_t)k / 256)
                                  : (k >= 128u ? mo.to[i] : mo.from[i]);
    }
    if (k >= 256u) {
        mo.on = 0;
        store_mark();
    }
}
static void morph_to_ms(const int16_t *v, uint32_t ms);
static void morph_to(const int16_t *v)
{
    morph_to_ms(v, ny.p[P_MORPH] ? NY_GFADE10[ny.p[P_MORPH]] * 100u : 1u);   /* (MORPH at 0: at once) */
}
static void morph_to_ms(const int16_t *v, uint32_t ms)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++) {
        mo.from[i] = ny.p[i];
        mo.to[i] = v[i];
    }
    for (i = 0; i < (P_COUNT + 31) / 32; i++)
        mo.done[i] = 0;
    ny.p[P_MOOD] = v[P_MOOD];                      /* (the mood changes at once) */
    mo.t0 = fm1_ms;
    mo.dur = ms ? ms : 1u;
    mo.on = 1;
    morph_step();
}

/* ------------------------------------------------------------- presets --- */
/* the PRESETS list: the 20 factory moods, then the user slots that hold a sound. P_PRESET is the entry: 0..19
 * factory, 20 + k user slot k */
static uint32_t pl_count(void)
{
    uint32_t n = NY_NPRESET, k;
    for (k = 0; k < NY_USER; k++)
        n += pr_used(k);
    return n;
}
static int32_t pl_entry(uint32_t i)
{
    uint32_t k;
    if (i < NY_NPRESET)
        return (int32_t)i;
    i -= NY_NPRESET;
    for (k = 0; k < NY_USER; k++)
        if (pr_used(k)) {
            if (!i)
                return (int32_t)(NY_NPRESET + k);
            i--;
        }
    return 0;
}
static uint32_t pl_index(int32_t e)
{
    uint32_t i, n = pl_count();
    for (i = 0; i < n; i++)
        if (pl_entry(i) == e)
            return i;
    return 0;
}
static const char *preset_name(int32_t e, char *b)   /* "ARCTIC SPRING", "USER 3" */
{
    if (e < (int32_t)NY_NPRESET)
        return NY_PRESETS[e].name;
    put_u(put_s(b, "USER "), (uint32_t)(e - (int32_t)NY_NPRESET + 1));
    return b;
}
static void preset_load_ms(int32_t e, uint32_t ms, int32_t chord)   /* ms 0: MORPH TIME; chord -1: the preset's */
{
    int16_t v[P_COUNT];
    uint32_t i;
    if (e < (int32_t)NY_NPRESET)
        ny_preset_values((uint32_t)e, v);
    else {
        for (i = 0; i < P_COUNT; i++)
            v[i] = pr_slot((uint32_t)(e - (int32_t)NY_NPRESET))[i];
        pr_melody_recall((uint32_t)(e - (int32_t)NY_NPRESET));   /* (a user preset brings its music box idea) */
    }
    if (chord >= 0)
        v[P_CHORD] = (int16_t)chord;
    if (e != (int32_t)NY_BLANK && (e < (int32_t)NY_NPRESET || !v[P_TXLVL])) {   /* TEXTURE stays as you set it (a user
                                                                      * preset saved with one: its own; BLANK: none) */
        static const int8_t TXP[6] = {P_TXTYPE, P_TXLVL, P_TXDENS, P_TXTONE, P_TXOCT, P_TXGR};
        for (i = 0; i < 6u; i++)
            v[TXP[i]] = ny.p[TXP[i]];
    }
    if (e != (int32_t)NY_BLANK && (e < (int32_t)NY_NPRESET || !(v[P_TREC] | v[P_TWOB] | v[P_TAGE] | v[P_TWEAR]))) {   /* the TAPE too */
        for (i = P_TREC; i <= P_TWEAR; i++)
            v[i] = ny.p[i];
    }
    if (e != (int32_t)NY_BLANK && (e < (int32_t)NY_NPRESET ||   /* the FX SENDs the same (BLANK: all 100) */
                                   v[P_SDRONE] + v[P_SNOISE] + v[P_STX] + v[P_SBOX] == 400)) {
        for (i = P_SDRONE; i <= P_SBOX; i++)
            v[i] = ny.p[i];
    }
    if (ms)
        morph_to_ms(v, ms);
    else
        morph_to(v);
    ny.p[P_PRESET] = (int16_t)e;
    ui.pr_edited = 0;
    ui.pr_ms = fm1_ms + 2500u;
    ui.edit_ms = 0;
    store_mark();
}
static void preset_load(int32_t e) { preset_load_ms(e, 0u, -1); }
static void preset_step(int32_t d)             /* PRESETS: the next in the list (at either end: the same, unedited) */
{
    int32_t i = (int32_t)pl_index(ny.p[P_PRESET]) + d, n = (int32_t)pl_count();
    preset_load(pl_entry((uint32_t)(i < 0 ? 0 : i >= n ? n - 1 : i)));
}

/* ------------------------------------------------------------- input --- */
/* a parameter's top: INSTRUMENT and AUTO PAD offer the mood's 3 (BLANK: all of them) */
static int32_t param_max(int32_t pi)
{
    return pi == P_INSTR ? ph_instr_max() : pi == P_PAD ? ph_pad_max() : NY_P[pi].max;
}
static void param_set(int32_t pi, int32_t v)
{
    const ny_param_t *p = &NY_P[pi];
    int32_t mx = param_max(pi);
    v = v < p->min ? p->min : v > mx ? mx : v;
    mo.done[pi >> 5] |= 1u << (pi & 31);           /* (out of a running MORPH) */
    if (v != ny.p[pi]) {
        ny.p[pi] = (int16_t)v;
        if (!ny_is_setting((uint32_t)pi))
            ui.pr_edited = 1;
        store_mark();                              /* (kept over a power-off, 3 s after the last change) */
        cc_out(pi);
    }
}
static void show(int32_t pi)                   /* the value full screen for 1.6 s */
{
    if (ui.page == PG_MIX && !ui.rehearse && !ui.perf &&
        (pi == P_MDRONE || pi == P_MBOX || pi == P_MPAD || pi == P_NLVL || pi == P_TXLVL || is_send(pi))) {   /* MIX: the mixer stays */
        ui.mix_pi = pi;                            /* (and that channel is lit, its name and value below) */
        ui.mix_ms = fm1_ms + 1600u;
        ui.edit_ms = 0;
        return;
    }
    ui.edit_pi = pi;
    ui.edit_ms = fm1_ms + 1600u;
    ui.pr_ms = 0;                                  /* (a knob turned: its value, not the mood's name) */
    ui.kick = 160;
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
    ui.last[pg_group(pg)] = (uint8_t)pg;
}

static void button(uint32_t b)
{
    uint32_t s;
    if (ui.save) {                                 /* SAVE: SAVE again stores; any other button cancels */
        ui.save = 0;
        ui.full = 1;
        if (b == BT_SAVE) {
            char t[16];
            if (pr_save(ui.save_slot) == 0) {
                ny.p[P_PRESET] = (int16_t)(NY_NPRESET + ui.save_slot);
                ui.pr_edited = 0;
                store_mark();
                say("SAVED TO ", preset_name(ny.p[P_PRESET], t), 1);
            } else {
                say("NOT SAVED", "", 1);
            }
        }
        return;
    }
    for (s = 0; s < 3u; s++)                       /* SEL ARP SEQ: the scenes (tap: recall; hold: store) */
        if (b == SCENE_BT[s]) {
            ui.sc_down[s] = stamp(fm1_ms);
            return;
        }
    if (b == BT_FX && ui.page == PG_MIX) {         /* MIX: FX held + K1..K4 the FX sends; a tap: the FX pages (on release) */
        ui.fx_down = stamp(fm1_ms);
        ui.fx_used = 0;
        return;
    }
    switch (b) {
    case BT_HOME: case BT_FX: case BT_LFO: case BT_ENV: case BT_EDIT: {   /* a group: its next page, round; */
        if (b == BT_HOME)
            ui.home_down = stamp(fm1_ms);
        uint32_t g = b == BT_HOME ? GP_VOICE : b == BT_FX ? GP_FX : b == BT_LFO ? GP_LFO : b == BT_ENV ? GP_ENV : GP_SETUP;
        if (pg_group(ui.page) != g)                /* from another group: back to its page shown last */
            page_go(ui.last[g]);
        else
            page_go(ui.page + 1u >= GP_FIRST[g + 1u] ? GP_FIRST[g] : ui.page + 1u);
        break;
    }
    case BT_SAVE: {                                /* the slot: this user preset's, else the first empty one */
        uint32_t k = 0;
        if (ny.p[P_PRESET] >= (int32_t)NY_NPRESET)
            k = (uint32_t)(ny.p[P_PRESET] - (int32_t)NY_NPRESET);
        else
            while (k + 1u < NY_USER && pr_used(k))
                k++;
        ui.save = 1;
        ui.save_slot = (uint8_t)k;
        ui.full = 1;
        break;
    }
    case BT_OCTDN:
    case BT_OCTUP:                                 /* TRANSPOSE a semitone; both: back to 0 */
        param_set(P_TRANS, (fm1_in.buttons & 3u) == 3u ? 0 : ny.p[P_TRANS] + (b == BT_OCTUP ? 1 : -1));
        show(P_TRANS);
        break;
    case BT_GLO: ui.glo_down = stamp(fm1_ms); break;   /* tap: CLEAN; held 1 s: AUTO (glo_poll) */
    case BT_PLAY: ny.drone ^= 1u; break;
    case BT_REC: ui.rec_down = stamp(fm1_ms); ui.rec_used = 0; break;   /* tap / hold / + a knob: rec_poll */
    }
}

/* REC: a tap, the keys play the instrument (or, again, the last phrase becomes the tape); held 2 s, the tape erased
 * (a bar fills from 0.4 s; let go before: nothing); a knob turned while held is a voice mute, nothing else */
/* REC's two actions (the button, MIDI CC 114 / 119): a tap: play mode, or done (the last phrase into the box); erase */
static void rec_tap(void)
{
    ui.full = 1;
    ui.rkeys = 0;
    if (!ui.rehearse) {
        ui.rehearse = 1;
        phrase_send(PE_REHEARSE, 0, 0);
        ui.msg_ms = 0;
    } else {
        ui.rehearse = 0;
        phrase_send(PE_COMMIT, 0, 0);
        say("IN THE MUSIC BOX", "", 1);
    }
}
static void rec_erase(void)
{
    ui.rehearse = 0;
    ui.rkeys = 0;
    ui.full = 1;
    phrase_send(PE_ERASE, 0, 0);
    say("MUSIC BOX EMPTY", "", 1);
}
static void rec_poll(uint32_t rel)
{
    uint32_t t;
    if (!ui.rec_down)
        return;
    t = fm1_ms - ui.rec_down;
    if (((rel >> BT_REC) & 1u) || !((fm1_in.buttons >> BT_REC) & 1u)) {   /* let go */
        ui.rec_down = 0;
        if (ui.rec_used)
            return;
        if (t < 400u) {
            rec_tap();
        } else {
            say("MUSIC BOX", "  -", 0);
        }
        return;
    }
    if (ui.rec_used || t < 400u)
        return;
    if (t >= 2000u) {
        ui.rec_down = 0;
        rec_erase();
    } else {
        static const char *const BAR[5] = {"  .    ", "  ..   ", "  ...  ", "  .... ", "  ....."};
        uint32_t k = (t - 400u) * 5u / 1600u;
        say("EMPTY THE BOX", BAR[k > 4u ? 4u : k], 0);
    }
}

static void auto_set(uint32_t on);
static void glo_poll(uint32_t rel)             /* GLO: a tap, CLEAN (the mood alone); held 1 s, AUTO on / off */
{
    if (!ui.glo_down)
        return;
    if (((rel >> BT_GLO) & 1u) || !((fm1_in.buttons >> BT_GLO) & 1u)) {   /* let go first: a tap */
        ui.glo_down = 0;
        ui.perf ^= 1u;
        ui.full = 1;
    } else if (fm1_ms - ui.glo_down >= 1000u) {
        ui.glo_down = 0;
        auto_set(!ny.p[P_AUTO]);
    }
}

/* ------------------------------------------------------------- AUTO: the endless player --- */
/* every AUTO TIME (+-20 %, at random) another preset at random (never the same twice), gliding in over 8 s or
 * MORPH TIME if longer, with AUTO CHORDS a random chord half the time; now and then (KEY FX) a random key layer
 * fades in for 15..40 s. It runs while the drone plays (PLAY stopped: it waits) */
static uint32_t au_rand(void)
{
    uint32_t x = ui.au_rng ? ui.au_rng : 0x9E3779B9u ^ fm1_ms;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return ui.au_rng = x;
}
static uint32_t au_span(uint32_t base)         /* base ms, +-20 % */
{
    return base * 4u / 5u + au_rand() % (base * 2u / 5u + 1u);
}
static void au_key_plan(void)                  /* the next key layer: on average every 40 s (100 %) .. 7 min (1 %) */
{
    uint32_t mean = 40u + (uint32_t)(100 - ny.p[P_AKEYS]) * 4u;
    ui.au_key_next = fm1_ms + au_span(mean * 1000u);
}
static void auto_set(uint32_t on)               /* (GLO held) */
{
    param_set(P_AUTO, (int32_t)on);
    say("AUTOPLAY ", on ? "ON" : "OFF", 1);
}
static void auto_poll(void)
{
    static uint8_t was;
    uint32_t now = fm1_ms;
    if (ny.p[P_AUTO] != was) {                 /* turned on (GLO, its knob, a CC, a power-on with it on): the drone
                                                * plays, the clocks start; off: its key layer goes */
        was = (uint8_t)ny.p[P_AUTO];
        if (was) {
            ui.au_on_ms = now;
            ny.drone = 1;
            ui.au_paused = 0;
            ui.au_next = now + au_span((uint32_t)ny.p[P_ATIME] * 60000u);
            au_key_plan();
        } else if (ui.au_key >= 0) {
            ny.gkeys &= ~(1u << ui.au_key);
            ui.au_key = -1;
        }
    }
    if (!ny.p[P_AUTO])
        return;
    if (!ny.drone) {                           /* PLAY stopped: the clocks wait */
        if (!ui.au_paused)
            ui.au_paused = stamp(now);
        return;
    }
    if (ui.au_paused) {
        uint32_t d = now - ui.au_paused;
        ui.au_next += d;
        ui.au_key_next += d;
        ui.au_key_end += d;
        ui.au_paused = 0;
    }
    if ((int32_t)(now - ui.au_next) >= 0) {
        uint32_t n = pl_count(), i = pl_index(ny.p[P_PRESET]), j = i;
        int32_t chord = -1;
        char t[16];
        while (n > 2u && (j == i || pl_entry(j) == (int32_t)NY_BLANK))   /* (never BLANK: nothing to hear in it) */
            j = au_rand() % n;
        if (ny.p[P_ACHORD] && (au_rand() & 1u))
            chord = (int32_t)(1u + au_rand() % (NY_NCHORD - 1u));
        preset_load_ms(pl_entry(j), ny.p[P_MORPH] && NY_GFADE10[ny.p[P_MORPH]] > 80u ? NY_GFADE10[ny.p[P_MORPH]] * 100u : 8000u,
                       chord);
        ui.au_next = now + au_span((uint32_t)ny.p[P_ATIME] * 60000u);
        say("AUTO  ", preset_name(ny.p[P_PRESET], t), 1);
    }
    if (ui.au_key >= 0 && (int32_t)(now - ui.au_key_end) >= 0) {   /* its key layer: let go (it fades out) */
        ny.gkeys &= ~(1u << ui.au_key);
        ui.au_key = -1;
        au_key_plan();
    }
    if (ny.p[P_AKEYS] && ui.au_key < 0 && (int32_t)(now - ui.au_key_next) >= 0) {
        uint32_t k = au_rand() % GR_KEYS;
        if (!((ny.gkeys >> k) & 1u)) {         /* (not one the player holds) */
            char t[20];
            ny.gkeys |= 1u << k;
            ui.au_key = (int8_t)k;
            ui.au_key_end = now + 15000u + au_rand() % 25000u;
            put_s(put_u(put_s(t, "AUTO  KEY "), k + 1u), "  ");
            say(t, NY_CLOUD[k].name, 0);
        } else {
            au_key_plan();
        }
    }
}

/* SEL ARP SEQ: a tap (under 0.4 s) recalls the scene (MORPH); held, a bar fills and at 1 s the sound is stored;
 * let go between the two: nothing (so a slow tap never stores, and a short hold never wipes the sound with a recall).
 * The button's own debounced state decides, not only its release edge (a release seen late is still a release). */
#define SC_TAP 400u
#define SC_HOLD 1000u
static void scenes_poll(uint32_t rel)
{
    static const char *const N[3] = {"SCENE A", "SCENE B", "SCENE C"};
    static const char *const BAR[5] = {"  .    ", "  ..   ", "  ...  ", "  .... ", "  ....."};
    uint32_t s;
    for (s = 0; s < 3u; s++) {
        uint32_t held, t;
        if (!ui.sc_down[s])
            continue;
        held = (fm1_in.buttons >> SCENE_BT[s]) & 1u;
        t = fm1_ms - ui.sc_down[s];
        if (held && !((rel >> SCENE_BT[s]) & 1u)) {
            if (t >= SC_HOLD) {
                ui.sc_down[s] = 0;
                if (pr_save(NY_SCENE0 + s) == 0) {
                    ui.sc_on = (int8_t)s;
                    say(N[s], " STORED", 1);
                } else {
                    say(N[s], " NOT STORED", 0);
                }
            } else if (t >= SC_TAP) {                /* holding: the bar to STORE */
                char m[24];
                uint32_t k = (t - SC_TAP) * 5u / (SC_HOLD - SC_TAP);
                put_s(put_s(m, " STORE"), BAR[k > 4u ? 4u : k]);
                say(N[s], m, 0);
            }
            continue;
        }
        ui.sc_down[s] = 0;                           /* let go */
        if (t >= SC_TAP) {
            say(N[s], "  -", 0);                     /* between a tap and a hold: nothing */
        } else if (pr_used(NY_SCENE0 + s)) {
            morph_to(pr_slot(NY_SCENE0 + s));
            ui.pr_edited = 1;
            ui.sc_on = (int8_t)s;
            say(N[s], "", 1);
        } else {
            say(N[s], " EMPTY: HOLD TO STORE", 0);
        }
    }
}

/* the keys: grain layers. HOLD: on while held; LATCH: a press turns it on or off */
static void key_down(uint32_t k)
{
    char t[40];                                    /* ("KEY 12  TEXTURE GRAINS OFF": 26 and its end) */
    if (k >= GR_KEYS)
        return;
    if (ui.rehearse) {                             /* REC: the instrument */
        ui.rkeys |= 1u << k;
        phrase_send(PE_ON, 53u + k, 100u);
        return;
    }
    if (ui.page == PG_TEXTURE && !ui.perf) {       /* TEXTURE: the key picks its grains (one; again: off) */
        ui.tgkeys |= 1u << k;
        param_set(P_TXGR, ny.p[P_TXGR] == (int32_t)k + 1 ? 0 : (int32_t)k + 1);
        put_s(put_u(put_s(t, "KEY "), k + 1u), ny.p[P_TXGR] ? "  TEXTURE GRAINS  " : "  TEXTURE GRAINS OFF");
        say(t, ny.p[P_TXGR] ? NY_TGPAT[k].name : "", ny.p[P_TXGR] != 0);
        return;
    }
    if (ny.p[P_GLATCH]) {                          /* LATCH: a tap on, a tap off */
        ny.gkeys ^= 1u << k;
    } else if ((ui.glatch >> k) & 1u) {            /* HOLD, a latched key: a tap lets it go */
        ui.glatch &= ~(1u << k);
        ny.gkeys &= ~(1u << k);
        ui.key_t[k] = 0;                           /* (so this tap doesn't start a double tap) */
        put_s(put_u(put_s(t, "KEY "), k + 1u), "  -  ");
        say(t, NY_CLOUD[k].name, 0);
        return;
    } else {                                       /* HOLD: while held; a double tap latches it */
        uint32_t now = fm1_ms;
        ny.gkeys |= 1u << k;
        if (ui.key_t[k] && now - ui.key_t[k] < 350u) {
            ui.glatch |= 1u << k;
            ui.key_t[k] = 0;
            put_s(put_u(put_s(t, "KEY "), k + 1u), "  LATCHED  ");
            say(t, NY_CLOUD[k].name, 1);
            return;
        }
        ui.key_t[k] = stamp(now);
    }
    put_s(put_u(put_s(t, "KEY "), k + 1u), (ny.gkeys >> k) & 1u ? "  +  " : "  -  ");
    say(t, NY_CLOUD[k].name, (ny.gkeys >> k) & 1u);
}
static void key_up(uint32_t k)
{
    if (k < GR_KEYS && (ui.tgkeys >> k) & 1u) {   /* (pressed on TEXTURE: nothing to let go) */
        ui.tgkeys &= ~(1u << k);
        return;
    }
    if (ui.rehearse && k < GR_KEYS) {
        ui.rkeys &= ~(1u << k);
        phrase_send(PE_OFF, 53u + k, 0);
        return;
    }
    if (k < GR_KEYS && !ny.p[P_GLATCH] && !((ui.glatch >> k) & 1u))   /* (a latched one stays) */
        ny.gkeys &= ~(1u << k);
}

/* a CC (0..127) onto parameter pi's whole range */
static void cc_set(int32_t pi, uint32_t v)
{
    const ny_param_t *p;
    int32_t was, mx;
    if (pi < 0)
        return;
    p = &NY_P[pi];
    mx = param_max(pi);                            /* (the whole CC range over what can be picked) */
    was = ny.p[P_CCOUT];                           /* (a CC in is not echoed out) */
    ny.p[P_CCOUT] = 0;
    param_set(pi, p->min + ((int32_t)v * (mx - p->min) + 63) / 127);
    ny.p[P_CCOUT] = (int16_t)was;
}

/* MIDI in, USB and the TRS jack alike (one queue, bsp usb.c), any channel:
 *   notes F3..G5: the keys' grain layers; program change: the PRESETS list; CC 16-19 the shown page's K1-K4 and
 *   the CCMAP above (the same numbers go out with CC OUT); clock (F8): MIDI CLOCK SYNC; START / CONTINUE: the drone
 *   on (and the LFOs from the top), STOP and CC 120 / 123: off */
static void midi_poll(void)
{
    if (midi_in_overflow) {                        /* a broken stream: drop it */
        mi_r = mi_w;
        midi_in_overflow = 0;
        return;
    }
    while (mi_r != mi_w) {
        uint32_t pkt = midi_in_q[mi_r % MQ], st = (pkt >> 8) & 0xF0u, b0 = (pkt >> 8) & 0xFFu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24 & 0x7Fu, t = midi_in_ms[mi_r % MQ];
        mi_r++;
        if (b0 == 0xF8u) {                         /* MIDI clock, 24 a beat: the tempo over the last beat */
            ui.ck_ms[ui.ck_n++ & 31u] = t;
            ui.ck_last = t;
            if (ui.ck_n > 24u) {
                uint32_t dt = t - ui.ck_ms[(ui.ck_n - 25u) & 31u], q;
                if (dt >= 100u && dt <= 3000u) {   /* 20 .. 600 BPM */
                    q = dt * NY_FS / 1000u;
                    ny.spq = ny.spq && (q > ny.spq ? q - ny.spq : ny.spq - q) < ny.spq / 8u ? (ny.spq * 3u + q) / 4u : q;
                }
            }
            continue;
        }
        if (b0 == 0xFAu || b0 == 0xFBu) {          /* START, CONTINUE */
            ny.drone = 1;
            if (b0 == 0xFAu)
                ny.clk_start++;
            continue;
        }
        if (b0 == 0xFCu) {                         /* STOP */
            ny.drone = 0;
            continue;
        }
        if (st == 0xC0u) {                         /* program change: the PRESETS list */
            if (d1 < pl_count())
                preset_load(pl_entry(d1));
            continue;
        }
        if (ui.rehearse && (st == 0x90u || st == 0x80u)) {   /* REC: any note plays the instrument */
            if (d1 >= 53u && d1 < 53u + GR_KEYS)  /* (and lights its key, if it has one) */
                ui.rkeys = st == 0x90u && d2 ? ui.rkeys | 1u << (d1 - 53u) : ui.rkeys & ~(1u << (d1 - 53u));
            phrase_send(st == 0x90u && d2 ? PE_ON : PE_OFF, d1, d2);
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
        if (d1 == 114u || d1 == 119u) {         /* REC by MIDI: 114 a tap (play mode / done), 119 erase; on a rise */
            static uint8_t hi[2];               /* (through 64: a button's press, a pedal's down) */
            uint32_t w = d1 == 119u, on = d2 >= 64u;
            if (on && !hi[w]) {
                if (w)
                    rec_erase();
                else
                    rec_tap();
            }
            hi[w] = (uint8_t)on;
        } else if (d1 >= 16u && d1 <= 19u)
            cc_set(slot_of(ui.page, d1 - 16u), d2);
        else if (d1 == 120u || d1 == 123u) {
            ny.drone = 0;
            ny.gkeys = 0;
            ui.glatch = 0;
        } else
            cc_set(cc_param(d1), d2);
    }
}

static void ui_poll(void)                      /* buttons, knobs, MIDI: often, also while the screen sends */
{
    uint32_t i, rel = 0, pressed, keys = fm1_in.notes, d = keys ^ ui.keys, rec = (fm1_in.buttons >> BT_REC) & 1u;
    for (i = 0; d && i < GR_KEYS; i++)             /* the keys: grain layers */
        if ((d >> i) & 1u) {
            if ((keys >> i) & 1u)
                key_down(i);
            else
                key_up(i);
        }
    ui.keys = keys;
    pressed = fm1_input_edges(&rel);
    if (pressed)
        ui.touched = 1;
    for (i = 0; i < 14u; i++)
        if ((pressed >> i) & 1u)
            button(i);
    scenes_poll(rel);
    glo_poll(rel);
    rec_poll(rel);
    if (ui.fx_down && (((rel >> BT_FX) & 1u) || !((fm1_in.buttons >> BT_FX) & 1u))) {   /* FX let go (MIX) */
        ui.fx_down = 0;
        if (!ui.fx_used)
            page_go(ui.last[GP_FX]);
        ui.full = 1;
    }
    if (ui.home_down) {                            /* HOME held: straight to the MUSIC BOX page (a tap: the next page) */
        if (((rel >> BT_HOME) & 1u) || !((fm1_in.buttons >> BT_HOME) & 1u))
            ui.home_down = 0;
        else if (fm1_ms - ui.home_down >= 600u) {
            ui.home_down = 0;
            page_go(PG_MELODY);
            ui.full = 1;
        }
    }
    auto_poll();
    if (ny.spq && fm1_ms - ui.ck_last > 600u) {    /* the clock stopped: free running again */
        ny.spq = 0;
        ui.ck_n = 0;
    }
    for (i = 0; i < FM1_NENC; i++) {
        int32_t s = fm1_enc_take(i), pi, k;
        uint32_t now = fm1_ms, dt;
        const page_t *pg = &PAGES[ui.page];
        if (!s)
            continue;
        ui.touched = 1;
        if (ui.save) {                             /* SAVE: K1 or PRESETS choose the slot */
            if (i == EN_K1 || i == EN_PRESETS) {
                k = (int32_t)ui.save_slot + (s > 0 ? 1 : -1);
                ui.save_slot = (uint8_t)(k < 0 ? 0 : k >= (int32_t)NY_USER ? NY_USER - 1u : (uint32_t)k);
            }
            continue;
        }
        if (i == EN_SELECT) {                      /* SELECT: the pages, one a click */
            int32_t n = (int32_t)ui.page + (s > 0 ? 1 : -1);
            page_go((uint32_t)(n < 0 ? 0 : n >= PG_REC ? PG_REC - 1 : n));
            continue;
        }
        if (i == EN_PRESETS) {                     /* the presets, one a click, loaded as they come */
            preset_step(s > 0 ? 1 : -1);
            continue;
        }
        dt = now - ui.enc_ms[i];
        ui.enc_ms[i] = now;
        if (ui.fx_down && ui.page == PG_MIX && i >= EN_K1 && i < EN_K1 + 4) {   /* MIX, FX held: the channels' FX SENDs */
            pi = MIX_SEND[i - EN_K1];
            param_set(pi, ny.p[pi] + accel(pi, s, dt));
            ui.fx_used = 1;
            show(pi);
            continue;
        }
        if (rec && i >= EN_K1 && i < EN_K1 + 4) {  /* REC held: K1..K4 mute (left) or unmute (right) a voice */
            ui.rec_used = 1;
            pi = P_MUTE1 + (int32_t)(i - EN_K1);
            param_set(pi, s < 0);
            show(pi);
            continue;
        }
        if (i == EN_ALGO) {
            if (pg->alg >= 0) {                    /* a page's own (PITCH: CHORD, REVERB: SHIMMER) */
                param_set(pg->alg, ny.p[pg->alg] + accel(pg->alg, s, dt));
                show(pg->alg);
            } else if (pg->voices) {                      /* ALL: the four voices together */
                if (ui.page == PG_WAVE) {          /* (WAVE: the next wave for all four) */
                    int32_t w = ny.p[P_WAV1] + (s > 0 ? 1 : -1);
                    for (k = 0; k < 4; k++)
                        param_set(P_WAV1 + k, w);
                } else {
                    int32_t dd = accel(slot_of(ui.page, 0), s, dt);
                    for (k = 0; k < 4; k++)
                        param_set(slot_of(ui.page, (uint32_t)k), ny.p[slot_of(ui.page, (uint32_t)k)] + dd);
                }
                show(FOCUS_ALL);
            }
            continue;
        }
        pi = slot_of(vpage(), i - EN_K1);
        if (pi >= P_PIT2 && pi <= P_PIT4 && ny.p[P_CHORD]) {   /* a CHORD: its notes become the voices' tuning */
            for (k = 1; k < 4; k++)
                param_set(P_PIT1 + k, ny_base_pitch((uint32_t)k) / (64 / NY_PIT_UNIT));
            param_set(P_CHORD, 0);
        }
        param_set(pi, ny.p[pi] + accel(pi, s, dt));
        show(pi);
    }
    midi_poll();
    morph_step();
}
static void gfx_poll(void)                     /* (not before the main loop: the splash is sent before the scan runs) */
{
    if (ui.live)
        ui_poll();
}

/* an LED's level: 0 dark, 1 a dim glow (it has a job), 2 lit (it is on), 3 breathing (press me) */
enum { LED_OFF, LED_DIM, LED_ON, LED_BREATH };
static void led_set(uint32_t id, uint32_t m)
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id) {
                uint8_t bit = (uint8_t)(1u << r);
                fm1_led[p] = m == LED_ON ? (uint8_t)(fm1_led[p] | bit) : (uint8_t)(fm1_led[p] & ~bit);
                fm1_led_dim[p] = m == LED_DIM ? (uint8_t)(fm1_led_dim[p] | bit) : (uint8_t)(fm1_led_dim[p] & ~bit);
                fm1_led_mid[p] = m == LED_DIM ? (uint8_t)(fm1_led_mid[p] | bit) : (uint8_t)(fm1_led_mid[p] & ~bit);
                fm1_led_breath[p] = m == LED_BREATH ? (uint8_t)(fm1_led_breath[p] | bit) : (uint8_t)(fm1_led_breath[p] & ~bit);
            }
}

/* every button has a job: it glows; on (its pages, PLAY, a stored scene, a transpose, a mute) it is lit; PLAY
 * breathes while the drone is stopped, SAVE while it waits for the second press */
static void ui_leds(void)
{
    uint32_t i, g = pg_group(ui.page);
    for (i = 0; i < 14u; i++) {
        uint32_t m = LED_DIM;
        switch (i) {
        case BT_HOME: m = g == GP_VOICE ? LED_ON : LED_DIM; break;
        case BT_FX: m = g == GP_FX ? LED_ON : LED_DIM; break;
        case BT_LFO: m = g == GP_LFO ? LED_ON : LED_DIM; break;
        case BT_ENV: m = g == GP_ENV ? LED_ON : LED_DIM; break;
        case BT_EDIT: m = g == GP_SETUP ? LED_ON : LED_DIM; break;
        case BT_SAVE: m = ui.save ? LED_BREATH : LED_DIM; break;
        case BT_SEL: m = pr_used(NY_SCENE0) ? LED_ON : LED_DIM; break;
        case BT_ARP: m = pr_used(NY_SCENE0 + 1u) ? LED_ON : LED_DIM; break;
        case BT_SEQ: m = pr_used(NY_SCENE0 + 2u) ? LED_ON : LED_DIM; break;
        case BT_OCTDN: m = ny.p[P_TRANS] < 0 ? LED_ON : LED_DIM; break;
        case BT_OCTUP: m = ny.p[P_TRANS] > 0 ? LED_ON : LED_DIM; break;
        case BT_REC: m = ui.rehearse ? LED_BREATH : ny_phr.n || ny.p[P_MUTE1] | ny.p[P_MUTE2] | ny.p[P_MUTE3] | ny.p[P_MUTE4] ? LED_ON : LED_DIM; break;
        case BT_PLAY: m = ny.drone ? LED_ON : LED_BREATH; break;
        case BT_GLO: m = ui.perf ? LED_ON : LED_DIM; break;
        }
        led_set(i, m);
    }
    for (i = 0; i < 27u; i++)                      /* a key lit while its layer sounds (fading out too); REC: while held */
        led_set(14u + i, ui.rehearse ? ((ui.rkeys >> i) & 1u ? LED_ON : LED_OFF)
                         : ui.page == PG_TEXTURE && !ui.perf ?   /* TEXTURE: its grains' key, lit on each step */
                               (ny.p[P_TXGR] != (int32_t)i + 1 ? LED_OFF : tg.blk - tg.hit_blk < MS2B(70u) ? LED_ON : LED_DIM)
                         : ((ny.gkeys >> i) & 1u) || gr.fade[i] > 0 ? LED_ON : LED_OFF);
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
/* value v of parameter pi as a number and a unit; brief: the small columns */
static void value_text_v(int32_t pi, int32_t v, char *num, char *unit, uint32_t brief)
{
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
        if (ny_synced()) {
            put_s(num, NY_DDIV_NAME[(uint32_t)v * NY_DDIV_N / 128u]);
            break;
        }
        if (m10 >= 10000u) { put_fix(num, m10, 10000u, 2u); put_s(unit, brief ? "s" : " s"); }
        else { put_u(num, (m10 + 5u) / 10u); put_s(unit, brief ? "ms" : " ms"); }
        break;
    }
    case FMT_FADE: put_fix(num, NY_GFADE10[v], 10u, NY_GFADE10[v] >= 100u ? 0u : 1u); put_s(unit, brief ? "s" : " s"); break;
    case FMT_LATCH: put_s(num, v ? "LATCH" : "HOLD"); break;
    case FMT_OCT:
        if (v > 0) *num++ = '+'; else if (v < 0) { *num++ = '-'; v = -v; }
        num = put_u(num, (uint32_t)v);
        if (brief)                               /* ("+1 OCT" in the small columns, the unit with the number) */
            put_s(num, " OCT");
        else
            put_s(unit, " OCT");
        break;
    case FMT_SEMI:
        if (v > 0) *num++ = '+'; else if (v < 0) { *num++ = '-'; v = -v; }
        put_u(num, (uint32_t)v);
        put_s(unit, brief ? "st" : " st");
        break;
    case FMT_MUTE: put_s(num, v ? "MUTED" : "ON"); break;
    case FMT_CHORD: put_s(num, NY_CHORD_NAME[v]); break;
    case FMT_MIN: put_u(num, (uint32_t)v); put_s(unit, brief ? "m" : " min"); break;
    case FMT_SNAP: put_s(num, brief ? NY_SNAP_BRIEF[v] : NY_SNAP_NAME[v]); break;
    case FMT_ONOFF: put_s(num, v ? "ON" : "OFF"); break;
    case FMT_LRATE: {
        uint32_t h = NY_LFO_HZ100[v];
        if (ny_synced()) {                         /* MIDI CLOCK: a note division */
            put_s(num, NY_LDIV_NAME[(uint32_t)v >> 3]);
            break;
        }
        if (h < 100u) put_fix(num, h, 100u, 2u);
        else if (h < 1000u) put_fix(num, h, 100u, 1u);
        else put_u(num, (h + 50u) / 100u);
        put_s(unit, brief ? "Hz" : " Hz");
        break;
    }
    case FMT_LWAVE: put_s(num, brief ? NY_LWAVE_BRIEF[v] : NY_LWAVE_NAME[v]); break;
    case FMT_LDEST: put_s(num, brief ? NY_LDEST_BRIEF[v] : NY_LDEST_NAME[v]); break;
    case FMT_INSTR: put_s(num, brief ? ph_instr(v)->brief : ph_instr(v)->name); break;
    case FMT_PAD: put_s(num, !v ? "OFF" : brief ? ph_pad(v - 1)->brief : ph_pad(v - 1)->name); break;
    case FMT_TXGR: put_s(num, v <= 0 || v > (int32_t)TG_KEYS ? "OFF" : NY_TGPAT[v - 1].name); break;
    case FMT_TXTYPE: put_s(num, (brief ? NY_TX_BRIEF : NY_TX_NAME)[v < 0 ? 0 : v > 9 ? 9 : v]); break;
    case FMT_XTYPE: put_s(num, brief ? NY_XTYPE_BRIEF[v] : NY_XTYPE_NAME[v]); break;
    case FMT_ORDER: {                              /* "DRV > DLY > REV"; brief "4/6" */
        uint32_t k;
        if (brief) {
            put_s(put_u(num, (uint32_t)v + 1u), "/6");
            break;
        }
        for (k = 0; k < 3u; k++) {
            num = put_s(num, NY_FX_BRIEF[NY_ORDER_FX[v][k]]);
            if (k < 2u)
                num = put_s(num, " > ");
        }
        break;
    }
    }
}
static void value_text(int32_t pi, char *num, char *unit, uint32_t brief)
{
    if (pi >= P_PIT2 && pi <= P_PIT4 && ny.p[P_CHORD])   /* (a CHORD: the note it gives the voice) */
        value_text_v(pi, ny_clamp(ny_base_pitch((uint32_t)(pi - P_PIT1)) / (64 / NY_PIT_UNIT), NY_PIT_MIN, NY_PIT_MAX), num, unit, brief);
    else
        value_text_v(pi, ny.p[pi], num, unit, brief);
}


/* ------------------------------------------------------------- drawing --- */
static int32_t gfx_strlen(const char *t) { int32_t n = 0; while (t[n]) n++; return n; }

/* a small picture of wave w, 28 x 14, at (x, y) */
static void draw_wave_icon(int32_t x, int32_t y, uint32_t w, uint16_t c)
{
    int32_t i, py = 0;
    for (i = 0; i <= 28; i++) {
        uint32_t ph = (uint32_t)i * (0xFFFFFFFFu / 28u);
        int32_t v = ny_clamp(ny_osc(w, ph, 1u, 1u), -32767, 32767), yy = y + 7 - v * 7 / 32767;
        if (i) {
            gfx_aline(x + i - 1, py, x + i, yy, c, 15u);
            gfx_aline(x + i - 1, py + 1, x + i, yy + 1, c, 7u);
        }
        py = yy;
    }
}

#define Y_TOP 26                                  /* the top bar: 0..Y_TOP */
#define Y_BOT 198                                 /* the bottom bar: Y_BOT..240; between them, the mood */

/* the four short labels of the bottom bar */
static const char *tiny_label(uint32_t pg, uint32_t i)
{
    static const char *const V[4] = {"V1", "V2", "V3", "V4"};
    static const char *const T[PG_COUNT][4] = {
        [PG_NOISE] = {"TYPE", "MOTION", "TONE", "LEVEL"}, [PG_TEXTURE] = {"TYPE", "DENSITY", "TONE", "LEVEL"}, [PG_REVERB] = {"SIZE", "MOD", "TONE", "MIX"},
        [PG_DELAY] = {"TIME", "FDBK", "MOD", "MIX"}, [PG_DRIVE] = {"TYPE", "DRIVE", "TONE", "MIX"},
        [PG_GRAINS] = {"KEYS", "IN", "OUT", "LEVEL"}, [PG_LFO1] = {"RATE", "DEPTH", "WAVE", "TARGET"},
        [PG_LFO2] = {"RATE", "DEPTH", "WAVE", "TARGET"}, [PG_LFO3] = {"RATE", "DEPTH", "WAVE", "TARGET"},
        [PG_SWELL] = {"TIME", "DEPTH", "FADE IN", "OUT"}, [PG_SETUP] = {"MORPH", "TUNING", "SYNC", "CC OUT"},
        [PG_AUTO] = {"AUTO", "TIME", "KEY FX", "CHORDS"}, [PG_MIX] = {"DRONE", "NOISE", "TEXTURE", "BOX"},
        [PG_MELODY] = {"INSTR", "FIT", "VARY", "CHANCE"}, [PG_PAD] = {"PAD", "SWELL", "TONE", "CHANCE"},
        [PG_MTAPE] = {"REC", "WOBBLE", "AGE", "WEAR"}, [PG_REC] = {"INSTR", "FIT", "BOX", "DRONE"}};
    if (PAGES[pg].voices)
        return V[i];
    if (pg == PG_CHAIN)
        return i ? NY_FX_BRIEF[NY_ORDER_FX[ny.p[P_ORDER]][i - 1u]] : "ORDER";
    return T[pg][i];
}

static int32_t text_mid(int32_t y, const ny_font_t *f, const char *t, uint16_t c)   /* centred */
{
    return gfx_text((240 - gfx_text_w(f, t)) / 2, y, f, t, c);
}

static int32_t mtape_on(void) { return ny.p[P_TREC] || ny.p[P_TWOB] || ny.p[P_TAGE] || ny.p[P_TWEAR]; }

/* a cassette, w x h around (cx, cy), line art; its reels turned to rot (0..1023); label: on its label (or none) */
static void draw_cassette(int32_t cx, int32_t cy, int32_t w, int32_t h, uint32_t rot, const char *label, uint16_t c,
                          uint32_t a)
{
    int32_t x0 = cx - w / 2, x1 = cx + w / 2, y0 = cy - h / 2, y1 = cy + h / 2, r = h / 7 + 1, k, rx = w / 6;
    int32_t cr = w / 24 + 1;                     /* the corners, cut */
    gfx_aline(x0 + cr, y0, x1 - cr, y0, c, a); gfx_aline(x0 + cr, y1, x1 - cr, y1, c, a);
    gfx_aline(x0, y0 + cr, x0, y1 - cr, c, a); gfx_aline(x1, y0 + cr, x1, y1 - cr, c, a);
    gfx_aline(x0, y0 + cr, x0 + cr, y0, c, a); gfx_aline(x1 - cr, y0, x1, y0 + cr, c, a);
    gfx_aline(x0, y1 - cr, x0 + cr, y1, c, a); gfx_aline(x1 - cr, y1, x1, y1 - cr, c, a);
    if (w >= 60) {                               /* the label, the window, the head opening, the screws */
        int32_t ly0 = y0 + h / 10, ly1 = cy - h / 8, wy0 = cy - h / 12, wy1 = cy + h / 4;
        gfx_aline(x0 + w / 14, ly0, x1 - w / 14, ly0, c, a / 2u); gfx_aline(x0 + w / 14, ly1, x1 - w / 14, ly1, c, a / 2u);
        gfx_aline(x0 + w / 14, ly0, x0 + w / 14, ly1, c, a / 2u); gfx_aline(x1 - w / 14, ly0, x1 - w / 14, ly1, c, a / 2u);
        if (label)
            gfx_text(cx - gfx_text_w(&F_LABEL, label) / 2, (ly0 + ly1) / 2 - 6, &F_LABEL, label, C_INK);
        gfx_aline(cx - w / 4, wy0, cx + w / 4, wy0, C_RULE, 15u); gfx_aline(cx - w / 4, wy1, cx + w / 4, wy1, C_RULE, 15u);
        gfx_aline(cx - w / 4, wy0, cx - w / 4, wy1, C_RULE, 15u); gfx_aline(cx + w / 4, wy0, cx + w / 4, wy1, C_RULE, 15u);
        gfx_aline(x0 + w / 5, y1, x0 + w / 5 + h / 8, y1 - h / 7, c, a / 2u);
        gfx_aline(x1 - w / 5, y1, x1 - w / 5 - h / 8, y1 - h / 7, c, a / 2u);
        gfx_aline(x0 + w / 5 + h / 8, y1 - h / 7, x1 - w / 5 - h / 8, y1 - h / 7, c, a / 2u);
        gfx_fill(x0 + 4, y0 + 4, 2, 2, c); gfx_fill(x1 - 5, y0 + 4, 2, 2, c);
        gfx_fill(x0 + 4, y1 - 5, 2, 2, c); gfx_fill(x1 - 5, y1 - 5, 2, 2, c);
        cy = (wy0 + wy1) / 2;
        gfx_aline(cx - rx, cy + r, cx + rx, cy + r, C_DIM, 10u);   /* the tape between the reels */
    } else {
        cy += h / 12;
    }
    for (k = -1; k <= 1; k += 2) {               /* the two reels, their spokes turning */
        int32_t rcx = cx + k * rx, j;
        gfx_ellipse(rcx, cy, r, r, 0, 32, c, a);
        if (w >= 60)
            gfx_ellipse(rcx, cy, r / 3 + 1, r / 3 + 1, 0, 32, c, a / 2u);
        for (j = 0; j < 3; j++) {
            uint32_t an = rot + (uint32_t)j * 341u;
            int32_t dx = (NY_SINE[(an + 256u) & 1023u] * (r - 1)) >> 15, dy = (NY_SINE[an & 1023u] * (r - 1)) >> 15;
            if (w >= 60)
                gfx_aline(rcx + dx / 3, cy - dy / 3, rcx + dx, cy - dy, c, a);
            else
                gfx_pix(rcx + dx / 2, cy - dy / 2, c, a);
        }
    }
}

/* a music box, w x h around (cx, cy), line art: the box with its lid open, the pinned cylinder turning to rot (0..1023),
 * the comb, the crank on its right side (turning with it); label: on the box's front (or none). Small (w < 60): the box
 * and the crank. */
static void draw_musicbox(int32_t cx, int32_t cy, int32_t w, int32_t h, uint32_t rot, const char *label, uint16_t c,
                          uint32_t a)
{
    uint32_t an = rot & 1023u;
    int32_t cs = NY_SINE[(an + 256u) & 1023u], sn = NY_SINE[an];
    if (w < 60) {                                /* (the top bar's) */
        int32_t bx0 = cx - w / 2, bx1 = cx + w / 2 - 7, y0 = cy - h / 2, y1 = cy + h / 2, ax = bx1 + 4;
        gfx_aline(bx0, y0, bx1, y0, c, a); gfx_aline(bx0, y1, bx1, y1, c, a);
        gfx_aline(bx0, y0, bx0, y1, c, a); gfx_aline(bx1, y0, bx1, y1, c, a);
        gfx_aline(bx0 + 2, cy - 1, bx1 - 2, cy - 1, c, a / 2u);   /* the cylinder */
        gfx_aline(bx1, cy - 1, ax, cy - 1, c, a / 2u);
        gfx_aline(ax, cy - 1, ax + ((cs * 3) >> 15), cy - 1 - ((sn * 3) >> 15), c, a);
        return;
    }
    {
        int32_t L = h / 6, bw = w - 2 * L - 10, bx0 = cx - w / 2, bx1 = bx0 + bw, y0 = cy - h / 2, y1 = cy + h / 2;
        int32_t lid = h / 7, yb = y0 + lid, rr = h / 8, cyc = yb + rr + h / 12, cx0 = bx0 + bw / 12, cx1 = bx1 - bw / 12;
        int32_t comb = cyc + rr + h / 8, front = comb + h / 12, ax = bx1 + L + 6, ay = cyc, j, ex, ey;
        gfx_aline(bx0, yb, bx0 + lid, y0, c, a / 2u); gfx_aline(bx1, yb, bx1 - lid, y0, c, a / 2u);   /* the lid, open */
        gfx_aline(bx0 + lid, y0, bx1 - lid, y0, c, a / 2u);
        gfx_aline(bx0 + lid + 4, y0 + 3, bx1 - lid - 4, y0 + 3, C_RULE, 15u);
        gfx_aline(bx0, yb, bx1, yb, c, a); gfx_aline(bx0, y1, bx1, y1, c, a);   /* the box */
        gfx_aline(bx0, yb, bx0, y1, c, a); gfx_aline(bx1, yb, bx1, y1, c, a);
        gfx_aline(bx0 + 5, front, bx1 - 5, front, c, a / 2u);                   /* its front panel */
        gfx_aline(bx0 + 5, front, bx0 + 5, y1 - 5, c, a / 2u); gfx_aline(bx1 - 5, front, bx1 - 5, y1 - 5, c, a / 2u);
        gfx_aline(bx0 + 5, y1 - 5, bx1 - 5, y1 - 5, c, a / 2u);
        gfx_aline(cx0, cyc - rr, cx1, cyc - rr, c, a); gfx_aline(cx0, cyc + rr, cx1, cyc + rr, c, a);   /* the cylinder */
        gfx_ellipse(cx0, cyc, rr / 3 + 1, rr, 8, 24, c, a);
        gfx_ellipse(cx1, cyc, rr / 3 + 1, rr, 0, 32, c, a);
        for (j = 0; j < 26; j++) {               /* its pins, coming round on the front as it turns */
            uint32_t p = (an + (uint32_t)j * 397u + (uint32_t)(j * j) * 61u) & 1023u;
            int32_t x = cx0 + 5 + j * (cx1 - cx0 - 10) / 25, y = cyc - ((NY_SINE[p] * (rr - 2)) >> 15);
            if (NY_SINE[(p + 256u) & 1023u] > 6000)
                gfx_fill(x, y, 2, 2, c);
        }
        for (j = 0; j < 20; j++) {               /* the comb: its teeth, long to short */
            int32_t x = cx0 + 6 + j * (cx1 - cx0 - 12) / 19;
            gfx_aline(x, cyc + rr + 3, x, comb - j * (h / 14) / 19, C_DIM, 13u);
        }
        gfx_aline(cx0 + 4, comb + 1, cx1 - 4, comb + 1 - h / 14, C_DIM, 13u);
        if (label)
            gfx_text((bx0 + bx1) / 2 - gfx_text_w(&F_LABEL, label) / 2, (front + y1 - 5) / 2 - 6, &F_LABEL, label, C_INK);
        gfx_aline(bx1, ay, ax, ay, c, a); gfx_aline(bx1, ay + 1, ax, ay + 1, c, a);   /* the axle, out of the side */
        gfx_ellipse(ax, ay, L, L, 0, 32, C_RULE, 15u);   /* (the circle the handle goes round) */
        ex = ax + ((cs * L) >> 15);
        ey = ay - ((sn * L) >> 15);
        gfx_aline(ax, ay, ex, ey, c, a); gfx_aline(ax + 1, ay, ex + 1, ey, c, a); gfx_aline(ax, ay + 1, ex, ey + 1, c, a);
        gfx_fill(ax - 2, ay - 1, 5, 3, c); gfx_fill(ax - 1, ay - 2, 3, 5, c);   /* the hub */
        gfx_fill(ex - 3, ey - 2, 7, 5, C_ACC); gfx_fill(ex - 2, ey - 3, 5, 7, C_ACC);   /* the handle */
    }
}

static void draw_top(void)
{
    char t[32], *q;
    int32_t x = gfx_text(12, 6, &F_WIDE, "NYMA", C_INK) + 4;
    if (ny.drone)                                  /* PLAY: lit, else hollow (centred on the letters, rows 10..21) */
        gfx_fill(x, 13, 6, 6, C_ACC);
    else {
        gfx_fill(x, 13, 6, 1, C_DIM); gfx_fill(x, 18, 6, 1, C_DIM);
        gfx_fill(x, 13, 1, 6, C_DIM); gfx_fill(x + 5, 13, 1, 6, C_DIM);
    }
    int32_t xa = x + 6;
    if (ny_phr.n) {                                /* a melody in the music box: a little one, its crank turning as it plays */
        draw_musicbox(xa + 13, 15, 18, 10, ph.rev >> 22, 0, ph.playing ? C_ACC : C_DIM, 15u);
        xa += 24;
    }
    if (mtape_on()) {                              /* the MASTER TAPE on: a little cassette, its reels turning */
        draw_cassette(xa + 12, 15, 16, 10, (fm1_ms / 120u % 6u) * 57u, 0, C_ACC, 15u);
        xa += 22;
    }
    {
        char nb[16];
        const char *nm = preset_name(ny.p[P_PRESET], nb);
        uint32_t li = pl_index(ny.p[P_PRESET]) + 1u;
        q = t;
        if (li < 10u)
            *q++ = '0';
        q = put_u(q, li);
        put_s(q, ui.pr_edited ? "*" : "");
        x = 240 - 12 - gfx_text_w(&F_LABEL, nm);
        gfx_text(x, 9, &F_LABEL, nm, C_INK);
    }
    if (x - 6 - gfx_text_w(&F_LABEL, t) > xa + 4)  /* (the number, where it fits) */
        gfx_text(x - 6 - gfx_text_w(&F_LABEL, t), 9, &F_LABEL, t, C_ACC);
    gfx_fill(12, Y_TOP - 2, 216, 1, C_RULE);
}


/* a tiny label in a bottom column: letters closer together when it is wider than w (WOBBLE) */
static void label_fit(int32_t x, int32_t y, const char *s, int32_t w, uint16_t c)
{
    int32_t n = gfx_strlen(s), over = gfx_text_w(&F_LABEL, s) - w, k, tight;
    char ch[2] = {0, 0};
    if (over <= 0 || n < 2) {
        gfx_text(x, y, &F_LABEL, s, c);
        return;
    }
    tight = (over + n - 2) / (n - 1);   /* pixels taken from each gap */
    for (k = 0; k < n; k++) {
        ch[0] = s[k];
        x = gfx_text(x, y, &F_LABEL, ch, c) - tight;
    }
}

static void draw_bottom(void)
{
    uint32_t i, pg = vpage();
    char n[32], *q;
    int32_t tw = gfx_text_w(&F_LABEL, PAGES[pg].tag), nw;
    if (pg == PG_REC) {                            /* (REC's play mode: no group) */
        put_s(n, "REC");
    } else {                                       /* the section and the page on its button, on the rule: "AUTO PAD --- MUSIC BOX 10/12" */
        const char *gn = pg_section(pg), *tg = PAGES[pg].tag;
        uint32_t k = 0;
        while (gn[k] && gn[k] == tg[k])
            k++;
        q = n;
        if (gn[k])                                 /* (not when the page's name starts with its section: MUSIC BOX) */
            q = put_s(put_s(q, gn), " ");
        q = put_u(q, pg - GP_FIRST[pg_group(pg)] + 1u);
        *q++ = '/';
        put_u(q, (uint32_t)(GP_FIRST[pg_group(pg) + 1u] - GP_FIRST[pg_group(pg)]));
    }
    nw = gfx_text_w(&F_LABEL, n);
    gfx_text(12, Y_BOT + 1, &F_LABEL, PAGES[pg].tag, C_ACC);
    gfx_fill(12 + tw + 6, Y_BOT + 7, 216 - tw - nw - 12, 1, C_RULE);
    gfx_text(228 - (gfx_text_w(&F_LABEL, n)), Y_BOT + 1, &F_LABEL, n, C_DIM);
    for (i = 0; i < 4u; i++) {
        char num[16], unit[8];
        int32_t pi = pg == PG_MIX && ui.fx_down ? MIX_SEND[i] : slot_of(pg, i), x = 12 + (int32_t)i * 56;   /* (FX held: sends) */
        value_text(pi, num, unit, 1);
        {
            int32_t hot = pg == PG_MIX && pi == ui.mix_pi && fm1_ms < ui.mix_ms;   /* (MIX: the fader being moved) */
            label_fit(x, Y_BOT + 15, tiny_label(pg, i), 52, hot ? C_ACC : C_DIM);
            x = gfx_text(x, Y_BOT + 28, &F_LABEL, num, hot ? C_ACC : C_INK);
        }
        gfx_text(x + 1, Y_BOT + 28, &F_LABEL, unit[0] == ' ' ? unit + 1 : unit, C_DIM);
    }
}

static void text_left(int32_t x, int32_t y, const char *t, uint16_t c) { gfx_text(x, y, &F_LABEL, t, c); }
static void text_right(int32_t x, int32_t y, const char *t, uint16_t c) { gfx_text(x - gfx_text_w(&F_LABEL, t), y, &F_LABEL, t, c); }
static void text_at(int32_t cx, int32_t y, const char *t, uint16_t c) { gfx_text(cx - gfx_text_w(&F_LABEL, t) / 2, y, &F_LABEL, t, c); }

/* ---- FX: each effect drawn as what it does (in place of the mood) ---- */
static uint32_t fx_hash(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; return x ^ (x >> 16); }

/* REVERB: the dry hit, then its tail of reflections dying away over the size (FREEZE: it never does); TONE how bright
 * the tail, MOD a ripple through it, MIX how loud; SHIMMER: sparks rising off it */
static void fx_draw_reverb(int32_t y0, int32_t y1)
{
    int32_t size = ny.p[P_RSIZE], tone = ny.p[P_RTONE], mod = ny.p[P_RMOD], mix = ny.p[P_RMIX], shim = ny.p[P_RSHIM];
    int32_t x0 = 22, x1 = 222, base = y1 - 22, top = y0 + 28, hmax = base - top, len = 24 + size * 176 / 100, x;
    uint32_t t = fm1_ms, a = (uint32_t)(5 + tone / 10);
    gfx_fill(x0, base, x1 - x0, 1, C_RULE);
    gfx_fill(x0, top, 4, hmax, C_INK);           /* the dry hit */
    for (x = x0 + 8; x < x1; x += 2) {
        int32_t d = x - x0 - 8, env, h, rip;
        if (size >= 100)
            env = 32767;                         /* FREEZE */
        else if (d >= len)
            break;
        else {
            int32_t f = 32767 - d * 32767 / len;
            env = (f + ((f >> 8) * (f >> 8) >> 1)) >> 1;   /* (dying away, a little steeper than a line) */
        }
        rip = 32767 + ((NY_SINE[((uint32_t)d * 28u + t / 3u) & 1023u] * mod) / 300);   /* MOD: a ripple */
        h = ((env >> 7) * (rip >> 7)) / 128 * hmax / 255;                            /* (px) */
        h = h * (int32_t)(fx_hash((uint32_t)x * 131u + t / 180u) % 100u + 30u) / 130;
        h = h * (mix ? 20 + mix * 80 / 100 : 6) / 100;
        h = h > hmax ? hmax : h;
        if (h > 0)
            gfx_aline(x, base - 1, x, base - h, mix ? C_ACC : C_DIM, mix ? a : 5u);
    }
    if (shim && mix) {                           /* SHIMMER: sparks drifting up out of the tail */
        int32_t k, n = 2 + shim / 8;
        for (k = 0; k < n; k++) {
            uint32_t h = fx_hash((uint32_t)k * 7919u), per = 1800u + h % 1700u, ph = (t + h) % per;
            int32_t sx = x0 + 12 + (int32_t)(h % (uint32_t)(len > 20 ? len : 20)), sy = base - 10 - (int32_t)(ph * (uint32_t)hmax / per);
            if (sx < x1)
                gfx_fill(sx, sy, 2, 2, ph * 4u < per * 3u ? C_INK : C_DIM);
        }
    }
    text_left(x0, y0 + 8, "DRY", C_DIM);
    text_right(x1, y0 + 8, size >= 100 ? "FREEZE" : "TAIL", mix ? C_ACC : C_DIM);

}

/* DELAY: the sound, then its echoes at the delay time, each softer by the FEEDBACK; MOD sways them, MIX how loud; a
 * light runs along them at the real time */
static void fx_draw_delay(int32_t y0, int32_t y1)
{
    int32_t mix = ny.p[P_DMIX], fb = ny.p[P_DFB], mod = ny.p[P_DMOD];
    uint32_t ms = NY_DT_MS10[ny_clamp(ny.p[P_DTIME], 0, 127)] / 10u, t = fm1_ms, k;
    int32_t x0 = 24, x1 = 222, base = y1 - 22, hmax = base - (y0 + 28), sp = 6 + (int32_t)ms * 70 / 1400, h = hmax;
    uint32_t cyc = ms * 12u + 600u, ph = t % cyc;
    gfx_fill(x0 - 4, base, x1 - x0 + 8, 1, C_RULE);
    for (k = 0; k < 40u; k++) {
        int32_t x = x0 + (int32_t)k * sp, hh, sw;
        if (x > x1)
            break;
        sw = k ? (NY_SINE[(t / 3u + k * 211u) & 1023u] * mod) / 250000 : 0;   /* MOD: the echoes sway */
        hh = k ? h * (mix ? 15 + mix * 85 / 100 : 6) / 100 : hmax;
        if (hh < 2 && k)
            break;
        {
            int32_t lit = ph >= k * ms && ph < k * ms + 90u;
            uint16_t c = !k ? C_INK : lit ? C_INK : mix ? C_ACC : C_DIM;
            gfx_fill(x + sw - 1, base - hh, 3, hh, c);
            gfx_fill(x + sw - 3, base - hh - 2, 7, 3, c);
        }
        if (k)
            h = h * (fb > 98 ? 98 : fb) / 100;
        if (k == 0)
            h = hmax * 85 / 100;
    }
    text_left(x0 - 4, y0 + 8, "DRY", C_DIM);
    text_right(x1, y0 + 8, fb >= 95 ? "ENDLESS" : "ECHOES", mix ? C_ACC : C_DIM);
}

/* DRIVE: a wave going in (dim) and what comes out (bright), with the real TYPE, DRIVE, TONE and MIX */
static void fx_draw_drive(int32_t y0, int32_t y1)
{
    int32_t mix = ny_clamp(ny.p[P_XMIX], 0, 100), d = ny_clamp(ny.p[P_XDRV], 0, 100), dg = NY_DRIVE_G[d];
    int32_t tk = NY_XTONE_K[ny_clamp(ny.p[P_XTONE], 0, 100)] >> 1, sh = d * 14 / 100, dry, wet, k, tone = 0, hold = 0;
    int32_t cy = (y0 + y1) / 2 + 4, amp = (y1 - y0) / 3, px = 0, py = 0, qx = 0, qy = 0;
    uint32_t type = (uint32_t)ny.p[P_XTYPE], hn = 1u + (uint32_t)(d * d / 200), hc = 0;
    uint32_t off = fm1_ms / 8u;
    dry = (100 - mix) * 32767 / 100;
    wet = mix * 32767 / 100;
    if (!mix) {                                  /* (MIX 0: what it would do, faint) */
        dry = 0;
        wet = 32767;
    }
    if (type <= X_FUZZ)
        wet = wet * 40 / (40 + d);
    gfx_fill(16, cy, 208, 1, C_RULE);
    for (k = -200; k < 416; k++) {               /* 2 px a sample, a 400-sample period (a low note); run in first */
        uint32_t an = ((uint32_t)(k + 400) * 1024u / 400u + off) & 1023u;
        int32_t x = NY_SINE[an] * 3 / 4, v = ((x >> 1) * dg) >> 7, y, X, Y;
        switch (type) {
        case X_SOFT: y = ny_softclip(v); break;
        case X_HARD: y = ny_clamp(v, -32767, 32767); break;
        case X_FOLD: {
            int32_t u = (ny_clamp(v, -1000000, 1000000) + 32768) & 0x1FFFF;
            y = u < 65536 ? u - 32768 : 98304 - u;
            break;
        }
        case X_FUZZ: y = v > 0 ? ny_softclip(v) : (v < -22000 ? -22000 : v); break;
        case X_CRUSH: y = (ny_clamp(x, -32767, 32767) >> sh) * (1 << sh); break;
        default:
            if (++hc >= hn) { hc = 0; hold = x; }
            y = hold;
            break;
        }
        tone += ((ny_clamp(y, -65535, 65535) - tone) * tk) >> 14;
        y = ny_clamp(((x * dry) >> 15) + ((tone * wet) >> 15), -65535, 65535);
        if (k < 0 || k >= 208 * 2)
            continue;
        X = 16 + k / 2;
        Y = cy - x * amp / 32767;
        if (k >= 2)
            gfx_aline(qx, qy, X, Y, C_DIM, 6u);
        qx = X; qy = Y;
        Y = cy - ny_clamp(y, -40000, 40000) * amp / 32767;
        if (k >= 2)
            gfx_aline(px, py, X, Y, mix ? C_ACC : C_DIM, mix ? 15u : 7u);
        px = X; py = Y;
    }
    text_left(16, y0 + 8, "IN", C_DIM);
    text_right(224, y0 + 8, mix ? "OUT" : "OFF  (MIX 0)", mix ? C_ACC : C_DIM);
}

/* a little picture of an effect in a box of the chain (w x h at x, y) */
static void fx_icon(uint32_t fx, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t k, cy = y + h / 2;
    if (fx == FX_REV) {                          /* a tail */
        for (k = 0; k < w; k += 2)
            gfx_aline(x + k, y + h, x + k, y + h - (h * (w - k) / w) * (w - k) / w, c, 12u);
    } else if (fx == FX_DLY) {                   /* echoes */
        for (k = 0; k < 4; k++)
            gfx_fill(x + k * w / 4 + 2, y + h - h * (4 - k) / 4, 3, h * (4 - k) / 4, c);
    } else {                                     /* a clipped wave */
        int32_t px = x, py = cy;
        for (k = 0; k <= w; k++) {
            int32_t yy = cy - ny_clamp((NY_SINE[(uint32_t)(k * 1024 / w) & 1023u] * h) >> 15, -h / 3, h / 3);
            gfx_aline(px, py, x + k, yy, c, 15u);
            px = x + k; py = yy;
        }
    }
}

/* FX CHAIN: IN, the three effects in their order, OUT; under each its mix as a line; signal dots running through */
static void fx_draw_chain(int32_t y0, int32_t y1)
{
    static const char *const NM[3] = {"REVERB", "DELAY", "DRIVE"};
    uint32_t o = (uint32_t)ny_clamp(ny.p[P_ORDER], 0, O_COUNT - 1), s, t = fm1_ms;
    int32_t bw = 48, bh = 46, cy = (y0 + y1) / 2 - 4, gap = 16, x = 12, k;
    text_left(4, cy - 18, "IN", C_DIM);
    x = 14;
    for (s = 0; s < 3u; s++) {
        uint32_t fx = NY_ORDER_FX[o][s];
        int32_t m = ny.p[NY_FX_MIX[fx]], bx = x + gap, on = m > 0;
        uint16_t c = on ? C_INK : C_DIM;
        gfx_fill(x, cy, gap - 4, 1, C_DIM);      /* the wire in, an arrow */
        gfx_aline(bx - 8, cy - 3, bx - 5, cy, C_DIM, 15u); gfx_aline(bx - 8, cy + 3, bx - 5, cy, C_DIM, 15u);
        gfx_aline(bx, cy - bh / 2, bx + bw, cy - bh / 2, c, on ? 15u : 8u); gfx_aline(bx, cy + bh / 2, bx + bw, cy + bh / 2, c, on ? 15u : 8u);
        gfx_aline(bx, cy - bh / 2, bx, cy + bh / 2, c, on ? 15u : 8u); gfx_aline(bx + bw, cy - bh / 2, bx + bw, cy + bh / 2, c, on ? 15u : 8u);
        fx_icon(fx, bx + 10, cy - 12, bw - 20, 24, on ? C_ACC : C_DIM);
        text_at(bx + bw / 2, cy - bh / 2 - 16, NM[fx], c);
        gfx_fill(bx, cy + bh / 2 + 10, bw, 1, C_RULE);   /* its mix as a line */
        if (m)
            gfx_fill(bx, cy + bh / 2 + 9, bw * m / 100, 3, C_ACC);
        {
            char nb[8];
            put_s(put_u(nb, (uint32_t)m), "%");
            text_at(bx + bw / 2, cy + bh / 2 + 18, nb, c);
        }
        x = bx + bw;
    }
    gfx_fill(x, cy, 236 - x, 1, C_DIM);
    text_right(236, cy - 18, "OUT", C_DIM);
    for (k = 0; k < 3; k++) {                    /* the signal going through */
        int32_t sx = 4 + (int32_t)((t / 14u + (uint32_t)k * 76u) % 228u);
        gfx_fill(sx, cy - 1, 3, 3, C_ACC);
    }
}

/* GRAINS: a layer's shape (FADE IN, held, FADE OUT) at its LEVEL, grains glittering in it; HOLD or LATCH */
static void fx_draw_grains(int32_t y0, int32_t y1)
{
    int32_t lvl = ny.p[P_GLVL], fi = ny.p[P_GIN], fo = ny.p[P_GOUT], base = y1 - 22, top = y0 + 30;
    int32_t h = (base - top) * (10 + lvl * 90 / 100) / 100, xa = 20, xb = xa + 6 + fi * 80 / 100, xd = 222, xc = xd - 6 - fo * 80 / 100;
    uint32_t t = fm1_ms, k;
    gfx_fill(14, base, 214, 1, C_RULE);
    gfx_aline(xa, base, xb, base - h, C_ACC, 15u);
    gfx_aline(xb, base - h, xc, base - h, C_ACC, 15u);
    gfx_aline(xc, base - h, xd, base, C_ACC, 15u);
    for (k = 0; k < 70u; k++) {                  /* the grains: inside the shape, each glinting for a moment */
        uint32_t r = fx_hash(k * 2654435761u + (t / 260u + k) / 6u * 97u);
        int32_t gx = xa + (int32_t)(r % (uint32_t)(xd - xa)), lim, gy;
        lim = gx < xb ? h * (gx - xa) / (xb - xa > 0 ? xb - xa : 1) : gx > xc ? h * (xd - gx) / (xd - xc > 0 ? xd - xc : 1) : h;
        if (lim < 3)
            continue;
        gy = base - 2 - (int32_t)((r >> 12) % (uint32_t)lim);
        gfx_fill(gx, gy, 2, 2, ((r >> 7) & 3u) ? C_DIM : C_INK);
    }
    text_left(xa, y0 + 8, "FADE IN", C_DIM);
    text_right(xd, y0 + 8, "FADE OUT", C_DIM);
    {
        char lt[24];
        uint32_t nl = 0, b;
        for (b = 0; b < GR_KEYS; b++)
            nl += (ui.glatch >> b) & 1u;
        if (ny.p[P_GLATCH] || !nl)
            put_s(lt, ny.p[P_GLATCH] ? "LATCH" : "HOLD");
        else                                     /* (HOLD with keys latched by a double tap) */
            put_s(put_u(put_s(lt, "HOLD  +"), nl), " LATCHED");
        text_at((xb + xc) / 2, base - h - 16 < y0 + 24 ? y0 + 24 : base - h - 16, lt, C_INK);
    }
}

static void fx_draw(uint32_t pg, int32_t y0, int32_t y1)
{
    gfx_fill(0, y0, 240, y1 - y0, C_BG);
    switch (pg) {
    case PG_REVERB: fx_draw_reverb(y0, y1 - 36); break;   /* (room for the ALGORITHM box: SHIMMER) */
    case PG_DELAY: fx_draw_delay(y0, y1); break;
    case PG_DRIVE: fx_draw_drive(y0, y1); break;
    case PG_CHAIN: fx_draw_chain(y0, y1); break;
    default: fx_draw_grains(y0, y1); break;
    }
}

/* a MIX channel's icon around (cx, iy): 0 the drone (a wave), 1 the music box, 2 the pad (a chord), 3 the noise */
static void mix_icon(uint32_t i, int32_t cx, int32_t iy, uint16_t c, uint32_t a, int32_t live)
{
    uint32_t t = fm1_ms;
    int32_t k;
    switch (i) {
    case 0: {                                /* the drone: a slow wave, moving while it plays */
        int32_t px = 0, py = 0;
        for (k = 0; k <= 26; k++) {
            uint32_t an = (uint32_t)k * 79u + (live ? t / 6u : 0u);
            int32_t x = cx - 13 + k, y = iy - ((NY_SINE[an & 1023u] * 6) >> 15);
            if (k)
                gfx_aline(px, py, x, y, c, a);
            px = x;
            py = y;
        }
        break;
    }
    case 1:                                  /* the music box, its crank turning as it plays */
        draw_musicbox(cx, iy, 28, 14, ph.rev >> 22, 0, c, a);
        break;
    case 2:                                  /* the pad: a chord, three notes on one stem */
        for (k = 0; k < 3; k++) {
            gfx_ellipse(cx - 2, iy + 7 - k * 6, 4, 3, 0, 32, c, a);
            gfx_fill(cx - 5, iy + 6 - k * 6, 6, 3, c);
        }
        gfx_aline(cx + 2, iy + 7, cx + 2, iy - 14, c, a);
        gfx_aline(cx + 3, iy + 7, cx + 3, iy - 14, c, a);
        break;
    case 4: {                                /* the texture: three hanging chimes, swaying while it sounds */
        int32_t sw = live ? (NY_SINE[(t / 4u) & 1023u] * 2) >> 15 : 0;
        gfx_aline(cx - 12, iy - 12, cx + 12, iy - 12, c, a);
        for (k = -1; k <= 1; k++) {
            int32_t x = cx + k * 8 + sw * (k + 2) / 2, len = 18 - (k + 1) * 4;
            gfx_aline(cx + k * 8, iy - 12, x, iy - 9, c, a / 2u);
            gfx_fill(x - 1, iy - 9, 3, len, c);
        }
        break;
    }
    default: {                               /* the noise: a scribble, restless while it sounds */
        uint32_t r = 0x2545F491u + (live ? t / 90u : 0u) * 2654435761u;
        int32_t px = cx - 13, py = iy;
        for (k = 1; k <= 13; k++) {
            int32_t x = cx - 13 + k * 2, y;
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            y = iy + (int32_t)(r % 15u) - 7;
            gfx_aline(px, py, x, y, c, a);
            px = x;
            py = y;
        }
        break;
    }
    }
}

/* TEXTURE: a scene for each type, moved by what it plays (the events it logs, its voices, its bed) */
static int32_t sx_sin(uint32_t ph) { return NY_SINE[(ph >> 22) & 1023u]; }       /* Q15, ph: a turn in 2^32 */
static int32_t sx_cos(uint32_t ph) { return NY_SINE[((ph >> 22) + 256u) & 1023u]; }
static uint32_t tx_ev_age(uint32_t k) { return tx.now - txe.t[k]; }               /* blocks (~0.73 ms) */
/* how much event k still shows, 0..15, over `life` blocks (0: gone or not there) */
static uint32_t tx_ev_glow(uint32_t k, uint32_t life)
{
    uint32_t age = tx_ev_age(k);
    if (txe.n < TX_EV && k >= txe.n)
        return 0;
    return age < life ? 15u - age * 15u / life : 0u;
}
/* a tube hanging from (x, y), length l, its foot moved dx (the swing); lit 0..15 */
static void sx_tube(int32_t x, int32_t y, int32_t l, int32_t dx, int32_t w, uint32_t lit, int32_t nodes)
{
    int32_t k;
    uint16_t c = lit > 2u ? C_ACC : C_DIM;
    uint32_t a = lit > 2u ? 6u + lit * 9u / 15u : 7u;
    gfx_aline(x, y - 10, x + dx / 4, y, C_RULE, 10u);                 /* its string */
    gfx_aline(x - w + dx / 4, y, x - w + dx, y + l, c, a);
    gfx_aline(x + w + dx / 4, y, x + w + dx, y + l, c, a);
    gfx_aline(x - w + dx / 4, y, x + w + dx / 4, y, c, a);
    gfx_aline(x - w + dx, y + l, x + w + dx, y + l, c, a);
    for (k = 1; k < nodes; k++) {                                     /* (bamboo: its nodes) */
        int32_t yy = y + l * k / nodes, xx = x + dx / 4 + (dx - dx / 4) * k / nodes;
        gfx_aline(xx - w, yy, xx + w, yy, c, a / 2u + 2u);
    }
}

static void draw_texture_page(int32_t y0, int32_t y1)
{
    int32_t on = ny.p[P_TXLVL] > 0, ty = ny_clamp(ny.p[P_TXTYPE], 0, 9), top = y0 + 34, bot = y1 - 52;   /* (over the ALGORITHM box) */
    int32_t k, mid = (top + bot) / 2;
    uint32_t t = fm1_ms, e, i;
    gfx_fill(0, y0, 240, y1 - y0, C_BG);
    text_mid(y0 + 8, &F_WIDE, NY_TX_NAME[ty], on ? C_INK : C_DIM);
    if (!on) {
        text_mid(mid, &F_LABEL, "LEVEL 0: TURN K4 UP", C_DIM);
        return;
    }
    switch (ty) {
    case 0: case 7: {                            /* CHIMES / BAMBOO: tubes on a bar, swung by the wind, lit when hit */
        int32_t nt = ty ? 5 : 6, gap = ty ? 34 : 28, x0 = 120 - gap * (nt - 1) / 2, bar = top + 10;
        uint32_t lit[6] = {0};
        int32_t kick[6] = {0};
        for (e = 0; e < TX_EV; e++) {
            uint32_t g = tx_ev_glow(e, ty ? 1400u : 2600u);
            int32_t j = txe.x[e] * nt / 256;
            if (g > lit[j])
                lit[j] = g;
            if (g)
                kick[j] += (int32_t)g * (txe.a[e] + 40) / 60;
        }
        gfx_fill(x0 - 18, bar - 10, gap * (nt - 1) + 36, 2, C_DIM);
        for (k = 0; k < nt; k++) {
            int32_t l = ty ? 58 - (k * 13 % 24) : 70 - k * 8, w = ty ? 6 : 3;
            int32_t sw = (sx_sin((uint32_t)(t * (2100u + (uint32_t)k * 170u)) * 1000u) * (2 + (tx.gust >> 12))) >> 15;
            int32_t dx = sw + ((kick[k] * sx_sin((uint32_t)t * 9000000u)) >> 15) / 4;
            sx_tube(x0 + k * gap, bar, l, dx, w, lit[k], ty ? 3 : 0);
            if (lit[k] > 8u)                     /* (it rings: a faint halo, widening) */
                gfx_ellipse(x0 + k * gap + dx / 2, bar + l / 2, w + 4 + (int32_t)(16u - lit[k]),
                            l / 2 + 2 + (int32_t)(16u - lit[k]) / 2, 0, 32, C_ACC, (lit[k] - 8u) / 2u);
        }
        if (!ty) {                               /* the clapper and its sail */
            int32_t cx = 120 + ((sx_sin((uint32_t)t * 1700000u) * (4 + (tx.gust >> 11))) >> 15);
            gfx_aline(120, bar - 8, cx, bar + 40, C_RULE, 10u);
            gfx_ellipse(cx, bar + 40, 5, 5, 0, 32, C_DIM, 10u);
            gfx_aline(cx, bar + 45, cx + (cx - 120), bar + 70, C_RULE, 9u);
            gfx_fill(cx + (cx - 120) - 4, bar + 70, 8, 6, C_RULE);
        }
        break;
    }
    case 1: {                                    /* BELLS: three bells that swing and ring */
        static const int32_t BX[3] = {64, 120, 176};
        uint32_t lit[3] = {0};
        for (e = 0; e < TX_EV; e++) {
            uint32_t g = tx_ev_glow(e, 3000u);
            int32_t j = txe.x[e] * 3 / 256;
            if (g > lit[j])
                lit[j] = g;
        }
        gfx_fill(24, top + 2, 192, 2, C_DIM);
        for (k = 0; k < 3; k++) {
            int32_t sw = (sx_sin((uint32_t)t * 3000000u + (uint32_t)k * 900000000u) * (int32_t)lit[k]) >> 15;
            int32_t cx = BX[k] + sw / 2, cy = top + 32, r = 18 - k * 2;
            uint16_t c = lit[k] > 2u ? C_ACC : C_DIM;
            uint32_t a = lit[k] > 2u ? 7u + lit[k] / 2u : 7u;
            gfx_aline(BX[k], top + 4, cx, cy - r, C_RULE, 10u);
            gfx_ellipse(cx, cy, r, r, 0, 16, c, a);                          /* its dome */
            gfx_aline(cx - r, cy, cx - r - 5 - sw / 3, cy + 18, c, a);       /* its flare */
            gfx_aline(cx + r, cy, cx + r + 5 - sw / 3, cy + 18, c, a);
            gfx_ellipse(cx - sw / 3, cy + 18, r + 5, 3, 0, 32, c, a);        /* its lip */
            gfx_ellipse(cx - sw, cy + 24, 3, 3, 0, 32, c, a);                /* the clapper */
            for (i = 1; i <= 2 && lit[k] > 5u; i++)                          /* its sound, spreading */
                gfx_ellipse(cx, cy + 8, r + (int32_t)(16u - lit[k]) * 2 + 8 * (int32_t)i, r / 2 + (int32_t)(16u - lit[k]) + 5 * (int32_t)i,
                            0, 32, C_ACC, (lit[k] - 4u) / (2u * i));
        }
        break;
    }
    case 2: {                                    /* GLASS: ice crystals drifting; each clink a star */
        for (k = 0; k < 22; k++) {
            uint32_t h = fx_hash((uint32_t)k * 2654435761u);
            int32_t x = 12 + (int32_t)(h % 216u) + ((sx_sin((uint32_t)t * 400000u + h) * 6) >> 15);
            int32_t y = top + (int32_t)(((h >> 9) + t / 90u) % (uint32_t)(bot - top)), s = 2 + (int32_t)(h >> 28) % 3;
            gfx_aline(x - s, y, x + s, y, C_DIM, 5u);
            gfx_aline(x - s / 2, y - s, x + s / 2, y + s, C_DIM, 5u);
            gfx_aline(x + s / 2, y - s, x - s / 2, y + s, C_DIM, 5u);
        }
        for (e = 0; e < TX_EV; e++) {
            uint32_t g = tx_ev_glow(e, 1400u);
            int32_t x = 20 + txe.x[e] * 200 / 256, y = bot - 10 - (ny_clamp(txe.y[e] - 150, 0, 100) * (bot - top - 30)) / 100;
            int32_t s = (int32_t)g * (6 + txe.a[e] / 24) / 15 + 2;
            if (!g)
                continue;
            gfx_aline(x - s, y, x + s, y, C_ACC, g);
            gfx_aline(x, y - s, x, y + s, C_ACC, g);
            gfx_aline(x - s / 2, y - s / 2, x + s / 2, y + s / 2, C_INK, g / 2u);
            gfx_aline(x + s / 2, y - s / 2, x - s / 2, y + s / 2, C_INK, g / 2u);
        }
        break;
    }
    case 3: case 4: {                            /* DROPS / RAIN: water, ripples where they land (rain: falling too) */
        int32_t sea = ty == 3 ? bot - 12 : bot - 6;
        for (k = 0; k < 24; k++) {               /* the water's surface */
            int32_t xa = k * 10, xb = xa + 10;
            int32_t ya = sea + ((sx_sin((uint32_t)(xa * 30000000 + (int32_t)t * 900000)) * 2) >> 15);
            int32_t yb = sea + ((sx_sin((uint32_t)(xb * 30000000 + (int32_t)t * 900000)) * 2) >> 15);
            gfx_aline(xa, ya, xb, yb, C_DIM, 9u);
        }
        if (ty == 4) {                           /* the rain falling */
            int32_t nr = (10 + ny.p[P_TXDENS]) * (tx.bed >> 10) / 32;
            for (k = 0; k < nr; k++) {
                uint32_t h = fx_hash((uint32_t)k * 2654435761u), sp = 3u + (h >> 29);
                int32_t x = (int32_t)(h % 250u) - 5, y = top - 10 + (int32_t)(((h >> 7) + t / sp) % (uint32_t)(sea - top + 10));
                gfx_aline(x, y, x - 2, y + 9, k & 3 ? C_DIM : C_INK, k & 3 ? 6u : 9u);
            }
        } else {                                 /* drips forming above */
            for (k = 0; k < 3; k++) {
                uint32_t h = fx_hash((uint32_t)k * 977u + (t / 2400u) * 31u), ph = (t + (uint32_t)k * 800u) % 2400u;
                int32_t x = 50 + k * 70 + (int32_t)(h % 20u), y = top + (int32_t)(ph < 1900u ? ph / 300u : (ph - 1900u) * (uint32_t)(sea - top) / 500u);
                gfx_ellipse(x, y, 2, 3, 0, 32, C_DIM, 10u);
            }
        }
        for (e = 0; e < TX_EV; e++) {
            uint32_t life = ty == 3 ? 2200u : 900u, g = tx_ev_glow(e, life), age = tx_ev_age(e);
            int32_t x = 12 + txe.x[e] * 216 / 256, r = 3 + (int32_t)(age * (ty == 3 ? 40u : 18u) / life);
            if (!g)
                continue;
            if (ty == 4)
                x = 6 + (int32_t)(fx_hash(txe.t[e]) % 228u);
            gfx_ellipse(x, sea, r, r / 4 + 1, 0, 32, C_ACC, g);              /* the ripples */
            if (ty == 3 && r > 12)
                gfx_ellipse(x, sea, r - 10, (r - 10) / 4 + 1, 0, 32, C_ACC, g / 2u);
            if (ty == 3 && age < 260u) {         /* the splash */
                int32_t hgt = (int32_t)(260u - age) / 14;
                gfx_aline(x, sea - 1, x - 3, sea - hgt, C_INK, 10u);
                gfx_aline(x, sea - 1, x + 3, sea - hgt, C_INK, 10u);
                gfx_fill(x - 1, sea - hgt - 4, 2, 2, C_INK);
            }
        }
        break;
    }
    case 5: {                                    /* FIRE: flames that lap and swell, embers flying from its crackles */
        int32_t base = bot - 6, hgt = 20 + (tx.flick >> 11) + ((tx.lap < 0 ? -tx.lap : tx.lap) >> 5);
        gfx_line(70, base + 8, 170, base - 2, 4, C_RULE);                   /* the logs */
        gfx_line(70, base - 2, 170, base + 8, 4, C_RULE);
        for (k = 0; k < 7; k++) {                /* the tongues: an outer one (amber), an inner (light) */
            int32_t cx = 84 + k * 12, j, h = hgt * (k == 3 ? 10 : 14 - (k > 3 ? k - 3 : 3 - k) * 2) / 10;
            for (j = 0; j < 2; j++) {
                int32_t hh = j ? h * 6 / 10 : h, w = j ? 4 : 8, px = cx - w, py = base, s;
                for (s = 1; s <= 6; s++) {
                    int32_t yy = base - hh * s / 6, ww = w * (6 - s) / 5;
                    int32_t wob = (sx_sin((uint32_t)t * (5000000u + (uint32_t)k * 700000u) - (uint32_t)s * 600000000u) * (s * 2)) >> 15;
                    gfx_aline(px, py, cx - ww + wob, yy, j ? C_INK : C_ACC, j ? 8u : 12u);
                    px = cx - ww + wob;
                    py = yy;
                }
                px = cx + w;
                py = base;
                for (s = 1; s <= 6; s++) {
                    int32_t yy = base - hh * s / 6, ww = w * (6 - s) / 5;
                    int32_t wob = (sx_sin((uint32_t)t * (5000000u + (uint32_t)k * 700000u) - (uint32_t)s * 600000000u) * (s * 2)) >> 15;
                    gfx_aline(px, py, cx + ww + wob, yy, j ? C_INK : C_ACC, j ? 8u : 12u);
                    px = cx + ww + wob;
                    py = yy;
                }
            }
        }
        for (e = 0; e < TX_EV; e++) {            /* embers */
            uint32_t g = tx_ev_glow(e, 2600u), age = tx_ev_age(e);
            int32_t x = 90 + txe.x[e] * 60 / 256 + ((sx_sin((uint32_t)age * 4000000u + txe.t[e] * 77u) * 10) >> 15) + (int32_t)(txe.y[e] - 128) / 4;
            int32_t y = base - 20 - (int32_t)age / 20;
            if (g && y > top)
                gfx_fill(x, y, 2, 2, g > 8u ? C_INK : C_ACC);
        }
        break;
    }
    case 6: {                                    /* VINYL: the record turning, its dust coming round to the needle */
        int32_t cx = 110, cy = mid, r;
        uint32_t ang = tx.rot;
        gfx_ellipse(cx, cy, 42, 42, 0, 32, C_DIM, 12u);
        for (r = 38; r > 14; r -= 4)
            gfx_ellipse(cx, cy, r, r, 0, 32, C_RULE, 9u);
        gfx_ellipse(cx, cy, 12, 12, 0, 32, C_ACC, 11u);                    /* the label, its mark turning */
        gfx_aline(cx, cy, cx + ((sx_cos(-ang) * 11) >> 15), cy - ((sx_sin(-ang) * 11) >> 15), C_ACC, 12u);
        gfx_fill(cx - 1, cy - 1, 3, 3, C_INK);
        for (k = 0; k < 2; k++) {                /* the sheen */
            uint32_t a2 = 0x30000000u + (uint32_t)k * 0x80000000u;
            gfx_aline(cx + ((sx_cos(a2) * 16) >> 15), cy - ((sx_sin(a2) * 16) >> 15), cx + ((sx_cos(a2) * 40) >> 15), cy - ((sx_sin(a2) * 40) >> 15), C_INK, 3u);
        }
        for (i = 0; i < tx.dn; i++) {            /* the dust: where on the turn, the needle at the right */
            uint32_t d = tx.dpos[i] - ang, h = fx_hash(i * 2654435761u + tx.dpos[i]);
            int32_t rr = 17 + (int32_t)(h % 22u), x = cx + ((sx_cos(d) * rr) >> 15), y = cy - ((sx_sin(d) * rr) >> 15);
            int32_t near = d < 0x08000000u || d > 0xF8000000u, s = tx.damp[i] > 6000 ? 2 : 1;
            gfx_fill(x, y, near ? s + 2 : s, near ? s + 2 : s, near ? C_ACC : C_INK);
        }
        gfx_line(196, top + 2, 196, top + 14, 5, C_DIM);                    /* the tonearm */
        gfx_line(196, top + 14, cx + 32, cy - 4, 2, C_DIM);
        gfx_fill(cx + 28, cy - 7, 8, 6, C_INK);
        for (e = 0; e < TX_EV; e++) {            /* each tick: a spark at the needle */
            uint32_t g = tx_ev_glow(e, 260u);
            if (g)
                gfx_ellipse(cx + 32, cy - 2, 3 + (int32_t)(15u - g), 3 + (int32_t)(15u - g), 0, 32, C_ACC, g);
        }
        break;
    }
    case 8: {                                    /* CREAKS: a beam under strain, bending as it creaks */
        int32_t s = 0, j, jit = 0;
        for (i = 0; i < TX_V; i++) {
            const tx_v_t *v = &tx.v[i];
            if (v->on && v->kind == TK_CREAK) {
                int32_t ph2 = v->age * 512 / (v->life ? v->life : 1);
                s += (NY_SINE[(uint32_t)ny_clamp(ph2, 0, 511)] * (v->amp[0] >> 8)) >> 15;
                jit = 1;
            }
        }
        s = ny_clamp(s / 6, 0, 20);
        gfx_fill(8, top + 4, 10, bot - top - 8, C_RULE);                    /* the posts */
        gfx_fill(222, top + 4, 10, bot - top - 8, C_RULE);
        for (j = 0; j < 4; j++) {                /* the beam's edges and its grain, sagging by s */
            int32_t px = 18, py = mid - 12 + j * 8, xx;
            for (xx = 30; xx <= 222; xx += 12) {
                int32_t u = (xx - 18) * (222 - xx) / 2600, yy = mid - 12 + j * 8 + s * u / 4;
                if (jit)
                    yy += (int32_t)(fx_hash((uint32_t)xx * 31u + t / 40u) % 3u) - 1;
                gfx_aline(px, py, xx, yy, j == 0 || j == 3 ? C_ACC : C_DIM, j == 0 || j == 3 ? 12u : 5u);
                px = xx;
                py = yy;
            }
        }
        for (e = 0; e < TX_EV; e++) {            /* dust shaken loose */
            uint32_t g = tx_ev_glow(e, 3000u), age = tx_ev_age(e);
            for (k = 0; k < 6 && g; k++) {
                int32_t x = 40 + (int32_t)(fx_hash(txe.t[e] + (uint32_t)k) % 160u), y = mid + 16 + s + (int32_t)(age / 30u) + k * 3;
                if (y < bot)
                    gfx_pix(x, y, C_DIM, g);
            }
        }
        break;
    }
    default: {                                   /* CHIRPS: a little bird on a branch, its song in the air */
        int32_t bx = 104, by = mid + 2, sing = 0, bob;
        for (i = 0; i < TX_V; i++)
            if (tx.v[i].on && tx.v[i].kind == TK_CHIRP)
                sing = 1;
        bob = sing ? ((sx_sin((uint32_t)t * 30000000u) * 2) >> 15) : 0;
        gfx_line(0, by + 22, 200, by + 6, 3, C_RULE);                        /* the branch, a twig, leaves */
        gfx_aline(150, by + 10, 186, by - 14, C_RULE, 12u);
        gfx_ellipse(190, by - 16, 7, 3, 0, 32, C_DIM, 8u);
        gfx_ellipse(40, by + 26, 8, 3, 0, 32, C_DIM, 8u);
        gfx_ellipse(bx, by + bob, 15, 10, 0, 32, C_INK, 12u);               /* the bird: body, head, eye, tail, legs */
        gfx_ellipse(bx + 14, by - 10 + bob, 7, 7, 0, 32, C_INK, 12u);
        gfx_fill(bx + 16, by - 12 + bob, 2, 2, C_ACC);
        gfx_aline(bx - 14, by + bob, bx - 28, by - 6 + bob, C_INK, 11u);
        gfx_aline(bx - 14, by + 3 + bob, bx - 28, by + 1 + bob, C_INK, 11u);
        gfx_aline(bx - 2, by + 10, bx - 4, by + 17, C_DIM, 10u);
        gfx_aline(bx + 4, by + 10, bx + 4, by + 16, C_DIM, 10u);
        gfx_aline(bx + 21, by - 11 + bob, bx + 29, by - (sing ? 15 : 10) + bob, C_ACC, 13u);   /* the beak, open when singing */
        gfx_aline(bx + 21, by - 9 + bob, bx + 29, by - (sing ? 5 : 9) + bob, C_ACC, 13u);
        gfx_ellipse(bx - 2, by + 1 + bob, 8, 4, 16, 32, C_DIM, 8u);          /* (a wing) */
        for (e = 0; e < TX_EV; e++) {            /* each phrase: a little wave, floating up and away */
            uint32_t g = tx_ev_glow(e, 2400u), age = tx_ev_age(e);
            int32_t x = bx + 34 + (int32_t)age / 30, y = by - 16 - (int32_t)age / 40, j, px = x, py = y;
            for (j = 1; j <= 5 && g; j++) {
                int32_t xx = x + j * 4, yy = y - j * 2 + ((j & 1) ? -3 : 3);
                gfx_aline(px, py, xx, yy, C_ACC, g);
                px = xx;
                py = yy;
            }
        }
        break;
    }
    }
    if (!ny.drone)                               /* (right of the ALGORITHM box) */
        gfx_text(232 - gfx_text_w(&F_LABEL, "PRESS PLAY"), y1 - 36, &F_LABEL, "PRESS PLAY", C_DIM);
}

/* NOISE: its own picture, alive with what it plays: grain for WHITE / PINK, a slow wave for BROWN, streams for WIND,
 * sparks for CRACKLE, blocks for DIGITAL; TONE: how high it reaches, MOTION: it wanders */
static void draw_noise_page(int32_t y0, int32_t y1)
{
    int32_t on = ny.p[P_NLVL] > 0, nt = ny_clamp(ny.p[P_NTYPE], 0, N_COUNT - 1), top = y0 + 36, bot = y1 - 8, k;
    int32_t lev = ny_clamp(st.nlev >> 6, 0, 15), reach = (bot - top) * (24 + ny.p[P_NTONE]) / 151, m = st.mot_b;
    uint32_t t = fm1_ms, fr = t / 40u;
    gfx_fill(0, y0, 240, y1 - y0, C_BG);
    text_mid(y0 + 8, &F_WIDE, NY_NOISE_NAME[nt], on ? C_INK : C_DIM);
    if (!on) {
        text_mid((top + bot) / 2, &F_LABEL, "LEVEL 0: TURN K4 UP", C_DIM);
        return;
    }
    if (lev < 2)
        lev = 2;                                 /* (stopped: a faint picture) */
    switch (nt) {
    case N_WHITE: case N_PINK:                   /* grain: everywhere (white), more of it low (pink) */
        for (k = 0; k < 40 + lev * 18; k++) {
            uint32_t h = fx_hash((uint32_t)k * 2654435761u + fr * 7919u);
            int32_t x = (int32_t)(h % 240u), d = (int32_t)((h >> 8) % (uint32_t)reach);
            if (nt == N_PINK)
                d = d * (int32_t)((h >> 20) % (uint32_t)reach) / reach;
            gfx_pix(x, bot - d, (h >> 30) ? C_INK : C_ACC, (uint32_t)(4 + lev / 2));
        }
        break;
    case N_BROWN: {                              /* a slow, heavy wave */
        int32_t j;
        for (j = 0; j < 3; j++) {
            int32_t px = 0, py = bot - reach / 2, x;
            for (x = 0; x <= 240; x += 8) {
                int32_t y = bot - reach / 2 + ((sx_sin((uint32_t)x * 9000000u + t * (300000u + (uint32_t)j * 90000u) + (uint32_t)j * 1400000000u) * (reach / 3)) >> 15)
                           + ((sx_sin((uint32_t)x * 23000000u - t * 500000u) * (reach / 8)) >> 15);
                if (x)
                    gfx_aline(px, py, x, y, j ? C_DIM : C_ACC, (uint32_t)(4 + lev / 2 + (j ? 0 : 3)));
                px = x;
                py = y;
            }
        }
        break;
    }
    case N_WIND: {                               /* streams, gusting with MOTION */
        int32_t j, spd = 900000 + ((m + 32768) >> 4) * 40;
        for (j = 0; j < 9; j++) {
            int32_t yb = bot - reach * (j + 1) / 10, px = 0, py = yb, x;
            for (x = 0; x <= 240; x += 8) {
                int32_t y = yb + ((sx_sin((uint32_t)x * 16000000u - t * (uint32_t)spd + (uint32_t)j * 700000000u) * (4 + ny.p[P_NMOT] / 12)) >> 15);
                if (x && ((x / 8 + (int32_t)(t / 60u) + j * 5) % 14 < 9))
                    gfx_aline(px, py, x, y, j & 1 ? C_DIM : C_ACC, (uint32_t)(3 + lev / 2));
                px = x;
                py = y;
            }
        }
        break;
    }
    case N_CRACKLE:                              /* sparks, here and gone */
        for (k = 0; k < 6 + lev; k++) {
            uint32_t h = fx_hash((uint32_t)k * 2654435761u + (t / 70u) * 7919u);
            int32_t x = 10 + (int32_t)(h % 220u), y = bot - (int32_t)((h >> 8) % (uint32_t)reach), s = 1 + (int32_t)(h >> 29);
            gfx_aline(x - s, y, x + s, y, C_ACC, 12u);
            gfx_aline(x, y - s, x, y + s, C_ACC, 12u);
            gfx_pix(x, y, C_INK, 15u);
        }
        break;
    default: {                                   /* DIGITAL: a register's bits as blocks; TONE: how fast they change */
        int32_t sz = 12, x, y;
        uint32_t step = 400u / (uint32_t)(1 + ny.p[P_NTONE] / 8);
        for (y = bot - sz; y > bot - reach - sz; y -= sz + 2)
            for (x = 6; x < 234 - sz; x += sz + 2) {
                uint32_t h = fx_hash((uint32_t)(x * 131 + y * 7) + (t / (step + 1u)) * 2654435761u);
                if ((h & 15u) < (uint32_t)(3 + lev / 3))
                    gfx_fill(x, y, sz, sz, (h >> 8) & 1u ? C_ACC : C_RULE);
            }
        break;
    }
    }
    gfx_fill(0, bot, 240, 1, C_RULE);
    if (!ny.drone)
        text_mid(y1 - 22, &F_LABEL, "PRESS PLAY TO HEAR IT", C_DIM);
}

/* ---- the MUSIC BOX section's pages: what the music box and the pad are doing (the mood is the drone's) ---- */
/* nothing recorded yet: say so, and how (the music box and the pad only play once there is an idea in the box) */
static void draw_empty_help(int32_t y, const char *what)
{
    static const char *const HOW = "REC   A FEW NOTES   REC";
    int32_t w = gfx_text_w(&F_LABEL, HOW);
    text_mid(y, &F_WIDE, "NOTHING RECORDED", C_INK);
    if ((fm1_ms / 500u) & 1u)                    /* (the REC light's blink) */
        gfx_fill((240 - w) / 2 - 12, y + 25, 7, 7, C_ACC);
    text_mid(y + 22, &F_LABEL, HOW, C_ACC);
    text_mid(y + 35, &F_LABEL, what, C_DIM);
}

/* MUSIC BOX: the box (its crank turns as it plays, the instrument on its front), the pass playing now as notes (this
 * pass's own version: VARIATION shows), the ones played lit, a line where the crank is; what it is doing */
static void draw_box_page(int32_t y0, int32_t y1)
{
    int32_t has = ny_phr.n > 0, k, rx0 = 18, rx1 = 222, ry0 = y0 + 76, ry1 = y0 + 102;   /* (over the ALGORITHM box) */
    const char *st;
    gfx_fill(0, y0, 240, y1 - y0, C_BG);
    draw_musicbox(120, y0 + 36, 140, 56, ph.rev >> 22, ph_instr(ny.p[P_INSTR])->name, ph.playing ? C_INK : C_DIM,
                  ph.playing ? 15u : 9u);
    if (!has) {
        draw_empty_help(y0 + 70, "IT PLAYS YOUR IDEA ON AND ON");
        return;
    }
    if (has && ph.pass_n) {                      /* the pass: notes on a little roll */
        int32_t lo = 127, hi = 0, len = (int32_t)ph.pass_len + 1, at = (int32_t)(ph.cpos >> 8) - (int32_t)MS2B(80u);
        for (k = 0; k < (int32_t)ph.pass_n; k++) {
            lo = ph.pass[k].note < lo ? ph.pass[k].note : lo;
            hi = ph.pass[k].note > hi ? ph.pass[k].note : hi;
        }
        if (hi - lo < 12) {
            lo -= (12 - (hi - lo)) / 2;
            hi = lo + 12;
        }
        gfx_fill(rx0, ry1 + 3, rx1 - rx0, 1, C_RULE);
        for (k = 0; k < (int32_t)ph.pass_n; k++) {
            const ph_ev_t *e = &ph.pass[k];
            int32_t x = rx0 + (int32_t)(e->t / 4u) * (rx1 - rx0) / (len / 4 + 1);
            int32_t w = (int32_t)(e->d / 4u) * (rx1 - rx0) / (len / 4 + 1), y = ry1 - (e->note - lo) * (ry1 - ry0) / (hi - lo);
            w = w < 4 ? 4 : w > 30 ? 30 : w;
            if (x + w > rx1)
                w = rx1 - x;
            if (w > 0)
                gfx_fill(x, y - 1, w, 3, ph.playing && k < (int32_t)ph.pass_i ? C_ACC : C_DIM);
        }
        if (ph.playing && at >= 0 && at <= len) {   /* where the crank has got to */
            int32_t x = rx0 + (at / 4) * (rx1 - rx0) / (len / 4 + 1);
            gfx_fill(x, ry0 - 4, 1, ry1 - ry0 + 8, C_INK);
        }
    }
    if (!ph.pass_n || !ny.drone) {               /* not playing yet: the idea itself, faint */
        int32_t lo = 127, hi = 0, len = 1;
        for (k = 0; k < (int32_t)ny_phr.n; k++) {
            lo = ny_phr.e[k].note < lo ? ny_phr.e[k].note : lo;
            hi = ny_phr.e[k].note > hi ? ny_phr.e[k].note : hi;
            len = ny_phr.e[k].t + ny_phr.e[k].d > len ? ny_phr.e[k].t + ny_phr.e[k].d : len;
        }
        if (hi - lo < 12) {
            lo -= (12 - (hi - lo)) / 2;
            hi = lo + 12;
        }
        gfx_fill(rx0, ry1 + 3, rx1 - rx0, 1, C_RULE);
        for (k = 0; k < (int32_t)ny_phr.n; k++) {
            int32_t x = rx0 + ny_phr.e[k].t * (rx1 - rx0) / len, w = ny_phr.e[k].d * (rx1 - rx0) / len;
            int32_t y = ry1 - (ny_phr.e[k].note - lo) * (ry1 - ry0) / (hi - lo);
            w = w < 4 ? 4 : w > 30 ? 30 : w;
            gfx_fill(x, y - 1, x + w > rx1 ? rx1 - x : w, 3, C_DIM);
        }
    }
    st = !ny.drone ? "PRESS PLAY TO HEAR IT" : ph.playing ? "PLAYING" : "A PAUSE";
    text_mid(y0 + 110, &F_LABEL, st, ph.playing ? C_ACC : C_DIM);
}

/* AUTO PAD: its four voices as lines at their notes (brighter as the pad swells, each dipping as it changes note),
 * their names; the pad's sound; what it is doing */
static void draw_pad_page(int32_t y0, int32_t y1)
{
    int32_t on = ny.p[P_PAD] > 0, k, lo = 36, hi = 84, ya = y0 + 38, yb = y0 + 102;
    const char *st;
    gfx_fill(0, y0, 240, y1 - y0, C_BG);
    text_mid(y0 + 8, &F_WIDE, on ? ph_pad(ph.pad_sel > 0 ? ph.pad_sel - 1 : 0)->name : "OFF", on ? C_INK : C_DIM);
    if (!ny_phr.n) {                             /* it follows the music box: nothing to follow yet */
        draw_empty_help(y0 + 60, "THE PAD PLAYS ALONG WITH IT");
        return;
    }
    for (k = 0; k <= 4; k++)                     /* C2 C3 C4 C5 (and C6): faint lines */
        if (lo + k * 12 <= hi)
            gfx_fill(56, yb - (k * 12) * (yb - ya) / (hi - lo), 168, 1, RGB(0x18, 0x18, 0x1C));
    if (on) {
        int32_t lab[4], nl = 0, j, near;
        for (k = 0; k < 4; k++) {
            int32_t p = ph.pad_p[k] >> 9, m = p / NY_PIT_UNIT, y, lvl;
            uint32_t a;
            char nt[12];
            if (!p)
                continue;
            y = yb - ny_clamp(m - lo, 0, hi - lo) * (yb - ya) / (hi - lo);
            lvl = (ph.pad_env >> 8) * (ph.pad_vg[k] >> 8) >> 7;   /* 0..127 */
            a = (uint32_t)(2 + lvl * 13 / 127);
            gfx_aline(60, y, 220, y, C_ACC, a);
            gfx_aline(60, y + 1, 220, y + 1, C_ACC, a);
            gfx_aline(60, y - 1, 220, y - 1, C_ACC, a / 3u);
            gfx_aline(60, y + 2, 220, y + 2, C_ACC, a / 3u);
            for (j = 0, near = 0; j < nl; j++)   /* (a name only where it has room) */
                near |= lab[j] - y < 13 && y - lab[j] < 13;
            if (!near) {
                note_text(nt, p, 0);
                gfx_text(14, y - 6, &F_LABEL, nt, lvl > 8 ? C_INK : C_DIM);
                lab[nl++] = y;
            }
        }
    }
    st = !on ? "TURN K1 TO CHOOSE A PAD" :
         ph.pad_env && ph.pad_on ? "PLAYING THE MUSIC BOX'S CHORDS" : ph.pad_env ? "FADING" : "RESTING";
    text_mid(y0 + 110, &F_LABEL, st, ph.pad_env ? C_ACC : C_DIM);
}

/* MIX: a mixer, four channel strips in HOME's order (DRONE, NOISE, TEXTURE, BOX: the music box and the pad), each with its icon and a
 * fader: the line filled up to its level, the cap on it; `hot` lit. The MIX page, and small when a level is turned. */
static int32_t mix_strip_of(int32_t pi)
{
    return pi == P_MDRONE || pi == P_SDRONE ? 0 : pi == P_NLVL || pi == P_SNOISE ? 1 : pi == P_TXLVL || pi == P_STX ? 2 :
           pi == P_MBOX || pi == P_MPAD || pi == P_SBOX ? 3 : -1;
}
/* (ay: the FX SENDs' arcs at that height, 0: none; hot_send: the lit one is the send, not the fader) */
static void mix_strips(int32_t iy, int32_t ft, int32_t fb, int32_t hot, int32_t ay, int32_t hot_send)
{
    static const int8_t PIDX[4] = {P_MDRONE, P_NLVL, P_TXLVL, P_MBOX};   /* (as on HOME) */
    static const uint8_t ICON[4] = {0, 3, 4, 1};
    uint32_t i;
    int32_t k;
    for (i = 0; i < 4u; i++) {
        const ny_param_t *pp = &NY_P[PIDX[i]];
        int32_t cx = 32 + (int32_t)i * 56, v = ny.p[PIDX[i]], span = pp->max - pp->min;
        int32_t lv = span ? (v - pp->min) * (fb - ft) / span : 0, yc = fb - lv, hs = (int32_t)i == hot && hot_send;
        int32_t h = (int32_t)i == hot && !hot_send;
        int32_t live = v > pp->min && (i == 3u ? ph.playing || ph.pad_env > 0 : ny.drone);
        uint16_t c = live || h ? C_INK : C_DIM;
        mix_icon(ICON[i], cx, iy, c, live || h ? 15u : 9u, live);
        for (k = 0; k <= 4; k++)                 /* the scale: a tick every quarter */
            gfx_fill(cx - 11, fb - k * (fb - ft) / 4, k == 0 || k == 4 ? 5 : 3, 1, C_RULE);
        gfx_fill(cx - 1, ft, 2, fb - ft + 1, C_RULE);   /* the fader's line */
        if (lv > 0)
            gfx_fill(cx - 1, yc, 3, lv + 1, h || live ? C_ACC : C_DIM);   /* filled up to the level */
        gfx_fill(cx - 8, yc - 2, 17, 5, h ? C_ACC : C_INK);               /* the cap */
        gfx_fill(cx - 6, yc, 13, 1, C_BG);
        if (h) {
            gfx_fill(cx - 10, yc - 4, 21, 1, C_ACC);
            gfx_fill(cx - 10, yc + 4, 21, 1, C_ACC);
        }
        if (ay) {                                /* its FX SEND: three quarters of a circle, 0 at the lower left */
            int32_t sv = ny.p[MIX_SEND[i]], a0 = 20 - 24 * sv / 100;
            gfx_ellipse(cx, ay, 9, 9, -4, 20, C_RULE, 15u);
            if (sv > 0) {
                uint16_t sc = hs || (live && sv) ? C_ACC : C_DIM;
                gfx_ellipse(cx, ay, 9, 9, a0, 20, sc, 15u);
                gfx_ellipse(cx, ay, 8, 8, a0, 20, sc, hs ? 15u : 10u);
            }
            if (hs) {
                gfx_ellipse(cx, ay, 12, 12, 0, 32, C_ACC, 6u);
            }
        }
    }
}
static void draw_mixer(int32_t y0, int32_t y1)
{
    int32_t on = fm1_ms < ui.mix_ms;
    mix_strips(y0 + 32, y0 + 58, y1 - 42, on ? mix_strip_of(ui.mix_pi) : -1, y1 - 18, on && is_send(ui.mix_pi));
    if (ui.fx_down)                                /* FX held: K1..K4 are the sends */
        text_mid(y0 + 4, &F_LABEL, "FX SEND", C_ACC);
}

/* REC: what you have played, the last ~10 s as notes (right: now); lit, the phrase REC will keep (the notes since the
 * last pause of 12 s, PH_PAUSE_MS, at most PH_MAXN, as ph_commit takes them); the older ones faint. Returns the kept count; *pause:
 * a pause long enough that the next note starts a new idea */
static uint32_t rec_roll(int32_t rx0, int32_t rx1, int32_t ry0, int32_t ry1, uint32_t *pause)
{
    uint32_t n = ph.cap_w < PH_CAP ? ph.cap_w : PH_CAP, i, kept = 0, now = ph.now, win = MS2B(10000u), first;
    int32_t lo = 127, hi = 0;
    *pause = 0;
    if (!n)
        return 0;
    {                                            /* (the view: 10 s, or back to where the kept idea starts, up to 60 s) */
        uint32_t i2, f2 = ph.cap_w - 1u, span;
        for (i2 = 1; i2 < n && i2 < PH_MAXN; i2++) {
            uint32_t a2 = (ph.cap_w - 1u - i2) % PH_CAP, b2 = (ph.cap_w - i2) % PH_CAP;
            uint32_t e2 = ph.cap[a2].t1 ? ph.cap[a2].t1 : now;
            if ((int32_t)(ph.cap[b2].t0 - e2) > (int32_t)MS2B(PH_PAUSE_MS))
                break;
            f2 = ph.cap_w - 1u - i2;
        }
        span = now - ph.cap[f2 % PH_CAP].t0 + MS2B(1000u);
        win = span > win ? (span < MS2B(60000u) ? span : MS2B(60000u)) : win;
    }
    first = ph.cap_w - 1u;                       /* the kept phrase: back from the last note while the gaps are short */
    kept = 1;
    for (i = 1; i < n && kept < PH_MAXN; i++) {
        uint32_t a = (ph.cap_w - 1u - i) % PH_CAP, b = (ph.cap_w - i) % PH_CAP;
        uint32_t end = ph.cap[a].t1 ? ph.cap[a].t1 : now;
        if ((int32_t)(ph.cap[b].t0 - end) > (int32_t)MS2B(PH_PAUSE_MS))
            break;
        first = ph.cap_w - 1u - i;
        kept++;
    }
    {
        uint32_t c = (ph.cap_w - 1u) % PH_CAP;
        *pause = ph.cap[c].t1 && (int32_t)(now - ph.cap[c].t1) > (int32_t)MS2B(PH_PAUSE_MS);
    }
    for (i = 0; i < n; i++) {
        uint32_t c = (ph.cap_w - 1u - i) % PH_CAP;
        if (now - ph.cap[c].t0 > win && ph.cap[c].t1 && now - ph.cap[c].t1 > win)
            continue;
        lo = ph.cap[c].note < lo ? ph.cap[c].note : lo;
        hi = ph.cap[c].note > hi ? ph.cap[c].note : hi;
    }
    if (hi < lo)
        return kept;
    if (hi - lo < 12) {
        lo -= (12 - (hi - lo)) / 2;
        hi = lo + 12;
    }
    gfx_fill(rx0, ry1 + 4, rx1 - rx0, 1, C_RULE);
    for (i = 0; i < n; i++) {
        uint32_t k = ph.cap_w - 1u - i, c = k % PH_CAP, t1 = ph.cap[c].t1 ? ph.cap[c].t1 : now;
        int32_t a = now - ph.cap[c].t0 > win ? 0 : (int32_t)(win - (now - ph.cap[c].t0));
        int32_t b = now - t1 > win ? 0 : (int32_t)(win - (now - t1)), xa, xb, y;
        if (b <= 0)
            continue;
        xa = rx0 + a / 16 * (rx1 - rx0) / (int32_t)(win / 16u);
        xb = rx0 + b / 16 * (rx1 - rx0) / (int32_t)(win / 16u);
        if (xb - xa < 3)
            xb = xa + 3;
        y = ry1 - (ph.cap[c].note - lo) * (ry1 - ry0) / (hi - lo);
        gfx_fill(xa, y - 1, xb - xa, 4, (int32_t)(k - first) >= 0 ? C_ACC : RGB(0x34, 0x30, 0x2C));
    }
    return kept;
}

/* what the ALGORITHM knob does on this page, in a box over the bottom bar's left (the knob sits just left of the
 * screen): PITCH: the CHORD; REVERB: SHIMMER; the voice pages: all four at once (WAVE: all to one wave); else none */
static void draw_algo_box(int32_t y1)
{
    const page_t *pg = &PAGES[ui.page];
    char v[24], u[8], t[40];
    int32_t w, x0 = 4, yb = y1 - 48;
    if (pg->alg >= 0) {
        const char *nm = pg->alg == P_MDRONE ? "DRONE LEVEL" : pg->alg == P_MBOX ? "MUSIC BOX LEVEL" :
                         pg->alg == P_MPAD ? "PAD LEVEL" : pg->alg == P_TXLVL ? "TEXTURE LEVEL" : NY_P[pg->alg].brief;
        value_text(pg->alg, v, u, 1);              /* (a level: its name says so) */
        put_s(put_s(put_s(put_s(t, nm), "  "), v), u[0] == ' ' ? u + 1 : u);
    } else if (pg->voices) {
        put_s(t, ui.page == PG_WAVE ? "ALL: ONE WAVE" : "ALL 4 VOICES");
    } else {
        return;
    }
    {
        int32_t tx = x0 + 18, k, tw = gfx_text_w(&F_LABEL, t), lw = gfx_text_w(&F_LABEL, "ALGORITHM");
        w = (tw > lw ? tw : lw) + 18 + 7;
        gfx_fill(x0, yb, w, 30, C_BG);
        gfx_fill(x0, yb, w, 1, C_RULE); gfx_fill(x0, yb + 29, w, 1, C_RULE);
        gfx_fill(x0, yb, 1, 30, C_RULE); gfx_fill(x0 + w - 1, yb, 1, 30, C_RULE);
        for (k = 0; k < 6; k++)                    /* an arrow to the knob (just left of the screen) */
            gfx_fill(x0 + 6 + k, yb + 15 - k, 1, 2 * k + 1, C_ACC);
        gfx_text(tx, yb + 2, &F_LABEL, "ALGORITHM", C_DIM);      /* (its name, as on the panel) */
        gfx_text(tx, yb + 15, &F_LABEL, t, C_INK);               /* what it does here */
    }
}

/* TEXTURE: a box beside ALGORITHM's: its grains' pattern by name and its bar of steps, the one playing lit; off: how */
static void draw_tg_box(int32_t y1)
{
    int32_t x0 = 138, w = 98, yb = y1 - 48, sel = ny.p[P_TXGR];
    gfx_fill(x0, yb, w, 30, C_BG);
    gfx_fill(x0, yb, w, 1, C_RULE); gfx_fill(x0, yb + 29, w, 1, C_RULE);
    gfx_fill(x0, yb, 1, 30, C_RULE); gfx_fill(x0 + w - 1, yb, 1, 30, C_RULE);
    if (sel <= 0 || sel > (int32_t)TG_KEYS) {
        gfx_text(x0 + 7, yb + 2, &F_LABEL, "GRAINS: OFF", C_DIM);
        gfx_text(x0 + 7, yb + 15, &F_LABEL, "PICK A KEY", C_DIM);
        return;
    }
    {
        const ny_tgpat_t *p = &NY_TGPAT[sel - 1];
        int32_t nb = 0, k, sw, cur = (int32_t)tg.step - 1, lit = tg.blk - tg.hit_blk < MS2B(90u);
        while (p->pat[nb])
            nb++;
        gfx_text(x0 + 7, yb + 2, &F_LABEL, p->name, C_INK);
        sw = (w - 14) / nb;                        /* the bar: a mark a step, the one just played amber */
        for (k = 0; k < nb; k++) {
            char c = p->pat[k];
            int32_t x = x0 + 7 + k * sw + (sw - 4) / 2, on = cur >= 0 && cur % nb == k, h = c == 'X' ? 8 : c == 'x' ? 5 : 1;
            gfx_fill(x, yb + 24 - h, sw > 5 ? 4 : 3, h, on && c != '.' && lit ? C_ACC : on ? C_INK : c == '.' ? C_RULE : C_DIM);
        }
    }
}

/* a new mood (a preset chosen, AUTO): its animation full screen, its name, where it is in the list; nothing else */
static void draw_preset_view(void)
{
    char t[16], nb[16], *q = t;
    const char *nm = preset_name(ny.p[P_PRESET], nb);
    uint32_t li = pl_index(ny.p[P_PRESET]), n = pl_count();
    gfx_fill(0, 0, 240, 240, C_BG);
    gfx_amul = (uint32_t)ui.vbright;
    scene_draw((uint32_t)ny.p[P_MOOD], 0, 240, (int32_t)(ui.vt & 0xFFFFFFu), ui.lvl + ui.kick);
    gfx_amul = 256;
    if (li < 9u)
        *q++ = '0';
    q = put_u(q, li + 1u);
    q = put_s(q, " / ");
    put_u(q, n);
    gfx_fill(0, 240 - 52, 240, 52, C_BG);
    text_mid(240 - 48, &F_WIDE, nm, C_INK);
    text_mid(240 - 22, &F_LABEL, t, C_ACC);
    gfx_text(10, 108, &F_MID, "<", li ? C_DIM : C_RULE);
    gfx_text(218, 108, &F_MID, ">", li + 1u < n ? C_DIM : C_RULE);
}

/* the mood, and what goes over it: the key pressed */
static void draw_mood(int32_t y0, int32_t y1)
{
    uint32_t now = fm1_ms;
    if (ui.trail && !ui.full)                      /* REVERB: what was there fades out slowly */
        gfx_fade(y0, y1, ui.trail, C_BG);
    else
        gfx_fill(0, y0, 240, y1 - y0, C_BG);
    if (ui.rehearse) {                             /* REC: the music box; its crank turns while a note sounds */
        static uint32_t rot;
        uint32_t k2, sounding = 0;
        for (k2 = 0; k2 < PH_MV; k2++)
            sounding |= ph.mv[k2].stage;
        rot += sounding ? 20u : 4u;
        gfx_fill(0, y0, 240, y1 - y0, C_BG);
        draw_musicbox(120, y0 + 60, 160, 66, rot, ph_instr(ny.p[P_INSTR])->name, C_INK, 13u);
        if ((now / 500u) & 1u)
            gfx_fill(16, y0 + 10, 7, 7, C_ACC);
        gfx_text(28, y0 + 7, &F_LABEL, "REC", C_ACC);
        if (ny.p[P_FIT] >= 67)                     /* the keys snap to the drone's 5-note scale (FIT): no wrong notes */
            gfx_text(224 - gfx_text_w(&F_LABEL, "SNAP ON"), y0 + 7, &F_LABEL, "SNAP ON", C_ACC);
        {
            uint32_t pause, kept = rec_roll(16, 224, y0 + 104, y0 + 130, &pause);
            char t[32];
            if (!kept)
                put_s(t, "PLAY YOUR IDEA");
            else
                put_s(put_u(put_s(t, "REC KEEPS THESE "), kept), kept == 1u ? " NOTE" : " NOTES");
            text_mid(y1 - 32, &F_LABEL, t, kept ? C_ACC : C_DIM);
            text_mid(y1 - 16, &F_LABEL, !kept ? "THEN PRESS REC" : pause ? "A NEW NOTE NOW STARTS AFRESH" : "PRESS REC WHEN DONE", C_DIM);
        }
    } else if (ui.page == PG_MELODY && !ui.perf) { /* MUSIC BOX: the box and what it plays (the mood is the drone's) */
        draw_box_page(y0, y1);
    } else if (ui.page == PG_TEXTURE && !ui.perf) {   /* TEXTURE: its sounds as they happen */
        draw_texture_page(y0, y1);
    } else if (ui.page == PG_NOISE && !ui.perf) {  /* NOISE: its own picture (it is not the drone's) */
        draw_noise_page(y0, y1);
    } else if (ui.page == PG_PAD && !ui.perf) {    /* AUTO PAD: its voices */
        draw_pad_page(y0, y1);
    } else if (pg_group(ui.page) == GP_FX && !ui.perf) {   /* FX: what each effect does */
        fx_draw(ui.page, y0, y1);
    } else if (ui.page == PG_MIX && !ui.perf) {    /* MIX: a mixer (CLEAN: the mood on every page) */
        gfx_fill(0, y0, 240, y1 - y0, C_BG);
        draw_mixer(y0, y1);
    } else if (ui.page == PG_MTAPE && !ui.perf) {  /* MASTER TAPE: the cassette everything goes onto; it turns when on */
        static uint32_t rot;
        int32_t on = mtape_on();
        rot += on ? 10u + (uint32_t)(ny.p[P_TWOB] + ny.p[P_TWEAR]) * (fm1_ms / 97u % 3u) / 40u : 0u;   /* (wobbling) */
        gfx_fill(0, y0, 240, y1 - y0, C_BG);
        draw_cassette(120, (y0 + y1) / 2 - 10, 176, 104, rot, "MASTER", on ? C_INK : C_DIM, on ? 13u : 7u);
        text_mid(y1 - 22, &F_LABEL, on ? "EVERYTHING ON TAPE" : "OFF    TURN ONE UP", on ? C_ACC : C_DIM);
    } else {
        gfx_amul = (uint32_t)ui.vbright;
        scene_draw((uint32_t)ny.p[P_MOOD], y0, y1, (int32_t)(ui.vt & 0xFFFFFFu), ui.lvl + ui.kick);
        gfx_amul = 256;

        if (!ny_phr.n && !ui.touched && !ny.p[P_AUTO] && !ui.perf && now > 6000u) {   /* the first run (nothing recorded, nothing touched yet): */
            static const char *const STEP[3] = {"PRESS REC", "PLAY A FEW NOTES", "PRESS REC AGAIN"};
            int32_t ym = y0 + 10, k, w = gfx_text_w(&F_LABEL, "2  PLAY A FEW NOTES");   /* how to start the music box, */
            gfx_fill(0, ym, 240, 92, C_BG);                                               /* over the drone's top */
            text_mid(ym + 4, &F_LABEL, "TRY THE MUSIC BOX", C_INK);
            for (k = 0; k < 3; k++) {                    /* three steps, numbered, left-aligned in the middle */
                char n[4] = {(char)('1' + k), 0, 0, 0};
                gfx_text(120 - w / 2, ym + 24 + k * 16, &F_LABEL, n, C_ACC);
                gfx_text(120 - w / 2 + gfx_text_w(&F_LABEL, "2  "), ym + 24 + k * 16, &F_LABEL, STEP[k], C_INK);
            }
            text_mid(ym + 76, &F_LABEL, "THEN IT PLAYS YOUR MELODY", C_DIM);
        }
    }
    if (ny.p[P_AUTO]) {                            /* AUTO: a loop sign in the middle, bright as it comes on, then a
                                                * faint watermark the mood shows through */
        static const int8_t LOOP[][4] = {
            {6, 9, 2, 9}, {2, 9, 0, 7}, {0, 7, 0, 2}, {0, 2, 2, 0}, {2, 0, 11, 0}, {9, -2, 11, 0}, {11, 0, 9, 2},
            {13, 0, 16, 0}, {16, 0, 18, 2}, {18, 2, 18, 7}, {18, 7, 16, 9}, {16, 9, 7, 9}, {9, 7, 7, 9}, {7, 9, 9, 11}};
        int32_t k, cx = 120 - 19, cy = (y0 + y1) / 2 - 9;
        uint32_t a = now - ui.au_on_ms < 2500u ? 15u : 5u;
        for (k = 0; k < (int32_t)(sizeof LOOP / sizeof LOOP[0]); k++) {
            int32_t xa = cx + LOOP[k][0] * 2, ya = cy + LOOP[k][1] * 2, xb = cx + LOOP[k][2] * 2, yb = cy + LOOP[k][3] * 2;
            gfx_aline(xa, ya, xb, yb, C_ACC, a);
            gfx_aline(xa + 1, ya, xb + 1, yb, C_ACC, a);   /* (2 px strokes) */
            gfx_aline(xa, ya + 1, xb, yb + 1, C_ACC, a);
        }
    }
    if (!ui.rehearse && !ui.perf)                  /* the ALGORITHM knob's job here (if any) */
        draw_algo_box(y1);
    if (ui.page == PG_TEXTURE && !ui.rehearse && !ui.perf)   /* TEXTURE: its grains (the keys) */
        draw_tg_box(y1);
    if (now < ui.msg_ms) {                         /* a key's layer, a scene, a save */
        gfx_fill(0, y0 + 2, 240, 18, C_BG);
        text_mid(y0 + 5, &F_LABEL, ui.msg, ui.msg_hot ? C_ACC : C_DIM);
    }
}

/* the edit view, full screen: what (top), the value (huge), a picture of it */
static void edit_titles(int32_t pi, int32_t all, char *who, char *what)
{
    const char *l = NY_P[pi].label;
    int32_t i = 0;
    if (all) {
        put_s(who, "ALL VOICES");
        put_s(what, PAGES[ui.page].tag);
        return;
    }
    if (pi == P_ORDER) {
        put_s(who, "FX CHAIN");
        put_s(what, "ORDER");
        return;
    }
    if (pi == P_PAD) {
        put_s(who, "AUTO PAD");
        put_s(what, "SOUND");
        return;
    }
    if (pi == P_TRANS || pi == P_SNAP || pi == P_CHORD || pi == P_AUTO) {
        put_s(who, l);
        what[0] = 0;
        return;
    }
    if (pi >= P_FM1 && pi <= P_FM4) {
        put_u(put_s(who, "VOICE "), (uint32_t)(pi - P_FM1 + 1));
        put_u(put_s(what, "FM FROM V"), (uint32_t)((pi - P_FM1 + 1) % 4 + 1));
        return;
    }
    if (l[0] == 'L' && l[1] == 'F' && l[2] == 'O' && l[3] == ' ') {   /* "LFO 1 RATE" */
        for (i = 0; i < 5; i++) who[i] = l[i];
        who[5] = 0;
        put_s(what, l + 6);
        return;
    }
    if (l[0] == 'V' && l[5] == ' ' && l[6] >= '1' && l[6] <= '4') {   /* "VOICE 1 LEVEL" */
        for (i = 0; i < 7; i++) who[i] = l[i];
        who[7] = 0;
        put_s(what, l + 8);
        return;
    }
    if ((l[0] == 'M' && l[1] == 'U' && l[2] == 'S' && l[5] == ' ' && l[9] == ' ') ||   /* "MUSIC BOX FIT", "AUTO PAD TONE": */
        (l[0] == 'A' && l[1] == 'U' && l[2] == 'T' && l[4] == ' ' && l[5] == 'P' && l[8] == ' ')) {   /* two words, one */
        i = l[0] == 'M' ? 9 : 8;
        for (int32_t j = 0; j < i; j++) who[j] = l[j];
        who[i] = 0;
        put_s(what, l + i + 1);
        return;
    }
    while (l[i] && l[i] != ' ' && i < 15) { who[i] = l[i]; i++; }    /* "REVERB SIZE": REVERB, SIZE */
    who[i] = 0;
    while (l[i] == ' ') i++;
    put_s(what, l + i);
}

/* ---- the edit view's explanation: what the value does, in a line, and for many a picture ---- */
static const char *const HELP[P_COUNT] = {
    [P_LVL1] = "HOW LOUD VOICE 1 IS", [P_LVL2] = "HOW LOUD VOICE 2 IS", [P_LVL3] = "HOW LOUD VOICE 3 IS",
    [P_LVL4] = "HOW LOUD VOICE 4 IS",
    [P_TONE1] = "DARKER  <  THE VOICE  >  BRIGHTER", [P_TONE2] = "DARKER  <  THE VOICE  >  BRIGHTER",
    [P_TONE3] = "DARKER  <  THE VOICE  >  BRIGHTER", [P_TONE4] = "DARKER  <  THE VOICE  >  BRIGHTER",
    [P_SUB1] = "A SINE AN OCTAVE BELOW IT", [P_SUB2] = "A SINE AN OCTAVE BELOW IT", [P_SUB3] = "A SINE AN OCTAVE BELOW IT",
    [P_SUB4] = "A SINE AN OCTAVE BELOW IT",
    [P_DET1] = "A SECOND OSCILLATOR, DETUNED: WIDER", [P_DET2] = "A SECOND OSCILLATOR, DETUNED: WIDER",
    [P_DET3] = "A SECOND OSCILLATOR, DETUNED: WIDER", [P_DET4] = "A SECOND OSCILLATOR, DETUNED: WIDER",
    [P_FM1] = "VOICE 2 BENDS VOICE 1'S WAVE: METALLIC", [P_FM2] = "VOICE 3 BENDS VOICE 2'S WAVE: METALLIC",
    [P_FM3] = "VOICE 4 BENDS VOICE 3'S WAVE: METALLIC", [P_FM4] = "VOICE 1 BENDS VOICE 4'S WAVE: METALLIC",
    [P_NTYPE] = "THE KIND OF NOISE UNDER THE DRONE", [P_NLVL] = "HOW LOUD THE NOISE IS",
    [P_NTONE] = "DARKER  <  THE NOISE  >  BRIGHTER", [P_NMOT] = "GUSTS: THE NOISE RISES AND FALLS",
    [P_RSIZE] = "HOW LONG THE TAIL RINGS (MAX: FREEZE)", [P_RTONE] = "DARK  <  THE TAIL  >  BRIGHT",
    [P_RMOD] = "A SLOW MOVEMENT IN THE TAIL", [P_RMIX] = "HOW MUCH REVERB",
    [P_RSHIM] = "THE TAIL SHIMMERS AN OCTAVE UP",
    [P_DTIME] = "THE TIME BETWEEN ECHOES", [P_DFB] = "HOW MANY ECHOES (MAX: ENDLESS)",
    [P_DMOD] = "THE ECHOES WAVER, LIKE TAPE", [P_DMIX] = "HOW LOUD THE ECHOES",
    [P_XTYPE] = "HOW THE WAVE IS BENT", [P_XDRV] = "HOW HARD IT IS DRIVEN", [P_XTONE] = "DARK  <  THE DRIVE  >  BRIGHT",
    [P_XMIX] = "HOW MUCH DRIVE", [P_ORDER] = "THE ORDER THE EFFECTS COME IN",
    [P_GLVL] = "HOW LOUD THE KEYS' LAYERS ARE", [P_GIN] = "HOW SLOWLY A LAYER FADES IN",
    [P_GOUT] = "HOW SLOWLY IT FADES OUT WHEN LET GO", [P_GLATCH] = "HOLD: WHILE HELD, DOUBLE TAP: STAYS ON   LATCH: TAP ON, TAP OFF",
    [P_L1RATE] = "HOW FAST IT MOVES", [P_L2RATE] = "HOW FAST IT MOVES", [P_L3RATE] = "HOW FAST IT MOVES",
    [P_L1DEPTH] = "HOW FAR IT MOVES ITS TARGET", [P_L2DEPTH] = "HOW FAR IT MOVES ITS TARGET",
    [P_L3DEPTH] = "HOW FAR IT MOVES ITS TARGET",
    [P_L1WAVE] = "THE SHAPE OF THE MOVEMENT", [P_L2WAVE] = "THE SHAPE OF THE MOVEMENT", [P_L3WAVE] = "THE SHAPE OF THE MOVEMENT",
    [P_L1DEST] = "WHAT IT MOVES", [P_L2DEST] = "WHAT IT MOVES", [P_L3DEST] = "WHAT IT MOVES",
    [P_SWTIME] = "HOW SLOWLY THE DRONE OPENS AFTER PLAY", [P_SWDEPTH] = "HOW DARK IT STARTS (0: NO SWELL)",
    [P_FADEIN] = "THE DRONE'S FADE IN WHEN PLAY STARTS", [P_FADEOUT] = "ITS FADE OUT WHEN PLAY STOPS",
    [P_MORPH] = "HOW SLOWLY PRESETS AND SCENES GLIDE IN", [P_SNAP] = "FREE, SEMITONES, OR JUST INTONATION",
    [P_SYNC] = "FOLLOW MIDI CLOCK: LFOS, DELAY IN TIME", [P_CCOUT] = "KNOBS SEND THEIR MIDI CC OVER USB",
    [P_AUTO] = "NYMA PLAYS BY ITSELF, PRESET TO PRESET", [P_ATIME] = "HOW LONG EACH PRESET PLAYS",
    [P_AKEYS] = "HOW OFTEN IT ADDS A KEY LAYER", [P_ACHORD] = "NOW AND THEN A NEW CHORD",
    [P_PAD] = "PADS PLAYING THE MUSIC BOX'S CHORDS", [P_PTONE] = "DARKER  <  THE PAD  >  BRIGHTER",
    [P_MDRONE] = "HOW LOUD THE DRONE IS", [P_MBOX] = "THE MUSIC BOX AND THE PAD", [P_MPAD] = "THE PAD, WITHIN THE MUSIC BOX",
    [P_TXLVL] = "HOW LOUD THE TEXTURE IS", [P_TXDENS] = "HOW MANY: RARE  <  >  BUSY",
    [P_TXTONE] = "LOWER, DARKER  <  >  HIGHER, BRIGHTER", [P_TXTYPE] = "LITTLE SOUNDS AROUND THE DRONE",
    [P_TXOCT] = "SLOWER, LOWER  <  >  FASTER, HIGHER",
    [P_TXGR] = "ON TEXTURE: A KEY, ITS GRAINS",
    [P_SDRONE] = "HOW MUCH GOES THROUGH THE EFFECTS", [P_SNOISE] = "HOW MUCH GOES THROUGH THE EFFECTS",
    [P_STX] = "HOW MUCH GOES THROUGH THE EFFECTS", [P_SBOX] = "HOW MUCH GOES THROUGH THE EFFECTS",
    [P_TREC] = "HOW HOT IT GOES ONTO THE TAPE: WARMTH", [P_TWOB] = "THE TAPE'S PITCH WAVERS",
    [P_TAGE] = "AN OLD CASSETTE: DARKER, HISS", [P_TWEAR] = "A WORN TAPE: DROPOUTS, SAGS",
};

/* the parameters with a picture (the value then smaller, above it) */
static int32_t explain_pic(int32_t pi)
{
    switch (pi) {
    case P_FIT: case P_VAR: case P_MCHANCE: case P_PAD: case P_PCHANCE: case P_PSWELL: case P_PTONE:
    case P_MDRONE: case P_MBOX: case P_MPAD: case P_NLVL: case P_TXLVL: case P_SDRONE: case P_SNOISE: case P_STX: case P_SBOX:
    case P_RSIZE: case P_RTONE: case P_RMOD: case P_RMIX: case P_RSHIM:
    case P_DTIME: case P_DFB: case P_DMOD: case P_DMIX:
    case P_XTYPE: case P_XDRV: case P_XTONE: case P_XMIX:
    case P_GLVL: case P_GIN: case P_GOUT: case P_GLATCH:
        return 1;
    }
    return 0;
}

/* a short note bar (a music box's note), x..x+w at y */
static void ex_note(int32_t x, int32_t y, int32_t w, uint16_t c) { gfx_fill(x, y - 2, w, 5, c); }
/* the idea's notes, the same in every picture: steps up and down a scale (rows), times */
static const int8_t EX_ROW[7] = {2, 4, 5, 3, 6, 4, 1};

/* FIT: the notes as played (faint) moving onto the scale's lines and an even step as FIT rises */
static void ex_fit(int32_t y0, int32_t y1)
{
    static const int8_t DT[7] = {0, 9, -7, 12, -5, 8, -3}, DY[7] = {5, -4, 6, 3, -6, 4, -5};
    int32_t fit = ny.p[P_FIT], k, row = 11, top = y0 + 10, sc = fit >= 34;
    for (k = 0; k < 8; k++)                      /* the scale's notes: lines (from 34 %: the drone's scale) */
        gfx_fill(18, top + k * row, 204, 1, sc ? C_RULE : RGB(0x18, 0x18, 0x1C));
    for (k = 0; k < 7; k++) {
        int32_t tx = 26 + k * 28, ty = top + (7 - EX_ROW[k]) * row, px = tx + DT[k], py = ty + DY[k];
        int32_t x = px + (tx - px) * fit / 100, y = py + (sc ? (ty - py) : (ty - py) * fit / 300);
        if (fit)
            ex_note(px, py, 16, RGB(0x30, 0x2C, 0x28));
        ex_note(x, y, 16, fit ? C_ACC : C_INK);
    }
    (void)y1;
}

/* VARIATION: from THE SAME to RANDOM. Your idea (faint) and a pass made from it (bright), as nyma_phrase.c varies it:
 * the notes drift in time, jump an octave, drop out (an outline where one was), passing notes come in, and from 70 %
 * more and more notes are its own (only the rhythm kept); a line from SAME to RANDOM, where it is, and its word */
static void ex_var(int32_t y0, int32_t y1)
{
    static const char *const STAGE[5] = {"THE SAME", "SUBTLE", "LOOSE", "WILD", "RANDOM"};
    int32_t v = ny.p[P_VAR], k, top = y0 + 4, row = 6, rnd = v > 70 ? (v - 70) * 100 / 30 : 0;
    int32_t bx0 = 20, bx1 = 220, by = y1 - 6, mx = bx0 + (bx1 - bx0) * v / 100;
    for (k = 0; k < 7; k++) {
        uint32_t h = fx_hash((uint32_t)k * 2654435761u + 12345u);
        int32_t ix = 22 + k * 28, iy = top + (7 - EX_ROW[k]) * row, x, y = iy;
        ex_note(ix, iy, 14, RGB(0x3A, 0x36, 0x30));   /* your idea */
        x = ix + ((int32_t)(h % 15u) - 7) * v / 50;   /* the timing drifts */
        if ((int32_t)((h >> 20) % 100u) < rnd)          /* a note of its own */
            y = top + (int32_t)((h >> 24) % 8u) * row;
        if ((int32_t)((h >> 8) % 100u) < v / 4) {      /* left out: an outline */
            gfx_fill(x, y - 2, 14, 1, C_RULE); gfx_fill(x, y + 2, 14, 1, C_RULE);
            gfx_fill(x, y - 2, 1, 5, C_RULE); gfx_fill(x + 13, y - 2, 1, 5, C_RULE);
            continue;
        }
        if ((int32_t)((h >> 14) % 100u) < v / 5)       /* an octave away */
            y -= 3 * row;
        y = y < top ? top : y;
        ex_note(x, y, 14, C_ACC);
        if (k < 6 && (int32_t)((h >> 4) % 100u) < v / 4)   /* a passing note in the leap after it */
            ex_note(x + 16, (y + top + (7 - EX_ROW[k + 1]) * row) / 2, 8, C_ACC);
    }
    gfx_fill(bx0, by, bx1 - bx0, 1, C_RULE);         /* SAME ... RANDOM */
    for (k = 0; k <= 4; k++)
        gfx_fill(bx0 + (bx1 - bx0) * k / 4, by - 2, 1, 5, C_RULE);
    gfx_fill(bx0, by - 1, mx - bx0, 3, C_ACC);
    gfx_fill(mx - 2, by - 6, 5, 13, C_INK);
    gfx_text(bx0, by - 20, &F_LABEL, "SAME", C_DIM);
    gfx_text(bx1 - gfx_text_w(&F_LABEL, "RANDOM"), by - 20, &F_LABEL, "RANDOM", C_DIM);
    text_mid(y1 + 8, &F_WIDE, STAGE[!v ? 0 : v <= 30 ? 1 : v <= 60 ? 2 : v <= 85 ? 3 : 4], v ? C_ACC : C_INK);
}

/* CHANCE: a row of passes, each plays (a block) or is a silence (an outline), about as often as CHANCE says */
static void ex_chance(int32_t y0, int32_t y1, int32_t pct)
{
    int32_t k, n = 10, w = 18, x0 = 120 - n * (w + 3) / 2, y = (y0 + y1) / 2 - 12;
    for (k = 0; k < n; k++) {
        int32_t on = (k * 7 + 3) % 10 < (pct + 5) / 10, x = x0 + k * (w + 3);   /* (as many as CHANCE says, spread) */
        if (on)
            gfx_fill(x, y, w, 24, C_ACC);
        else {
            gfx_fill(x, y, w, 1, C_RULE); gfx_fill(x, y + 23, w, 1, C_RULE);
            gfx_fill(x, y, 1, 24, C_RULE); gfx_fill(x + w - 1, y, 1, 24, C_RULE);
        }
    }
}

/* a choice of names in a row (or two), the chosen one boxed */
static void ex_choice(int32_t y0, const char *const *nm, int32_t n, int32_t on)
{
    int32_t k;
    for (k = 0; k < n; k++) {
        int32_t cx = 120 + (k - (n - 1) * 1 / 2) * 0, x, y = y0 + 8 + (n > 3 ? (k / 2) * 30 : 0), w;
        if (n > 3)
            cx = k % 2 ? 176 : 64;
        else
            cx = 40 + k * 80;
        w = gfx_text_w(&F_LABEL, nm[k]);
        x = cx - w / 2;
        if (k == on) {
            gfx_fill(x - 6, y - 5, w + 12, 1, C_ACC); gfx_fill(x - 6, y + 18, w + 12, 1, C_ACC);
            gfx_fill(x - 6, y - 5, 1, 24, C_ACC); gfx_fill(x + w + 5, y - 5, 1, 24, C_ACC);
        }
        gfx_text(x, y, &F_LABEL, nm[k], k == on ? C_INK : C_DIM);
    }
}

/* AUTO PAD: OFF or the mood's three pads */
static void ex_pad(int32_t y0, int32_t y1)
{
    const char *nm[4];
    int32_t k, n = ph_pad_max() + 1, v = ny_clamp(ny.p[P_PAD], 0, n - 1);
    if (n > 4) {                                 /* BLANK: all of them: the dots (OFF first) */
        for (k = 0; k < n; k++) {
            int32_t on = k == v, x = 120 + k * 16 - (n - 1) * 8, s = on ? 6 : 4;
            gfx_fill(x - s / 2, (y0 + y1) / 2 - s / 2, s, s, on ? C_ACC : k ? C_RULE : C_DIM);
        }
        return;
    }
    nm[0] = "OFF";
    for (k = 0; k < 3; k++)
        nm[k + 1] = ph_pad(k)->brief;
    ex_choice(y0 + 14, nm, 4, v);
}

/* SWELL: the pad's coming and going over the time it takes (0.4 .. 14 s, on 30 s) */
static void ex_swell(int32_t y0, int32_t y1)
{
    int32_t s = ny.p[P_PSWELL], ms = 400 + s * s * 14 / 10, w = 8 + ms * 90 / 14000, base = y1 - 12, top = y0 + 16;
    gfx_fill(20, base, 200, 1, C_RULE);
    gfx_aline(20, base, 20 + w, top, C_ACC, 15u);
    gfx_aline(20 + w, top, 220 - w, top, C_ACC, 15u);
    gfx_aline(220 - w, top, 220, base, C_ACC, 15u);
}

/* TONE: the pad's low-pass: flat, then falling from where it cuts */
static void ex_tone(int32_t y0, int32_t y1, int32_t v)
{
    int32_t fc = 30 + v * 160 / 100, base = y1 - 12, top = y0 + 20;
    gfx_fill(20, base, 200, 1, C_RULE);
    gfx_aline(20, top, fc, top, C_ACC, 15u);
    gfx_aline(fc, top, fc + 40, base, C_ACC, 15u);
    gfx_text(20, base + 2, &F_LABEL, "LOW", C_DIM);
    gfx_text(220 - gfx_text_w(&F_LABEL, "HIGH"), base + 2, &F_LABEL, "HIGH", C_DIM);
}

/* a MIX level: the mixer, small, this channel lit */
static void ex_mix(int32_t y0, int32_t y1, int32_t pi)
{
    if (is_send(pi))                               /* (a send: the arcs under the faders, this one lit) */
        mix_strips(y0 + 12, y0 + 30, y1 - 30, mix_strip_of(pi), y1 - 12, 1);
    else
        mix_strips(y0 + 12, y0 + 32, y1 - 6, mix_strip_of(pi), 0, 0);
}

static void explain_draw(int32_t pi, int32_t y0, int32_t y1)
{
    switch (pi) {
    case P_FIT: ex_fit(y0, y1); break;
    case P_VAR: ex_var(y0, y1); break;
    case P_MCHANCE: ex_chance(y0, y1, ny.p[P_MCHANCE]); break;
    case P_PCHANCE: ex_chance(y0, y1, ny.p[P_PCHANCE]); break;
    case P_PAD: ex_pad(y0, y1); break;
    case P_PSWELL: ex_swell(y0, y1); break;
    case P_PTONE: ex_tone(y0, y1, ny.p[P_PTONE]); break;
    case P_MDRONE: case P_MBOX: case P_MPAD: case P_NLVL: case P_TXLVL:
    case P_SDRONE: case P_SNOISE: case P_STX: case P_SBOX: ex_mix(y0, y1, pi); break;
    case P_RSIZE: case P_RTONE: case P_RMOD: case P_RMIX: case P_RSHIM: fx_draw_reverb(y0 - 6, y1 + 6); break;
    case P_DTIME: case P_DFB: case P_DMOD: case P_DMIX: fx_draw_delay(y0 - 6, y1 + 6); break;
    case P_XTYPE: case P_XDRV: case P_XTONE: case P_XMIX: fx_draw_drive(y0 - 6, y1 + 6); break;
    default: fx_draw_grains(y0 - 6, y1 + 6); break;
    }
}

/* the line under it: what it does (some say what the value means now) */
static void explain_text(int32_t pi, char *t)
{
    int32_t v = ny.p[pi];
    const char *h = HELP[pi];
    switch (pi) {
    case P_FIT:
        h = !v ? "YOUR NOTES EXACTLY AS PLAYED" : v < 34 ? "TIMING TIDIED, NOTES AS PLAYED" :
            v < 67 ? "ONTO THE DRONE'S SCALE" : "A 5-NOTE SCALE: NO WRONG NOTES";
        break;
    case P_VAR: t[0] = 0; return;               /* (its word is in the picture) */
    case P_MCHANCE: case P_PCHANCE: {
        int32_t p = v;
        if (!p) {
            put_s(t, pi == P_MCHANCE ? "PLAYS ONCE, THEN RESTS" : "THE PAD STAYS SILENT");
            return;
        }
        if (p >= 100) {
            put_s(t, pi == P_MCHANCE ? "PLAYS EVERY PASS" : "THE PAD WITH EVERY PASS");
            return;
        }
        put_s(put_u(put_s(t, pi == P_MCHANCE ? "PLAYS ABOUT " : "THE PAD IN ABOUT "), (uint32_t)((p + 5) / 10)),
              pi == P_MCHANCE ? " IN 10 PASSES" : " OF 10 PASSES");
        return;
    }
    case P_TXTYPE: {
        static const char *const D[10] = {"WIND CHIMES, TUNED TO THE DRONE", "SMALL BELLS NOW AND THEN",
                                          "ICE AND GLASS, CLINKING", "WATER DRIPPING, TUNED", "RAIN, NEAR AND FAR",
                                          "A FIRE: A ROAR, CRACKLES, POPS", "A RECORD'S CRACKLE AND HISS",
                                          "HOLLOW WOODEN CHIMES", "OLD WOOD CREAKING", "A LITTLE BIRD SINGING"};
        h = D[ny_clamp(v, 0, 9)];
        break;
    }
    case P_PSWELL: {
        uint32_t ms = 400u + (uint32_t)(v * v) * 14u / 10u;
        put_s(put_u(put_s(t, "IT COMES AND GOES OVER "), (ms + 500u) / 1000u ? (ms + 500u) / 1000u : 1u), " S");
        return;
    }
    }
    put_s(t, h ? h : "");
}

/* the explanation's line(s) at y: split at a space when too wide */
static void explain_line(int32_t y, const char *t)
{
    int32_t n = gfx_strlen(t), k, cut = -1;
    char a[48], b[48];
    if (gfx_text_w(&F_LABEL, t) <= 224 || n >= 47) {
        text_mid(y + 7, &F_LABEL, t, C_DIM);
        return;
    }
    for (k = 0; k < n; k++)
        if (t[k] == ' ') {
            for (int32_t j = 0; j < k; j++) a[j] = t[j];
            a[k] = 0;
            if (gfx_text_w(&F_LABEL, a) <= 224)
                cut = k;
        }
    if (cut < 0) {
        text_mid(y + 7, &F_LABEL, t, C_DIM);
        return;
    }
    for (k = 0; k < cut; k++) a[k] = t[k];
    a[cut] = 0;
    for (k = cut + 1; k <= n; k++) b[k - cut - 1] = t[k];
    text_mid(y, &F_LABEL, a, C_DIM);
    text_mid(y + 14, &F_LABEL, b, C_DIM);
}

/* an instrument of the music box as a picture, ~120 x 80 around (cx, cy): its library index (NY_INSTR's order) */
static void ln(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    gfx_aline(x0, y0, x1, y1, c, 15u);
    gfx_aline(x0 + 1, y0, x1 + 1, y1, c, 15u);
}
static void instr_icon(uint32_t idx, int32_t cx, int32_t cy, uint16_t c, uint16_t a2)
{
    int32_t k;
    switch (idx) {
    case 0: {                                    /* E PIANO: a keyboard */
        int32_t x0 = cx - 56, y0 = cy - 28, w = 112, h = 56;
        ln(x0, y0, x0 + w, y0, c); ln(x0, y0 + h, x0 + w, y0 + h, c);
        ln(x0, y0, x0, y0 + h, c); ln(x0 + w, y0, x0 + w, y0 + h, c);
        for (k = 1; k < 8; k++)
            gfx_aline(x0 + k * 14, y0, x0 + k * 14, y0 + h, c, 12u);
        for (k = 0; k < 7; k++)
            if (k != 2 && k != 6)
                gfx_fill(x0 + k * 14 + 9, y0 + 1, 10, h * 3 / 5, a2);
        break;
    }
    case 1:                                      /* KALIMBA: a board, its tines (long in the middle), a hole */
        gfx_ellipse(cx, cy + 4, 46, 38, 0, 32, c, 15u);
        gfx_ellipse(cx, cy + 22, 7, 7, 0, 32, c, 12u);
        ln(cx - 34, cy - 18, cx + 34, cy - 18, c);
        for (k = -4; k <= 4; k++) {
            int32_t len = 30 - (k < 0 ? -k : k) * 5;
            gfx_fill(cx + k * 7 - 1, cy - 18 - 2, 3, -0 + 2, c);
            gfx_fill(cx + k * 7 - 1, cy - 18 + 2, 3, len - 10 > 4 ? len - 10 : 4, a2);
        }
        break;
    case 2:                                      /* GLASS: a wine glass, a little ring of sound */
        gfx_ellipse(cx, cy - 20, 22, 6, 0, 32, c, 15u);
        gfx_ellipse(cx, cy - 20, 22, 24, 16, 32, c, 15u);
        ln(cx, cy + 4, cx, cy + 30, c);
        gfx_ellipse(cx, cy + 32, 16, 4, 0, 32, c, 15u);
        gfx_ellipse(cx, cy - 20, 34, 12, 2, 14, a2, 9u);
        gfx_ellipse(cx, cy - 20, 44, 18, 3, 13, a2, 6u);
        break;
    case 3: {                                    /* BELL */
        int32_t px = 0, py = 0;
        for (k = -20; k <= 20; k++) {            /* its side: straight down from the crown, flaring out at the lip */
            int32_t t = k + 20, y = cy - 26 + t * 50 / 40, hw = 16 + t / 5 + t * t * t / 2800;
            if (k > -20) {
                ln(cx - px, py, cx - hw, y, c);
                ln(cx + px, py, cx + hw, y, c);
            }
            px = hw;
            py = y;
        }
        ln(cx - px - 4, py, cx + px + 4, py, c);
        gfx_ellipse(cx, cy - 26, 16, 12, 0, 16, c, 15u);   /* the crown */
        gfx_ellipse(cx, cy - 40, 4, 3, 0, 32, c, 15u);
        gfx_ellipse(cx, py + 6, 6, 6, 0, 32, a2, 15u);   /* the clapper */
        break;
    }
    case 4:                                      /* MARIMBA: bars long to short, two mallets */
        for (k = 0; k < 7; k++) {
            int32_t x = cx - 50 + k * 15, h = 56 - k * 5;
            gfx_fill(x, cy + 24 - h, 11, h, k & 1 ? a2 : c);
        }
        ln(cx - 30, cy - 40, cx - 6, cy - 14, c);
        gfx_ellipse(cx - 32, cy - 42, 4, 4, 0, 32, c, 15u);
        ln(cx + 34, cy - 40, cx + 14, cy - 18, c);
        gfx_ellipse(cx + 36, cy - 42, 4, 4, 0, 32, c, 15u);
        break;
    case 5:                                      /* FLUTE: a long tube, its holes, a breath */
        ln(cx - 58, cy - 6, cx + 58, cy - 6, c); ln(cx - 58, cy + 6, cx + 58, cy + 6, c);
        ln(cx - 58, cy - 6, cx - 58, cy + 6, c); ln(cx + 58, cy - 6, cx + 58, cy + 6, c);
        gfx_ellipse(cx - 44, cy, 4, 3, 0, 32, c, 15u);
        for (k = 0; k < 6; k++)
            gfx_ellipse(cx - 8 + k * 11, cy, 3, 3, 0, 32, a2, 15u);
        for (k = 0; k < 3; k++)
            gfx_ellipse(cx - 44, cy - 14 - k * 8, 8 + k * 6, 4, 2, 14, a2, (uint32_t)(12 - k * 3));
        break;
    case 6: {                                    /* SOFT LEAD: a round, singing wave */
        int32_t px = 0, py = 0;
        for (k = 0; k <= 112; k++) {
            int32_t s = NY_SINE[(uint32_t)(k * 1024 * 2 / 112) & 1023u];
            int32_t y = cy - (s * 26 >> 15) - ((NY_SINE[(uint32_t)(k * 1024 * 6 / 112) & 1023u] * 4) >> 15);
            if (k)
                ln(cx - 56 + k - 1, py, cx - 56 + k, y, k < 56 ? c : a2);
            px = k;
            py = y;
        }
        (void)px;
        break;
    }
    case 7:                                      /* TINES: a music box's steel comb over its pinned cylinder */
        gfx_fill(cx - 54, cy - 36, 108, 9, c);
        for (k = 0; k < 15; k++) {
            int32_t x = cx - 52 + k * 7, len = 46 - k * 2;
            gfx_fill(x, cy - 27, 4, len, k % 3 ? c : a2);
        }
        gfx_aline(cx - 54, cy + 26, cx + 54, cy + 26, c, 12u);
        gfx_aline(cx - 54, cy + 40, cx + 54, cy + 40, c, 12u);
        gfx_ellipse(cx - 54, cy + 33, 3, 7, 0, 32, c, 12u);
        gfx_ellipse(cx + 54, cy + 33, 3, 7, 0, 32, c, 12u);
        for (k = 0; k < 9; k++)
            gfx_fill(cx - 46 + k * 12 + (k & 1) * 4, cy + 28 + (k % 3) * 4, 2, 2, a2);
        break;
    case 8:                                      /* HARP: its frame and strings */
        ln(cx - 38, cy + 36, cx - 38, cy - 36, c);   /* the pillar */
        ln(cx - 38, cy - 36, cx + 40, cy - 12, c);   /* the neck */
        ln(cx - 38, cy + 36, cx + 40, cy - 12, c);   /* the soundboard */
        for (k = 1; k < 8; k++) {
            int32_t x = cx - 38 + k * 10, yt = cy - 36 + k * 10 * 24 / 78, yb = cy + 36 - k * 10 * 48 / 78;
            gfx_aline(x, yt + 1, x, yb - 1, a2, 15u);
        }
        break;
    default:                                     /* CHOIR: three singers, mouths open */
        for (k = -1; k <= 1; k++) {
            int32_t x = cx + k * 38, y = cy - 6 + (k ? 6 : 0);
            gfx_ellipse(x, y - 14, 13, 15, 0, 32, c, 15u);
            gfx_ellipse(x, y - 8, 4, 5, 0, 32, a2, 15u);
            gfx_ellipse(x, y + 30, 20, 22, 0, 16, c, 15u);
        }
        break;
    }
}

/* MUSIC BOX INSTRUMENT: its name, its picture, which of the three (BLANK: of all ten) (dots) */
static void draw_instr_edit(void)
{
    int32_t n = ph_instr_max() + 1;
    uint32_t sel = (uint32_t)ny_clamp(ny.p[P_INSTR], 0, n - 1), lib = ph_instr_lib((int32_t)sel), k;
    const char *nm = NY_INSTR[lib].name;
    const ny_font_t *f = gfx_text_w(&F_BIG, nm) <= 224 ? &F_BIG : &F_MID;
    text_mid(f == &F_BIG ? 50 : 58, f, nm, C_INK);
    instr_icon(lib, 120, 152, C_INK, C_ACC);
    for (k = 0; k < (uint32_t)n; k++) {          /* which one: of the mood's 3 (BLANK: of all 10) */
        int32_t on = k == sel, x = 120 + (int32_t)k * 16 - (n - 1) * 8, s = on ? 6 : 4;
        gfx_fill(x - s / 2, 220 - s / 2, s, s, on ? C_ACC : C_RULE);
    }
}

static void draw_edit(void)
{
    char num[16], unit[8], who[24], what[24];
    int32_t all = ui.edit_pi == FOCUS_ALL, pi = all ? slot_of(ui.page, 0) : ui.edit_pi, x, w;
    const ny_param_t *p = &NY_P[pi];
    const char *s;
    int32_t huge = 1;
    gfx_fill(0, 0, 240, 240, C_BG);
    edit_titles(pi, all, who, what);
    gfx_text(16, 16, &F_WIDE, who, C_ACC);
    gfx_text(240 - 16 - gfx_text_w(&F_LABEL, what), 19, &F_LABEL, what, C_INK);
    value_text(pi, num, unit, 0);
    if (pi == P_INSTR && !all) {                   /* the instrument: its name and its picture, nothing more */
        draw_instr_edit();
        return;
    }
    if (!all && explain_pic(pi)) {                 /* the value smaller, a picture of what it does, the line under it */
        char t[64];
        const ny_font_t *f = gfx_text_w(&F_BIG, num) + gfx_text_w(&F_MID, unit) <= 220 ? &F_BIG : &F_WIDE;
        w = gfx_text_w(f, num) + gfx_text_w(&F_MID, unit);
        x = gfx_text((240 - w) / 2, 46, f, num, C_INK);
        if (unit[0])
            gfx_text(x + 2, 46 + f->asc - F_MID.asc, &F_MID, unit[0] == ' ' ? unit + 1 : unit, C_ACC);
        explain_draw(pi, 100, 196);
        explain_text(pi, t);
        explain_line(206, t);
        return;
    }
    for (s = num; *s; s++)
        huge &= F_HUGE.g[(uint8_t)*s - 32u].adv != 0;
    w = gfx_text_w(&F_HUGE, num) + gfx_text_w(&F_MID, unit);
    if (huge && w <= 228) {
        x = gfx_text((240 - w) / 2, 52, &F_HUGE, num, C_INK);
        gfx_text(x + 2, 52 + F_HUGE.asc - F_MID.asc - 12, &F_MID, unit[0] == ' ' ? unit + 1 : unit, C_ACC);
    } else {
        const ny_font_t *f = gfx_text_w(&F_BIG, num) + gfx_text_w(&F_BIG, unit) <= 228 ? &F_BIG : &F_MID;
        x = text_mid(f == &F_BIG ? 74 : 84, f, num, C_INK);
        if (unit[0])
            gfx_text(x, f == &F_BIG ? 74 : 84, f, unit, C_ACC);
    }
    switch (p->fmt) {
    case FMT_PITCH: {                              /* a wave: more cycles the higher it is; the note */
        int32_t cyc = 2 + (ny.p[pi] - NY_PIT_MIN) * 8 / (NY_PIT_MAX - NY_PIT_MIN), i, px = 0, py = 0;
        char nt[20];
        for (i = 0; i <= 200; i += 2) {
            int32_t y = 170 - ((sc_sin(i * cyc * 1024 / 200) * 14) >> 15);
            if (i)
                gfx_aline(20 + px, py, 20 + i, y, C_ACC, 15u);
            if (i)
                gfx_aline(20 + px, py + 1, 20 + i, y + 1, C_ACC, 6u);
            px = i;
            py = y;
        }
        put_s(note_text(nt, ny.p[pi], 1), ny.p[pi] % NY_PIT_UNIT ? " ct" : "");
        text_mid(200, &F_WIDE, nt, C_INK);
        break;
    }
    case FMT_WAVE: {                               /* the waves in a row, the chosen one boxed */
        int32_t k;
        for (k = 0; k < W_COUNT; k++) {
            int32_t bx = 9 + k * 32, on = k == ny.p[pi];
            uint16_t c = on ? C_ACC : C_DIM;
            if (on) {
                gfx_fill(bx - 2, 150, 30, 1, C_ACC); gfx_fill(bx - 2, 179, 30, 1, C_ACC);
                gfx_fill(bx - 2, 150, 1, 30, C_ACC); gfx_fill(bx + 27, 150, 1, 30, C_ACC);
            }
            draw_wave_icon(bx - 1, 158, (uint32_t)k, c);
        }
        break;
    }
    case FMT_CHORD: {                              /* the four notes it gives */
        char nt[48], *q = nt;
        int32_t k;
        for (k = 0; k < 4; k++) {
            q = note_text(q, ny_clamp(ny_base_pitch((uint32_t)k) / (64 / NY_PIT_UNIT), NY_PIT_MIN, NY_PIT_MAX), 0);
            if (k < 3)
                q = put_s(q, "  ");
        }
        text_mid(150, &F_WIDE, nt, C_ACC);
        text_mid(178, &F_LABEL, ny.p[P_CHORD] ? "VOICE 1 IS THE ROOT" : "AS THE PRESET TUNES THEM", C_DIM);
        break;
    }
    case FMT_ORDER: {                              /* the chain */
        int32_t k;
        for (k = 0; k < 3; k++) {
            uint32_t fx = NY_ORDER_FX[ny.p[P_ORDER]][k];
            int32_t bx = 14 + k * 74;
            gfx_fill(bx, 150, 64, 1, C_ACC); gfx_fill(bx, 182, 64, 1, C_ACC);
            gfx_fill(bx, 150, 1, 33, C_ACC); gfx_fill(bx + 63, 150, 1, 33, C_ACC);
            gfx_text(bx + (64 - gfx_text_w(&F_LABEL, NY_FX_NAME[fx])) / 2, 161, &F_LABEL, NY_FX_NAME[fx], C_INK);
            if (k < 2)
                gfx_text(bx + 66, 160, &F_LABEL, ">", C_DIM);
        }
        break;
    }
    default:
        if (p->fine == 1u && p->max - p->min < 12) {   /* a choice: a dot for each, the chosen one lit */
            int32_t n = p->max - p->min + 1, k;
            for (k = 0; k < n; k++) {
                int32_t dx = 120 - (n - 1) * 9 + k * 18, on = k == ny.p[pi] - p->min;
                gfx_fill(dx - (on ? 4 : 2), 166 - (on ? 4 : 2), on ? 8 : 4, on ? 8 : 4, on ? C_ACC : C_RULE);
            }
        } else {                                   /* a bar, with its two ends */
            int32_t fr = (ny.p[pi] - p->min) * 192 / (p->max - p->min);
            char n0[16], u0[8], n1[16], u1[8];
            gfx_fill(24, 160, 192, 6, C_RULE);
            gfx_fill(24, 160, fr, 6, C_ACC);
            value_text_v(pi, p->min, n0, u0, 1);
            value_text_v(pi, p->max, n1, u1, 1);
            put_s(n0 + gfx_strlen(n0), u0);
            put_s(n1 + gfx_strlen(n1), u1);
            gfx_text(24, 176, &F_LABEL, n0, C_DIM);
            gfx_text(216 - gfx_text_w(&F_LABEL, n1), 176, &F_LABEL, n1, C_DIM);
        }
        break;
    }
    if (!all && p->fmt != FMT_PITCH && p->fmt != FMT_CHORD && HELP[pi]) {   /* what it does, in a line */
        char t[64];
        explain_text(pi, t);
        explain_line(206, t);
    }
}

/* SAVE: which user slot (K1 or PRESETS), SAVE again stores it, any other button cancels */
static void draw_save(void)
{
    char t[16];
    gfx_fill(0, 0, 240, 240, C_BG);
    gfx_text(16, 16, &F_WIDE, "SAVE", C_ACC);
    gfx_text(240 - 16 - gfx_text_w(&F_LABEL, "USER PRESET"), 19, &F_LABEL, "USER PRESET", C_INK);
    put_u(put_s(t, "USER "), ui.save_slot + 1u);
    text_mid(70, &F_BIG, t, C_INK);
    text_mid(126, &F_WIDE, pr_used(ui.save_slot) ? "REPLACES" : "EMPTY", pr_used(ui.save_slot) ? C_ACC : C_DIM);
    {                                              /* the ten slots as dots: filled = used, the chosen one large */
        uint32_t k;
        for (k = 0; k < NY_USER; k++) {
            int32_t x = 120 - 81 + (int32_t)k * 18, on = k == ui.save_slot, sz = on ? 8 : 4;
            gfx_fill(x - sz / 2, 160 - sz / 2, sz, sz, on ? C_ACC : pr_used(k) ? C_DIM : C_RULE);
        }
    }
    text_mid(184, &F_LABEL, "K1  CHOOSE THE SLOT", C_DIM);
    text_mid(200, &F_LABEL, "SAVE  STORE      OTHER  CANCEL", C_DIM);
}

/* the signature of what a band shows: redrawn and sent only when it changes */
static void band_sig(uint32_t b, char *s)
{
    char *p = s, num[16], unit[8];
    int32_t i;
    *p++ = (char)('A' + vpage());
    *p++ = (char)('0' + ui.perf);
    if (b == 0) {                                  /* the top */
        *p++ = (char)('0' + ny.drone);
        *p++ = (char)('0' + ny.p[P_AUTO]);
        *p++ = (char)('a' + ny.p[P_PRESET]);
        *p++ = (char)('0' + ui.pr_edited);
        *p++ = (char)('0' + (ny_phr.n > 0) + 2 * ph.playing);
        *p++ = (char)('0' + ((ph.rev >> 22) / 64u));   /* (the little music box's crank) */
        *p++ = (char)('0' + (mtape_on() ? 1u + (fm1_ms / 120u) % 6u : 0u));   /* (the little cassette's reels turning) */
    } else if (b == 1) {                           /* the bottom */
        *p++ = (char)('0' + (vpage() == PG_MIX && fm1_ms < ui.mix_ms ? 1 + ui.mix_pi % 64 : 0));   /* (MIX: the fader lit) */
        *p++ = (char)('0' + (vpage() == PG_MIX && ui.fx_down));   /* (MIX, FX held: the sends below) */
        for (i = 0; i < 4; i++) {
            value_text(vpage() == PG_MIX && ui.fx_down ? MIX_SEND[i] : slot_of(vpage(), (uint32_t)i), num, unit, 1);
            p = put_s(p, num);
            *p++ = '|';
        }
    } else if (ui.save) {                          /* the SAVE view */
        *p++ = 'S';
        *p++ = (char)('a' + ui.save_slot);
        *p++ = (char)('0' + pr_used(ui.save_slot));
    } else {                                       /* the edit view */
        int32_t pi = ui.edit_pi == FOCUS_ALL ? slot_of(ui.page, 0) : ui.edit_pi;
        *p++ = ui.edit_pi == FOCUS_ALL ? '!' : (char)('A' + pi);   /* (one character: the value shown, 0..P_COUNT) */
        value_text(pi, num, unit, 0);
        p = put_s(p, num);
        if (NY_P[pi].fmt == FMT_PITCH)
            p = note_text(p, ny.p[pi], 0);
    }
    *p = 0;
}
static int band_changed(uint32_t b)
{
    char sig[48];
    uint32_t i;
    band_sig(b, sig);
    for (i = 0; i < sizeof sig; i++) {
        if (sig[i] != ui.sig[b][i])
            break;
        if (!sig[i])
            return ui.full;
    }
    for (i = 0; i < sizeof sig; i++)
        ui.sig[b][i] = sig[i];
    return 1;
}

/* the moods follow the sound: levels, waves, tones, pitches, FM, noise, the effects (scenes.c vis) */
static void vis_update(void)
{
    uint32_t k, now = fm1_ms, dt = now - ui.vt_ms;
    int32_t freeze = ny.p[P_RSIZE] >= 100 && ny.p[P_RMIX] > 0, sp, br, tr;
    for (k = 0; k < 4u; k++) {
        /* (as the sound has them now: the LFOs' movement included, a muted voice flat) */
        int32_t lv = ny_modv(ny_modv(ny.p[P_LVL1 + k], T_LVLALL, 50, 0, 100), T_LVL1 + k, 50, 0, 100);
        int32_t tn = ny_modv(ny_modv(ny.p[P_TONE1 + k], T_TONEALL, 64, 0, 127), T_TONE1 + k, 64, 0, 127);
        int32_t pt = ny_base_pitch(k) / (64 / NY_PIT_UNIT) + ny.p[P_TRANS] * NY_PIT_UNIT + (((ny_mod[T_PITALL] + ny_mod[T_PIT1 + k]) >> 4) * 384 >> 11);
        int32_t l = ny.p[P_MUTE1 + k] ? 0 : ny_level_q15(lv) >> 7;          /* 0..256 */
        vis.vlvl[k] = l;
        vis.vbr[k] = ((96 + l) * (170 + tn)) >> 8;                          /* (TONE 0..127): ~256 at 60 %, 100 */
        vis.freqk[k] = ny_clamp(150 + (pt - NY_PIT_MIN) * 260 / (NY_PIT_MAX - NY_PIT_MIN), 100, 500);
        vis.shape[k] = (uint8_t)ny.p[P_WAV1 + k];
        vis.wob[k] = ny_modv(ny.p[P_FM1 + k], T_FMALL, 50, 0, 100) * 256 / 100;
    }
    vis.jag = ny.p[P_XMIX] * ny.p[P_XDRV] / 100;                             /* 0..100 */
    vis.jq = (ny.p[P_XTYPE] == X_CRUSH || ny.p[P_XTYPE] == X_DECIM) ? 1 + vis.jag / 12 : 0;
    if (vis.jq)
        vis.jag /= 3;
    vis.dust = ny_modv(ny.p[P_NLVL], T_NLVL, 50, 0, 100);
    vis.ntype = ny.p[P_NTYPE];
    vis.nmot = ny.p[P_NMOT];
    vis.echo = ny.p[P_DMIX];
    vis.echo_dt = (int32_t)(NY_DT_MS10[ny.p[P_DTIME]] / 10u);
    sp = freeze ? 0 : ny.drone ? 256 : 90;                                  /* PLAY off: slower; FREEZE: still */
    br = ny.drone || st.amp ? 256 : 150;
    tr = ny.p[P_RMIX] * ny.p[P_RSIZE] / 100;                                 /* 0..100 */
    ui.vspeed += (sp - ui.vspeed) / 6;
    ui.vbright += (br - ui.vbright) / 6;
    ui.trail = freeze ? 215u : (uint32_t)(tr * 190 / 100);
    if (dt > 200u)
        dt = 200u;
    ui.vt += dt * (uint32_t)ui.vspeed / 256u;
    ui.vt_ms = now;
    ui.kick -= ui.kick / 5 + (ui.kick > 0);
}

static void ui_frame(void)
{
    uint32_t now = fm1_ms, k, w = ny_scope_w;
    int32_t m = 0;
    ui_leds();
    for (k = 0; k < 64u; k++) {                    /* the level: the moods breathe with it */
        int32_t v = ny_scope[(w - 1u - k * 2u) & (NY_SCOPE_N - 1u)];
        m += v < 0 ? -v : v;
    }
    m = 256 + ny_clamp(m / 64 / 24, 0, 200);
    ui.lvl += (m - ui.lvl) / 4;
    vis_update();
    if (ui.save) {                                 /* SAVE: the slot, full screen */
        if (!ui.was_edit)
            ui.full = 1;
        ui.was_edit = 1;
        if (band_changed(2)) {
            draw_save();
            gfx_flush_rows(0, 240);
        }
        ui.full = 0;
        ui.frames++;
        return;
    }
    if (now < ui.pr_ms && !ui.rehearse) {          /* a new mood: full screen, whatever the page (no bars, no boxes) */
        if (!ui.was_edit)
            ui.full = 1;
        ui.was_edit = 1;
        draw_preset_view();
        gfx_flush_rows(0, 240);
        ui.full = 0;
        ui.frames++;
        return;
    }
    if (now < ui.edit_ms) {                        /* a knob turned: its value full screen */
        if (!ui.was_edit)
            ui.full = 1;
        ui.was_edit = 1;
        if (band_changed(2)) {
            draw_edit();
            gfx_flush_rows(0, 240);
        }
        ui.full = 0;
        ui.frames++;
        return;
    }
    if (ui.was_edit) {
        ui.was_edit = 0;
        ui.full = 1;
    }
    if (ui.perf) {                                 /* CLEAN: the mood alone */
        draw_mood(0, 240);
        gfx_flush_rows(0, 240);
    } else {
        if (band_changed(0)) {
            gfx_fill(0, 0, 240, Y_TOP, C_BG);
            draw_top();
            gfx_flush_rows(0, Y_TOP);
        }
        draw_mood(Y_TOP, Y_BOT);
        gfx_flush_rows(Y_TOP, Y_BOT);
        if (band_changed(1)) {
            gfx_fill(0, Y_BOT, 240, 240 - Y_BOT, C_BG);
            draw_bottom();
            gfx_flush_rows(Y_BOT, 240);
        }
    }
    ui.full = 0;
    ui.frames++;
}

static void ui_init(void)
{
    ui.full = 1;
    ui.lvl = 256;
    ui.last[GP_FX] = PG_REVERB;
    ui.last[GP_LFO] = PG_LFO1;
    ui.last[GP_ENV] = PG_SWELL;
    ui.last[GP_SETUP] = PG_SETUP;
    ui.sc_on = -1;
    ui.au_key = -1;
    ui.last[GP_SETUP] = PG_SETUP;
    ui.vspeed = 256;
    ui.vbright = 256;
}
