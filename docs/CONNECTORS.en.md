# Connectors

The **Connection** widget (category *Inputs / outputs*) links the channels of the presentation to devices, services or files, without code. Channels feed instruments, `{{channel}}` texts and scripts; controls and forms write them.

*Français : [CONNECTORS.fr.md](CONNECTORS.fr.md).*

## Common to every link

Each row joins a **topic** to a **channel**: `direction` is `receive` (the topic writes the channel) or `send` (the channel is sent).

| Member of a row | Meaning |
|---|---|
| `field` | path of the value in a JSON message |
| `words` | sends ON / OFF instead of 1 / 0 |
| `retain` | MQTT: the broker keeps the last value |
| `unit` | unit shown |
| `range` | `[device min, device max, channel min, channel max]`: scaling |
| `safe` | safe value |

On the connection: `read_only` sends nothing, `silence` (seconds) flags a silent device and applies the safe values.

**Consent**: nothing starts without your agreement, asked again at each opening. User names and passwords stay on the computer, never in the presentation. Gamepads need no consent.

**Checking**: **View > Connections** shows the state, errors and last messages; **Record** then **Stop and replay** replaces the device with the values received.

The examples below are widgets as written in `presentation.json` (without `frame`).

## MQTT

`host`, `port` (1883, 8883 with `tls`), `qos`, `client_id`. Received topics accept the wildcards `+` and `#`. `ON`, `true`, `open` count as 1.

```json
{"type": "connection", "protocol": "mqtt", "host": "localhost", "port": 1883, "rows": [
  {"topic": "zigbee2mqtt/living_room", "field": "temperature", "channel": "temperature", "direction": "receive"},
  {"topic": "zigbee2mqtt/lamp/set", "field": "state", "channel": "lamp", "direction": "send", "words": true}]}
```

## HTTP

`host`, `port`, `path`, `period`, `tls`. Received: the topic is a JSON path in the answer. Sent: an address with `{value}` or `{on}`, preceded by `POST` or `PUT` and followed by the body if needed.

```json
{"type": "connection", "protocol": "http", "host": "192.168.1.40", "port": 80, "path": "/rpc/Switch.GetStatus?id=0", "period": 2, "rows": [
  {"topic": "apower", "channel": "power", "direction": "receive"},
  {"topic": "/relay/0?turn={on}", "channel": "relay", "direction": "send"}]}
```

## WebSocket

`host`, `port`, `path`. Received: a name or JSON path (empty: the whole message). Sent: a name (`{"speed": 3}`) or a whole message with `{value}` / `{on}`.

```json
{"type": "connection", "protocol": "websocket", "host": "localhost", "port": 8080, "path": "/ws", "rows": [
  {"topic": "data.temp", "channel": "temperature", "direction": "receive"},
  {"topic": "speed", "channel": "speed", "direction": "send"}]}
```

## UDP and OSC

`host`, `port` (recipient), `listen` (port listened on). UDP: `name=value`, JSON or CSV lines. OSC: the topic is an address, `:2` for its second argument.

```json
{"type": "connection", "protocol": "osc", "host": "192.168.1.20", "port": 9000, "listen": 8000, "rows": [
  {"topic": "/1/fader1", "channel": "level", "direction": "receive"}]}
```

## Modbus TCP and RTU

`protocol` `modbus` (`host`, `port`) or `modbus_rtu` (`serial_port`, `baud`, `even_parity`), with `unit` and `period`. Topic: a point (`hr100`, `ir5`, `co3`, `di2`), followed by `s` (signed) or `f` (real).

```json
{"type": "connection", "protocol": "modbus", "host": "192.168.1.50", "port": 502, "unit": 1, "period": 1, "rows": [
  {"topic": "hr100", "channel": "speed", "direction": "receive", "range": [0, 1000, 0, 100]},
  {"topic": "co3", "channel": "pump", "direction": "send", "safe": 0}]}
```

## Serial (text)

`serial_port`, `baud`. Topic: a name in the lines received (`t` in `t=21.5`) or the place of a number (`0`, `1`). Sent: `name=value`.

```json
{"type": "connection", "protocol": "serial", "serial_port": "COM3", "baud": 115200, "rows": [
  {"topic": "t", "channel": "temperature", "direction": "receive"},
  {"topic": "led", "channel": "led", "direction": "send"}]}
```

## Serial (binary)

`frame_header`, `frame_length`, `frame_check` (0 none, 1 sum, 2 XOR, 3 CRC-16). Received: `position:type` (`2:u16`, `4:i16be`, `6:f32`). Sent: a message with `{u8}`.

```json
{"type": "connection", "protocol": "serial_binary", "serial_port": "COM4", "baud": 115200,
 "frame_header": "AA 55", "frame_length": 8, "frame_check": 1, "rows": [
  {"topic": "2:u16", "channel": "rpm", "direction": "receive"},
  {"topic": "AA 55 01 {u8}", "channel": "command", "direction": "send"}]}
```

## MIDI

`midi_in`, `midi_out` (port names), `midi_in_bus`, `midi_out_bus`. Topic: `cc7`, `note60`, `bend`, `program`, `pressure`, `keys`; `/2` for channel 2 only.

```json
{"type": "connection", "protocol": "midi", "midi_in": "nanoKONTROL2", "midi_out": "", "rows": [
  {"topic": "cc7", "channel": "volume", "direction": "receive"}]}
```

## Gamepad

Read only. `device`: 0 for the first one. Topic: `left_x`, `a`, `axis2`, `button5`…

```json
{"type": "connection", "protocol": "gamepad", "device": 0, "rows": [
  {"topic": "left_x", "channel": "steer", "direction": "receive"}]}
```

## HID

Windows and Linux. `hid_device` (`vendor:product`). Fields and messages as for binary serial, on the reports.

```json
{"type": "connection", "protocol": "hid", "hid_device": "046d:c216", "rows": [
  {"topic": "1:u8", "channel": "knob", "direction": "receive"}]}
```

## Bluetooth LE

Windows, paired device. `ble_device`, `period`. Received: a characteristic UUID, with `/position:type` for one field. Sent: UUID then bytes (`ff01 01 {u8}`).

```json
{"type": "connection", "protocol": "ble", "ble_device": "AA:BB:CC:DD:EE:FF", "period": 5, "rows": [
  {"topic": "2a19", "channel": "battery", "direction": "receive"}]}
```

## File

`file` (`.txt`, `.log`, `.csv`, `.json` of the presentation folder), `file_mode`: 0 text, 1 log (a dated line at each change, or at each rise of the `trigger` channel), 2 JSON (the topic is a key). Writing requires **Allow writing on this computer**.

```json
{"type": "connection", "protocol": "file", "file": "machine.json", "file_mode": 2, "rows": [
  {"topic": "limits.max", "channel": "machine_max", "direction": "receive"}]}
```

## Databases

**Database** protocol of the Connection widget. Evisto holds no database: a **module**, a program apart in the `connectors/` folder, talks to one database system. Evisto ships none: modules are downloaded from the [evisto-modules](https://github.com/rebisway/evisto-modules) repository, on request, with the **Available modules** and **Install the module** buttons of the panel. A package is signed; it is installed in the data folder of the user, with an example added to the examples menu. The first module is **SQLite** (Windows).

- **Database file**: a file of the folder of the presentation (relative path) or of any local or network folder (`\\server\share\base.db`).
- **Writing**: a row which **sends** holds an `UPDATE`, a `DELETE`, a `CREATE TABLE` or a `DROP TABLE` (a `DROP TABLE` erases the table for good). With `{value}` or `{on}` it runs at each change of the channel; without, at each rise (a button). Nothing is written at the opening. A presentation whose connections are allowed can change any base your account reaches. On a network share, avoid several computers writing at once.
- **Period**: the queries are asked again at this pace.
- One row: a `SELECT` **query**, a **column** (empty: the first) and a channel. The first row of the result is read.
- The connections have to be allowed.

A module is named `evisto-db-<name>` and exchanges one JSON object per line: `hello`, `open` (`source`), `execute` (`sql`, `value`), `query` (`sql`, answered with `columns` and `rows`), `close`. A failure is answered `{"id", "error": {"message"}}`.

**Help ▸ Modules** lists the modules: install, update, uninstall. **Install from a file** takes the zip of a module written by someone else, after a confirmation when it is not signed.

Writing a module: a zip holding `module.json` (`name` in lower case, `version`, `protocol`: 1, optional `example`) and the program `evisto-db-<name>.exe`, which follows the protocol above.

**PostgreSQL** (module `postgresql`): host, port, base, user and password, saved only encrypted (AES-256-GCM) with the passphrase of the presentation, asked at the opening and never saved. A forgotten passphrase means typing the data again. Encryption on Windows only. `open` takes `host`, `port`, `base`, `user`, `password`, `write`.

**The whole result**: a receiving row whose column is `*` makes the result (1000 rows at most) a table named like its channel, which holds the number of rows. A **Data** widget picks it under **Database** and shows it as a table or a chart.

**Inserting**: a sending row `INSERT INTO measures VALUES ({speed}, {temperature})`; `{name}` takes the value of that channel when it is sent. Without `{value}` nor `{on}`, the statement runs at each rise of the channel of the row (a button).

Once connected, the panel lists the **tables** and their columns: a click adds the row which reads them. The PostgreSQL module brings an example, which creates the table `evisto_example`, adds measures to it and plots them.

**SQL Server** (module `sqlserver`): server, port (ignored for `server\instance` or `(localdb)\name`), base, user and password; without a user, the Windows account. It uses the ODBC driver of the computer (18, 17, else the one of Windows; LocalDB needs 17 or 18). When reading, each query is rolled back afterwards, as there is no read only session.
