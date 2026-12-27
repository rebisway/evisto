# Audio and MIDI

Bricks to wire: a source, effects and an output for the sound; MIDI blocks for the notes.

## Audio chain

Wire the sound output of a source (player, synthesizer, input) to the input of an effect, then from effect to effect down to the main output. **Mix** balances the processed sound and the original one. The last slide of the “audio” sample chains the eight effects below.

| Effect | Purpose | Settings |
|---|---|---|
| Filter | low pass, high pass, band pass, notch, peak | type, frequency, resonance |
| Compressor | lowers what exceeds the threshold | threshold, ratio |
| Noise gate | cuts below the threshold | threshold, release |
| Tremolo | moves the volume | rate |
| Flanger | very short, moving delay | rate, depth |
| Auto-wah | filter following the level played | sensitivity, resonance |
| Bit crusher | rough digital sound | bits |
| Cabinet | response of a guitar speaker | mix |

## MIDI buses

Notes travel on named buses. The parameter `in` names the bus listened to, `out` the bus fed. A bus is read by one block: to combine processings, chain them with a bus named between each.

```
in=keys out=clean low=48 high=72
in=clean out=synth semitones=12
```

A synthesizer plays the bus given in its MIDI input.

## MIDI blocks

| Block | Purpose | Parameters |
|---|---|---|
| Note to MIDI | sends the note of a channel, such as the one of an on-screen piano | `out` |
| Monitor | gives the note, the velocity and whether a note is held | `in` |
| Transpose | shifts the notes; input `SEMI` adds to the shift | `semitones` |
| Filter | keeps a range and a channel (0: all) | `low`, `high`, `channel` |
| Scale | brings each note into the scale | `scale` (`major`, `minor`, `penta`), `root` (0 = C) |
| Arpeggiator | plays the held notes one after the other | `rate` (notes per second), `pattern` (`up`, `down`, `updown`), `octaves` |
| Drum machine | 16 steps of percussion | `tempo`, `kick`, `snare`, `hat` |

In a drum pattern, `x` hits and `.` rests:

```
out=drums tempo=120 kick=x...x...x...x... snare=....x.......x... hat=x.x.x.x.x.x.x.x.
```

Input `RUN` starts and stops; input `BPM` replaces the tempo.
