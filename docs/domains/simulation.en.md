# Simulation and logic

Blocks to wire together, showing a circuit, a motor, a sequence or a logic bus which reacts during the talk.

## Placing a block

Pick the block in the widget library, then drag wires from its outputs to the inputs of other widgets. The **Parameters** field of the inspector describes its behaviour. The “logic” sample has a slide for each family.

## Electric circuit

One element per statement, separated by semicolons: name, two nodes, value. Node 0 is the ground.

```
V1 1 0 A; R1 1 2 1k; C1 2 0 1000u
```

| First letter | Element |
|---|---|
| R, C, L | resistor, capacitor, inductor |
| V, I | voltage source, current source |
| D | diode |
| S | switch, driven by an input |

A value takes the prefixes p, n, u, m, k and M. It may come from an input (`A`, `B`, `C`, `S`) or describe a sine: `V1 1 0 sin 50 5` gives 5 V at 50 Hz. The outputs V1 to V4 are the voltages of the first four nodes.

## Motor and sensor

The **direct current motor** takes a voltage `U` and a load torque `LOAD`. It gives the speed `W` (rad/s), the current `I` and the angle `ANG` (degrees).

```
R=1 L=0.01 k=0.05 J=0.001 f=0.0001
```

The **sensor** adds to a quantity a delay (`delay`, seconds), noise (`noise`), a quantization step (`step`) and bounds (`min`, `max`).

## Grafcet

Each transition is written `steps before > steps after : receptivity`, transitions separated by commas.

```
0>1:A, 1>2+3:B, 2+3>0:C 2s
```

- `+` activates, or waits for, several steps at once.
- `!A` requires input A to be false.
- `2s` requires two seconds spent in the steps before.

Step 0 is the initial step; input `R` returns to it. Output `M` encodes the active steps, `X0` to `X3` give them one by one.

## Mechanisms

| Block | Input | Output | Parameters |
|---|---|---|---|
| Cam | angle | height `H` | `lift`, `rise`, `dwell`, `fall` (degrees) |
| Rack | angle | position `X` | `radius`, `min`, `max` |
| Belt | angle | angle `ANG2`, ratio | `d1`, `d2` |

Wire the `ANG` output of the motor to these blocks to drive them.

## Three-state logic

The **three-state** gate passes `A` while `EN` is true and is high impedance otherwise. The **bus** block joins up to four outputs: one active driver sets the level, none leaves the bus high impedance (`Z`), two opposite levels give an unknown state (`X`).

## Totalizer

It integrates its input (`per` = length of one unit, in seconds), and counts running hours and starts.

## Technical symbols

The shapes include resistor, capacitor, inductor, diode, ground, source, switch, valve, pump and tank. Their terminals are on the left and on the right, where connectors attach.
