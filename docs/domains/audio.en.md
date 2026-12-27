# Audio and MIDI

- **Sources** : [Audio player](#audio-player), [Synthesizer](#synthesizer), [Buzzer](#buzzer), [Audio input](#audio-input)
- **Level and tone** : [Amplifier](#amplifier), [Equalizer](#equalizer), [Filter](#filter)
- **Dynamics** : [Compressor](#compressor), [Noise gate](#noise-gate)
- **Distortion** : [Distortion pedal](#distortion-pedal), [Saturation](#saturation), [Bit crusher](#bit-crusher), [Speaker cabinet](#speaker-cabinet)
- **Time and modulation** : [Echo](#echo), [Delay](#delay), [Reverb](#reverb), [Chorus](#chorus), [Tremolo](#tremolo), [Flanger](#flanger), [Auto-wah](#auto-wah)
- **Outputs** : [WAV recorder](#wav-recorder), [Speaker](#speaker)
- **MIDI** : [Note to MIDI](#note-to-midi), [MIDI monitor](#midi-monitor), [MIDI transpose](#midi-transpose), [MIDI filter](#midi-filter), [Scale quantizer](#scale-quantizer), [Arpeggiator](#arpeggiator), [Drum machine](#drum-machine), [MIDI player](#midi-player), [MIDI recorder](#midi-recorder)

- Sound travels on sound buses (OUT port to IN port), notes on named MIDI buses.
- A MIDI bus is read by one block: chain blocks with a different bus between each (`out=a`, then `in=a`).
- Full example: `samples/audio`.

## Sources

### Audio player

![Audio player](../images/domains/en/audio_0.png)

Plays a sound file of the presentation.

| Input | Role |
|---|---|
| EN | rise: plays from the start; when looping, 0 stops |
| VOL | volume 0 to 100 |

| Output | Role |
|---|---|
| OUT | sound bus |

**Properties**

- File · Loop · Playback speed 0.25 to 4 (channel possible) · Position channel (0 to 100 %) · Volume: 35

**Example**: EN = “jingle” button → OUT to the mixer.

### Synthesizer

![Synthesizer](../images/domains/en/audio_1.png)

Polyphonic synthesizer (48 voices) played over MIDI; pitch bend and sustain pedal honoured.

| Input | Role |
|---|---|
| MIDI | MIDI bus (piano, arpeggiator, file, device) |
| EN | 0: muted (1 by default) |
| VOL | volume |

| Output | Role |
|---|---|
| OUT | sound bus |

**Properties**

- Wave: sine, square, triangle, random, sawtooth
- Sound settings: attack and release (ms, 5 and 80); fm (depth) and ratio (modulator/note, 2); cutoff (Hz, 0 = no filter) and res (0.7); lfo (Hz, 5); vibrato (semitones); tremolo (0 to 1); sweep (octaves of the filter)

**Example**: Pad: “attack=600 release=900 cutoff=1200 sweep=1 lfo=0.3”. Bell: “fm=4 ratio=3.5 release=1500”. Bass: sawtooth, “cutoff=500 res=3”.

### Buzzer

![Buzzer](../images/domains/en/audio_2.png)

Steady tone at a frequency.

| Input | Role |
|---|---|
| EN | 1: sounds |
| Hz | frequency 8 to 20000 (440) |
| VOL | volume |

| Output | Role |
|---|---|
| OUT | sound bus |

**Properties**

- Wave: sine, square, triangle, random, sawtooth

**Example**: EN = alarm threshold, Hz = 880.

### Audio input

![Audio input](../images/domains/en/audio_11.png)

Input of a sound card (microphone, instrument). Connected from the properties.

| Input | Role |
|---|---|
| EN | listen |
| VOL | volume |

| Output | Role |
|---|---|
| OUT | sound bus |

**Properties**

- Input device · Channels: stereo, left, right, mono · Connect input

**Example**: Guitar → distortion → cabinet → speaker.


## Level and tone

### Amplifier

![Amplifier](../images/domains/en/audio_3.png)

Gain in decibels.

| Input | Role |
|---|---|
| IN | sound bus |
| dB | −60 to +24 |

| Output | Role |
|---|---|
| OUT | sound bus |

**Properties**

- Gain: 0 dB

**Example**: dB = knob: master volume.

### Equalizer

![Equalizer](../images/domains/en/audio_9.png)

Three-band equalizer (crossovers at 250 Hz and 4 kHz).

| Input | Role |
|---|---|
| IN | sound bus |
| LOW, MID, HIGH | −24 to +24 dB |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: LOW = +6 to thicken a thin voice.

### Filter

![Filter](../images/domains/en/audio_12.png)

Resonant filter.

| Input | Role |
|---|---|
| IN | sound bus |
| Hz | frequency (1000) |
| Q | resonance 0.1 to 20 (0.7) |
| MIX | share of processed sound (100 %) |

| Output | Role |
|---|---|
| OUT | sound bus |

**Properties**

- Operation: low pass, high pass, band pass, notch, peak (+12 dB)

**Example**: Hz = output of a 200 to 3000 generator → sweep.


## Dynamics

### Compressor

![Compressor](../images/domains/en/audio_13.png)

Compressor: above the threshold the level rises “ratio” times less. 5 ms attack.

| Input | Role |
|---|---|
| IN | sound bus |
| THR | threshold −60 to 0 dB (−24) |
| RATIO | 1 to 20 (4) |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: Voice: threshold −20, ratio 3.

### Noise gate

![Noise gate](../images/domains/en/audio_14.png)

Noise gate: cuts while the level stays under the threshold.

| Input | Role |
|---|---|
| IN | sound bus |
| THR | threshold (−40 dB) |
| ms | release (80 ms) |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: After a microphone: removes the hiss between sentences.


## Distortion

### Distortion pedal

![Distortion pedal](../images/domains/en/audio_4.png)

Distortion: hard clipping.

| Input | Role |
|---|---|
| IN | sound bus |
| DRIVE | 0 to 60 dB (12) |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: Rock guitar: drive 30 then Cabinet.

### Saturation

![Saturation](../images/domains/en/audio_20.png)

Soft asymmetric saturation (even harmonics), then low pass.

| Input | Role |
|---|---|
| IN | sound bus |
| DRIVE | 1 to 20 (4) |
| TONE | low pass cutoff (6000 Hz) |
| MIX | processed share (100 %) |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: Warm bass: drive 3, tone 3000.

### Bit crusher

![Bit crusher](../images/domains/en/audio_18.png)

Reduces the bit depth and the rate.

| Input | Role |
|---|---|
| IN | sound bus |
| BITS | 1 to 16 (6) |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: BITS = 4: old console sound.

### Speaker cabinet

![Speaker cabinet](../images/domains/en/audio_19.png)

Response of a guitar speaker: cuts below 90 Hz and above 4.5 kHz, presence at 2.5 kHz.

| Input | Role |
|---|---|
| IN | sound bus |
| MIX | processed share (100 %) |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: Always after a distortion.


## Time and modulation

### Echo

![Echo](../images/domains/en/audio_5.png)

Repeating echo.

| Input | Role |
|---|---|
| IN | sound bus |
| ms | delay 1 to 2000 (250) |
| FB | feedback 0 to 95 % (35) |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: 375 ms, 45 %: dotted echo at 120 bpm.

### Delay

![Delay](../images/domains/en/audio_6.png)

Single delay, one repeat.

| Input | Role |
|---|---|
| IN | sound bus |
| ms | delay (250) |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: 30 ms: voice doubling.

### Reverb

![Reverb](../images/domains/en/audio_7.png)

Reverberation.

| Input | Role |
|---|---|
| IN | sound bus |
| DECAY | 0.1 to 10 s (1.5) |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: Room: 1.2 s, 25 % mix.

### Chorus

![Chorus](../images/domains/en/audio_8.png)

Chorus: delayed, modulated copy.

| Input | Role |
|---|---|
| IN | sound bus |
| RATE | 0.1 to 5 Hz (0.8) |
| DEPTH | 0 to 10 ms (4) |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: Clean guitar: 0.6 Hz, 5 ms.

### Tremolo

![Tremolo](../images/domains/en/audio_15.png)

Periodic volume variation.

| Input | Role |
|---|---|
| IN | sound bus |
| RATE | Hz |
| MIX | depth |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: 5 Hz, 60 % mix.

### Flanger

![Flanger](../images/domains/en/audio_16.png)

Swept, fed back delay of 1 to 9 ms.

| Input | Role |
|---|---|
| IN | sound bus |
| RATE | sweep speed (Hz) |
| DEPTH | amount 0 to 10 |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: 0.3 Hz, depth 7.

### Auto-wah

![Auto-wah](../images/domains/en/audio_17.png)

Band pass whose frequency (350 to 2850 Hz) follows the level played.

| Input | Role |
|---|---|
| IN | sound bus |
| SENS | sensitivity to level (0 to 10) |
| Q | resonance |
| MIX | processed share |

| Output | Role |
|---|---|
| OUT | sound bus |

**Example**: SENS 6, Q 4 on a bass.


## Outputs

### WAV recorder

![WAV recorder](../images/domains/en/audio_10.png)

Records the bus into a WAV file while REC = 1.

| Input | Role |
|---|---|
| IN | sound bus |
| REC | record |

| Output | Role |
|---|---|
| OUT | sound bus (through) |

**Properties**

- WAV file

**Example**: REC = switch, at the end of the chain.

### Speaker

![Speaker](../images/domains/en/speaker.png)

Output to a loudspeaker; can also play a file or a tone without an audio chain.

| Input | Role |
|---|---|
| IN, EN, Hz, VOL | according to the source |

| Output | Role |
|---|---|
| OUT | sound bus (audio input mode) |

**Properties**

- Device · Channels · Source: file, tone, MIDI note, audio input · Volume: 35

**Example**: End of chain: IN = OUT of the last effect.


## MIDI

### Note to MIDI

![Note to MIDI](../images/domains/en/block_midi_note.png)

Sends the note of a number channel over MIDI, such as an on-screen piano. 0 = silence.

| Input | Role |
|---|---|
| NOTE | MIDI number 0 to 127 |
| VEL | velocity (100 without channel) |

| Output | Role |
|---|---|
| N | note playing |

**Properties**

- Parameters: out=keys

**Example**: NOTE = piano channel → “out=keys” → arpeggiator “in=keys”.

### MIDI monitor

![MIDI monitor](../images/domains/en/block_midi_monitor.png)

Reads a bus and shows the last note.

| Output | Role |
|---|---|
| NOTE | number |
| VEL | velocity |
| GATE | 1 while a note is held |

**Properties**

- Parameters: in=keys

**Example**: GATE → LED, NOTE → display.

### MIDI transpose

![MIDI transpose](../images/domains/en/block_midi_transpose.png)

Shifts the notes.

| Input | Role |
|---|---|
| SEMI | semitones added to the parameter |

| Output | Role |
|---|---|
| NOTE, VEL, GATE | last note sent |

**Properties**

- Parameters: in=keys out=synth semitones=12

**Example**: “semitones=12”: an octave up.

### MIDI filter

![MIDI filter](../images/domains/en/block_midi_filter.png)

Keeps a range and a MIDI channel only.

| Output | Role |
|---|---|
| NOTE, VEL, GATE | last note kept |

**Properties**

- Parameters: in=keys out=synth low=48 high=72 channel=0 (0: all)

**Example**: “high=59” to a bass, a second filter for the right hand.

### Scale quantizer

![Scale quantizer](../images/domains/en/block_midi_scale.png)

Brings each note to the scale note at or just below it.

| Output | Role |
|---|---|
| NOTE, VEL, GATE | note sent |

**Properties**

- Parameters: in=keys out=synth scale=major|minor|penta root=0 (0 = C)

**Example**: “scale=penta root=9”: A pentatonic.

### Arpeggiator

![Arpeggiator](../images/domains/en/block_arpeggiator.png)

Plays the held notes one after the other.

| Input | Role |
|---|---|
| RUN | run (1 by default) |

| Output | Role |
|---|---|
| NOTE | current note |
| GATE | 1 while playing |

**Properties**

- Parameters: in=keys out=synth rate=8 (notes/s) pattern=up|down|updown octaves=1 to 4

**Example**: Hold C-E-G, “pattern=updown octaves=2”.

### Drum machine

![Drum machine](../images/domains/en/block_drum_machine.png)

Drum step sequencer in sixteenths (notes 36, 38, 42, channel 10).

| Input | Role |
|---|---|
| RUN | run |
| BPM | tempo; replaces the parameter |

| Output | Role |
|---|---|
| STEP | step 1 to 16 |

**Properties**

- Parameters: out=drums tempo=120 kick=x...x...x...x... snare=....x.......x... hat=x.x.x.x.x.x.x.x. (x hit, . rest)

**Example**: Synthesizer on bus “drums”, random wave, “release=60”.

### MIDI player

![MIDI player](../images/domains/en/block_midi_player.png)

Plays a MIDI file (.mid, format 0 or 1, tempo changes followed). RUN starts it over.

| Input | Role |
|---|---|
| RUN | run |

| Output | Role |
|---|---|
| TIME | position (s) |
| ON | 1 while notes remain |

**Properties**

- Parameters: file=assets/song.mid out=synth loop=0 (path in the presentation folder, no space)

**Example**: “loop=1”: looping backing track.

### MIDI recorder

![MIDI recorder](../images/domains/en/block_midi_recorder.png)

Records a bus while REC = 1 and writes the file when REC falls.

| Input | Role |
|---|---|
| REC | record |

| Output | Role |
|---|---|
| COUNT | notes recorded |

**Properties**

- Parameters: in=keys out=synth file=assets/take.mid (out: monitoring)

**Example**: Record, then replay with the MIDI player on the same file.
