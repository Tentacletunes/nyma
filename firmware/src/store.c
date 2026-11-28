/* NYMA sound memory: the sound as you left it comes back after a power-off.
 *
 * Records of 128 bytes appended to one 4 KiB flash sector (0xF3000, in felucca-bsp's FL_XDATA1, the firmware's own
 * data); the last valid one wins. A record: 'N' 'Y' np 01, np values (int16, by parameter index), zeros, a 16-bit
 * checksum in its last two bytes. Parameters are only ever appended (nyma_params.h), so an older record loads with
 * the new ones at their defaults.
 * An erase stops the audio for ~20 ms: it is done at start-up (before the audio runs) when the sector is nearly full or
 * holds someone else's data, and otherwise only while the drone is silent. Written 3 s after the last change.
 * Bytes 0xE00.. of the sector stay erased (the update loader looks at 0xF00..). */
#define ST_SECT 0x000F3000u
#define ST_END 0xE00u
#define ST_REC 128u
#define ST_NP_MAX ((ST_REC - 6u) / 2u)
#if P_COUNT > 61
#error "the sound record holds 61 parameters: make ST_REC bigger"
#endif

static uint32_t st_at;                         /* where the next record goes; ST_END: erase first */
static uint8_t st_dirty;
static uint32_t st_due;

static uint32_t st_sum(const uint8_t *r)
{
    uint32_t s = 0x811Cu, i;
    for (i = 0; i < ST_REC - 2u; i++)
        s = ((s ^ r[i]) * 0x1A7u + (s >> 11)) & 0xFFFFu;
    return s;
}

static int st_valid(const uint8_t *r)
{
    return r[0] == 'N' && r[1] == 'Y' && r[2] >= 1u && r[2] <= ST_NP_MAX && r[3] == 1u &&
           st_sum(r) == ((uint32_t)r[ST_REC - 2u] | (uint32_t)r[ST_REC - 1u] << 8);
}

static void st_load(const uint8_t *r)
{
    uint32_t i, np = r[2];
    for (i = 0; i < P_COUNT && i < np; i++) {
        int32_t v = (int16_t)(r[4u + 2u * i] | r[5u + 2u * i] << 8);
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
    r[3] = 1u;
    for (i = 0; i < P_COUNT; i++) {
        r[4u + 2u * i] = (uint8_t)ny.p[i];
        r[5u + 2u * i] = (uint8_t)((uint16_t)ny.p[i] >> 8);
    }
    s = st_sum(r);
    r[ST_REC - 2u] = (uint8_t)s;
    r[ST_REC - 1u] = (uint8_t)(s >> 8);
    if (fl_write(ST_SECT + st_at, r, ST_REC))
        return -1;
    st_at += ST_REC;
    return 0;
}

static void st_erase(void)
{
    uint32_t took, f = irq_save();
    audio_silence();
    FL_FAR(fl_erase4k_ram)(ST_SECT, &took);
    irq_restore(f);
    st_at = 0;
}

/* at start-up, before the audio: the last sound kept (else the defaults stay) */
static uint32_t store_boot(void)                /* 1: a sound was kept */
{
    static uint8_t buf[256];
    uint32_t o, i, f, found = 0, foreign = 0;
    st_at = ST_END;
    if (!flash_ok)
        return 0;
    for (o = 0; o < ST_END && st_at == ST_END && !foreign; o += 256u) {
        f = irq_save();
        FL_FAR(fl_read_ram)(ST_SECT + o, buf, 256);
        irq_restore(f);
        for (i = 0; i < 256u; i += ST_REC) {
            if (buf[i] == 0xFFu) {                 /* the end of the records */
                st_at = o + i;
                break;
            }
            if (!st_valid(buf + i)) {              /* not ours (or broken): start the sector again */
                foreign = 1;
                break;
            }
            st_load(buf + i);
            found = 1;
        }
    }
    if (foreign || st_at + 4u * ST_REC > ST_END) {   /* (nearly) full or not ours: erase now, while it is quiet */
        st_erase();
        if (found)
            st_write();
    }
    return found;
}

static void store_mark(void)
{
    st_dirty = 1;
    st_due = fm1_ms + 3000u;
}

static void store_service(void)                /* main loop */
{
    if (!st_dirty || (int32_t)(fm1_ms - st_due) < 0 || !flash_ok)
        return;
    if (st_at + ST_REC > ST_END) {             /* full: erase only while nothing sounds (no click in a drone) */
        if (ny.drone || st.amp)
            return;
        st_erase();
    }
    st_dirty = 0;
    st_write();
}
