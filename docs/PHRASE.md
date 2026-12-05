# NYMA: the tape (2.0)

One short idea, played on the keys, becomes an endless piece over the drone. The code is
`firmware/dsp/nyma_phrase.c` (part of the sound engine: the host test plays whole compositions); the
UI only sends events and draws the cassette.

## The flow

1. Choose a mood, shape the drone.
2. REC (tap): play mode. A cassette fills the screen; the keys and MIDI notes play the mood's instrument; K1 instrument,
   K2 WEAR, K3 TAPE level, K4 DRONE level. Everything played goes into a rolling memory (48 notes).
3. REC (tap) again: the last phrase (the notes since the last pause of 1.5 s, at most 24) is the tape. The keys are
   grains again. With PLAY on the composition starts at once.
4. REC held 2 s (a bar from 0.4 s; let go early: nothing): the tape erased. REC + a knob stays a voice mute.

One slot. Recording again replaces it. Kept in flash ('NP' records in the sound sector, 0xF3000).

## The composer (once a block, while PLAY is on and a tape is in)

- The drone's harmony: root = voice 1; its notes' pitch classes; the mode (aeolian, ionian, dorian, lydian,
  mixolydian, phrygian) holding most of them; its five-note scale (minor or major pentatonic).
- FIT: slips out (< 40 ms, double presses) · an octave move to sing above the drone · onto the mode (≥ 34) or the
  pentatonic (≥ 67; then the keys in play mode snap too) · the timing pulled towards the median step (≤ 62 %), long
  hesitations shortened (≥ 50) · the last note on a chord tone, ≥ 1.2 s (≥ 50).
- VARIATION per pass: tempo 0.69 – 1.16 · a fragment (first or second half) · notes left out · octaves · loose
  timing · softer notes · passing notes in leaps · an echo of the last two notes.
- CHANCE: after a pass a breath (1.2 s + up to half a pass), then 15 – 100 % the next pass, else a silence.
- The auto pad: at each pass the triad on the scale degree that holds most of the pass's notes (the root preferred),
  root / fifth / third + octave / octave + fifth around C3 – B3 at first, then each voice to the nearest tone of the
  next chord (a 40 ms dip, a 0.25 s return: no glide); steady pitch, no tape; a second chord at the middle of passes
  longer than 5 s; on with PAD CHANCE (stays on more easily than it comes); swell 0.4 – 14 s.

## Sound

- Instruments: 2-operator FM (ratio, index from strike to hold, ADSR, breath, vibrato, octave), 3 voices.
- Pads: 2 oscillators a voice (waves, detune, octave), 2-pole low-pass, chorus wobble; 4 voices panned.
- Tape (melody only): through a 1024-sample delay WOW (a 2.5 - 4 Hz random waver, smoothed twice, over a ~3 s drift),
  FLUTTER (6.7 Hz) and failures (a ~50 cent sag, WEAR > 30); saturation; AGE (a 2-pole low-pass from ~16 kHz to ~900 Hz,
  a ~120 Hz head bump, a 40 Hz high-pass, hiss through the tone); dropouts; the tape starting (from 1/4 speed, ~0.35 s)
  or stopping (~1.3 s) at a pass, each with chance WEAR / 3 %; WEAR adds to WOW, FLUTTER and AGE and drives saturation and dropouts. Wow up to about +-45 cents,
  flutter about +-13 cents (at 100); defaults WEAR 35, WOW 25, FLUTTER 25, AGE 30.
- Levels: every instrument and pad normalised (gain fields), then each mood's melody ~2 dB and pad ~6 dB under its
  drone through its effects (NY_KITG). MIX scales DRONE (the four voices), TAPE, PAD, NOISE.
- Cost on the AC79: ~39 % CPU with drone, melody and pad (from ~30 %), no late audio.
