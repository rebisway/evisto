# My home: the guide

Real sensors and a real lamp on a slide, through **MQTT**, the messages that home automation systems exchange: Home Assistant, Zigbee2MQTT, Tasmota, Shelly, ESPHome... No code.

## Before you start

You need an MQTT broker on your network, such as **Mosquitto**, often installed with Home Assistant. Without one, the instruments show their fixed values: the slide still looks right.

## 1. Connect to the broker

Press **Ctrl+E** for the creation mode and select the card **Home broker** at the top left.

- **Broker** and **Port**: the address of your broker, `1883` in most cases.
- **User** and **Password**: if the broker asks for them. They stay on this computer, never in the presentation: you can share the file without them.
- The first time, press **Allow the connections**. Evisto asks again each time the presentation is opened.

The light of the card turns green once connected; under it, the last message received helps you check a topic.

## 2. The topics

Each row joins a topic to a channel:

- `zigbee2mqtt/living_room` → `temperature` and `humidity`: the sensor sends a JSON message such as `{"temperature": 21.5, "humidity": 48}`; the **JSON field** picks the value.
- `zigbee2mqtt/lamp` → `lamp_state`: the state of the lamp, `ON` or `OFF`, read as 1 or 0.
- `lamp` → `zigbee2mqtt/lamp/set`, **Send**: the switch of the slide sends `{"state": "ON"}` or `{"state": "OFF"}`.

Put the names of your own devices in place of `living_room` and `lamp`. A topic read may hold wildcards: `+` for one level, `#` for all those that follow.

## 3. During the talk

Click the switch: the lamp turns on, and the LED shows its answer. The thermometer and the ring follow the sensor.

## Ideas

- A **threshold** block on `temperature` and a **Send** row: a fan that starts above 25 °C.
- A **text** with `{{temperature:.1f}} °C` in a sentence.
- A script reads the same values in `ui.shared["temperature"]`.
