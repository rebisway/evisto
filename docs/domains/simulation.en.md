# Simulation and logic

- **Signals** : [Generator](#generator), [Threshold](#threshold), [Logic gate](#logic-gate), [Operation](#operation), [Timer](#timer), [Smoothing](#smoothing), [Integrator](#integrator), [Counter](#counter), [PID regulator](#pid-regulator), [Formula](#formula), [Stopwatch](#stopwatch), [Pendulum oscillator](#pendulum-oscillator), [Spring](#spring), [Relay](#relay), [Saturation](#saturation), [Dead zone](#dead-zone), [Ramp](#ramp), [Derivative](#derivative), [Moving average](#moving-average), [Peak hold](#peak-hold), [Edge detector](#edge-detector), [Debounce](#debounce), [Delay](#delay), [RMS](#rms), [Sample and hold](#sample-and-hold), [Multiplexer](#multiplexer), [Interpolation](#interpolation), [Sliding window](#sliding-window), [Noise](#noise)
- **Arrays and channels** : [Array](#array), [Array reading](#array-reading), [Conversion](#conversion), [Channel quality](#channel-quality)
- **Combinational and sequential logic** : [Truth table](#truth-table), [Flip-flop](#flip-flop), [Shift register](#shift-register), [Binary counter](#binary-counter), [Adder](#adder), [Word comparator](#word-comparator), [Register](#register), [RAM](#ram), [ROM](#rom), [ALU](#alu), [Encoder](#encoder), [Decoder](#decoder), [Bus merge](#bus-merge), [Bus split](#bus-split), [Quartz clock](#quartz-clock), [Programmable counter](#programmable-counter), [State machine](#state-machine), [Time schedule](#time-schedule), [Three-state buffer](#three-state-buffer), [Shared bus](#shared-bus)
- **Automation and physics** : [Transfer function](#transfer-function), [ADSR envelope](#adsr-envelope), [Electric circuit](#electric-circuit), [DC motor](#dc-motor), [Sensor](#sensor), [Grafcet](#grafcet), [Cam](#cam), [Rack and pinion](#rack-and-pinion), [Belt drive](#belt-drive), [Totalizer](#totalizer), [Gear](#gear)

- A logic level is 0 (zero) or 1 (any other value).
- An input without a channel takes the value typed in the properties.
- Full example: `samples/logic`.

## Control loop

<img src="../images/domains/en/wiring_loop.png" alt="Control loop" width="477">

Slider → SP of the PID; Q of the PID → U of the transfer function “1 / 2 1”; its output → Noise (amplitude 1) → PV of the PID. A timing diagram follows setpoint, command and measure.

## Signals

### Generator

<img src="../images/domains/en/block_generator.png" alt="Generator" width="184">

Periodic wave or random value: output = offset + amplitude × wave(−1 to 1). The random value changes once per period.

| Input | Role |
|---|---|
| EN | 0 stops the generator; no channel: active |

| Output | Role |
|---|---|
| Q | signal |

**Properties**

- Operation: sine (default), square, triangle, sawtooth, random
- Period (s): 4 · Amplitude: 50 · Offset: 50

**Example**: Sine, period 2, amplitude 100, offset 0 → Q swings from −100 to 100.

### Threshold

<img src="../images/domains/en/block_compare.png" alt="Threshold" width="184">

Threshold with hysteresis: 1 above threshold + hysteresis/2, 0 below threshold − hysteresis/2, keeps its value in between.

| Input | Role |
|---|---|
| A | number compared |

| Output | Role |
|---|---|
| Q | 0 or 1 |

**Properties**

- Threshold: 50 · Hysteresis: 0

**Example**: Thermostat: threshold 20, hysteresis 2 → Q = 1 from 21 °C, 0 below 19 °C.

### Logic gate

<img src="../images/domains/en/block_logic.png" alt="Logic gate" width="184">

Logic gate; any value other than 0 counts as 1.

| Input | Role |
|---|---|
| A, B | levels; NOT and BUF read A only |

| Output | Role |
|---|---|
| Q | result, 0 or 1 |

**Properties**

- Operation: AND, OR, XOR, NOT, NAND, NOR, XNOR, buffer

**Example**: AND with A = door closed, B = start button → Q drives the motor.

### Operation

<img src="../images/domains/en/block_math.png" alt="Operation" width="184">

Operation on two numbers. Division by 0 gives 0.

| Input | Role |
|---|---|
| A, B | operands; \|A\| reads A only |

| Output | Role |
|---|---|
| Q | result |

**Properties**

- Operation: A+B, A−B, A×B, A÷B, min, max, |A|

**Example**: A = voltage, B = current, A×B → power.

### Timer

<img src="../images/domains/en/block_timer.png" alt="Timer" width="184">

Timing of an on/off signal.

| Input | Role |
|---|---|
| A | command signal |

| Output | Role |
|---|---|
| Q | 0 or 1 |

**Properties**

- Operation: on delay (Q = 1 once A has held for the duration), pulse (Q = 1 for the duration after a rise), blinker (Q alternates while A = 1)
- Duration (s): 4

**Example**: 0.5 s pulse on a button → Q triggers one action even if the button stays pressed.

### Smoothing

<img src="../images/domains/en/block_smooth.png" alt="Smoothing" width="184">

First order low pass.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | smoothed signal |

**Properties**

- Time constant (s): 4

**Example**: Noisy sensor → 0.5 s smoothing → steady display.

### Integrator

<img src="../images/domains/en/block_integrator.png" alt="Integrator" width="184">

Sum of A × gain over time, bounded.

| Input | Role |
|---|---|
| A | rate integrated |
| R | other than 0: back to 0 |

| Output | Role |
|---|---|
| Q | total |

**Properties**

- Gain: 1 · Minimum: 0 · Maximum: 100

**Example**: A = flow of a valve (l/s), Q → level of a tank.

### Counter

<img src="../images/domains/en/block_counter.png" alt="Counter" width="184">

Counts the rises of A.

| Input | Role |
|---|---|
| A | pulses |
| R | back to 0 |

| Output | Role |
|---|---|
| Q | count |

**Example**: A = push button, Q → seven-segment display.

### PID regulator

<img src="../images/domains/en/block_pid.png" alt="PID regulator" width="184">

PID controller of the measure PV towards the setpoint SP; the integral freezes while the output is at a limit.

| Input | Role |
|---|---|
| SP | setpoint |
| PV | process value |

| Output | Role |
|---|---|
| Q | command |

**Properties**

- Kp: 1 · Ki: 0.2 · Kd: 0 · Minimum: 0 · Maximum: 100

**Example**: SP = slider, PV = output of a transfer function “1 / 2 1”, Q → input U of that function.

### Formula

<img src="../images/domains/en/block_formula.png" alt="Formula" width="184">

Free formula; an unreadable formula keeps the last value.

| Input | Role |
|---|---|
| A, B, C | variables a, b, c |

| Output | Role |
|---|---|
| Q | result |

**Properties**

- Formula: a * b + c. Operators + - * / % ^, comparisons, && || !, cond ? x : y; functions sin cos tan asin acos atan atan2 sqrt abs exp log log10 floor ceil round min max pow clamp sign; constants pi, e; variables t (s), dt, out (previous output)

**Example**: “out + (a - out) * dt / 2”: a filter; “a > 30 && !b”: a condition.

### Stopwatch

<img src="../images/domains/en/block_stopwatch.png" alt="Stopwatch" width="184">

Stopwatch in seconds.

| Input | Role |
|---|---|
| A | run |
| R | back to 0 |

| Output | Role |
|---|---|
| Q | seconds |

**Properties**

- Operation: while A = 1, or start/stop on each press of A

**Example**: A = motor contact → Q = running time.

### Pendulum oscillator

<img src="../images/domains/en/block_pendulum.png" alt="Pendulum oscillator" width="184">

Damped pendulum, let go from the start angle.

| Input | Role |
|---|---|
| L | length (m) |
| D | damping |
| R | rise: lets the pendulum go again |

| Output | Role |
|---|---|
| Q | angle (degrees) |

**Properties**

- Start angle (°): amplitude

**Example**: Q → Pendulum instrument.

### Spring

<img src="../images/domains/en/block_spring.png" alt="Spring" width="184">

Mass on a spring with damping.

| Input | Role |
|---|---|
| K | stiffness (N/m) |
| M | mass (kg) |
| D | damping |

| Output | Role |
|---|---|
| Q | position |

**Properties**

- Start position: 50

**Example**: Q → Spring and mass instrument; compare D = 0.2 and D = 2.

### Relay

<img src="../images/domains/en/block_relay.png" alt="Relay" width="184">

Lets the signal through according to the trigger.

| Input | Role |
|---|---|
| Signal | number passed |
| Commande | 0 or 1 |

| Output | Role |
|---|---|
| Q | signal, or 0 |

**Properties**

- Operation: normally open (passes when trigger = 1) or normally closed (passes when trigger = 0)

**Example**: Signal = speed, Trigger = emergency stop, normally closed.

### Saturation

<img src="../images/domains/en/block_saturation.png" alt="Saturation" width="184">

Clamps the value.

| Input | Role |
|---|---|
| A | number |

| Output | Role |
|---|---|
| Q | A limited to [minimum, maximum] |

**Properties**

- Minimum: 0 · Maximum: 100

**Example**: PID command → clamp 0–24 → motor voltage.

### Dead zone

<img src="../images/domains/en/block_dead_zone.png" alt="Dead zone" width="184">

Dead zone around 0: 0 while |A| ≤ width, else A brought closer to 0 by the width.

| Input | Role |
|---|---|
| A | number |

| Output | Role |
|---|---|
| Q | result |

**Properties**

- Width: 5

**Example**: Removes the play of a joystick.

### Ramp

<img src="../images/domains/en/block_ramp.png" alt="Ramp" width="184">

The output moves towards A at a limited slope.

| Input | Role |
|---|---|
| A | target |

| Output | Role |
|---|---|
| Q | ramped value |

**Properties**

- Rate (per second): 10

**Example**: A = 0/100 button, rate 20 → start-up over 5 s.

### Derivative

<img src="../images/domains/en/block_derivative.png" alt="Derivative" width="184">

Change of A per second.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | slope |

**Example**: A = position → Q = speed.

### Moving average

<img src="../images/domains/en/block_average.png" alt="Moving average" width="184">

Mean of A over the last seconds.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | mean |

**Properties**

- Period (s): 1

**Example**: 10 s mean of a temperature.

### Peak hold

<img src="../images/domains/en/block_extremum.png" alt="Peak hold" width="184">

Highest or lowest value since the start.

| Input | Role |
|---|---|
| A | signal |
| R | starts again from the present value |

| Output | Role |
|---|---|
| Q | extreme |

**Properties**

- Operation: maximum, minimum

**Example**: Peak speed of a run.

### Edge detector

<img src="../images/domains/en/block_edge.png" alt="Edge detector" width="184">

One-step pulse when A changes.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | 1 for one step |

**Properties**

- Operation: rising, falling, both

**Example**: Rising edge of a sensor → input of a counter.

### Debounce

<img src="../images/domains/en/block_debounce.png" alt="Debounce" width="184">

Copies A once it has stayed the same for the duration.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | stable signal |

**Properties**

- Period (s): 0.05

**Example**: Bouncing contact → 0.05 s debounce → counter.

### Delay

<img src="../images/domains/en/block_delay.png" alt="Delay" width="184">

A as it was that long ago; 0 before.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | delayed signal |

**Properties**

- Period (s): 1

**Example**: Transport delay of a conveyor.

### RMS

<img src="../images/domains/en/block_rms.png" alt="RMS" width="184">

Root mean square of A over the period.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | RMS |

**Properties**

- Period (s): 1

**Example**: Sine of amplitude 100, period 1 s → 70.7.

### Sample and hold

<img src="../images/domains/en/block_sample_hold.png" alt="Sample and hold" width="184">

Keeps A when T rises.

| Input | Role |
|---|---|
| A | signal |
| T | sampling |

| Output | Role |
|---|---|
| Q | held value |

**Example**: T = 2 Hz quartz → sampled signal.

### Multiplexer

<img src="../images/domains/en/block_multiplexer.png" alt="Multiplexer" width="184">

Picks A or B.

| Input | Role |
|---|---|
| A, B | two sources |
| S | 0: A; else B |

| Output | Role |
|---|---|
| Q | value picked |

**Example**: S = manual/auto switch, A = slider, B = PID output.

### Interpolation

<img src="../images/domains/en/block_interpolation.png" alt="Interpolation" width="184">

Straight lines between x:y points; flat beyond the ends.

| Input | Role |
|---|---|
| A | x |

| Output | Role |
|---|---|
| Q | y |

**Properties**

- Points: 0:0, 100:100

**Example**: “0:0, 50:80, 100:100”: calibration curve of a sensor.

### Sliding window

<img src="../images/domains/en/block_window.png" alt="Sliding window" width="184">

Extreme of A over the sliding period.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | value |

**Properties**

- Operation: maximum, minimum, gap · Period (s): 1

**Example**: Gap over 5 s → amplitude of an oscillation.

### Noise

<img src="../images/domains/en/block_noise.png" alt="Noise" width="184">

Adds a noise drawn at each step.

| Input | Role |
|---|---|
| A | signal |

| Output | Role |
|---|---|
| Q | noisy signal |

**Properties**

- Operation: uniform (± amplitude) or gaussian (amplitude = standard deviation) · Amplitude: 5

**Example**: Simulates a sensor to try a filter.


## Arrays and channels

### Array

<img src="../images/domains/en/block_collect.png" alt="Array" width="184">

Builds an array: last samples of A, or A, B, C side by side.

| Input | Role |
|---|---|
| A (B, C) | values |

| Output | Role |
|---|---|
| Q | array |

**Properties**

- Operation: history, or pack · Period (s): 0.1 · Length: 100 (1 to 1024)

**Example**: History → Array bars instrument.

### Array reading

<img src="../images/domains/en/block_array.png" alt="Array reading" width="184">

Takes one number out of an array.

| Input | Role |
|---|---|
| A | array |
| B | item index, from 0 |

| Output | Role |
|---|---|
| Q | number |

**Properties**

- Operation: item, size, sum, mean, minimum, maximum

**Example**: Mean of the array made by an Array block.

### Conversion

<img src="../images/domains/en/block_convert.png" alt="Conversion" width="184">

Unit conversion or rounding.

| Input | Role |
|---|---|
| A | value |

| Output | Role |
|---|---|
| Q | converted value |

**Properties**

- Operation: °C↔°F, °C↔K, °↔rad, m/s↔km/h, bar↔psi, ratio↔dB, round to step · Step: 1

**Example**: °C → °F: 100 gives 212.

### Channel quality

<img src="../images/domains/en/block_quality.png" alt="Channel quality" width="184">

Tells about the channel wired to A.

| Input | Role |
|---|---|
| A | channel watched |

| Output | Role |
|---|---|
| Q | state, age or time |

**Properties**

- Operation: state (0 valid, 1 old, 2 absent, 3 forced), age (s), time of last write · Old after (s): 5

**Example**: Q ≠ 0 → “silent sensor” light.


## Combinational and sequential logic

### Truth table

<img src="../images/domains/en/truth_table.png" alt="Truth table" width="184">

Truth table shown during the talk; the active row is highlighted.

| Input | Role |
|---|---|
| A, B, Cin… | 1 to 6 binary inputs |

| Output | Role |
|---|---|
| S, Cout… | 1 to 8 outputs |

**Properties**

- Type: AND, OR, XOR, NOT, NAND, NOR, XNOR, buffer, half adder, full adder, multiplexer, demultiplexer, decoder, custom table

**Example**: Full adder: A=1, B=1, Cin=0 → S=0, Cout=1.

### Flip-flop

<img src="../images/domains/en/block_flip_flop.png" alt="Flip-flop" width="184">

RS, D, JK or T flip-flop; D, JK and T change on the rise of CLK. R is asynchronous and has priority.

| Input | Role |
|---|---|
| S, D, J/K, T | according to the type |
| CLK | clock (not for RS) |
| R | reset |

| Output | Role |
|---|---|
| Q | state |
| Q̅ | complement |

**Properties**

- Operation: RS, D, JK, T

**Example**: T with T = 1 and CLK = 2 Hz quartz → Q at 1 Hz.

### Shift register

<img src="../images/domains/en/block_shift_register.png" alt="Shift register" width="184">

Shifts the bits towards the high end on each rise of CLK; D enters at bit 0.

| Input | Role |
|---|---|
| D | bit in |
| CLK | clock |
| R | reset |

| Output | Role |
|---|---|
| N | register value |
| Q0…Qn | one channel per bit |

**Properties**

- Bit count: 4 (1 to 16)

**Example**: Running light: Q0…Q3 → four LEDs.

### Binary counter

<img src="../images/domains/en/block_binary_counter.png" alt="Binary counter" width="184">

Counts the rises of CLK while EN = 1, then wraps to 0.

| Input | Role |
|---|---|
| EN | enable (1 by default) |
| CLK | clock |
| R | reset |

| Output | Role |
|---|---|
| N | value |
| Q0…Qn | bits |

**Properties**

- Bit count: 4

**Example**: CLK = button → N on a display.

### Adder

<img src="../images/domains/en/block_adder.png" alt="Adder" width="184">

Adds two unsigned words with carry.

| Input | Role |
|---|---|
| A, B | words |
| CI | carry in |

| Output | Role |
|---|---|
| S | sum |
| CO | carry out |

**Properties**

- Word bits: 8 (1 to 32)

**Example**: 8 bits, A=200, B=100 → S=44, CO=1.

### Word comparator

<img src="../images/domains/en/block_comparator.png" alt="Word comparator" width="184">

Compares two numbers, sign and fraction included.

| Input | Role |
|---|---|
| A, B | numbers |

| Output | Role |
|---|---|
| GT, EQ, LT | A>B, A=B, A<B |

**Example**: GT → motor forward, LT → motor backward.

### Register

<img src="../images/domains/en/block_register.png" alt="Register" width="184">

Keeps D on the rise of CLK.

| Input | Role |
|---|---|
| D | word |
| CLK | clock |
| R | reset |

| Output | Role |
|---|---|
| Q | stored word |

**Properties**

- Word bits: 8

**Example**: Freeze the value of a keypad on “enter”.

### RAM

<img src="../images/domains/en/block_ram.png" alt="RAM" width="184">

Memory of 256 words; writes D at address ADR on the rise of WE.

| Input | Role |
|---|---|
| ADR | address |
| D | word written |
| WE | write |

| Output | Role |
|---|---|
| Q | word read at ADR |

**Properties**

- Word bits: 8 · Initial content: “1, 2, 0x0C”

**Example**: ADR = counter, Q → LEDs.

### ROM

<img src="../images/domains/en/block_rom.png" alt="ROM" width="184">

Read-only memory.

| Input | Role |
|---|---|
| ADR | address |

| Output | Role |
|---|---|
| Q | word |

**Properties**

- Initial content · Word bits

**Example**: Content “63, 6, 91, 79”: segments of digits 0 to 3.

### ALU

<img src="../images/domains/en/block_alu.png" alt="ALU" width="184">

Arithmetic and logic unit; OP: 0 A+B, 1 A−B, 2 AND, 3 OR, 4 XOR, 5 NOT A, 6 A<<1, 7 A>>1.

| Input | Role |
|---|---|
| A, B | operands |
| OP | code 0 to 7 |

| Output | Role |
|---|---|
| Q | result |
| C | carry, borrow or bit shifted out |

**Properties**

- Word bits: 8

**Example**: OP = 8-position selector.

### Encoder

<img src="../images/domains/en/block_encoder.png" alt="Encoder" width="184">

Gives the index of the highest active input.

| Input | Role |
|---|---|
| I0…In | lines |

| Output | Role |
|---|---|
| Q | index |
| V | 1 when an input is active |

**Properties**

- Bit count: number of inputs

**Example**: Four buttons → number of the pressed one.

### Decoder

<img src="../images/domains/en/block_decoder.png" alt="Decoder" width="184">

Sets the output of index A.

| Input | Role |
|---|---|
| A | index |
| EN | enable (1 by default) |

| Output | Role |
|---|---|
| N | word of the outputs |
| Q0…Qn | one line per index |

**Properties**

- Bit count: number of outputs

**Example**: A = counter 0–3 → one light at a time.

### Bus merge

<img src="../images/domains/en/block_bus_merge.png" alt="Bus merge" width="184">

Packs bits into a word, I0 lowest.

| Input | Role |
|---|---|
| I0…In | bits |

| Output | Role |
|---|---|
| Q | word |

**Properties**

- Bit count

**Example**: Four switches → number 0 to 15.

### Bus split

<img src="../images/domains/en/block_bus_split.png" alt="Bus split" width="184">

Splits a word into bits.

| Input | Role |
|---|---|
| A | word |

| Output | Role |
|---|---|
| N | word |
| Q0…Qn | bits |

**Properties**

- Bit count

**Example**: Word of a ROM → seven segments.

### Quartz clock

<img src="../images/domains/en/block_quartz.png" alt="Quartz clock" width="184">

Fixed frequency clock.

| Input | Role |
|---|---|
| EN | 0 stops (1 by default) |

| Output | Role |
|---|---|
| Q | 0/1 square wave |

**Properties**

- Frequency: 1 Hz (0 to 1000) · Duty cycle: 50 %

**Example**: Q → CLK of a counter.

### Programmable counter

<img src="../images/domains/en/block_preset_counter.png" alt="Programmable counter" width="184">

Counts from 0 to P, or down from P to 0.

| Input | Role |
|---|---|
| CLK | clock |
| LOAD | reloads the start value |
| P | preset (10 by default) |

| Output | Role |
|---|---|
| Q | value |
| TC | 1 at the end |

**Properties**

- Operation: up, down · Display: octal, decimal, hexadecimal · Word bits

**Example**: Count down from 10, CLK = 1 Hz quartz → TC raises an alarm.

### State machine

<img src="../images/domains/en/block_state_machine.png" alt="State machine" width="184">

State machine with one active state; one transition at most per step. A transition is written “from>to:condition”, with A, B, C, !A and a time “3s”.

| Input | Role |
|---|---|
| A, B, C | conditions |
| R | back to state 0 |

| Output | Role |
|---|---|
| Q | state number |

**Properties**

- Transitions: “0>1:A, 1>2:3s, 2>0:!B”

**Example**: Traffic light: “0>1:5s, 1>2:1s, 2>0:5s” → positions indicator.

### Time schedule

<img src="../images/domains/en/block_schedule.png" alt="Time schedule" width="184">

Output at 1 during the time ranges, from the computer clock.

| Input | Role |
|---|---|
| EN | enable |

| Output | Role |
|---|---|
| Q | 0 or 1 |

**Properties**

- Time ranges: “08:00-12:00, 22:00-06:00” (a range may cross midnight)

**Example**: Shop window lighting.

### Three-state buffer

<img src="../images/domains/en/block_tristate.png" alt="Three-state buffer" width="184">

Three-state gate: passes A while EN = 1, high impedance (Z) otherwise.

| Input | Role |
|---|---|
| A | level |
| EN | enable |

| Output | Role |
|---|---|
| Y | 0, 1 or Z |

**Example**: Two gates on one Shared bus, enabled in turn.

### Shared bus

<img src="../images/domains/en/block_bus_resolve.png" alt="Shared bus" width="184">

Resolves up to four joined outputs: one level driven, Z if none, X on conflict.

| Input | Role |
|---|---|
| A, B, C, D | three-state outputs |

| Output | Role |
|---|---|
| Y | 0, 1, Z or X |

**Example**: A=1, B=Z → 1; A=1, B=0 → X.


## Automation and physics

### Transfer function

<img src="../images/domains/en/block_transfer.png" alt="Transfer function" width="184">

Transfer function N(s)/D(s), 4th order at most.

| Input | Role |
|---|---|
| U | input |

| Output | Role |
|---|---|
| Q | response |

**Properties**

- Coefficients: numerator / denominator, decreasing powers of s. “1 / 1 1” first order; “1 / 1 0.4 1” lightly damped second order; “1 / 1 0” integrator

**Example**: Step from a switch → Q on a Recorder.

### ADSR envelope

<img src="../images/domains/en/block_envelope.png" alt="ADSR envelope" width="184">

Attack, decay, sustain, release envelope, from 0 to 1.

| Input | Role |
|---|---|
| GATE | 1: note held |

| Output | Role |
|---|---|
| Q | level 0 to 1 |

**Properties**

- Envelope: “0.1 0.2 0.7 0.5” (s, s, level, s)

**Example**: Q × 100 → volume of a buzzer.

### Electric circuit

<img src="../images/domains/en/block_circuit.png" alt="Electric circuit" width="184">

Simulates a circuit written element by element: “name node node value”, separated by “;”. Node 0 = ground. Letters: R, C, L, V (voltage source), I (current), D (diode), S (switch). Values with p n u m k M, input A/B/C/S, or “sin frequency amplitude”.

| Input | Role |
|---|---|
| A, B, C | values of sources or parts |
| S | drives the switches |

| Output | Role |
|---|---|
| V1…V4 | voltage of nodes 1 to 4 |

**Properties**

- Parameters: V1 1 0 A; R1 1 2 1k; C1 2 0 1000u

**Example**: RC charge: A = 5 → V2 rises to 5 with τ = 1 s. Rectifier: “V1 1 0 sin 1 5; D1 1 2; R1 2 0 1k”.

### DC motor

<img src="../images/domains/en/block_motor.png" alt="DC motor" width="184">

Direct current motor.

| Input | Role |
|---|---|
| U | voltage (V) |
| LOAD | load torque (N·m) |

| Output | Role |
|---|---|
| W | speed (rad/s) |
| I | current (A) |
| ANG | angle (°) |

**Properties**

- Parameters: R=1 L=0.01 k=0.05 J=0.001 f=0.0001 (resistance, inductance, constant, inertia, friction)

**Example**: U = 12 → W ≈ 230 rad/s; raising LOAD lowers W and raises I.

### Sensor

<img src="../images/domains/en/block_sensor.png" alt="Sensor" width="184">

Imperfect sensor: delay, noise, quantization, bounds.

| Input | Role |
|---|---|
| X | true quantity |

| Output | Role |
|---|---|
| Y | measure |

**Properties**

- Parameters: noise=0 step=0 delay=0 min=-1000 max=1000

**Example**: “noise=2 step=0.5 delay=0.3” in front of a PID.

### Grafcet

<img src="../images/domains/en/block_grafcet.png" alt="Grafcet" width="184">

Grafcet with simultaneous steps. Transition “steps>steps:condition”; “+” joins steps, !A negates, “2s” requires a time. Step 0 is initial.

| Input | Role |
|---|---|
| A, B, C | conditions |
| R | back to step 0 |

| Output | Role |
|---|---|
| M | active steps as bits (bit n = step n) |
| X0…X3 | steps 0 to 3 |

**Properties**

- Parameters: 0>1:A, 1>2+3:B, 2+3>0:C

**Example**: A = start, X2 → pump, X3 → stirrer.

### Cam

<img src="../images/domains/en/block_cam.png" alt="Cam" width="184">

Cam: rise, dwell, fall, rest, cosine law.

| Input | Role |
|---|---|
| ANG | angle (°) |

| Output | Role |
|---|---|
| H | lift |

**Properties**

- Parameters: lift=20 rise=120 dwell=60 fall=120

**Example**: ANG = ANG output of a motor, H → Bar.

### Rack and pinion

<img src="../images/domains/en/block_rack.png" alt="Rack and pinion" width="184">

Rack and pinion: position = accumulated angle (rad) × radius, bounded.

| Input | Role |
|---|---|
| ANG | pinion angle (°) |

| Output | Role |
|---|---|
| X | position |

**Properties**

- Parameters: radius=10 min=-1000 max=1000

**Example**: Motor → rack “max=200”: carriage with an end stop.

### Belt drive

<img src="../images/domains/en/block_belt.png" alt="Belt drive" width="184">

Belt drive.

| Input | Role |
|---|---|
| ANG | driving pulley angle (°) |

| Output | Role |
|---|---|
| ANG2 | driven pulley angle |
| RATIO | d1/d2 |

**Properties**

- Parameters: d1=40 d2=80 (diameters)

**Example**: Motor → belt → cam: half the speed.

### Totalizer

<img src="../images/domains/en/block_totalizer.png" alt="Totalizer" width="184">

Integrates X and counts running.

| Input | Role |
|---|---|
| X | flow or power; ≠ 0 = running |
| R | reset |

| Output | Role |
|---|---|
| SUM | total of X (time unit: per seconds) |
| HOURS | running hours |
| STARTS | starts |

**Properties**

- Parameters: per=3600

**Example**: X = power in kW → SUM in kWh.

### Gear

<img src="../images/domains/en/gear.png" alt="Gear" width="184">

Spur gear, turning by itself or meshing with another: opposite direction, ratio of the teeth.

| Input | Role |
|---|---|
| Canal vitesse | turns per minute |
| Engrènement | output of the driving gear |

| Output | Role |
|---|---|
| Angle | degrees |

**Properties**

- Teeth: 20 · Pressure angle: 20° · Speed: 10 rpm · Spokes, hub, colours

**Example**: 20-tooth gear at 10 rpm driving a 40-tooth one → 5 rpm.
