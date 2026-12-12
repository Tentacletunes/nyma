# Changelog

## 2.3

- USB audio: the FM-1 shows up on a computer as an audio input (NYMA FM-1, class compliant, no driver): record NYMA
  straight into a DAW over the cable, 16-bit stereo, 44.1 or 48 kHz (resampled in the FM-1), after MASTER. MIDI and
  the installer work as before, on the same cable. (The FM-1 shows itself as plain audio + MIDI, audio first, so
  macOS 13-15 take the audio too; the serial console of the earlier versions is off.)

## 2.2.3

- LEVEL: ALGORITHM moves all four voices' levels together again, as before 2.1 (and as on the other voice pages).
  The drone's own level (its fader) stays on MIX (K1) and on MIDI CC 36.

## 2.2.2

- TEXTURE GRAINS: a second press on the same key turns them off again, on every key (the message it shows was too
  long for its buffer and could undo the press).

## 2.2.1

- MIDI CCs (in, and out with CC OUT) for what 2.2 added and the GRAINS page: CC 3 TEXTURE GRAINS (0: off, then the
  27 patterns over the range), CC 12 · 13 GRAINS fade in · fade out, CC 15 GRAINS HOLD / LATCH, CC 65–68 FX SEND
  drone, noise, texture, box. (CC 64, the sustain pedal, does nothing.)

## 2.2

- FX SEND on the mixer: under each channel a small arc, 0 to 100 %, how much of it goes through the effects (the
  rest past them, dry). On MIX, hold FX and turn K1-K4 (the bottom bar shows the sends while FX is held); a tap on FX
  still goes to the FX pages. 100 % (the default) sounds exactly as before. The grains go with the drone, the pad with
  the music box. Kept over preset changes like TEXTURE and MASTER TAPE (a user preset saved with them brings its own;
  BLANK: all 100).
- TEXTURE GRAINS: on the TEXTURE page the keys pick rhythmic grains made of the texture alone (the keys' usual grains
  are the drone's), woven like granular "weaving" of field recordings: each step catches the loudest moment of the
  texture and plays it again and again in overlapping micro-grains, so a drop or a click becomes a tone that swells
  and fades (a BLOOM), rings at a note of the drone's scale (KNOCK, RING, RATCHET), rises reversed (REVERSE,
  BACKWASH) or weaves into a steady cloud (WEAVE, HALO). 27 patterns on a steady 100 BPM clock, low and slow to high
  and loose: DEEP BLOOM, TIDE, BACKWASH, WEAVE LOW, BLOOM LOW, KNOCK, BLOOM, BREATH, REVERSE, WEAVE, PULSE, GALLOP,
  TRIPLETS, SWING, BROKEN, STUTTER, ROLL, RING, RATCHET, PING PONG, OCT BOUNCE, FIFTHS, ARP UP, ARP DOWN, HALO,
  SCATTER, SPARK. One at a time: a key turns its pattern on (the one before off), the same key again turns the grains
  off. Its box beside ALGORITHM shows the pattern and its bar; its key's light blinks with the steps. The grains go
  with the texture (its LEVEL, its FX SEND) and mostly take its place; kept over preset changes with the texture.
- REC (the music box's play mode): the keys light up as you play them, instead of showing the grain layers.
- TEXTURE DROPS without the pops and clicks: the splash after a drop was a hard digital click (loud, as DROPS is
  boosted the most); now a faint short hiss, and on one drop in three. Every texture's sounds also end more softly:
  the last trace of a ring fades instead of stopping, and a sound cut short for a new one fades smoothly.

## 2.1

- TEXTURE (HOME, after NOISE): a new layer of little random sounds for the drone: CHIMES, BELLS, GLASS, DROPS, RAIN,
  FIRE, VINYL, BAMBOO, CREAKS, CHIRPS. Chimes, bells, glass and drops are tuned to the drone's scale. LEVEL (0: off),
  DENSITY, TONE. Only while the drone plays; through the effects. Its page shows the sounds as they ring.
- FIRE, RAIN and VINYL made to sound like the real thing (matched against recordings): a fire's roar that laps
  and swells, its hiss and crackles; rain as countless drops, near and far; an old record's dust that comes round
  with each turn (33 1/3), its rumble and hiss.
- DROPS, CHIRPS and CREAKS too: drips that bend up and die in ~30 ms, in little clusters (a splash now and then);
  a small bird singing phrases that rise to its note and flutter; wood that sticks and slips 70 .. 340 times a
  second, wandering, for seconds.
- Its ALGORITHM: OCTAVE, like a sample played slower or faster (the pitch, the rhythm, the rings): -2, -1, 0, +1.
- A new mood shows full screen from any page: its animation, its name, its place in the list (no bars, no ALGORITHM
  box); turning a knob ends it.
- TEXTURE and MASTER TAPE stay as you set them when you change presets (the moods, AUTO, MIDI program change); a
  user preset saved with them on brings its own; BLANK clears them, a start from zero. (The tape starts as ARCTIC SPRING's touch on a first start.)
- The button lights no longer blink when the sound is kept (3 s after a change): the record goes to the flash in
  small pieces, one every 50 ms (each write stops the LED scan for a moment; eight in a row read as a blink).
- No clicks: OCTAVE fades out and in (~6 ms) as it changes speed; a voice taken for a new sound while still ringing
  fades out instead of stopping; a texture's sounds keep their loudness when the type changes; strikes start from zero.
- The same knob for the same job: TONE on K3 and the level / mix on K4 wherever a page has them (NOISE: type, motion,
  tone, level; TEXTURE: type, density, tone, level; REVERB: size, mod, tone, mix; GRAINS: keys, in, out, level).
- MIX, four channels in HOME's order: DRONE, NOISE, TEXTURE, BOX (the music box and the pad together, at 70 % as before).
- A level turned anywhere shows the mixer small, its channel lit. ALGORITHM is a level where you are: on LEVEL the
  drone's, on MUSIC BOX its channel's, on AUTO PAD the pad's (within it). The MUSIC BOX and AUTO PAD pages made room.
- TEXTURE's page: a scene for each type, moved by what it plays: chimes and bamboo swinging and lit when struck,
  bells ringing, ice glinting, ripples where drops land, rain falling, flames and embers, the record turning with its
  dust coming round to the needle, a beam bending as it creaks, a bird singing.
- NOISE is its own section (not the drone's), with its own picture: grain, a slow wave, wind streams, sparks, blocks.
- MIDI: CC 33 texture type, 34 density, 35 tone, 39 its level, 79 its octave.
- User presets keep it. (To make room: when all ten user presets hold long melodies, the longest keep at least 16
  of their notes.)

## 2.0.1

- Keys in HOLD: a double tap latches a layer (it stays on after you let go), a tap lets it go; the GRAINS page
  shows how many are latched. LATCH mode as before.

## 2.0

- THE MUSIC BOX. REC: the keys play the mood's instrument (a music box on the screen; K1 instrument, K2 fit, K3 the
  music box's level, K4 the drone's). REC again: the last phrase played goes into the music box; held 2 s: erased.
  Kept over a power-off.
- NYMA turns the idea into an endless piece: FIT (corrected onto the drone's scale, register, timing, ending),
  VARIATION (each pass different, and the hand on the crank: the tempo a little faster, slower, uneven; never the
  pitch), CHANCE (silences); refitted when the drone changes. Through the global effects, like the drone.
- An AUTO PAD that follows the melody: 4 voices on the chord it suggests, moving to the nearest notes of each new
  chord (no gliding, steady) (PAD, CHANCE, SWELL, TONE).
- MASTER TAPE (FX), optional: the whole mix onto a cassette at the end (it turns on its page): REC LEVEL (saturation,
  level kept), WOBBLE, AGE, WEAR. All 0 (the default): off.
- Each button does what it says: HOME the drone, the music box (MUSIC BOX, AUTO PAD) and the mixer (MIX, MASTER
  TAPE); FX the effects; LFO the LFOs; ENV DRONE SWELL; EDIT SETUP and AUTO. The screen names the section.
- REC shows what you play under the music box, the notes REC will keep lit (since the last pause of 12 s); SNAP ON
  when FIT makes the keys snap to the scale.
- User presets keep the music box's idea with the sound.
- VARIATION goes to RANDOM: from 70 % the box plays more and more notes of its own (your rhythm kept).
- A first-start hint over the drone (nothing recorded yet): TRY THE MUSIC BOX, 1 PRESS REC, 2 PLAY A FEW NOTES,
  3 PRESS REC AGAIN.
- A touch of MASTER TAPE on almost every mood (each to its character, barely audible: the level within 0.5 dB, the
  peaks a little rounder); more on BROKEN RADIO and DREAM MACHINE; BLANK clean.
- CHANCE in plain numbers: about CHANCE passes in 100 (music box: 0 plays once after PLAY / REC, then rests; pad: 0
  never). The pad plays on its own: PAD CHANCE 100 is always there, through the box's rests too.
- The bottom bar always names the section (PITCH --- DRONE 3/12). A small box just above it, next to the
  ALGORITHM knob, says what that knob does on the page: "< CHORD PRESET", "< SHIMMER 35%", "< ALL 4 VOICES".
- GLO's CLEAN shows the mood animation full screen on every page (the mixer, the FX, the music box pages too).
- AUTO PAD's CHANCE on K4, as on the MUSIC BOX page (PAD, SWELL, TONE, CHANCE).
- HOME held: straight to the MUSIC BOX page. MIDI CC 114: REC (play mode / done), CC 119: erase.
- BLANK: the auto pad can be any of all 8 pads too. The instrument MUSIC BOX is now TINES (a steel comb).
- MIX: DRONE, MUSIC BOX, PAD, NOISE, shown as a mixer: four faders with icons; turning one moves its fader on the mixer
  itself (lit, its name and value lit below), no full-screen value.
- The MUSIC BOX section has its own pages (the mood animation is the drone's): MUSIC BOX shows the box, its crank
  turning as it plays, and the pass playing now as notes with where the crank is; AUTO PAD its four voices as lines
  at their notes, swelling. With nothing recorded both say so, and how: REC, a few notes, REC.
- The FX pages show what each effect does in place of the mood: the reverb's tail (shimmer sparks, FREEZE), the
  echoes (a light running along them at the delay time), the wave through the drive (the real curve), the chain in its
  order with each mix, the grains' shape.
- In BLANK (and user presets made from it) INSTRUMENT picks from all 10 instruments, not a mood's 3.
- The music box's INSTRUMENT screen: its name and a picture of it (e-piano, kalimba, glass, bell, marimba, flute,
  soft lead, tines, harp, choir), three dots for which of the mood's three.
- Turning a knob explains it: a line saying what it does, and for the music box, the auto pad, the mix and the
  effects a picture (FIT tidying the notes, three passes of VARIATION, CHANCE's passes and silences, the pad's swell and tone, the reverb's tail, the echoes, the drive's wave, the grains).
- No more pops: REVERB (size, tone, mod, mix), DELAY (mix, feedback), DRIVE (mix; a new type crossfades), the MIX
  faders, the music box and pad levels and the pad's tone glide instead of jumping; a new FX CHAIN order and a new pad
  sound dip out and back in; the MASTER TAPE fills before it fades in. The sound is saved (3 s after a change) in small
  pieces between the audio's buffers, so the save no longer hiccups the output; the memory is only tidied (erased)
  when even the reverb's tail is silent.
- GRAINS LEVEL starts at 50 % (was 70).
- Each mood its kit: 3 instruments (of 10) and 3 pads (of 8), balanced against its drone.
- SWELL is now DRONE SWELL (it shapes the drone's start with PLAY, not the pad).
- New pages MIX, MUSIC BOX, AUTO PAD, MASTER TAPE; MIDI CCs 91–98, 36–38, 115–118; the REC light breathes in
  play mode, lit with a melody in.

## 1.1

- BLANK, preset 21: a start from zero. C in four octaves (C2, C3, C4, C5), plain sines at 50 %, tone open, and nothing
  else: no noise, reverb, delay, drive, shimmer, LFOs, cross FM, sub, detune or swell. Its scene is four plain lines,
  one a voice. AUTO never picks it. Program change 20; the user presets now start at 21.
- The kept sound (v3 records): a sound kept by an older NYMA on a user preset comes back as that user preset.

## 1.0.1

- The bottom bar: short names where the long ones did not fit (SQR, NARR, CRACK, DIGI, TN V1, REV, DLY T, DLY);
  full screen keeps the full names.
- Quieter noise in the presets: at most 25 %, each about as far under the voices as ARCTIC SPRING's wind.
- HAUNTED HOUSE: noise 20 %. STORM: noise 20 %, its noise LFO 25 % deep at 0.02 Hz.
- Every preset about as loud as ARCTIC SPRING to the ear (within ~2.5 dB). The deep ones (DEEP OCEAN, VOID, GLACIER,
  SUBMARINE, FOG HARBOR, VOLCANO, STORM) had their weight below hearing: voices under C2 an octave up, tones a little
  more open, subs halved, then levelled.

## 1.0

- The start: no title splash before the intro, only the intro's dark with the version and the start-up dots.
- Storing a scene or a user preset: the sound fades out and back in around the flash erase (a soft dip of
  ~50 ms) instead of a click and a pop.
- SAVE held at power-on: erase the memory (user presets, scenes, the last sound), after a second press of SAVE.
- Scenes: a tap recalls, a 1 s hold stores (a bar fills; letting go in between does nothing). Fixed: a press on
  an even millisecond stored the scene at once (and a GLO tap could switch AUTO).

- First build: four drone voices (level, tone, pitch, wave), noise (six types, tone, motion), PLAY fades all in and out.
- The sound is kept over a power-off.
- Built on the ABYSS base: boot guard, boot log, update mode (OCT- + OCT+ at power-on), identity FM-1_1350.
- CROSS FM page; effects (big modulated reverb with FREEZE and SHIMMER, modulated delay, six drives) in any order.
- 27 granular key layers (HOLD / LATCH) that fade in and out; 3 LFOs with 22 targets.
- 20 mood presets with a mood animation each (interactive with the sound), 10 user presets (SAVE), MORPH between
  sounds, scenes A / B / C (SEL ARP SEQ).
- SUB and DETUNE per voice, SWELL and PLAY fades (ENV), TRANSPOSE (OCT), TUNING free / semitones / just, voice mutes
  (REC + K1..K4), MIDI clock sync, MIDI CC in and out, SETUP page (EDIT).
- Intro animation and key light sweep at power-on; every button with a job glows.
- CHORD on ALGORITHM (PITCH page): 25 chords from plain to weird to dissonant over voice 1.
- AUTO, the endless player (EDIT > AUTO, or GLO held 1 s): random presets every few minutes, now and then a key
  layer, optionally random chords.
- More reverb in every preset; the reverb's wet level matches the dry.
