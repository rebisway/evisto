# Tutorials: slides that measure, compute and control

*Version française : [TUTORIALS.fr.md](TUTORIALS.fr.md).*

These five tutorials build lively slides without a line of code: a dashboard, a simulation, a physics experiment, a connected home and a game controller. The `samples/tutorials` example holds the result of each one; open it alongside to compare.

Three ideas are enough:

- A **control** (slider, switch, button) writes a value into a **channel**, just a name such as `speed`.
- An **instrument** (dial, light, recorder) shows the channel it reads.
- A **wire** joins them: in creation mode, drag from the right-hand dot of a widget to another widget.

Everything happens in creation mode (**Ctrl+E**) and in the library, opened with **+ Widget**.

## 1. A dashboard

![A slider drives a dial, a display and a traffic light](images/tutorial-1.png)

1. Create a presentation (**Ctrl+N**), then add from the library a **slider** (*Controls*), a **dial with a needle**, a **Seven segments** and a **traffic light** (*Instruments*).
2. Select the slider: in its properties, give it the channel `speed`, a minimum of 0, a maximum of 160 and the unit `km/h`.
3. Drag a wire from the slider's output to the dial, then to the display and the light. Each one takes the channel `speed`.
4. On the dial and the light, set the warning to 110 and the alarm to 140: the arc gets its colours and the light turns amber, then red.
5. Add a **switch** and an **LED**, joined by a wire: the smallest dashboard there is.

Present (**F5**) and move the slider: everything follows. To keep the wires in front of the audience, tick **Wires during the talk** in the presentation's properties.

## 2. A simulation without code

![A simulated process, a recorder and an alarm log](images/tutorial-2.png)

**Blocks** compute at every frame and write their result into a channel, like a control.

1. Add a **Generator** block (*Blocks*): sine, period 10 s, amplitude 45, offset 50, output `raw`.
2. Add a **Smoothing** block: wire `raw` to its input A, time constant 1.5 s, output `level`. This is your sensor.
3. Wire `level` to a **recorder**, a **tank** and an **alarm log**, with a warning at 75 and an alarm at 90.
4. Add a **push button** and wire it to the second input of the log: each press acknowledges the alarms.

While presenting, the log writes each crossing of a threshold with its time; the button clears it.

## 3. Physics you can touch

![A pendulum whose length comes from a slider, and a curve reshaped by a knob](images/tutorial-3.png)

1. Add a slider `length` from 0.2 to 3 m, then a **Pendulum** block: wire `length` to its input L, start angle 40°, output `angle`.
2. Wire `angle` to a **Pendulum** instrument, which draws it, and to a recorder. Make the string longer: the period grows, as the formula says.
3. Add a **knob** `b` and a **Function plot** with the formula `a * sin(b * x) * exp(-x^2 / 40)`. Wire the slider to its input a and the knob to its input b.

Turn the knob: the curve tightens live. The **Spring** and **Formula** blocks work the same way.

## 4. Real devices

![A Zigbee sensor, a Shelly plug and an Arduino board](images/tutorial-4.png)

Each connection adds channels that come from a real device, and each row can also send a channel back to it.

1. **Zigbee sensor**: add **+ MQTT (home automation)** with the address of your broker (Zigbee2MQTT or Home Assistant). A row reads the topic `zigbee2mqtt/salon`, field `temperature`, into the channel `temperature`; wire it to a thermometer.
2. **Shelly plug**: add **+ HTTP (Shelly, Tasmota)** with the address of the plug. A row reads `apower` into `power`, wired to a **panel meter**. A second row, sending, asks for `/relay/0?turn={on}`: wire a switch to it and it switches the plug.
3. **Arduino**: add **+ Serial port**, pick the port and the speed. A board that prints `t=21.5` fills the channel `t`; a sending row writes `led=1` to it when a switch changes.

On opening, Evisto asks before reaching the network: click **Allow the connections**. The dot of each card turns green once the device answers. **+ Modbus TCP** reads the registers of a PLC or a meter the same way.

## 5. Gamepads and MIDI

![A gamepad, a mouse joystick and a MIDI keyboard](images/tutorial-5.png)

1. Plug in a gamepad, then add **+ Joystick / gamepad**. Add a row, click its **?** button and move the stick: the row picks the axis by itself. Do the same for a button.
2. Wire both axes to an **XY oscilloscope**: the dot follows the stick.
3. Add **+ MIDI**, pick the input of your keyboard and teach it the modulation wheel with **?**: it drives a **bargraph** from 0 to 127.

No gamepad at hand? The **Joystick** control writes the same channels with the mouse.

## Going further

- The [manual](MANUAL.en.md) describes each widget, block and connection.
- The [script tutorial](SCRIPT-TUTORIAL.en.md) shows how to read and write the same channels in Python, with `ui.shared`.
