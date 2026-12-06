# NYMA: the music box (2.0)

One short idea, played on the keys, becomes an endless piece over the drone. The code is
`firmware/dsp/nyma_phrase.c` (part of the sound engine: the host test plays whole compositions); the
UI only sends events and draws the music box.

## The flow

1. Choose a mood, shape the drone.
2. REC (tap): play mode. A music box fills the screen (its crank turns while a note sounds); the keys and MIDI notes
   play the mood's instrument; K1 instrument, K2 FIT, K3 BOX level, K4 DRONE level. Everything played goes into a rolling memory (48 notes).
3. REC (tap) again: the last phrase (the notes since the last pause of 12 s, at most 24) goes into the music box. The keys
   are grains again. With PLAY on the composition starts at once.
4. REC held 2 s (a bar from 0.4 s; let go early: nothing): the melody erased. REC + a knob stays a voice mute.

One slot. Recording again replaces it. Kept in flash ('NP' records in the sound sector, 0xF3000).

## The composer (once a block, while PLAY is on and a melody is in)

- The drone's harmony: root = voice 1; its notes' pitch classes; the mode (aeolian, ionian, dorian, lydian,
  mixolydian, phrygian) holding most of them; its five-note scale (minor or major pentatonic).
- FIT: slips out (< 40 ms, double presses) · an octave move to sing above the drone · onto the mode (≥ 34) or the
  pentatonic (≥ 67; then the keys in play mode snap too) · the timing pulled towards the median step (≤ 62 %), long
  hesitations shortened (≥ 50) · the last note on a chord tone, ≥ 1.2 s (≥ 50).
- VARIATION per pass: tempo 0.69 – 1.16 · a fragment (first or second half) · notes left out · octaves · loose
  timing · softer notes · passing notes in leaps · an echo of the last two notes.
- The crank (VARIATION): the pass's events come round at the crank's pace (a clock of blocks x 256, advanced by
  the crank's speed; note lengths scaled with it; pitch untouched). At 0 exactly as played; higher: each pass +-20 %
  (x VARIATION), a push and ease each turn (~1.2 s a turn, +-6 %), a slow wander (+-6 %, a new target every 1 - 2.5 s),
  slowing over the last quarter (to -12 %). Its angle turns the screen's crank.
- CHANCE: after a pass a breath (1.2 s + up to half a pass), then CHANCE % the next pass, else a silence (and again
  after it); at 0 only the first pass after PLAY / REC.
- The auto pad: at each pass the triad on the scale degree that holds most of the pass's notes (the root preferred),
  root / fifth / third + octave / octave + fifth around C3 – B3 at first, then each voice to the nearest tone of the
  next chord (a 40 ms dip, a 0.25 s return: no glide); steady pitch; a second chord at the middle of passes
  longer than 5 s; on in PAD CHANCE % of the passes and of the box's rests (it plays on its own: through a rest on the
  last chord); swell 0.4 – 14 s.

## Sound

- Instruments: 2-operator FM (ratio, index from strike to hold, ADSR, breath, vibrato, octave), 3 voices.
- Pads: 2 oscillators a voice (waves, detune, octave), 2-pole low-pass, chorus wobble; 4 voices panned.
- The melody and the pad go into the mix before the effects, like the drone.
- MASTER TAPE (optional, after the effects, before the final soft clip), stereo, on the whole mix: through a
  1024-sample delay WOBBLE (a 2.5 - 4 Hz random waver, smoothed twice, over a ~3 s drift, and flutter at 6.7 Hz),
  WEAR (failures: a ~50 cent sag above 30; dropouts above 15), saturation that keeps the level, AGE (a 2-pole
  low-pass from ~16 kHz to ~900 Hz, a ~120 Hz head bump, a 40 Hz high-pass, hiss through the tone); at half level on
  the tape; REC LEVEL x2 + WEAR drive the saturation; a gentler head bump; crossfaded in and out
  (~45 ms); all four at 0: bypassed.
- Levels: every instrument and pad normalised (gain fields), then each mood's melody ~2 dB and pad ~6 dB under its
  drone through its effects (NY_KITG). MIX scales DRONE (the four voices), BOX, PAD, NOISE.
- Cost on the AC79 (emulator): ~36 % CPU with drone, melody, pad and the master tape on; no late audio.
