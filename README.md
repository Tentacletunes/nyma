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

<p align="center"><img src="docs/screens.png" width="100%" alt="NYMA 2.0 screens: COSMIC DUST with the ALGORITHM box, recording an idea (REC), the music box playing, the instrument TINES, the mixer, the reverb"></p>

## About

**Version 2.3: USB audio.** Record NYMA straight into a computer over the USB cable: it shows up as an audio input,
no driver needed.

**Version 2.2: texture blooms.** On the TEXTURE page the keys now weave the texture itself into rhythm: each
step catches a drop, a crackle or a chime and turns it into a swelling, fluttering tone, a ring tuned to the drone or
a reversed rise, 27 patterns on a steady clock. The mixer gets an FX SEND per channel (hold FX, turn K1-K4).

**Version 2.1: textures.** Around the drone, a new layer of little random sounds that feel real: wind chimes,
bells, glass, water drops, rain, a fire, an old record, bamboo, creaking wood, a bird; the pitched ones tuned to the
drone, OCTAVE plays them slower or faster like a sample, and each has its own living picture.

**An ambient machine.** Press **REC**, play a few notes, any notes, press **REC** again. NYMA keeps your
idea in a hand-cranked **music box** and turns it into an endless piece: it fits the notes to the drone, plays them
on one of the mood's three instruments, a little different every time (the hand on the crank a little uneven too),
with silences, and an **auto pad** plays the melody's chords, coming and going on its own. A touch of **MASTER TAPE**
records everything onto a cassette at the very end. Drone + pad + melody + noise: a composition, from a few seconds
of playing.

**The drone.** Four free-running drone voices (level, tone, free pitch, seven waves, sub-octave, detune, cross FM
in a ring) and a noise source (white, pink, brown, wind, crackle, digital). **PLAY** starts and stops the whole
drone, fading in and out. The keys do not play notes: each of the 27 is a **granular layer** of the drone that
fades in while you hold it (or latch it). A big modulated **reverb** (with FREEZE and SHIMMER), a modulated
**delay** and six **drives**, in any order. Three **LFOs** with 22 targets, **CHORDS** from plain to dissonant,
**TRANSPOSE**, just-intonation **TUNING**, a **DRONE SWELL** that opens the drone's tone with PLAY.

**20 mood presets**, each with its own animated scene that breathes with the sound, **BLANK** to start from zero, 10 user presets, **MORPH**
between sounds, three **scenes** to glide between, and **AUTO**: an endless player that wanders through the presets
by itself. The sound is kept over a power-off. MIDI in and out over USB and the TRS jack, clock sync. **USB audio**: record NYMA straight into a computer over the cable.

## Controls

Five buttons, each does what it says (press it again for its next page; the screen names the section and the page,
e.g. "AUTO PAD · MUSIC BOX 10/12"). Every page has four values on **K1–K4**; turning one shows it full screen, with a line saying what it does and,
for the music box, the auto pad, the mix and the effects, a picture of it (how FIT tidies the notes, three passes
of VARIATION, how often CHANCE plays, the reverb's tail, the echoes ...).

| Button | Pages |
|---|---|
| **HOME** (held: straight to MUSIC BOX) | the drone: LEVEL · TONE · PITCH · WAVE · SUB · DETUNE · CROSS FM · then NOISE and TEXTURE (each its own section and picture) · the music box: MUSIC BOX · AUTO PAD (their own pages: the box and the notes it is playing, the pad's voices; with nothing recorded they say how) · the mixer: MIX (faders) · MASTER TAPE (the cassette) |
| **FX** | REVERB · DELAY · DRIVE · FX CHAIN · GRAINS (each drawn as what it does: the reverb's tail, the echoes, the wave through the drive, the chain, the grains' shape) |
| **LFO** | LFO 1 · LFO 2 · LFO 3 (they move the drone, and the effects' mixes; the screen says DRONE) |
| **ENV** | DRONE SWELL (the drone's swell, fade in, fade out) |
| **EDIT** | SETUP · AUTO |

| Control | Does |
|---|---|
| K1–K4 | the page's four values |
| ALGORITHM | the voice pages (LEVEL, TONE ...): all four voices at once (WAVE: all to one wave) · PITCH: **CHORD** · MUSIC BOX: its level (with the pad) · AUTO PAD: the pad's level · TEXTURE: octave · REVERB: **SHIMMER** (a box at the screen's lower left, next to the knob, shows it) |
| SELECT knob | turn through all the pages |
| PRESETS | the 20 moods, BLANK, then your user presets (they glide in over MORPH TIME) |
| MASTER | output level |
| **PLAY** | the drone on / off (breathing while stopped) |
| **SAVE** | a user preset (the sound and the music box's idea): K1 picks USER 1–10, SAVE again stores, any other button cancels |
| **SEL · ARP · SEQ** | scenes A · B · C: tap to recall (it morphs) · hold 1 s to store the sound (a bar fills; let go early and nothing happens) |
| **OCT− / OCT+** | transpose a semitone (both: back to 0) |
| **REC** | tap: play mode, the keys play the mood's instrument (a music box on the screen) · tap again: the last phrase goes into the music box · hold 2 s: erase it |
| **REC** + K1–K4 | mute (turn left) / unmute (right) a voice |
| **GLO** | tap: CLEAN (the mood animation alone, full screen, on any page) · hold 1 s: AUTO on / off |
| Keys | 27 granular layers (HOLD or LATCH on the GRAINS page; in HOLD a double tap keeps a layer on, a tap lets it go) · on the TEXTURE page: the texture's grains, one pattern at a time (the same key again: off) |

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
| NOISE | type | motion (gusts) | tone | level |
| TEXTURE | type (CHIMES, BELLS, GLASS, DROPS, RAIN, FIRE, VINYL, BAMBOO, CREAKS, CHIRPS) | density | tone (the register; chimes, bells, glass, drops, chirps follow the drone's scale) | level · ALGORITHM: octave (−2 … +1, like a sample: slower and lower, faster and higher) |
| DRONE SWELL | time | depth (the drone starts dark and opens over TIME) | drone fade in (PLAY) | drone fade out |
| LFO 1–3 | rate (0.02 – 20 Hz) | depth | wave | target |
| MUSIC BOX | instrument (the mood's 1 / 2 / 3; BLANK: any of all 10) | fit | variation (also the crank) | chance |
| AUTO PAD | off / the mood's pad 1 / 2 / 3 (BLANK: any of all 8) | swell (how slowly it comes and goes) | tone | chance |
| REVERB | size (0.8 s … 60 s, FREEZE) | mod | tone | mix |
| DELAY | time (20 ms … 1.4 s) | feedback | mod (wow, flutter) | mix |
| DRIVE | type (soft, hard, fold, fuzz, crush, decimate) | drive | tone | mix |
| FX CHAIN | order (any of 6) | mix of the 1st | 2nd | 3rd effect |
| GRAINS | keys: HOLD / LATCH | fade in | fade out | level |
| MIX | drone | noise | texture | box (the music box and the pad) · FX held: their FX SENDs |
| MASTER TAPE | rec level | wobble | age | wear (all 0: off) |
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

**The music box, step by step**

1. Choose a mood (PRESETS) and shape the drone.
2. Press **REC**: a music box fills the screen and the keys play the mood's instrument. K1 picks one of its three
   instruments (K2 FIT, K3 the music box's level, K4 the drone's). Play freely, as long as you like: nothing is fixed yet.
3. Press **REC** again: NYMA takes the last phrase you played (the notes since your last pause of 12 s, up to 24)
   and the keys are grains again. With PLAY on it starts at once; a little music box in the top bar shows a melody is
   in, its crank turning while it plays.
4. Hold **REC** 2 s to erase the melody. Recording again replaces it. It is kept over a power-off.

What NYMA does with it:

- **FIT** tidies the idea: slips out (very short notes, double presses), into a good register above the drone, onto
  the drone's scale (from 34 %; from 67 % a five-note scale, and the keys themselves can't play a wrong note), the
  timing evened out (never onto a grid), the last note on a chord tone, held. At 0 your notes stay as played.
- **VARIATION**: each pass its own version: notes left out, octaves, passing notes, only a half, an echo of the end,
  a little faster or slower, loose timing. It is also the hand on the crank: at 0 the box turns exactly as you played;
  higher, each pass is cranked a little faster or slower, the pace pushes and eases with each turn, wanders, and slows
  towards the end of the pass. Like a real music box, only the tempo changes, never the pitch. From 70 % more and
  more notes are its own (random, on the drone's scale with FIT, your rhythm kept): at 100 the box plays its own
  melody. The screen shows it from THE SAME to RANDOM.
- **CHANCE**: after each pass a breath, then the next pass, or a silence for a while: about CHANCE passes in 100
  play. At 0 the box plays once after PLAY or REC and then rests; at 100 every pass.
- While you play (REC), the notes run under the music box and the ones REC will keep are lit: the notes since your
  last pause of 12 s. SNAP ON in the corner: FIT is 67 % or more and the keys can't play a wrong note.
- A **user preset** keeps the music box's idea with its sound: choosing it brings both back (one saved without an idea
  leaves the one playing). The 20 moods and BLANK, and the scenes, share the idea that is playing: going from a user
  preset back to a mood keeps that preset's idea playing.
- In BLANK the instrument and the auto pad can be any of all of them (10 instruments, 8 pads).
- MASTER TAPE and TEXTURE stay as you set them when you change presets (the moods, AUTO, a program change); a user
  preset saved with them on brings its own; BLANK clears them (no effects, no tape, no texture). On a first start the tape is ARCTIC SPRING's touch; 0 for the clean
  sound.
- When the drone changes (a preset, a chord, AUTO), the next pass fits the new harmony.
- **AUTO PAD**: four voices on the chord the melody suggests (from the drone's scale); at a new chord each voice
  moves to the nearest note of it, with a soft dip (no gliding), steady; one chord a pass, two for long ones. CHANCE: how often it plays, on its own (0: never, 100: always, under the
  melody and through its rests too); SWELL: how slowly it comes and goes (0.4 – 14 s); TONE.
- The melody and the pad play through the global effects (reverb, delay, drive), like the drone.
- **TEXTURE** (HOME, after NOISE): a layer of little random sounds around the drone, while it plays: wind chimes,
  bells, glass, water drops, rain, a fire crackling, vinyl crackle, bamboo, creaking wood, far-away birds. The chimes,
  bells, glass and drops are tuned to the drone (its chord's scale); the rest stay noise. LEVEL (0: off, the
  default), DENSITY (how many, the chimes come in gusts of wind), TONE (lower or higher); ALGORITHM: OCTAVE, like a
  sample played slower or faster: one down is half speed (lower, slower, longer), two down a quarter, one up double. Through the effects, not
  into the keys' grains. Its page shows each sound as it rings. It stays as you set it when you change presets (a user
  preset saved with a texture brings its own).
- **TEXTURE GRAINS**: on the TEXTURE page the keys pick the texture's own grains, on a steady 100 BPM clock: each
  step catches the loudest moment of the texture and weaves it, again and again in overlapping micro-grains, into a
  bloom that swells and fades, a ring at a note of the drone's scale, a reversed swell or a steady cloud (F3 → G5):
  deep bloom, tide, backwash, weave low, bloom low, knock, bloom, breath, reverse, weave, pulse, gallop, triplets,
  swing, broken, stutter, roll, ring, ratchet, ping pong, oct bounce, fifths, arp up, arp down, halo, scatter,
  spark. One at a time: a key turns its pattern on (and the one before
  off), the same key again turns them off. The box beside ALGORITHM shows the pattern and its bar, and the key's
  light blinks with the steps. They follow the texture's LEVEL and FX SEND, and stay with the texture over preset
  changes.
- **MIX**: four channels, in HOME's order: the drone's four voices, the noise, the texture, BOX (the music box
  and the auto pad together; the pad's own level, within it, on AUTO PAD's ALGORITHM). Its page is a mixer, a fader for each with its
  icon (lit while that part sounds); a level turned anywhere shows the same mixer, small, that channel lit. Under
  each channel its **FX SEND**, a small arc: how much of it goes through the effects (100 %, the default: all; 0: dry).
  Hold **FX** on MIX and turn K1-K4 to set them; a tap on FX still goes to the FX pages.
- **MASTER TAPE** (FX), an extra: everything (drone, grains, melody, pad, effects) onto a cassette at the very end;
  its page shows the cassette, turning when it is on, and a little one sits in the top bar. REC LEVEL: how hard it hits the tape (warm saturation, the level stays the same), WOBBLE, AGE, WEAR (dropouts
  and failures). All four at 0 (the default): off, nothing changes.
- Each mood has its own **kit**: three instruments (from e-piano, kalimba, glass, bell, marimba, flute, soft lead,
  tines, harp, choir) and three pads (warm, glass, air, strings, dark, choir, hollow, shimmer), made to fit it.
- In play mode MIDI notes play the instrument too.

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
| CC 48–51 | DRONE SWELL time, depth, fade in, fade out |
| CC 14 · 80–83 · 9 | transpose · voice mutes 1–4 · grains level |
| CC 12 · 13 · 15 | GRAINS fade in · fade out · HOLD / LATCH |
| CC 91–94 · 95–98 | MUSIC BOX instrument, fit, variation, chance · AUTO PAD pad, chance, swell, tone |
| CC 36–39 | MIX drone, box, the pad (within box), texture |
| CC 33 · 34–35 · 79 · 3 | TEXTURE type · density, tone · octave · TEXTURE GRAINS (0: off, then the 27 patterns) |
| CC 65–68 | FX SEND drone, noise, texture, box |
| CC 115–118 | MASTER TAPE rec level, wobble, age, wear |
| CC 114 · 119 | REC: a tap (play mode / done) · erase the music box (on a rise through 64: a button or a pedal) |
| CC 120, 123 | all off |

With **CC OUT** on (SETUP), turning a knob sends the same CC over USB (channel 1): record automation in a DAW.

## USB audio

Connect the FM-1 to a computer with a USB cable: next to its MIDI port it shows up as an audio input, **NYMA FM-1**
(class compliant: no driver on macOS, Windows, Linux or iPad). Pick it as the input in your DAW or recorder: 16-bit
stereo, 44.1 or 48 kHz (the computer chooses; 48 kHz is resampled in the FM-1). It carries exactly what the FM-1 plays,
after MASTER (the knob sets the recording level too; the loudest it gets is about -6 dBFS, room to spare).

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
