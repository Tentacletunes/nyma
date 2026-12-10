/* NYMA memory, in felucca-bsp's FL_XDATA1 (the firmware's own flash). Bytes 0xE00.. of each sector stay erased (the
 * update loader looks at 0xF00..). Values are stored by parameter index, and parameters are only ever appended
 * (nyma_params.h): an older record loads with the new ones at their defaults.
 *
 * THE SOUND (0xF3000): the sound as you left it, back after a power-off. Records appended to the sector, the last
 * valid one wins: v3 'N' 'Y' np 03, np values (int16), zeros, a 16-bit checksum, 256 bytes (v2 the same with PRESET
 * numbered before BLANK, see st_load; v1, 128 bytes, is read
 * too: a sector holding v1 records is rewritten as v3 at start-up). An erase stops the audio for ~20 ms: done at
 * start-up (before the audio runs) when the sector is nearly full or holds someone else's data, and otherwise only
 * while the drone is silent. Written 3 s after the last change.
 * THE TAPE (the same sector): 'N' 'P' 01 n, n notes of 6 bytes (note, velocity, start, length in 10 ms), zeros, the
 * checksum, 256 bytes: written when an idea is recorded or erased; the last one wins.
 *
 * USER PRESETS AND SCENES (0xF0000 / 0xF1000): 10 user presets and the 3 scenes in one record, written to the two
 * sectors in turn (magic, sequence, np, which slots are used, the values, a checksum): at start-up the valid record
 * with the higher sequence wins; a save writes the other sector, so a power cut loses that save only. Each user
 * preset also keeps the music box's idea (after the record, see pr_pack); choosing it brings that idea back. */
#define ST_SECT 0x000F3000u
#define ST_END 0xE00u
#define ST_REC 256u
#define ST_REC1 128u                           /* (v1 records) */
#define ST_NP_MAX ((ST_REC - 6u) / 2u)
#if P_COUNT > 125
#error "the sound record holds 125 parameters"
#endif

static uint32_t st_at;                         /* where the next record goes; ST_END: erase first */
static uint8_t st_dirty;
static uint32_t st_due;

static uint32_t st_sum(const uint8_t *r, uint32_t len)
{
    uint32_t s = 0x811Cu, i;
    for (i = 0; i < len - 2u; i++)
        s = ((s ^ r[i]) * 0x1A7u + (s >> 11)) & 0xFFFFu;
    return s;
}

static uint32_t st_valid(const uint8_t *r)     /* the record's length (v1 128, v2 / v3 256), 0: not one */
{
    uint32_t len = r[3] == 1u ? ST_REC1 : r[3] == 2u || r[3] == 3u ? ST_REC : 0u;
    if (!len || r[0] != 'N' || r[1] != 'Y' || r[2] < 1u || r[2] > (len - 6u) / 2u)
        return 0;
    return st_sum(r, len) == ((uint32_t)r[len - 2u] | (uint32_t)r[len - 1u] << 8) ? len : 0u;
}

static uint32_t st_is_tape(const uint8_t *r)  /* a tape record (256 bytes, its checksum good) */
{
    return r[0] == 'N' && r[1] == 'P' && r[2] == 1u && r[3] <= PH_MAXN &&
           st_sum(r, ST_REC) == ((uint32_t)r[ST_REC - 2u] | (uint32_t)r[ST_REC - 1u] << 8);
}
static void st_load_tape(const uint8_t *r)
{
    uint32_t i;
    ny_phr.n = r[3];
    for (i = 0; i < ny_phr.n; i++) {
        const uint8_t *q = r + 4u + 6u * i;
        ny_phr.e[i].note = q[0];
        ny_phr.e[i].vel = q[1];
        ny_phr.e[i].t = (uint16_t)(q[2] | q[3] << 8);
        ny_phr.e[i].d = (uint16_t)(q[4] | q[5] << 8);
    }
}
/* A record written while the sound plays. Programming the flash stops everything (interrupts off, no code from flash)
 * for as long as it takes: a whole 256-byte page can outlast the audio's half buffer (2.9 ms, half of it rendering)
 * and the output hiccups: a pop. So: 32 bytes at a time (well under a millisecond each), each started just after the
 * audio interrupt has refilled its half, when it has the most time to spare. */
/* a write stops the interrupts for each chunk, the LED scan with them: 8 chunks in a row read as a blink (DIM
 * buttons the most). Once running, a record goes out a chunk at a time, one every ST_GAP_MS (store_service): each
 * pause alone is too short to see. At start-up (st_live 0, before the audio and the LEDs) at once. */
#define ST_GAP_MS 50u
static uint8_t st_live;
static uint8_t st_q[2u * ST_REC];               /* (at most the sound and the tape, one after the other) */
static uint32_t st_q_dst, st_q_len, st_q_done, st_q_ms;
static int st_fl_write_now(uint32_t off, const uint8_t *p, uint32_t n);
static int st_fl_write(uint32_t off, const uint8_t *p, uint32_t n)
{
    uint32_t i;
    if (!st_live)
        return st_fl_write_now(off, p, n);
    if (!st_q_len)
        st_q_dst = off, st_q_done = 0;
    if (off != st_q_dst + st_q_len || st_q_len + n > sizeof st_q)
        return st_fl_write_now(off, p, n);      /* (not the next in a row, or no room: as before) */
    for (i = 0; i < n; i++)
        st_q[st_q_len + i] = p[i];
    st_q_len += n;
    return 0;
}
static uint32_t st_q_step(void)                 /* main loop: the next chunk when its time has come; 1: still busy */
{
    if (st_q_done >= st_q_len) {
        st_q_len = st_q_done = 0;
        return 0;
    }
    if (fm1_ms - st_q_ms < ST_GAP_MS)
        return 1;
    st_fl_write_now(st_q_dst + st_q_done, st_q + st_q_done, 32u);
    st_q_done += 32u;
    st_q_ms = fm1_ms;
    return 1;
}
static int st_fl_write_now(uint32_t off, const uint8_t *p, uint32_t n)
{
    while (n) {
        uint32_t c = n > 32u ? 32u : n, h = audio_halves, t0 = fm1_ms;
        while (audio_halves == h && fm1_ms - t0 < 8u)
            ;                                  /* (the audio's next half just done; no audio: on after 8 ms) */
        if (fl_write(off, p, c))
            return -1;
        off += c;
        p += c;
        n -= c;
    }
    return 0;
}

static int st_write_tape(void)
{
    static uint8_t r[ST_REC];
    uint32_t i, s;
    for (i = 0; i < ST_REC; i++)
        r[i] = 0;
    r[0] = 'N';
    r[1] = 'P';
    r[2] = 1u;
    r[3] = ny_phr.n;
    for (i = 0; i < ny_phr.n && i < PH_MAXN; i++) {
        uint8_t *q = r + 4u + 6u * i;
        q[0] = ny_phr.e[i].note;
        q[1] = ny_phr.e[i].vel;
        q[2] = (uint8_t)ny_phr.e[i].t;
        q[3] = (uint8_t)(ny_phr.e[i].t >> 8);
        q[4] = (uint8_t)ny_phr.e[i].d;
        q[5] = (uint8_t)(ny_phr.e[i].d >> 8);
    }
    s = st_sum(r, ST_REC);
    r[ST_REC - 2u] = (uint8_t)s;
    r[ST_REC - 1u] = (uint8_t)(s >> 8);
    if (st_fl_write(ST_SECT + st_at, r, ST_REC))
        return -1;
    st_at += ST_REC;
    return 0;
}

static void st_load(const uint8_t *r)
{
    uint32_t i, np = r[2];
    for (i = 0; i < P_COUNT && i < np; i++) {
        int32_t v = (int16_t)(r[4u + 2u * i] | r[5u + 2u * i] << 8);
        if (i == P_PRESET && r[3] < 3u && v >= 20)   /* (v1, v2: 20 factory presets, the user slots from 20; BLANK came
                                                  * in at 20 with v3, the user slots from 21) */
            v++;
        ny.p[i] = (int16_t)(v < NY_P[i].min ? NY_P[i].min : v > NY_P[i].max ? NY_P[i].max : v);
    }
}

static int st_write(void)
{
    static uint8_t r[ST_REC];
    uint32_t i, s;
    for (i = 0; i < ST_REC; i++)
        r[i] = 0;
    r[0] = 'N';
    r[1] = 'Y';
    r[2] = P_COUNT;
    r[3] = 3u;
    for (i = 0; i < P_COUNT; i++) {
        r[4u + 2u * i] = (uint8_t)ny.p[i];
        r[5u + 2u * i] = (uint8_t)((uint16_t)ny.p[i] >> 8);
    }
    s = st_sum(r, ST_REC);
    r[ST_REC - 2u] = (uint8_t)s;
    r[ST_REC - 1u] = (uint8_t)(s >> 8);
    if (st_fl_write(ST_SECT + st_at, r, ST_REC))
        return -1;
    st_at += ST_REC;
    return 0;
}

static void st_erase(void)
{
    uint32_t took, f = irq_save();
    audio_silence();
    FL_IRQ_OFF_HOOK();
    FL_FAR(fl_erase4k_ram)(ST_SECT, &took);
    irq_restore(f);
    st_at = 0;
}

/* at start-up, before the audio: the last sound kept (1), else the defaults stay (0) */
static uint32_t store_boot(void)
{
    static uint8_t buf[256];
    uint32_t o, i, f, found = 0, foreign = 0, v1 = 0, tape = 0;
    st_at = ST_END;
    if (!flash_ok)
        return 0;
    for (o = 0; o < ST_END && st_at == ST_END && !foreign; o += 256u) {
        f = irq_save();
        FL_IRQ_OFF_HOOK();
        FL_FAR(fl_read_ram)(ST_SECT + o, buf, 256);
        irq_restore(f);
        for (i = 0; i < 256u;) {
            uint32_t len;
            if (buf[i] == 0xFFu) {                 /* the end of the records */
                st_at = o + i;
                break;
            }
            if (i == 0u && st_is_tape(buf)) {      /* (a tape record: always a whole 256) */
                st_load_tape(buf);
                tape = 1;
                i += ST_REC;
                continue;
            }
            len = st_valid(buf + i);
            if (!len || i + len > 256u) {          /* not ours (or broken): start the sector again */
                foreign = 1;
                break;
            }
            v1 |= len == ST_REC1;
            st_load(buf + i);
            found = 1;
            i += len;
        }
    }
    if (foreign || v1 || st_at + 3u * ST_REC > ST_END) {   /* nearly full, v1, not ours: erase now, while quiet */
        st_erase();
        if (found)
            st_write();
        if (tape && ny_phr.n)
            st_write_tape();
    }
    ny_phr_changed = 0;
    st_live = 1;                               /* (from now on records go out a chunk at a time) */
    return found;
}

static void store_mark(void)
{
    st_dirty = 1;
    st_due = fm1_ms + 3000u;
}

static uint32_t st_quiet(void)                 /* nothing sounds: the drone, the music box, the pad, and the effects' tails */
{
    uint32_t i, m = 0;
    if (ny.drone || st.amp || ph.tail || ph.pad_env)
        return 0;
    for (i = 0; i < NY_SCOPE_N; i++) {         /* (the output's last ~23 ms: a reverb's tail rings on long after) */
        int32_t v = ny_scope[i] < 0 ? -ny_scope[i] : ny_scope[i];
        m = (uint32_t)v > m ? (uint32_t)v : m;
    }
    return m < 24u;
}
static void store_service(void)                /* main loop */
{
    uint32_t tape, snd;
    if (st_q_step())                           /* (a record still going out, a chunk at a time) */
        return;
    tape = ny_phr_changed;
    snd = st_dirty && (int32_t)(fm1_ms - st_due) >= 0;
    if ((!tape && !snd) || !flash_ok)
        return;
    if (st_at + ST_REC > ST_END) {             /* full: erase only while nothing sounds (no click in a drone), then
                                                * the sound and the tape again */
        if (!st_quiet())
            return;
        st_erase();
        st_dirty = 0;
        st_write();
        if (ny_phr.n || tape) {
            ny_phr_changed = 0;
            st_write_tape();
        }
        return;
    }
    if (tape) {
        ny_phr_changed = 0;
        st_write_tape();
    } else {
        st_dirty = 0;
        st_write();
    }
}

/* ---------------------------------------------------------------- user presets and scenes --- */
#define PR_SECT_A 0x000F0000u
#define PR_SECT_B 0x000F1000u
#define PR_MAGIC 0x3150594Eu                   /* "NYP1" */
#define PR_USER 10u                            /* user presets: slots 0..9 */
#define PR_SCENES 3u                           /* scenes A B C: slots 10..12 */
#define PR_SLOTS (PR_USER + PR_SCENES)

typedef struct {
    uint32_t magic, seq;
    uint16_t np, used;                         /* parameters per slot; bit k: slot k holds a sound */
    int16_t v[PR_SLOTS][P_COUNT];
    uint8_t mn[PR_USER];                       /* each user preset's music box idea: how many notes (0: none) */
    uint32_t mw[PR_USER][PH_MAXN];             /* ... packed (pr_pack) */
} pr_rec_t;
/* After the record's sum (where 1.x stops reading): 'N' '2', for each user preset its count and its notes, 4 bytes a
 * note (note 7 bits, velocity 4, start 13 in 20 ms: 163 s, length 8 in 50 ms: 12.7 s), a sum. ('N' 'M': the first
 * 2.0 builds' layout, start 12 in 10 ms, length 9 in 40 ms, read too.) Scenes share the idea playing. */
#define PR_MEL_MAX (2u + PR_USER * (1u + PH_MAXN * 4u) + 4u)
#define PR_BASE (12u + PR_SLOTS * P_COUNT * 2u + 4u + 2u + PR_USER + 4u)   /* the record and the ideas' frame */
typedef char pr_fits[PR_BASE + PR_USER * 4u * 16u <= 0xE00u ? 1 : -1];   /* (room for 16 notes each, at least) */
static uint8_t pr_mel_v1;                       /* (the ideas loaded are in the 'N' 'M' layout) */
static uint32_t pr_pack(const ph_note_t *e)
{
    uint32_t t = ((uint32_t)e->t + 1u) / 2u, d = ((uint32_t)e->d + 2u) / 5u;
    return (uint32_t)(e->note & 0x7Fu) | (uint32_t)(e->vel >> 3) << 7 | (t > 8191u ? 8191u : t) << 11 |
           (d > 255u ? 255u : d) << 24;
}
static void pr_unpack(uint32_t w, ph_note_t *e)
{
    uint32_t t = pr_mel_v1 ? (w >> 11) & 4095u : ((w >> 11) & 8191u) * 2u, d = pr_mel_v1 ? (w >> 23) * 4u : (w >> 24) * 5u;
    e->note = (uint8_t)(w & 0x7Fu);
    e->vel = (uint8_t)(((w >> 7) & 15u) * 8u + 7u);
    e->t = (uint16_t)(t > 60000u ? 60000u : t);
    e->d = (uint16_t)(d ? d : 1u);
}

static pr_rec_t pr __attribute__((aligned(4)));
/* the ideas trimmed (the longest loses its last notes first) when all of them would not fit in the sector's 0xE00 */
static void pr_mel_fit(void)
{
    for (;;) {
        uint32_t k, tot = PR_BASE, big = 0;
        for (k = 0; k < PR_USER; k++) {
            tot += pr.mn[k] * 4u;
            if (pr.mn[k] > pr.mn[big])
                big = k;
        }
        if (tot <= 0xE00u || !pr.mn[big])
            return;
        pr.mn[big]--;
    }
}

static uint32_t pr_sector;                     /* where the current record is (0: none yet) */

static uint32_t pr_sum(const uint8_t *b, uint32_t bytes)
{
    uint32_t s = 0x9E3779B9u, i;
    for (i = 0; i < bytes; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}

static int pr_load_from(uint32_t off, uint32_t *seq)   /* a record at off, of any np: 1 = loaded into pr */
{
    static uint8_t buf[0xE00] __attribute__((aligned(4)));
    uint32_t np, bytes, i, k, sum, magic, f, o;
    for (o = 0; o < sizeof buf; o += 256u) {
        f = irq_save();
        FL_IRQ_OFF_HOOK();
        FL_FAR(fl_read_ram)(off + o, buf + o, 256);
        irq_restore(f);
    }
    magic = (uint32_t)buf[0] | (uint32_t)buf[1] << 8 | (uint32_t)buf[2] << 16 | (uint32_t)buf[3] << 24;
    np = (uint32_t)buf[8] | (uint32_t)buf[9] << 8;
    bytes = 12u + PR_SLOTS * np * 2u;
    if (magic != PR_MAGIC || !np || bytes + 4u > sizeof buf)
        return 0;
    sum = (uint32_t)buf[bytes] | (uint32_t)buf[bytes + 1u] << 8 | (uint32_t)buf[bytes + 2u] << 16 |
          (uint32_t)buf[bytes + 3u] << 24;
    if (sum != pr_sum(buf, bytes))
        return 0;
    *seq = (uint32_t)buf[4] | (uint32_t)buf[5] << 8 | (uint32_t)buf[6] << 16 | (uint32_t)buf[7] << 24;
    pr.used = (uint16_t)(buf[10] | buf[11] << 8);
    {                                          /* the ideas (none in an older record) */
        uint32_t m = bytes + 4u, p = m + 2u, j;
        uint32_t ok = m + 2u < sizeof buf && buf[m] == 'N' && (buf[m + 1u] == '2' || buf[m + 1u] == 'M');
        pr_mel_v1 = ok && buf[m + 1u] == 'M';
        for (k = 0; k < PR_USER; k++)
            pr.mn[k] = 0;
        for (k = 0; ok && k < PR_USER; k++) {
            uint32_t c = buf[p++];
            if (c > PH_MAXN || p + c * 4u + 4u > sizeof buf) {
                ok = 0;
                break;
            }
            pr.mn[k] = (uint8_t)c;
            for (j = 0; j < c; j++, p += 4u)
                pr.mw[k][j] = (uint32_t)buf[p] | (uint32_t)buf[p + 1u] << 8 | (uint32_t)buf[p + 2u] << 16 |
                              (uint32_t)buf[p + 3u] << 24;
        }
        if (ok) {
            uint32_t s2 = (uint32_t)buf[p] | (uint32_t)buf[p + 1u] << 8 | (uint32_t)buf[p + 2u] << 16 |
                          (uint32_t)buf[p + 3u] << 24;
            ok = s2 == pr_sum(buf + m, p - m);
        }
        if (!ok)
            for (k = 0; k < PR_USER; k++)
                pr.mn[k] = 0;
        if (ok && pr_mel_v1) {                 /* the first layout: into the current one (written so at the next save) */
            for (k = 0; k < PR_USER; k++)
                for (j = 0; j < pr.mn[k]; j++) {
                    ph_note_t e;
                    pr_unpack(pr.mw[k][j], &e);
                    pr_mel_v1 = 0;
                    pr.mw[k][j] = pr_pack(&e);
                    pr_mel_v1 = 1;
                }
        }
        pr_mel_v1 = 0;
    }
    for (k = 0; k < PR_SLOTS; k++) {
        const uint8_t *v = buf + 12u + k * np * 2u;
        for (i = 0; i < P_COUNT; i++) {
            int32_t x = i < np ? (int16_t)(v[2u * i] | v[2u * i + 1u] << 8) : NY_P[i].def;
            pr.v[k][i] = (int16_t)(x < NY_P[i].min ? NY_P[i].min : x > NY_P[i].max ? NY_P[i].max : x);
        }
    }
    return 1;
}

static void pr_boot(void)
{
    uint32_t sa = 0, sb = 0, a, b;
    pr.magic = PR_MAGIC;
    pr.np = P_COUNT;
    if (!flash_ok)
        return;
    a = pr_load_from(PR_SECT_A, &sa);
    b = pr_load_from(PR_SECT_B, &sb);
    if (a && b) {                              /* both good: the newer one */
        if ((int32_t)(sb - sa) > 0)
            b = pr_load_from(PR_SECT_B, &sb), a = 0;
        else
            a = pr_load_from(PR_SECT_A, &sa), b = 0;
    }
    pr.seq = a ? sa : b ? sb : 0u;
    pr_sector = a ? PR_SECT_A : b ? PR_SECT_B : 0u;
}

/* the current sound into slot k (a user preset 0..9, a scene 10..12): 0 = done */
static int pr_save(uint32_t k)
{
    uint32_t i, took, f, off = pr_sector == PR_SECT_A ? PR_SECT_B : PR_SECT_A;
    int rc;
    if (!flash_ok || k >= PR_SLOTS)
        return -1;
    for (i = 0; i < P_COUNT; i++)
        pr.v[k][i] = ny.p[i];
    if (k < PR_USER) {                         /* a user preset keeps the music box's idea too */
        pr.mn[k] = ny_phr.n > PH_MAXN ? PH_MAXN : ny_phr.n;
        for (i = 0; i < pr.mn[k]; i++)
            pr.mw[k][i] = pr_pack(&ny_phr.e[i]);
    }
    pr.used |= (uint16_t)(1u << k);
    pr.seq++;
    pr.np = P_COUNT;
    {                                          /* the record, byte by byte: the sum right after the values */
        static uint8_t out[12u + PR_SLOTS * P_COUNT * 2u + 4u + PR_MEL_MAX] __attribute__((aligned(4)));
        pr_mel_fit();
        uint32_t n = 0, j, sum;
        for (j = 0; j < 4u; j++) out[n++] = (uint8_t)(pr.magic >> (8u * j));
        for (j = 0; j < 4u; j++) out[n++] = (uint8_t)(pr.seq >> (8u * j));
        out[n++] = (uint8_t)pr.np; out[n++] = (uint8_t)(pr.np >> 8);
        out[n++] = (uint8_t)pr.used; out[n++] = (uint8_t)(pr.used >> 8);
        for (j = 0; j < PR_SLOTS; j++)
            for (i = 0; i < P_COUNT; i++) {
                out[n++] = (uint8_t)pr.v[j][i];
                out[n++] = (uint8_t)((uint16_t)pr.v[j][i] >> 8);
            }
        sum = pr_sum(out, n);
        for (j = 0; j < 4u; j++) out[n++] = (uint8_t)(sum >> (8u * j));
        {                                      /* the ideas */
            uint32_t m = n, q;
            out[n++] = 'N';
            out[n++] = '2';
            for (j = 0; j < PR_USER; j++) {
                out[n++] = pr.mn[j];
                for (i = 0; i < pr.mn[j]; i++)
                    for (q = 0; q < 4u; q++)
                        out[n++] = (uint8_t)(pr.mw[j][i] >> (8u * q));
            }
            sum = pr_sum(out + m, n - m);
            for (j = 0; j < 4u; j++) out[n++] = (uint8_t)(sum >> (8u * j));
        }
        audio_quiet();                         /* the erase stops everything for ~20 ms: faded out first */
        f = irq_save();
        audio_silence();
        FL_IRQ_OFF_HOOK();
        rc = FL_FAR(fl_erase4k_ram)(off, &took);
        irq_restore(f);
        if (!rc)
            rc = fl_write(off, out, n);
        audio_resume();
    }
    if (!rc)
        pr_sector = off;
    return rc;
}
static uint32_t pr_used(uint32_t k) { return (pr.used >> k) & 1u; }
/* a user preset chosen: its music box idea becomes the one playing (none kept with it: the one playing stays). The
 * audio reads the idea at each pass: swapped with the interrupts held off for the copy. */
static void pr_melody_recall(uint32_t k)
{
    ph_note_t e[PH_MAXN];
    uint32_t i, n, f;
    if (k >= PR_USER || !pr_used(k) || !pr.mn[k])
        return;
    n = pr.mn[k];
    for (i = 0; i < n; i++)
        pr_unpack(pr.mw[k][i], &e[i]);
    f = irq_save();
    for (i = 0; i < n; i++)
        ny_phr.e[i] = e[i];
    ny_phr.n = (uint8_t)n;
    irq_restore(f);
    ny_phr_changed = 1;                        /* (and kept as the one playing over a power-off) */
}
static const int16_t *pr_slot(uint32_t k) { return pr.v[k]; }

/* SAVE held at power-on, confirmed: the user presets, the scenes and the kept sound erased (the boot log stays);
 * NYMA goes on as on its very first start: the defaults and preset 1. 0 = done */
static int store_erase_all(void)
{
    static const uint32_t S[3] = {PR_SECT_A, PR_SECT_B, ST_SECT};
    uint32_t i, took, f;
    int rc = 0;
    if (!flash_ok)
        return -1;
    for (i = 0; i < 3u; i++) {
        fm1_wdt_feed();
        f = irq_save();
        audio_silence();
        FL_IRQ_OFF_HOOK();
        rc |= FL_FAR(fl_erase4k_ram)(S[i], &took);
        irq_restore(f);
    }
    pr.used = 0;
    pr_sector = 0;
    st_at = 0;
    st_dirty = 0;
    ny_phr.n = 0;                              /* (the tape too) */
    ny_phr_changed = 0;
    for (i = 0; i < P_COUNT; i++)
        ny.p[i] = NY_P[i].def;
    ny_preset_apply(0);
    return rc;
}
