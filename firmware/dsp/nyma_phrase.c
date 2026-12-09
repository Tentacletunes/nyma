/* NYMA: the tape. A short idea played on the keys becomes an endless, changing melody over the drone, with a pad
 * that follows it. Part of the sound engine (included by nyma_dsp.c, runs in the audio interrupt, portable C, 32-bit
 * fixed point); the UI only sends events (phrase_send) and reads a few flags.
 *
 *   REC: the keys play the mood's instrument (rehearsal); everything played is kept in a rolling memory.
 *   REC again: the last phrase (the notes since the last pause) is the idea: the tape. Held: the tape erased.
 *   The composer, once a block while PLAY is on and a tape is in:
 *     FIT       the idea tidied: slips out, into a good register, onto the drone's scale (7 notes; high: 5), the
 *               timing evened (never onto a grid), the last note onto a chord tone
 *     VARIATION each pass different: notes left out, octaves, passing notes, a fragment, an echo, the tempo
 *     CHANCE    whether the next pass plays or leaves a silence
 *   INSTRUMENT ─ TAPE (wow, flutter, saturation, age, dropouts) ─┐
 *   PAD: 4 gliding voices on the chord the melody suggests ──────┼─ the mix, into the effects with the drone
 * The mood's kit: 3 instruments and 3 pads from the libraries below, chosen for each factory mood (P_MOOD). */

#define MS2B(ms) ((uint32_t)(ms) * 1379u / 1000u)   /* milliseconds -> blocks of NY_BLOCK at NY_FS */

/* ---------------------------------------------------------------- the libraries --- */
typedef struct {
    const char *name, *brief;
    uint16_t ratio;              /* modulator : carrier, Q8 */
    uint16_t idx0, idx1;         /* FM index at the strike, held (65535 = 2 pi) */
    uint16_t idec;               /* the index falls to idx1 in about this (ms) */
    uint16_t att, dec;           /* attack (ms), decay towards SUSTAIN (ms) */
    uint8_t sus;                 /* % */
    uint16_t rel;                /* release (ms) */
    uint8_t breath, vib;         /* breath noise %, vibrato (cents) */
    int8_t oct;                  /* octaves up from the played note */
    uint16_t gain;               /* Q8: all the instruments about as loud */
} ny_instr_t;
enum { I_EPIANO, I_KALIMBA, I_GLASS, I_BELL, I_MARIMBA, I_FLUTE, I_LEAD, I_MBOX, I_HARP, I_CHOIR, I_COUNT };
static const ny_instr_t NY_INSTR[I_COUNT] = {
    [I_EPIANO] = {"E PIANO", "E PIANO", 256, 17000, 3000, 900, 3, 1600, 0, 500, 0, 0, 0, 242},
    [I_KALIMBA] = {"KALIMBA", "KALIMBA", 768, 13000, 600, 120, 2, 900, 0, 350, 0, 0, 0, 262},
    [I_GLASS] = {"GLASS", "GLASS", 896, 9000, 2500, 1500, 4, 3200, 0, 1400, 0, 0, 0, 120},
    [I_BELL] = {"BELL", "BELL", 361, 22000, 4000, 2500, 2, 4500, 0, 2000, 0, 0, 0, 110},
    [I_MARIMBA] = {"MARIMBA", "MARIMBA", 1024, 16000, 0, 45, 2, 550, 0, 300, 0, 0, 0, 315},
    [I_FLUTE] = {"FLUTE", "FLUTE", 256, 2600, 1800, 400, 110, 400, 80, 600, 28, 9, 0, 220},
    [I_LEAD] = {"SOFT LEAD", "LEAD", 256, 9000, 7000, 600, 60, 900, 75, 700, 0, 6, 0, 228},
    [I_MBOX] = {"TINES", "TINES", 512, 9000, 800, 350, 1, 1400, 0, 600, 0, 0, 1, 130},
    [I_HARP] = {"HARP", "HARP", 256, 26000, 1500, 60, 2, 2200, 0, 900, 0, 0, 0, 220},
    [I_CHOIR] = {"CHOIR", "CHOIR", 256, 1800, 1500, 300, 350, 600, 95, 1300, 12, 7, 0, 201},
};
typedef struct {
    const char *name, *brief;
    uint8_t w1, w2;              /* the two oscillators' waves */
    uint8_t det;                 /* the second one detuned (cents) */
    uint8_t oct2;                /* ... and an octave up (1) */
    uint8_t tone;                /* its low-pass, 0..127 (TONE moves it) */
    uint8_t vib;                 /* (unused: the pads stay steady) */
    uint16_t gain;               /* Q8: all the pads about as loud */
} ny_pad_t;
enum { D_WARM, D_GLASS, D_AIR, D_STRINGS, D_DARK, D_CHOIR, D_HOLLOW, D_SHIMMER, D_COUNT };
static const ny_pad_t NY_PADS[D_COUNT] = {
    [D_WARM] = {"WARM", "WARM", W_SAW, W_SAW, 9, 0, 66, 3, 593},
    [D_GLASS] = {"GLASS", "GLASS", W_SINE, W_TRI, 4, 1, 104, 2, 262},
    [D_AIR] = {"AIR", "AIR", W_TRI, W_SINE, 7, 1, 92, 5, 294},
    [D_STRINGS] = {"STRINGS", "STRINGS", W_SAW, W_SAW, 16, 0, 80, 6, 396},
    [D_DARK] = {"DARK", "DARK", W_TRI, W_SQR, 6, 0, 46, 2, 1080},
    [D_CHOIR] = {"CHOIR", "CHOIR", W_PULSE, W_TRI, 11, 0, 72, 5, 410},
    [D_HOLLOW] = {"HOLLOW", "HOLLOW", W_SQR, W_SQR, 5, 0, 60, 3, 461},
    [D_SHIMMER] = {"SHIMMER", "SHIMMR", W_SINE, W_SINE, 3, 1, 118, 4, 226},
};
/* each factory mood's kit: its 3 instruments, its 3 pads (the moods' order, then BLANK) */
static const uint8_t NY_KIT[21][2][3] = {
    {{I_GLASS, I_MBOX, I_BELL}, {D_GLASS, D_AIR, D_SHIMMER}},         /* ARCTIC SPRING */
    {{I_EPIANO, I_FLUTE, I_CHOIR}, {D_WARM, D_DARK, D_AIR}},          /* DEEP OCEAN */
    {{I_KALIMBA, I_FLUTE, I_HARP}, {D_WARM, D_HOLLOW, D_STRINGS}},    /* DESERT HEAT */
    {{I_GLASS, I_CHOIR, I_BELL}, {D_SHIMMER, D_STRINGS, D_GLASS}},    /* NORTHERN LIGHTS */
    {{I_MARIMBA, I_LEAD, I_BELL}, {D_DARK, D_HOLLOW, D_WARM}},        /* IRON FOUNDRY */
    {{I_CHOIR, I_BELL, I_FLUTE}, {D_CHOIR, D_WARM, D_AIR}},           /* MONASTERY */
    {{I_KALIMBA, I_MARIMBA, I_FLUTE}, {D_AIR, D_WARM, D_STRINGS}},    /* RAIN FOREST */
    {{I_EPIANO, I_CHOIR, I_LEAD}, {D_DARK, D_AIR, D_WARM}},           /* FOG HARBOR */
    {{I_GLASS, I_MBOX, I_LEAD}, {D_SHIMMER, D_GLASS, D_AIR}},         /* COSMIC DUST */
    {{I_EPIANO, I_LEAD, I_MBOX}, {D_HOLLOW, D_WARM, D_DARK}},         /* BROKEN RADIO */
    {{I_GLASS, I_BELL, I_FLUTE}, {D_GLASS, D_AIR, D_SHIMMER}},        /* GLACIER */
    {{I_HARP, I_EPIANO, I_FLUTE}, {D_STRINGS, D_WARM, D_SHIMMER}},    /* SUNRISE */
    {{I_MBOX, I_CHOIR, I_BELL}, {D_DARK, D_CHOIR, D_HOLLOW}},         /* HAUNTED HOUSE */
    {{I_MARIMBA, I_LEAD, I_EPIANO}, {D_DARK, D_WARM, D_HOLLOW}},      /* VOLCANO */
    {{I_EPIANO, I_HARP, I_FLUTE}, {D_WARM, D_STRINGS, D_AIR}},        /* MOONLIGHT */
    {{I_LEAD, I_BELL, I_CHOIR}, {D_DARK, D_STRINGS, D_HOLLOW}},       /* STORM */
    {{I_BELL, I_KALIMBA, I_CHOIR}, {D_CHOIR, D_WARM, D_SHIMMER}},     /* TEMPLE BELLS */
    {{I_EPIANO, I_GLASS, I_LEAD}, {D_DARK, D_HOLLOW, D_AIR}},         /* SUBMARINE */
    {{I_MBOX, I_GLASS, I_EPIANO}, {D_SHIMMER, D_STRINGS, D_GLASS}},   /* DREAM MACHINE */
    {{I_BELL, I_CHOIR, I_GLASS}, {D_DARK, D_AIR, D_SHIMMER}},         /* VOID */
    {{I_EPIANO, I_HARP, I_FLUTE}, {D_WARM, D_STRINGS, D_AIR}},        /* BLANK */
};
/* each mood's melody and pad gains, Q8: the melody about 2 dB under its drone, the pad about 6 dB (through its effects) */
static const uint16_t NY_KITG[21][2] = {
    {405, 341},   /* ARCTIC SPRING */
    {403, 319},   /* DEEP OCEAN */
    {160, 208},   /* DESERT HEAT */
    {418, 345},   /* NORTHERN LIGHTS */
    {84, 116},   /* IRON FOUNDRY */
    {363, 341},   /* MONASTERY */
    {267, 326},   /* RAIN FOREST */
    {517, 435},   /* FOG HARBOR */
    {462, 396},   /* COSMIC DUST */
    {229, 194},   /* BROKEN RADIO */
    {522, 430},   /* GLACIER */
    {269, 334},   /* SUNRISE */
    {378, 247},   /* HAUNTED HOUSE */
    {190, 165},   /* VOLCANO */
    {216, 218},   /* MOONLIGHT */
    {192, 218},   /* STORM */
    {390, 392},   /* TEMPLE BELLS */
    {488, 311},   /* SUBMARINE */
    {501, 353},   /* DREAM MACHINE */
    {638, 281},   /* VOID */
    {187, 218},   /* BLANK */
};
static uint32_t ph_mood(void) { return (uint32_t)ny_clamp(ny.p[P_MOOD], 0, 20); }
#define PH_MOOD_BLANK 20u                       /* BLANK (and the user presets made from it): every instrument to pick */
#define PH_NINSTR (int32_t)(sizeof NY_INSTR / sizeof NY_INSTR[0])
static int32_t ph_instr_max(void) { return ph_mood() == PH_MOOD_BLANK ? PH_NINSTR - 1 : 2; }
static uint32_t ph_instr_lib(int32_t k)         /* INSTRUMENT -> the library: the mood's kit, or (BLANK) the library itself */
{
    k = ny_clamp(k, 0, ph_instr_max());
    return ph_mood() == PH_MOOD_BLANK ? (uint32_t)k : NY_KIT[ph_mood()][0][k];
}
static const ny_instr_t *ph_instr(int32_t k) { return &NY_INSTR[ph_instr_lib(k)]; }
#define PH_NPADS (int32_t)(sizeof NY_PADS / sizeof NY_PADS[0])
static int32_t ph_pad_max(void) { return ph_mood() == PH_MOOD_BLANK ? PH_NPADS : 3; }   /* AUTO PAD: off + this many */
static const ny_pad_t *ph_pad(int32_t k)        /* pad k (0..): the mood's kit, or (BLANK) the library itself */
{
    k = ny_clamp(k, 0, ph_pad_max() - 1);
    return &NY_PADS[ph_mood() == PH_MOOD_BLANK ? (uint32_t)k : NY_KIT[ph_mood()][1][k]];
}

/* ---------------------------------------------------------------- the tape (the idea) --- */
#define PH_MAXN 24u
typedef struct { uint8_t note, vel; uint16_t t, d; } ph_note_t;   /* MIDI note, velocity, start and length in 10 ms */
typedef struct { uint8_t n; ph_note_t e[PH_MAXN]; } ny_phrase_t;
static ny_phrase_t ny_phr;                      /* the one slot; kept in flash by store.c */
static volatile uint8_t ny_phr_changed;         /* recorded or erased: store.c writes it */

/* the UI's events into the engine (one writer, one reader) */
enum { PE_ON = 1, PE_OFF, PE_REHEARSE, PE_COMMIT, PE_ERASE };
#define PQ 32u
static volatile uint32_t ph_q[PQ];
static volatile uint32_t ph_qw, ph_qr;
static void phrase_send(uint32_t type, uint32_t note, uint32_t vel)
{
    uint32_t w = ph_qw;
    if (w - ph_qr >= PQ)
        return;
    ph_q[w % PQ] = type | note << 8 | vel << 16;
    ph_qw = w + 1u;
}

/* ---------------------------------------------------------------- the engine's state --- */
#define PH_MV 3u                                 /* melody voices */
#define PH_CAP 48u                               /* the rolling memory, notes */
#define PH_PAUSE_MS 12000u                       /* a pause this long ends an idea (REC keeps the notes after it) */
#define PH_PASS 40u
#define TB_N 1024u                               /* the tape's delay line (wow, flutter) */
typedef struct {
    uint8_t note, stage;                         /* stage: 0 off, 1 attack, 2 decay / sustain, 3 release */
    uint32_t cph, mph, cinc, minc;
    int32_t idx, env, gain;                      /* index (65535 = 2 pi), envelope Q15, velocity gain Q15 */
    uint32_t off_at;                             /* the block its note ends (0: held, a key) */
    const ny_instr_t *ins;
} ph_mv_t;
typedef struct { uint8_t note, vel; uint32_t t, d; } ph_ev_t;   /* blocks */
/* the tape's movement: its delay through the line, its dropouts, its hiss */
typedef struct {
    uint32_t wow_ph, flut_ph, wv_next, drop_until, fail_until;
    int32_t wow_d, wow_t, wv_t, wv_a, wv_b, fail_d, fail_t, drop_g, drop_t, dly, hiss_g;
} tape_mod_t;
typedef struct { int32_t lp, lp2, hp, bump; } tape_tone_t;   /* a tape's tone (one a channel) */
static struct {
    uint32_t now, rng;
    uint8_t rehearse, playing;                   /* (playing: a pass sounding, the music box's crank turns) */
    ph_mv_t mv[PH_MV];
    struct { uint8_t note, vel; uint32_t t0, t1; } cap[PH_CAP];
    uint32_t cap_w;
    /* the composer */
    ph_ev_t pass[PH_PASS];
    uint32_t pass_n, pass_i, pass_len, next_at;
    uint32_t cpos;                               /* where the crank is in the pass: blocks x 256 (from -80 ms) */
    uint8_t state;                               /* 0 waiting for the tape / PLAY, 1 a pass, 2 a gap */
    int32_t root, top;                           /* the drone's root (MIDI), its highest voice */
    uint32_t mode, pent, chord;                  /* pitch-class masks over the root */
    /* the pad */
    uint8_t pad_on;
    int32_t pad_env, pad_p[4], pad_t[4];         /* level Q15; pitch, target in 1/64 semitone x 256 */
    int32_t pad_vg[4];                           /* each voice's own level, Q15: it dips to change its note */
    int32_t pad_sel, pad_xg;                     /* the pad sound playing (1..3); its level, Q15: it dips (~60 ms) to
                                                  * change to another sound, never a jump */
    uint32_t pad_ph[4][2];
    int32_t pad_l1[4], pad_l2[4];
    int32_t chord2[4];
    uint32_t chord2_at;                          /* (in the pass, blocks; 0: none) */
    uint32_t vph;                                /* the vibrato / chorus phase */
    /* the music box's crank: how fast the hand turns it (the tempo, never the pitch) */
    uint32_t tail;
    int32_t crank, crank_base;                   /* Q16: 65536 = as played */
    int32_t drift, drift_t;                      /* the hand's slow wander, Q16 */
    uint32_t drift_next;
    uint32_t rev;                                /* the crank's angle (the screen's crank turns with it) */
} ph;

static int32_t ph_mel[NY_BLOCK], ph_pad_l[NY_BLOCK], ph_pad_r[NY_BLOCK];

static uint32_t ph_rand(void)
{
    uint32_t x = ph.rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return ph.rng = x;
}
static uint32_t ph_rnd(uint32_t n) { return n ? (ph_rand() >> 8) % n : 0u; }   /* 0 .. n-1 */
static uint32_t ph_chance(uint32_t pct) { return ph_rnd(100u) < pct; }

static void phrase_init(void)
{
    uint8_t *z = (uint8_t *)&ph;
    uint32_t i;
    for (i = 0; i < sizeof ph; i++)
        z[i] = 0;
    ph.rng = 0x9E3779B9u;
    ph.crank = ph.crank_base = 65536;
    ph.pad_xg = 32767;
    ph.pad_vg[0] = ph.pad_vg[1] = ph.pad_vg[2] = ph.pad_vg[3] = 32767;
}

/* ---------------------------------------------------------------- the drone's harmony --- */
static const uint16_t PH_MODES[6] = {   /* bit k: k semitones over the root */
    0x5AD, /* aeolian 0 2 3 5 7 8 10 */ 0xAB5, /* ionian 0 2 4 5 7 9 11 */ 0x6AD, /* dorian 0 2 3 5 7 9 10 */
    0xAD5, /* lydian 0 2 4 6 7 9 11 */ 0x6B5, /* mixolydian 0 2 4 5 7 9 10 */ 0x5AB, /* phrygian 0 1 3 5 7 8 10 */
};
static uint32_t ph_count(uint32_t m) { uint32_t c = 0; while (m) { c += m & 1u; m >>= 1; } return c; }
static void ph_harmony(void)
{
    int32_t k, tr = ny.p[P_TRANS] * 64, best = -1;
    uint32_t pcs = 0, i;
    int32_t p0 = ny_base_pitch(0) + tr;
    ph.root = (p0 + 32) / 64;
    ph.top = 0;
    for (k = 0; k < (int32_t)NY_NV; k++) {
        int32_t p = (ny_base_pitch((uint32_t)k) + tr + 32) / 64;
        if (ny.p[P_MUTE1 + k] || ny.p[P_LVL1 + k] < 5)
            continue;
        pcs |= 1u << (uint32_t)(((p - ph.root) % 12 + 12) % 12);
        if (p > ph.top)
            ph.top = p;
    }
    if (!ph.top)
        ph.top = ph.root;
    pcs |= 1u;
    ph.chord = pcs;
    ph.mode = PH_MODES[0];
    for (i = 0; i < 6u; i++) {                   /* the mode holding the most of the drone's notes */
        int32_t s = (int32_t)ph_count(PH_MODES[i] & pcs) * 2 - (int32_t)ph_count(pcs & ~PH_MODES[i]) * 3;
        if (s > best) {
            best = s;
            ph.mode = PH_MODES[i];
        }
    }
    ph.pent = (ph.mode & 8u) ? 0x4A9u /* minor: 0 3 5 7 10 */ : 0x295u /* major: 0 2 4 7 9 */;
}
static int32_t ph_snap(int32_t note, uint32_t mask)   /* the nearest note in the mask (over the root) */
{
    int32_t d;
    for (d = 0; d < 7; d++) {
        int32_t a = note - d, b = note + d;
        if ((mask >> (uint32_t)(((a - ph.root) % 12 + 12) % 12)) & 1u)
            return a;
        if ((mask >> (uint32_t)(((b - ph.root) % 12 + 12) % 12)) & 1u)
            return b;
    }
    return note;
}
/* a scale step away (dir +1 / -1) in the mask */
static int32_t ph_step(int32_t note, int32_t dir, uint32_t mask)
{
    int32_t n = note + dir, i;
    for (i = 0; i < 12; i++, n += dir)
        if ((mask >> (uint32_t)(((n - ph.root) % 12 + 12) % 12)) & 1u)
            return n;
    return note + dir;
}

/* ---------------------------------------------------------------- the melody voices --- */
static void ph_note_on(int32_t note, uint32_t vel, uint32_t dur)   /* dur: blocks (0: held, a key) */
{
    const ny_instr_t *in = ph_instr(ny.p[P_INSTR]);
    ph_mv_t *v = &ph.mv[0];
    uint32_t i, best = 0;
    int32_t low = 0x7FFFFFFF;
    for (i = 0; i < PH_MV; i++) {                /* a free voice, else the quietest */
        int32_t e = ph.mv[i].stage ? ph.mv[i].env + (ph.mv[i].stage == 3 ? 0 : 40000) : -1;
        if (e < low) {
            low = e;
            best = i;
        }
    }
    v = &ph.mv[best];
    note = ny_clamp(note + 12 * in->oct, 36, 100);
    v->note = (uint8_t)note;
    v->ins = in;
    v->cinc = ny_pitch_inc(note * 64);
    v->minc = (v->cinc >> 8) * in->ratio;
    v->idx = in->idx0;
    v->gain = ny_clamp((int32_t)(vel * vel * 32767u / 16129u) * in->gain >> 8, 0, 65534);
    v->off_at = dur ? ph.now + dur : 0u;
    if (!v->stage || v->stage == 3)
        v->env = v->stage ? v->env : 0;
    v->stage = 1;
}
static void ph_note_off(int32_t note)
{
    uint32_t i;
    for (i = 0; i < PH_MV; i++)
        if (ph.mv[i].stage && ph.mv[i].stage != 3 && !ph.mv[i].off_at &&
            ph.mv[i].note == (uint8_t)ny_clamp(note + 12 * ph.mv[i].ins->oct, 36, 100))
            ph.mv[i].stage = 3;
}
static void ph_all_off(void)
{
    uint32_t i;
    for (i = 0; i < PH_MV; i++)
        if (ph.mv[i].stage)
            ph.mv[i].stage = 3;
}
static int32_t ph_tau(uint32_t ms) { uint32_t b = MS2B(ms); return (int32_t)(65536u / (b ? b : 1u)); }   /* per block, Q16 */

/* the melody's block into ph_mel (mono, Q15) */
static void ph_melody_run(uint32_t n)
{
    uint32_t i, k;
    int32_t vib = NY_SINE[ph.vph >> 22];
    for (i = 0; i < n; i++)
        ph_mel[i] = 0;
    for (k = 0; k < PH_MV; k++) {
        ph_mv_t *v = &ph.mv[k];
        const ny_instr_t *in = v->ins;
        int32_t e0, e1, d0, d1, g;
        uint32_t cinc, minc;
        if (!v->stage)
            continue;
        if (v->off_at && v->stage != 3 && (int32_t)(ph.now - v->off_at) >= 0)
            v->stage = 3;
        e0 = v->env;
        if (v->stage == 1) {                     /* attack: a straight line */
            uint32_t ab = MS2B(in->att);
            v->env += 32767 / (int32_t)(ab ? ab : 1u);
            if (v->env >= 32767) {
                v->env = 32767;
                v->stage = 2;
            }
        } else if (v->stage == 2) {              /* decay towards SUSTAIN */
            int32_t s = in->sus * 327;
            v->env += (((s - v->env) >> 4) * (ph_tau(in->dec) >> 4)) >> 8;
        } else {                                 /* release */
            v->env -= ((v->env >> 4) * (ph_tau(in->rel) >> 4)) >> 8;
            v->env -= v->env > 0 ? 1 : 0;
            if (v->env <= 8) {
                v->env = 0;
                v->stage = 0;
            }
        }
        e1 = v->env;
        d0 = v->idx;                             /* the index falls to its held value */
        v->idx += (((int32_t)in->idx1 - v->idx) >> 4) * (ph_tau(in->idec) >> 4) >> 8;
        d1 = v->idx;
        cinc = v->cinc;
        if (in->vib)                             /* vibrato: +-vib cents at ~5 Hz */
            cinc += (uint32_t)(((int32_t)(cinc >> 12) * ((vib * in->vib) >> 15) * 19) >> 3);   /* (a cent: x 1.000578) */
        minc = (cinc >> 8) * in->ratio;
        for (i = 0; i < n; i++) {
            int32_t m = NY_SINE[v->mph >> 22], dd = d0 + (((d1 - d0) * (int32_t)i) >> 5), x;
            uint32_t ph2 = v->cph + (uint32_t)(m * dd) * 2u;
            x = NY_SINE[ph2 >> 22];
            if (in->breath) {                    /* breath: a little noise on the tone */
                int32_t nz = (int32_t)(ph_rand() >> 17) - 16384;
                x += (nz * in->breath) / 100;
            }
            g = e0 + (((e1 - e0) * (int32_t)i) >> 5);
            ph_mel[i] += (((x * (g >> 1)) >> 14) * (v->gain >> 1)) >> 14;
            v->cph += cinc;
            v->mph += minc;
        }
    }
}

/* ---------------------------------------------------------------- the tape effect --- */
/* The MASTER TAPE's machinery (one a channel): through a short delay line WOBBLE: an irregular waver (2.5 ..
 * 4 Hz) over a slow drift, and a fast flutter (6.7 Hz); WEAR: now and then a failure (the pitch sags and comes back)
 * and a dropout, and saturation; AGE: a cassette's tone (two poles down from ~16 kHz to ~900 Hz, a warm bump low down,
 * the lowest lows gone) and its hiss. WEAR adds to WOBBLE and AGE. */
#define TB_BASE (480 << 8)                       /* the line's middle, samples x 256 */

/* once a block: the delay this block ends on (m->dly), the dropout's level target */
static void tape_mod_block(tape_mod_t *m, int32_t wob, int32_t wear)
{
    int32_t wow = ny_clamp(wob + wear * 6 / 10, 0, 100), flut = ny_clamp(wob * 8 / 10 + wear / 2, 0, 100);
    m->wow_ph += 1000000u;                       /* the slow drift: a new target every ~3 s, smoothed */
    if (m->wow_ph < 1000000u)
        m->wow_t = (int32_t)(ph_rand() >> 17) - 16384;
    m->wow_d += (m->wow_t - m->wow_d) >> 10;
    if ((int32_t)(ph.now - m->wv_next) >= 0) {  /* the waver: a new target every 0.15 .. 0.4 s, smoothed twice */
        m->wv_next = ph.now + MS2B(150u + ph_rnd(250u));
        m->wv_t = (int32_t)(ph_rand() >> 17) - 16384;
    }
    m->wv_a += (m->wv_t - m->wv_a) >> 6;
    m->wv_b += (m->wv_a - m->wv_b) >> 6;
    if (m->fail_until && (int32_t)(ph.now - m->fail_until) >= 0) {   /* a failure: the pitch sags (~50 cents), back */
        m->fail_until = 0;
        m->fail_t = 0;
    } else if (!m->fail_until && wear > 30 && ph_rnd(300000u) < (uint32_t)(wear - 30) * 3u) {
        m->fail_until = ph.now + MS2B(120u + ph_rnd(180u));
        m->fail_t = (int32_t)(120u + ph_rnd(130u)) << 8;
    }
    m->fail_d += (m->fail_t - m->fail_d) >> (m->fail_t ? 5 : 7);
    m->flut_ph += 21000000u;
    m->dly = TB_BASE + ((m->wow_d * wow) >> 5) + ((m->wv_b * wow * 3) >> 8) + m->fail_d +
             ((NY_SINE[m->flut_ph >> 22] * flut) >> 11);   /* 480 +- 200 +- 75 + 250 +- 6 samples */
    if (m->drop_until && (int32_t)(ph.now - m->drop_until) >= 0) {   /* dropouts: rare short dips, more with WEAR */
        m->drop_until = 0;
        m->drop_t = 32767;
    } else if (!m->drop_until && wear > 15 && ph_rnd(60000u) < (uint32_t)(wear - 15)) {
        m->drop_until = ph.now + MS2B(40u + ph_rnd(90u));
        m->drop_t = 6000 + (int32_t)ph_rnd(14000u);
    }
}
/* one sample out of a channel's line (written first), through the saturation and the tone; x: what goes in */
static inline int32_t tape_sample(int16_t *buf, uint32_t tw, int32_t d, int32_t x, tape_tone_t *t, int32_t sat,
                                  int32_t sinv, int32_t alp, int32_t ahp, int32_t abump, int32_t hiss)
{
    uint32_t p;
    int32_t y, a, b;
    buf[tw & (TB_N - 1u)] = (int16_t)ny_clamp(x, -32767, 32767);
    p = (tw << 8) - (uint32_t)d;
    a = buf[(p >> 8) & (TB_N - 1u)];
    b = buf[((p >> 8) + 1u) & (TB_N - 1u)];
    y = a + (((b - a) * (int32_t)(p & 255u)) >> 8);
    if (sat)                                     /* saturation: driven into the soft clip (x sat / 32), brought back as
                                                  * much: the quiet parts as loud as before, the peaks rounded */
        y = (ny_softclip((y * sat) >> 5) * sinv) >> 15;
    t->bump += ((y - t->bump) * 560) >> 15;      /* the head bump (~120 Hz) */
    y = ny_clamp(y + ((t->bump * (abump >> 1)) >> 14), -65535, 65535);
    if (hiss)                                    /* the hiss, on the tape: it goes through its tone */
        y += (((int32_t)(ph_rand() >> 16) - 32768) * hiss) >> 14;
    y = ny_clamp(y, -65535, 65535);              /* (the differences >> 1 times alp >> 1 stay below 2^31) */
    t->lp += (((y - t->lp) >> 1) * (alp >> 1)) >> 13;
    t->lp2 += (((t->lp - t->lp2) >> 1) * (alp >> 1)) >> 13;
    t->hp += ((t->lp2 - t->hp) * ahp) >> 15;
    return t->lp2 - t->hp;
}
static int32_t tape_alp(int32_t age) { return 3600 + (100 - age) * (100 - age) * 29167 / 10000; }   /* ~16k .. ~900 Hz */

/* ---------------------------------------------------------------- the MASTER TAPE --- */
/* everything (after the effects) onto a cassette, stereo: REC LEVEL (how hot it goes on: saturation), WOBBLE, AGE,
 * WEAR (failures, dropouts; no stops). All four at 0: off (it fades out, ~50 ms, then nothing runs). */
static int16_t ny_mtbuf[2][TB_N] NY_POOL;
static struct {
    tape_mod_t m;
    tape_tone_t t[2];
    uint32_t tw;
    int32_t mix;                                 /* 0 off .. 32767 on (a crossfade with the dry) */
    uint32_t warm;                               /* blocks run since it came on (the line filling) */
} mt;
static void master_tape_run(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t rec = ny.p[P_TREC], wear = ny.p[P_TWEAR], age = ny_clamp(ny.p[P_TAGE] + wear * 6 / 10, 0, 100);
    int32_t on = rec || ny.p[P_TWOB] || ny.p[P_TAGE] || wear, m0 = mt.mix, m1, d0, d1, i, alp, ahp, abump, hiss, sg, sinv;
    if (!on && !mt.mix) {
        mt.warm = 0;
        return;
    }
    if (!mt.m.drop_g)
        mt.m.drop_g = mt.m.drop_t = 32767;
    if (on && mt.warm < TB_N / NY_BLOCK + 2u) {  /* just on: the tape fills first (it held old sound), then it fades in */
        mt.warm++;
        if (mt.mix)
            mt.warm = TB_N / NY_BLOCK + 2u;
    } else {
        mt.mix = ny_clamp(mt.mix + (on ? 96 : -96), 0, 32767);   /* (~0.25 s) */
    }
    m1 = mt.mix;
    d0 = mt.m.dly;
    tape_mod_block(&mt.m, ny.p[P_TWOB], wear);
    d1 = mt.m.dly;
    if (!d0)
        d0 = d1;
    alp = tape_alp(age);
    ahp = 30 + age * 3;
    abump = age * 200;                           /* (a gentler bump: the whole mix, its bass too) */
    hiss = ny.p[P_TAGE] + wear > 10 ? (age * age) / 12 : 0;
    mt.m.hiss_g += (hiss - mt.m.hiss_g) >> 6;
    {                                            /* REC LEVEL (and WEAR): how hard it hits the tape, a drive of 1 .. 7 */
        int32_t s2 = ny_clamp(rec * 2 + wear, 0, 200);
        sg = s2 ? 32 + s2 : 0;
        sinv = sg ? 32 * 32768 / sg : 0;
    }
    for (i = 0; i < (int32_t)n; i++) {
        int32_t d = d0 + (((d1 - d0) * i) >> 5), mx = m0 + (((m1 - m0) * i) >> 5), xl, xr, yl, yr;
        xl = ny_clamp(l[i], -65535, 65535) >> 1;  /* (at half level on the tape: the mix may run above full scale) */
        xr = ny_clamp(r[i], -65535, 65535) >> 1;
        yl = tape_sample(ny_mtbuf[0], mt.tw, d, xl, &mt.t[0], sg, sinv, alp, ahp, abump, mt.m.hiss_g) * 2;
        yr = tape_sample(ny_mtbuf[1], mt.tw, d, xr, &mt.t[1], sg, sinv, alp, ahp, abump, mt.m.hiss_g) * 2;
        mt.tw++;
        mt.m.drop_g += (mt.m.drop_t - mt.m.drop_g) >> 7;
        yl = (yl * mt.m.drop_g) >> 15;
        yr = (yr * mt.m.drop_g) >> 15;
        l[i] = l[i] + ((((ny_clamp(yl, -65535, 65535) - l[i]) >> 1) * (mx >> 1)) >> 13);   /* (the crossfade) */
        r[i] = r[i] + ((((ny_clamp(yr, -65535, 65535) - r[i]) >> 1) * (mx >> 1)) >> 13);
    }
}

/* ---------------------------------------------------------------- the pad --- */
static void ph_pad_run(uint32_t n)
{
    static const int16_t PL[4] = {26000, 14000, 22000, 18000}, PR[4] = {14000, 26000, 18000, 22000};
    const ny_pad_t *pd;
    int32_t e0 = ph.pad_env, e1, tgt = ph.pad_on && ny.p[P_PAD] ? 32767 : 0, k, i, want = ny.p[P_PAD];
    if (!ph.pad_sel)
        ph.pad_sel = want ? want : 1;
    if (want && want != ph.pad_sel) {            /* another sound: down first, then it, then back up */
        if (!ph.pad_env || ph.pad_xg <= -8192)   /* (switched a little after it is out: the level glides behind) */
            ph.pad_sel = want;
        else
            ph.pad_xg = ny_clamp(ph.pad_xg - 32767 / (int32_t)MS2B(60u), -8192, 32767);
    } else if (ph.pad_xg < 32767) {
        ph.pad_xg = ny_clamp(ph.pad_xg + 32767 / (int32_t)MS2B(60u), 0, 32767);
    }
    pd = ph_pad(ph.pad_sel - 1);
    uint32_t sw = MS2B(400u + (uint32_t)ny.p[P_PSWELL] * (uint32_t)ny.p[P_PSWELL] * 14u / 10u);   /* 0.4 .. 14 s */
    int32_t cut = ny_clamp(pd->tone + (ny.p[P_PTONE] - 50) * 6 / 5, 0, 127), c = ny_clamp(NY_CUT_F[cut] * 4, 200, 32000);
    static ny_sm_t sc;
    c = ny_sm(&sc, c, &k);                       /* (TONE glides: no jump in the filters) */
    for (i = 0; i < (int32_t)n; i++)
        ph_pad_l[i] = ph_pad_r[i] = 0;
    if (ph.pad_env < tgt)
        ph.pad_env = ny_clamp(ph.pad_env + 32767 / (int32_t)(sw ? sw : 1u), 0, tgt);
    else if (ph.pad_env > tgt)
        ph.pad_env = ny_clamp(ph.pad_env - 32767 / (int32_t)(sw ? sw : 1u), tgt, 32767);
    e1 = ph.pad_env;
    if (!e0 && !e1)
        return;
    for (k = 0; k < 4; k++) {
        uint32_t inc1, inc2, div1, div2;
        int32_t p, v0 = ph.pad_vg[k], v1;
        /* a new note: no glide (it sounded like a tape stopping): the voice dips (~40 ms), takes its note, swells back
         * (~0.25 s) */
        if (ph.pad_t[k] != ph.pad_p[k]) {
            if (!e0 || !v0)
                ph.pad_p[k] = ph.pad_t[k];
            else
                ph.pad_vg[k] = ny_clamp(v0 - 32767 / (int32_t)MS2B(40u), 0, 32767);
        } else if (v0 < 32767) {
            ph.pad_vg[k] = ny_clamp(v0 + 32767 / (int32_t)MS2B(250u), 0, 32767);
        }
        v1 = ph.pad_vg[k];
        p = ph.pad_p[k] >> 8;
        inc1 = ny_pitch_inc(p);                  /* (steady: no wobble, nothing tape-like on the pad) */
        inc2 = ny_pitch_inc(p + pd->det * 64 / 100 + (pd->oct2 ? 768 : 0));
        div1 = (inc1 >> 15) | 1u;
        div2 = (inc2 >> 15) | 1u;
        for (i = 0; i < (int32_t)n; i++) {
            int32_t x = (ny_osc(pd->w1, ph.pad_ph[k][0], inc1, div1) + ny_osc(pd->w2, ph.pad_ph[k][1], inc2, div2)) >> 1;
            int32_t g = e0 + (((e1 - e0) * i) >> 5), y, gv = v0 + (((v1 - v0) * i) >> 5);
            g = (g * (gv >> 1)) >> 14;
            ph.pad_ph[k][0] += inc1;
            ph.pad_ph[k][1] += inc2;
            ph.pad_l1[k] += ((x - ph.pad_l1[k]) * c) >> 15;
            ph.pad_l2[k] += ((ph.pad_l1[k] - ph.pad_l2[k]) * c) >> 15;
            y = (((ph.pad_l2[k] * (g >> 1)) >> 14) * pd->gain) >> 8;
            y = ny_clamp(y, -262143, 262143);    /* (y >> 4 <= 16383: the products stay below 2^31) */
            ph_pad_l[i] += ((y >> 4) * PL[k]) >> 13;
            ph_pad_r[i] += ((y >> 4) * PR[k]) >> 13;
        }
    }
}
/* the pad's chord for notes n0..n1 of the pass: the triad on the scale's degree that holds most of them (the root
 * preferred), voiced between the drone and the melody */
static void ph_pad_chord(uint32_t n0, uint32_t n1, int32_t *out)
{
    int32_t best = -1000, br = ph.root, d;
    for (d = 0; d < 12; d++) {
        int32_t rd = ph.root + d, th, fi, s = d == 0 ? 2 : 0;
        uint32_t i, tri;
        if (!((ph.mode >> (uint32_t)d) & 1u))
            continue;
        th = ph_step(ph_step(rd, 1, ph.mode), 1, ph.mode) - rd;      /* two steps up the scale: a third */
        fi = ph_step(ph_step(rd + th, 1, ph.mode), 1, ph.mode) - rd; /* two more: a fifth */
        if (fi != 7)                                                  /* (no diminished chords) */
            continue;
        tri = (1u << (uint32_t)d) | (1u << (uint32_t)((d + th) % 12)) | (1u << (uint32_t)((d + fi) % 12));
        for (i = n0; i < n1 && i < ph.pass_n; i++)
            if ((tri >> (uint32_t)(((ph.pass[i].note - ph.root) % 12 + 12) % 12)) & 1u)
                s += 1 + (int32_t)(ph.pass[i].d / MS2B(300u));
        s += (int32_t)ph_count(tri & ph.chord);                     /* sharing the drone's notes */
        if (s > best) {
            best = s;
            br = rd;
        }
    }
    {
        int32_t th = ph_step(ph_step(br, 1, ph.mode), 1, ph.mode) - br, r = br;
        while (r < 48) r += 12;
        while (r > 59) r -= 12;
        out[0] = r * 64 * 256;                                      /* root, fifth, third and octave above */
        out[1] = (r + 7) * 64 * 256;
        out[2] = (r + 12 + th) * 64 * 256;
        out[3] = (r + 19) * 64 * 256;
    }
}

/* the pad onto the chord c (root, fifth, third, octave): voiced as given when it is silent, else each voice to the
 * nearest note of the new chord (the root, the third and the fifth each taken by the voice nearest it): small steps */
static void ph_pad_target(const int32_t *c)
{
    int32_t pc[3], k, j, taken[4] = {0, 0, 0, 0}, cur[4], tgt[4];
    if (!ph.pad_env) {
        for (k = 0; k < 4; k++)
            ph.pad_t[k] = ph.pad_p[k] = c[k];
        return;
    }
    pc[0] = (c[0] / (64 * 256)) % 12;            /* root, fifth, third */
    pc[1] = (c[1] / (64 * 256)) % 12;
    pc[2] = (c[2] / (64 * 256)) % 12;
    for (k = 0; k < 4; k++) {
        cur[k] = (ph.pad_t[k] / 256 + 32) / 64;  /* (the note it is on, or going to) */
        tgt[k] = cur[k];
    }
    for (j = 0; j < 3; j++) {                    /* each chord tone: the free voice nearest it */
        int32_t bk = -1, bn = 0, bd = 99;
        for (k = 0; k < 4; k++) {
            int32_t n, d;
            if (taken[k])
                continue;
            for (n = 46; n <= 79; n++)
                if (((n % 12) == pc[j]) && (d = n > cur[k] ? n - cur[k] : cur[k] - n) < bd) {
                    bd = d;
                    bk = k;
                    bn = n;
                }
        }
        if (bk >= 0) {
            taken[bk] = 1;
            tgt[bk] = bn;
        }
    }
    for (k = 0; k < 4; k++) {                    /* the fourth: the nearest chord tone not already sounding there */
        int32_t n, bn = cur[k], bd = 99;
        if (taken[k])
            continue;
        for (n = 46; n <= 79; n++) {
            int32_t d = n > cur[k] ? n - cur[k] : cur[k] - n, m;
            if ((n % 12) != pc[0] && (n % 12) != pc[1] && (n % 12) != pc[2])
                continue;
            for (m = 0; m < 4; m++)
                if (taken[m] && tgt[m] == n)
                    break;
            if (m == 4 && d < bd) {
                bd = d;
                bn = n;
            }
        }
        tgt[k] = bn;
    }
    for (k = 0; k < 4; k++)
        ph.pad_t[k] = tgt[k] * 64 * 256;
}

/* ---------------------------------------------------------------- the composer --- */
static uint32_t ph_ev_end(const ph_ev_t *e, uint32_t n)
{
    uint32_t i, end = 0;
    for (i = 0; i < n; i++)
        if (e[i].t + e[i].d > end)
            end = e[i].t + e[i].d;
    return end;
}
/* the tape -> one pass: FIT, then VARIATION, in ph.pass */
static void ph_build(void)
{
    ph_ev_t w[PH_PASS];
    uint32_t n = 0, i, j, fit = (uint32_t)ny.p[P_FIT], var = (uint32_t)ny.p[P_VAR];
    uint32_t mask = fit >= 67u ? ph.pent : ph.mode;
    int32_t sum = 0, shift = 0, center;
    ph_harmony();
    for (i = 0; i < ny_phr.n && n < PH_PASS; i++) {   /* slips out: very short notes, double presses */
        const ph_note_t *e = &ny_phr.e[i];
        if (ny_phr.n > 1u && e->d < 4u)
            continue;
        if (n && w[n - 1u].note == e->note && MS2B(e->t * 10u) - w[n - 1u].t < MS2B(60u))
            continue;
        w[n].note = e->note;
        w[n].vel = e->vel;
        w[n].t = MS2B((uint32_t)e->t * 10u);
        w[n].d = MS2B((uint32_t)e->d * 10u);
        n++;
    }
    if (!n) {
        ph.pass_n = 0;
        return;
    }
    if (fit >= 20u) {                            /* the register: an octave move so it sings above the drone */
        for (i = 0; i < n; i++)
            sum += w[i].note;
        center = ny_clamp(ph.top + 14, 64, 79);
        while (sum / (int32_t)n + shift < center - 6)
            shift += 12;
        while (sum / (int32_t)n + shift > center + 6)
            shift -= 12;
    }
    for (i = 0; i < n; i++) {
        int32_t nt = w[i].note + shift;
        if (fit >= 34u)
            nt = ph_snap(nt, mask);
        w[i].note = (uint8_t)ny_clamp(nt, 40, 96);
    }
    if (fit >= 20u && n > 1u) {                  /* the timing: towards a common step, never onto a grid */
        uint32_t unit = 0, s = (fit - 20u) * 160u / 80u, iois[PH_PASS], m = 0;
        for (i = 1; i < n; i++)
            if (w[i].t - w[i - 1u].t >= MS2B(80u))
                iois[m++] = w[i].t - w[i - 1u].t;
        for (i = 0; i < m; i++)                  /* the median (a little sort) */
            for (j = i + 1u; j < m; j++)
                if (iois[j] < iois[i]) {
                    uint32_t t = iois[i];
                    iois[i] = iois[j];
                    iois[j] = t;
                }
        unit = m ? iois[m / 2u] : MS2B(400u);
        for (i = 1; i < n; i++) {
            uint32_t gap = w[i].t - w[i - 1u].t, q;
            if (fit >= 50u && gap > unit * 4u)   /* long hesitations shortened */
                gap = unit * 2u + (gap - unit * 4u) / 4u;
            q = (gap + unit / 4u) / unit * unit;
            if (!q)
                q = unit / 2u;
            gap = (uint32_t)((int32_t)gap + (((int32_t)q - (int32_t)gap) * (int32_t)s >> 8));
            {
                uint32_t moved = w[i - 1u].t + gap;
                int32_t dt = (int32_t)moved - (int32_t)w[i].t;
                for (j = i; j < n; j++)
                    w[j].t = (uint32_t)((int32_t)w[j].t + dt);
            }
        }
    }
    if (fit >= 50u) {                            /* the end: a chord tone, held */
        w[n - 1u].note = (uint8_t)ph_snap(w[n - 1u].note, ph.chord);
        if (w[n - 1u].d < MS2B(1200u))
            w[n - 1u].d = MS2B(1200u);
    }
    /* VARIATION: this pass's own version */
    {
        uint32_t stretch = 256u + ((ph_rnd(121u) * var) / 100u) - (80u * var) / 100u;   /* 0.69 .. 1.16 */
        uint32_t a = 0, b = n, t0, rnd = var > 70u ? (var - 70u) * 100u / 30u : 0u;   /* (from 70: notes of its own) */
        int32_t lo = 127, hi = 0;
        for (i = 0; i < n; i++) {                /* the idea's range: the random notes stay in it (a little wider) */
            lo = w[i].note < lo ? w[i].note : lo;
            hi = w[i].note > hi ? w[i].note : hi;
        }
        lo -= 3;
        hi += 3;
        if (n > 3u && ph_chance(var * 30u / 100u)) {   /* a fragment: the first or the second half */
            if (ph_rand() & 1u)
                b = (n + 1u) / 2u;
            else
                a = n / 2u;
        }
        t0 = w[a].t;
        ph.pass_n = 0;
        for (i = a; i < b && ph.pass_n < PH_PASS; i++) {
            ph_ev_t e = w[i];
            uint32_t first = i == a, last = i + 1u == b;
            if (!first && !last && ph_chance(var / 4u))   /* a note left out */
                continue;
            e.t = (e.t - t0) * stretch >> 8;
            e.d = e.d * stretch >> 8;
            if (!first) {                        /* loose timing */
                int32_t j2 = (int32_t)ph_rnd(MS2B(20u + var) * 2u + 1u) - (int32_t)MS2B(20u + var);
                e.t = (uint32_t)ny_clamp((int32_t)e.t + j2, 0, 0x7FFFFFFF);
            }
            if (!first && !last && ph_chance(var * 12u / 100u))   /* an octave away */
                e.note = (uint8_t)ny_clamp(e.note + ((ph_rand() & 1u) ? 12 : -12), 48, 96);
            if (rnd && ph_chance(rnd)) {         /* RANDOM (VARIATION 70 .. 100): a note of its own, the rhythm kept; on
                                                  * the scale with FIT, and the last still lands on the chord */
                int32_t r = lo + (int32_t)ph_rnd((uint32_t)(hi - lo + 1));
                if (fit >= 34u)
                    r = ph_snap(r, last && fit >= 50u ? ph.chord : mask);
                e.note = (uint8_t)ny_clamp(r, 40, 96);
            }
            e.vel = (uint8_t)ny_clamp((int32_t)e.vel - (int32_t)ph_rnd(var / 3u + 1u), 20, 127);
            /* a passing note between this one and the next, when they leap */
            if (i + 1u < b && ph.pass_n + 2u < PH_PASS && ph_chance(var / 5u)) {
                int32_t nx = w[i + 1u].note + (e.note - w[i].note), dir = nx > e.note ? 1 : -1;
                if ((nx - e.note) * dir >= 3) {
                    ph.pass[ph.pass_n++] = e;
                    e.note = (uint8_t)ph_step(e.note, dir, fit >= 34u ? mask : 0xFFFu);
                    e.t += ((w[i + 1u].t - w[i].t) * stretch >> 8) / 2u;
                    e.d = MS2B(180u);
                    e.vel = (uint8_t)(e.vel * 3u / 4u);
                }
            }
            ph.pass[ph.pass_n++] = e;
        }
        if (ph.pass_n >= 2u && ph.pass_n + 2u <= PH_PASS && ph_chance(var / 5u)) {   /* an echo of the end, softer */
            ph_ev_t e1 = ph.pass[ph.pass_n - 2u], e2 = ph.pass[ph.pass_n - 1u];
            uint32_t end = ph_ev_end(ph.pass, ph.pass_n) + MS2B(250u), gap = e2.t > e1.t ? e2.t - e1.t : MS2B(300u);
            e1.t = end;
            e1.vel = (uint8_t)(e1.vel / 2u + 10u);
            e2.t = end + gap;
            e2.vel = (uint8_t)(e2.vel / 2u + 8u);
            ph.pass[ph.pass_n++] = e1;
            ph.pass[ph.pass_n++] = e2;
        }
    }
}

/* the music box's crank, once a block in a pass: it sets the pace the notes come round at (never their pitch). At
 * VARIATION 0 it turns exactly as played; higher, the hand gets uneven: a pass a little faster or slower (up to +-20 %,
 * at its start), a push and ease within each turn (+-6 %), a slow wander (+-6 %), and slowing towards the end of the
 * pass (up to -12 % over its last quarter). */
static void ph_crank_step(void)
{
    int32_t v = ny.p[P_VAR], c, push, slow = 0;
    uint32_t at = ph.cpos >> 8, len = ph.pass_len + MS2B(80u);
    if ((int32_t)(ph.now - ph.drift_next) >= 0) {
        ph.drift_next = ph.now + MS2B(1000u + ph_rnd(1500u));
        ph.drift_t = ((int32_t)ph_rnd(201u) - 100) * v * 39 / 100;
    }
    ph.drift += (ph.drift_t - ph.drift) >> 8;
    push = (NY_SINE[ph.rev >> 22] * v * 39) >> 15;
    if (len && at * 4u > len * 3u) {             /* the last quarter: the hand slows */
        uint32_t fr = (at * 4u - len * 3u) * 256u / len;
        slow = (int32_t)(fr > 256u ? 256u : fr) * v * 80 / 256;
    }
    c = ny_clamp(ph.crank_base + ph.drift + push - slow, 32768, 98304);
    ph.crank = c;
    ph.cpos += (uint32_t)(c >> 8);
    ph.rev += (4294967295u / MS2B(1200u) >> 8) * (uint32_t)(c >> 8);   /* (a turn ~1.2 s as played) */
}

/* the next pass, its pad chords: from now */
static void ph_start_pass(void)
{
    uint32_t len;
    ph_build();
    if (!ph.pass_n) {
        ph.state = 0;
        return;
    }
    ph.cpos = 0;
    ph.pass_i = 0;
    len = ph_ev_end(ph.pass, ph.pass_n);
    ph.pass_len = len;
    ph.state = 1;
    ph.playing = 1;
    {                                            /* VARIATION: the hand turns the crank a little faster or slower each
                                                  * pass (up to +-20 %) */
        int32_t v = ny.p[P_VAR];
        ph.crank_base = 65536 + ((int32_t)ph_rnd((uint32_t)(2 * v + 1)) - v) * 131;
    }
    ph.pad_on = ny.p[P_PAD] && ph_chance((uint32_t)ny.p[P_PCHANCE]);   /* (PAD CHANCE: in about that many passes of 100) */
    {
        int32_t c[4], k;
        uint32_t half = ph.pass_n / 2u;
        ph_pad_chord(0, len > MS2B(5000u) && half ? half : ph.pass_n, c);
        (void)k;
        ph_pad_target(c);
        ph.chord2_at = 0;
        if (len > MS2B(5000u) && half) {         /* a long pass: a second chord for its second half */
            ph_pad_chord(half, ph.pass_n, ph.chord2);
            ph.chord2_at = ph.pass[half].t + MS2B(80u);
        }
    }
}

/* the rolling memory -> the tape: the notes since the last pause of 12 s (PH_PAUSE_MS; at most PH_MAXN), times in 10 ms */
static void ph_commit(void)
{
    uint32_t i, k, n = ph.cap_w < PH_CAP ? ph.cap_w : PH_CAP, first, cnt = 0;
    int32_t start;
    if (!n)
        return;
    first = ph.cap_w - 1u;
    for (i = 1; i < n && cnt + 1u < PH_MAXN; i++) {   /* back from the last note while the gaps are short */
        uint32_t a = (ph.cap_w - 1u - i) % PH_CAP, b = (ph.cap_w - i) % PH_CAP;
        uint32_t end = ph.cap[a].t1 ? ph.cap[a].t1 : ph.now;
        if ((int32_t)(ph.cap[b].t0 - end) > (int32_t)MS2B(PH_PAUSE_MS))
            break;
        first = ph.cap_w - 1u - i;
        cnt++;
    }
    start = (int32_t)ph.cap[first % PH_CAP].t0;
    ny_phr.n = 0;
    for (k = first; k != ph.cap_w && ny_phr.n < PH_MAXN; k++) {
        uint32_t c = k % PH_CAP, t1 = ph.cap[c].t1 ? ph.cap[c].t1 : ph.now;
        ph_note_t *e = &ny_phr.e[ny_phr.n++];
        e->note = ph.cap[c].note;
        e->vel = ph.cap[c].vel;
        e->t = (uint16_t)ny_clamp(((int32_t)ph.cap[c].t0 - start) * 1000 / 1379 / 10, 0, 60000);
        e->d = (uint16_t)ny_clamp((int32_t)(t1 - ph.cap[c].t0) * 1000 / 1379 / 10, 1, 60000);
    }
    ny_phr_changed = 1;
}

/* once a block: the UI's events, the composer, the pad's chord changes */
static void ph_tick(void)
{
    ph.now++;
    ph.vph += 15500000u;                         /* ~5 Hz */
    while (ph_qr != ph_qw) {
        uint32_t e = ph_q[ph_qr % PQ], type = e & 0xFFu, note = (e >> 8) & 0x7Fu, vel = (e >> 16) & 0x7Fu;
        ph_qr++;
        switch (type) {
        case PE_ON: {
            int32_t nt = (int32_t)note;
            uint32_t c = ph.cap_w % PH_CAP;
            if (ny.p[P_FIT] >= 67) {             /* (a high FIT: the keys can't play a wrong note) */
                ph_harmony();
                nt = ph_snap(nt, ph.pent);
            }
            ph_note_on(nt, vel ? vel : 100u, 0);   /* (held until its key is let go) */
            ph.cap[c].note = (uint8_t)nt;
            ph.cap[c].vel = (uint8_t)(vel ? vel : 100u);
            ph.cap[c].t0 = ph.now;
            ph.cap[c].t1 = 0;
            ph.cap_w++;
            break;
        }
        case PE_OFF: {
            uint32_t i;
            int32_t nt = (int32_t)note;
            if (ny.p[P_FIT] >= 67)
                nt = ph_snap(nt, ph.pent);
            ph_note_off(nt);
            for (i = 1; i <= PH_CAP && i <= ph.cap_w; i++) {
                uint32_t c = (ph.cap_w - i) % PH_CAP;
                if (ph.cap[c].note == (uint8_t)nt && !ph.cap[c].t1) {
                    ph.cap[c].t1 = ph.now;
                    break;
                }
            }
            break;
        }
        case PE_REHEARSE:
            ph.rehearse = 1;
            ph.cap_w = 0;
            ph_all_off();
            ph.state = 0;
            ph.playing = 0;
            ph.pad_on = 0;
            break;
        case PE_COMMIT:
            ph.rehearse = 0;
            ph_all_off();
            ph_commit();
            ph.state = 0;
            break;
        case PE_ERASE:
            ph.rehearse = 0;
            ny_phr.n = 0;
            ny_phr_changed = 1;
            ph_all_off();
            ph.state = 0;
            ph.playing = 0;
            ph.pad_on = 0;
            break;
        }
    }
    if (ph.rehearse || !ny_phr.n || !ny.drone) {  /* no composition: what sounds rings out */
        if (ph.state)
            ph_all_off();
        ph.state = 0;
        ph.playing = 0;
        ph.pad_on = 0;
        return;
    }
    if (ph.state == 0) {                         /* PLAY on, a tape in: the first pass at once */
        ph_start_pass();
        return;
    }
    if (ph.state == 1) {                         /* a pass: its notes as the crank brings them round */
        uint32_t at;
        ph_crank_step();
        at = ph.cpos >> 8;                       /* (blocks into the pass, at the crank's pace; the first note 80 ms in) */
        while (ph.pass_i < ph.pass_n && at >= ph.pass[ph.pass_i].t + MS2B(80u)) {
            const ph_ev_t *e = &ph.pass[ph.pass_i++];
            uint32_t d = e->d ? e->d : 1u;
            d = d * 256u / (uint32_t)((ph.crank >> 8) > 64 ? (ph.crank >> 8) : 64);   /* (d: blocks, below 2^23) */
            ph_note_on(e->note, e->vel, d ? d : 1u);   /* (held as long as the turning crank keeps it) */
        }
        if (ph.chord2_at && at >= ph.chord2_at) {
            ph_pad_target(ph.chord2);
            ph.chord2_at = 0;
        }
        if (ph.pass_i >= ph.pass_n && at >= ph.pass_len + MS2B(80u)) {   /* the pass is over: a breath */
            uint32_t len = ph.pass_len;
            ph.state = 2;
            ph.playing = 0;
            ph.next_at = ph.now + MS2B(1200u) + ph_rnd(len / 2u + 1u);
        }
        return;
    }
    if ((int32_t)(ph.now - ph.next_at) >= 0) {   /* after the gap: CHANCE says whether it plays */
        uint32_t len = ph.pass_len;
        if (ph_chance((uint32_t)ny.p[P_MCHANCE])) {   /* (CHANCE: about that many passes of 100; 0: it played once after
                                                       * PLAY or REC and rests) */
            ph_start_pass();
        } else {                                 /* silence for a pass's length; the pad goes its own way: PAD CHANCE says
                                                  * whether it plays on (on the last chord) while the box rests */
            ph.next_at = ph.now + len / 2u + ph_rnd(len + 1u);
            ph.pad_on = ny.p[P_PAD] && ph_chance((uint32_t)ny.p[P_PCHANCE]);
        }
    }
}

/* the melody and the pad of a block, added onto the mix (after PLAY's fade: they have their own) */
static void phrase_run(int32_t *l, int32_t *r, uint32_t n)
{
    static ny_sm_t sgt, sgp;
    uint32_t i, k, any = 0;
    int32_t gt, gp, g0;
    ph_tick();
    for (k = 0; k < PH_MV; k++)
        any |= ph.mv[k].stage;
    if (any)
        ph.tail = 4u;
    if (ph.tail) {                               /* the music box: into the mix, through the global effects */
        ph.tail--;
        ph_melody_run(n);
        gt = ny_sm(&sgt, ny_clamp(ny_level_q15(ny.p[P_MBOX]) * NY_KITG[ph_mood()][0] >> 8, 0, 65534), &g0);
        for (i = 0; i < n; i++) {
            int32_t y = ((ny_clamp(ph_mel[i], -65535, 65535) >> 1) * (NY_SM_AT(g0, gt, i, n) >> 1)) >> 14;
            l[i] += y;
            r[i] += y;
        }
    }
    ph_pad_run(n);
    if (ph.pad_env) {
        gp = ny_clamp(ny_level_q15(ny.p[P_MPAD]) * NY_KITG[ph_mood()][1] >> 8, 0, 65534);
        gp = ny_clamp(gp * (ny_level_q15(ny.p[P_MBOX]) >> 4) / (ny_level_q15(70) >> 4), 0, 65534);   /* (the BOX channel moves the pad too: at 70 as it was) */
        gp = ny_sm(&sgp, (gp >> 1) * ((ph.pad_xg > 0 ? ph.pad_xg : 0) >> 1) >> 13, &g0);   /* (and the dip to another sound) */
        for (i = 0; i < n; i++) {
            int32_t g = NY_SM_AT(g0, gp, i, n);
            l[i] += ((ny_clamp(ph_pad_l[i], -262143, 262143) >> 3) * (g >> 1)) >> 11;
            r[i] += ((ny_clamp(ph_pad_r[i], -262143, 262143) >> 3) * (g >> 1)) >> 11;
        }
    }
}
