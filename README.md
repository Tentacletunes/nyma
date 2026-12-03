<p align="center"><img src="docs/fmhub.png" width="320" alt="NYMA"></p>

<h3 align="center">Four-voice drone synthesizer firmware for the M-VAVE FM-1</h3>

<p align="center">Built on <a href="https://github.com/hugelton/felucca-bsp">felucca-bsp</a> and the <a href="https://github.com/Tentacletunes/abyss">ABYSS</a> base</p>

<p align="center">
  <a href="https://tentacletunes.github.io/nyma/emu/">Play in your browser</a> ·
  <a href="docs/INSTALL.md">Install</a> ·
  <a href="https://tentacletunes.github.io/nyma/docs/cheatsheet.html">Cheat sheet</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#midi">MIDI</a> ·
  <a href="#presets">Presets</a> ·
  <a href="https://thefirmwarehub.com">The Firmware Hub</a>
</p>

<p align="center"><img src="docs/screens.png" width="100%" alt="NYMA screens: ARCTIC SPRING, choosing DEEP OCEAN, a chord, the FX chain, COSMIC DUST on the LFO page"></p>

## About

**Version 1.1.** Four free-running drone voices (level, tone, free pitch, seven waves, sub-octave, detune, cross FM
in a ring) and a noise source (white, pink, brown, wind, crackle, digital). **PLAY** starts and stops the whole
drone, fading in and out. The keys do not play notes: each of the 27 is a **granular layer** of the drone that
fades in while you hold it (or latch it). A big modulated **reverb** (with FREEZE and SHIMMER), a modulated
**delay** and six **drives**, in any order. Three **LFOs** with 22 targets, **CHORDS** from plain to dissonant,
**TRANSPOSE**, just-intonation **TUNING**, a **SWELL** that opens the tone with PLAY.

**20 mood presets**, each with its own animated scene that breathes with the sound, **BLANK** to start from zero, 10 user presets, **MORPH**
between sounds, three **scenes** to glide between, and **AUTO**: an endless player that wanders through the presets
by itself. The sound is kept over a power-off. MIDI in and out over USB and the TRS jack, clock sync.

## Controls

Five groups of pages, one button each. Every page has four values on **K1–K4**; turning one shows it full screen.

| Control | Does |
|---|---|
| **HOME** | LEVEL · TONE · PITCH · WAVE · SUB · DETUNE · CROSS FM · NOISE |
| **FX** | REVERB · DELAY · DRIVE · FX CHAIN · GRAINS |
| **LFO** | LFO 1 · LFO 2 · LFO 3 |
| **ENV** | SWELL |
| **EDIT** | SETUP · AUTO |
| K1–K4 | the page's four values |
| ALGORITHM | voice pages: all four voices at once (WAVE: all to one wave) · PITCH: **CHORD** · REVERB: **SHIMMER** |
| SELECT knob | turn through all the pages |
| PRESETS | the 20 moods, BLANK, then your user presets (they glide in over MORPH TIME) |
| MASTER | output level |
| **PLAY** | the drone on / off (breathing while stopped) |
| **SAVE** | a user preset: K1 picks USER 1–10, SAVE again stores, any other button cancels |
| **SEL · ARP · SEQ** | scenes A · B · C: tap to recall (it morphs) · hold 1 s to store the sound (a bar fills; let go early and nothing happens) |
| **OCT− / OCT+** | transpose a semitone (both: back to 0) |
| **REC** + K1–K4 | mute (turn left) / unmute (right) a voice |
| **GLO** | tap: CLEAN (the mood animation alone) · hold 1 s: AUTO on / off |
| Keys | 27 granular layers (HOLD or LATCH on the GRAINS page) |

Buttons with a job glow; the one that is on is lit. Held while switching on: **OCT− + OCT+** update mode (see Install) · **SAVE** erase the memory (user presets,
scenes, the last sound; press SAVE again to erase, any other button keeps everything) · **REC** the boot log.

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| LEVEL | voice 1 | voice 2 | voice 3 | voice 4 |
| TONE | low-pass per voice, 40 Hz – 16 kHz | | | |
| PITCH | free, C1 – C7, 1/32 semitone a slow click, semitones turned fast | | | |
| WAVE | sine · triangle · saw · square · pulse · narrow · fold | | | |
| SUB | a sine an octave below each voice | | | |
| DETUNE | a second, detuned oscillator per voice (up to 25 cents) | | | |
| CROSS FM | voice 2 → 1 | 3 → 2 | 4 → 3 | 1 → 4 |
| NOISE | type | level | tone | motion (gusts) |
| REVERB | size (0.8 s … 60 s, FREEZE) | tone | mod | mix |
| DELAY | time (20 ms … 1.4 s) | feedback | mod (wow, flutter) | mix |
| DRIVE | type (soft, hard, fold, fuzz, crush, decimate) | drive | tone | mix |
| FX CHAIN | order (any of 6) | mix of the 1st | 2nd | 3rd effect |
| GRAINS | level | fade in | fade out | keys: HOLD / LATCH |
| LFO 1–3 | rate (0.02 – 20 Hz) | depth | wave | target |
| SWELL | time | depth | PLAY fade in | PLAY fade out |
| SETUP | morph time | tuning (free, semitones, just) | MIDI clock sync | CC out |
| AUTO | on / off | time a preset (1–15 min) | key effects | random chords |

**CHORD** (ALGORITHM on PITCH): PRESET, OCTAVES, FIFTHS, POWER, MAJOR, MINOR, SUS2, SUS4, ADD9, MAJ7, MIN7, MIN9,
QUARTAL, LYDIAN, HARMONIC, PHRYGIAN, WHOLE TONE, AUGMENTED, DIMINISHED, TRITONE, BEATING, MICROTONAL, CLUSTER,
DISSONANT, ALIEN. Voice 1 is the root; turning a voice 2–4 pitch knob takes the chord as its starting point.

**LFO targets**: pitch, level or tone of all voices or one voice, cross FM, noise level, noise tone, reverb mix,
delay time, delay mix, drive. With MIDI CLOCK SYNC on and a clock coming in, LFO rates and the delay time become
note divisions.

**Keys** (F3 → G5): octave down, sub drone, deep wash, fourth down, freeze, reverse, micro chorus, stutter, swarm,
cloud, fifth, fifth + octave, shimmer, reverse octave, major, minor, sus, minor 7, ninth, tritone, octaves, high
shimmer, dust, glitch, scatter, bells, sparkle. The grains are made from the last 1.5 s of the drone and go through
the effects.

**AUTO** plays on by itself: every few minutes (AUTO TIME ±20 %) another preset at random gliding in, now and then
a key layer for 15–40 s, optionally a random chord. Turning it on starts the drone; stopping PLAY pauses it. It
stays on over a power-off.

## MIDI

USB-MIDI and TRS MIDI IN (type A), any channel.

| Message | Does |
|---|---|
| Notes F3 – G5 (53 – 79) | the keys' granular layers |
| Program change | the PRESETS list (0–19 the moods, 20 BLANK, then user presets) |
| START / CONTINUE · STOP | the drone on (START also restarts the LFOs) · off |
| Clock | MIDI CLOCK SYNC |
| CC 16–19 | the shown page's K1–K4 |
| CC 20–23 · 24–27 · 28–31 | LEVEL · TONE · PITCH, voices 1–4 |
| CC 102–105 · 40–43 · 44–47 | WAVE · SUB · DETUNE, voices 1–4 |
| CC 110–113 | CROSS FM 1–4 |
| CC 106–109 | NOISE type, level, tone, motion |
| CC 85–88 · 90 | REVERB size, tone, mod, mix · shimmer |
| CC 75–78 | DELAY time, feedback, mod, mix |
| CC 70–73 · 89 | DRIVE type, drive, tone, mix · FX CHAIN order |
| CC 52–63 | LFO 1, 2, 3: rate, depth, wave, target |
| CC 48–51 | SWELL time, depth, fade in, fade out |
| CC 14 · 80–83 · 9 | transpose · voice mutes 1–4 · grains level |
| CC 120, 123 | all off |

With **CC OUT** on (SETUP), turning a knob sends the same CC over USB (channel 1): record automation in a DAW.

## Presets

1 ARCTIC SPRING · 2 DEEP OCEAN · 3 DESERT HEAT · 4 NORTHERN LIGHTS · 5 IRON FOUNDRY · 6 MONASTERY · 7 RAIN FOREST ·
8 FOG HARBOR · 9 COSMIC DUST · 10 BROKEN RADIO · 11 GLACIER · 12 SUNRISE · 13 HAUNTED HOUSE · 14 VOLCANO ·
15 MOONLIGHT · 16 STORM · 17 TEMPLE BELLS · 18 SUBMARINE · 19 DREAM MACHINE · 20 VOID · 21 BLANK.

Each mood has its own chord, waves, noise, effects and chain, LFO movement and an animated scene. **BLANK** is a
start from zero: C in four octaves (C2–C5), plain sines at 50 %, tone open, no noise, effects, LFOs, cross FM, sub,
detune or swell; AUTO never picks it. The sound as you left
it comes back after a power-off (written 3 s after a change); user presets and scenes live in flash (two
alternating sectors, so a power cut during a save loses only that save; a save dips the sound for ~50 ms).

## Try it without hardware

<https://tentacletunes.github.io/nyma/emu/> runs the real firmware in your browser (fm1-emu by Joakim Eriksson).
Or open <https://joakimeriksson.github.io/fm1-emu/>, click **Open .fwsc…** and pick `nyma.fwsc`.

## Install / recovery

From [The Firmware Hub](https://thefirmwarehub.com) in one click, or by hand: see [docs/INSTALL.md](docs/INSTALL.md)
(installing, going back to the official firmware, recovery, the boot log).

## Build (macOS)

Needs Python 3 with Pillow, Docker Desktop (the JieLi compiler is Linux x86-64), the JieLi toolchain and three
files of the AC79 SDK (see `build_mac.sh`). Then `./build_mac.sh` makes `build/nyma.fwsc`.

Host DSP test (any C compiler): `cc -O2 -Ibuild/gen -Ifirmware/dsp host/render.c -o build/render && build/render build/wav`

## Your data and other firmwares

NYMA keeps its sound, user presets, scenes and boot log in flash 0xF0000–0xF3FFF (Felucca's area for a firmware's
own data). A firmware installed after it may use the same area, so **back up first** (the rescue tool in
`docs/INSTALL.md` saves the whole flash). If NYMA finds data that is not its own there, it starts afresh.
Reinstalling NYMA keeps its memory; to clear it, hold **SAVE** while switching on and press SAVE again.

## Licence

GPL-3.0-only (it uses Felucca's build tools and update loader). felucca-bsp files keep MPL-2.0; Inter Tight is OFL.
By Tentacle · [tentacletunes.com](https://tentacletunes.com)
