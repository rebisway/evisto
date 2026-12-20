# Tutorials: dynamic presentations without code

*Version française : [TUTORIALS.fr.md](TUTORIALS.fr.md).*

These five tutorials show how to build live slides without programming: a dashboard, a simulation, a physics experiment, a connected home, and a control desk with a gamepad and a MIDI keyboard. The finished result of each one is in the `samples/tutorials` example, which you can keep open for comparison.

## How it works

Everything is built on **channels**. A channel is just a name, such as `speed`, that carries a value.

- A **control** (slider, switch, button…) writes its value to a channel.
- An **instrument** (dial, light, chart recorder…) displays the value of the channel it reads.
- A **wire** connects the two. In creation mode, drag the dot on the right-hand side of a widget onto another widget.

All the tutorials take place in creation mode (**Ctrl+E**). Widgets are added from the library, with the **+ Widget** button.

## 1. A dashboard

![A slider drives a dial, a display and a traffic light](images/tutorial-1.png)

1. Create a presentation (**Ctrl+N**). From the library, add a **slider** (*Controls* category), then a **dial with a needle**, a **Seven segments** display and a **traffic light** (*Instruments* category).
2. Select the slider and set it up in its properties: channel `speed`, minimum 0, maximum 160, unit `km/h`.
3. Drag a wire from the slider to the dial, then to the display and the light. They all read the `speed` channel now.
4. On the dial and the light, set the warning to 110 and the alarm to 140. The dial shows orange and red zones, and the light changes colour as each threshold is crossed.
5. To finish, add a **switch** and an **LED**, and wire them together.

Start the presentation (**F5**) and move the slider: all three instruments respond at once. To let the audience see the wires as well, tick **Wires during the talk** in the presentation properties.

## 2. A simulation without code

![A simulated process, a chart recorder and an alarm log](images/tutorial-2.png)

**Blocks** perform a calculation on every frame and write the result to a channel, just as a control would.

1. Add a **Generator** block (*Blocks* category): sine wave, period 10 s, amplitude 45, offset 50, output `raw`.
2. Add a **Smoothing** block: wire `raw` to its input A, set the time constant to 1.5 s and name the output `level`. This block acts as a slightly sluggish sensor.
3. Wire `level` to a **recorder**, a **tank** and an **alarm log**, with a warning at 75 and an alarm at 90.
4. Add a **push button** and wire it to the log's second input; it will acknowledge the alarms.

During the presentation, the log records the time of every threshold crossing, and the button clears it.

## 3. Live physics

![A pendulum whose length comes from a slider, and a curve changed with a knob](images/tutorial-3.png)

1. Add a `length` slider from 0.2 to 3 m, then a **Pendulum oscillator** block. Wire `length` to its L input, set the starting angle to 40° and name the output `angle`.
2. Wire `angle` to a **Pendulum** instrument, which draws the swing, and to a recorder. Make the pendulum longer and the period increases, just as theory predicts.
3. Add a **knob** `b` and a **Function plot** with the formula `a * sin(b * x) * exp(-x^2 / 40)`. Wire the slider to its input a and the knob to its input b.

Turn the knob during the talk and the curve tightens in real time. The **Spring** and **Formula** blocks work the same way.

## 4. Real devices

![A Zigbee sensor, a Shelly plug and an Arduino board](images/tutorial-4.png)

A connection brings the values of a real device into the presentation. Each row of a connection can also work the other way round and send a channel to the device.

1. **Zigbee sensor**: add **+ MQTT (home automation)** and enter the address of your broker (Zigbee2MQTT or Home Assistant). Create a row that reads the topic `zigbee2mqtt/salon`, field `temperature`, into the `temperature` channel, then wire that channel to a thermometer.
2. **Shelly plug**: add **+ HTTP (Shelly, Tasmota)** with the plug's address. A first row reads `apower` into the `power` channel, shown on a **panel meter**. A second, sending row calls `/relay/0?turn={on}`: wire a switch to it to turn the plug on and off.
3. **Arduino**: add **+ Serial port** and pick the port and speed. If the board prints `t=21.5`, the `t` channel takes the value 21.5. The other way round, a sending row can write `led=1` to the board whenever a switch changes.

When the presentation opens, Evisto asks for your permission before going on the network: click **Allow the connections**. Each connection's indicator turns green as soon as the device answers. **+ Modbus TCP** works the same way with the registers of a PLC or an energy meter.

## 5. Gamepads and MIDI

![A gamepad, a mouse-driven joystick and a MIDI keyboard](images/tutorial-5.png)

1. Plug in a gamepad, then add **+ Joystick / gamepad**. Add a row, click its **?** button and move a stick: the row recognises the axis by itself. Do the same for a button.
2. Wire both axes to an **XY oscilloscope**: the dot follows the stick.
3. Add **+ MIDI**, choose your keyboard's input and use **?** to have it recognise the modulation wheel. Wire it to a **bargraph** scaled from 0 to 127.

No gamepad to hand? The **Joystick** control writes the same channels with the mouse.

## Going further

- The [user manual](MANUAL.en.md) describes every widget, block and connection.
- The [script tutorial](SCRIPT-TUTORIAL.en.md) shows how to read and write the same channels in Python, with `ui.shared`.
