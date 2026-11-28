# NYMA: specification (v0.1)

> The original v0.1 design document. The current behaviour is described in README.md and CHANGELOG.md.

A four-voice drone synthesizer firmware for the M-VAVE FM-1, inspired by the Crows Electromusic OVUM. It is built on the
ABYSS base (boot, guard, boot log, update mode, packaging); only the instrument is new.

- Name: **NYMA**. USB port: `NYMA FM-1`. Identity: **FM-1_1350** (the short form `FM-1_135` for M-UPGRADE). It is not used
  by any firmware in the hub's catalog (checked 2026-11-28).
- Author: Tentacle. Licence GPL-3.0 (felucca-bsp files keep MPL-2.0, the font keeps OFL).

## Playing

- **No notes.** The keys do not play: four voices drone at the pitches set on the PITCH page.
- **PLAY** starts and stops all four voices and the noise together (fades in over 0.5 s and out over 1.5 s). The
  oscillators run on in silence, like an analog drone.
- MASTER pot: the output level.

## Pages (HOME steps through them, SELECT turns through them)

| Page  | K1      | K2      | K3      | K4      | ALGORITHM (ALL)            |
|-------|---------|---------|---------|---------|----------------------------|
| LEVEL | voice 1 | voice 2 | voice 3 | voice 4 | all four levels together   |
| TONE  | voice 1 | voice 2 | voice 3 | voice 4 | all four tones together    |
| PITCH | voice 1 | voice 2 | voice 3 | voice 4 | transposes all four        |
| WAVE  | voice 1 | voice 2 | voice 3 | voice 4 | sets all four to one wave  |
| NOISE | type    | level   | tone    | motion  | (nothing)                  |

- **LEVEL** 0-100 % (an audio taper).
- **TONE**: a 2-pole low-pass per voice with a little resonance, 40 Hz-16 kHz.
- **PITCH**: free, not quantised, C1 (32.7 Hz) to C7 (2093 Hz), in steps of 1/32 semitone (about 3 cents). Turned
  slowly a click is about 3 cents, turned fast it jumps by semitones. The screen shows the frequency large and the
  nearest note with its cents.
- **WAVE**: sine, triangle, saw, square, pulse (25 %), narrow (12.5 %), fold (a folded triangle).
- **NOISE**: type white, pink, brown, wind (a narrow resonant band, TONE is its centre), crackle, digital (a sampled
  shift register, TONE is its clock); level; tone (a low-pass, or the band / clock); motion (a slow random wander
  of the noise's level and tone: gusts).
- GLO: performance mode (the last touched value, huge).

## Memory

The sound (all 20 values) is kept over a power-off: written to flash 3 s after the last change (records appended to
sector 0xF3000). The drone always starts stopped.

## MIDI (USB and TRS, any channel)

Notes do nothing. CC 16-19 = the shown page's K1-K4; CC 20-23 LEVEL 1-4, 24-27 TONE 1-4, 28-31 PITCH 1-4, 102-105
WAVE 1-4, 106-109 NOISE type, level, tone, motion. START / CONTINUE starts the drone; STOP and CC 120 / 123 stop it.

## Later (not in v0.1)

- Effects (e.g. reverb, delay, drive) on their own pages; the parameter list is append-only so saved sounds keep loading.
- Instant effects on the keys (hold a key: a momentary effect). The keys, OCT-/OCT+, FX, ENV, LFO, EDIT, SAVE, SEL,
  ARP, SEQ and REC are left free for these.
- Presets (the PRESETS knob is free).

## Kept from ABYSS, unchanged

Start-up order, watchdog 4 s, the 150 ms settle delay, the boot guard (3 failed starts → update mode), the boot log
(0xF2000; REC held at power-on shows it), OCT- + OCT+ at power-on → 3 s countdown → update mode, the update loader,
both flash chips (856014, B36014), the identity handshake without `OTA_FLASH_ID`.
