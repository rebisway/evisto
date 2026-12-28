// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Links with devices

#pragma once
#include "model/widget.h"

namespace model
{
	// A link to the world outside, without code: each row joins a topic of an MQTT broker to a channel, one way or the
	// other. The name and the password of the broker are kept in the preferences of the computer, never in the presentation
	class ConnectionWidget : public Widget
	{
	public:
		struct Row
		{
			std::string topic;						// wildcards + and # when it is read
			std::string channel;
			std::string field;						// a JSON message: the path of the value in it ("temperature", "state")
			bool send = false;						// false: the topic writes the channel; true: the channel is sent to the topic
			bool words = false;						// sent as ON / OFF instead of 1 / 0
			bool retain = false;					// sent: the broker keeps the last value for those who come later
			std::string unit;						// of the channel, shown beside its value
			bool scaled = false;					// the range of the device is converted into the range of the channel
			double device[2] = { 0.0, 100.0 }, range[2] = { 0.0, 1.0 };
			// Safe value: given to the channel of a received row when the device falls silent, sent to the device of a
			// sending row when the connection closes
			bool has_safe = false;
			double safe = 0.0;
			// A value received, held within the range of the channel; and a value of the channel as the device takes it
			double to_channel(double v) const { return convert(v, device, range); }
			double to_device(double v) const { return convert(v, range, device); }
		private:
			double convert(double v, const double (&from)[2], const double (&to)[2]) const
			{
				if (!scaled || from[0] == from[1])
					return v;
				const double at = (v - from[0]) / (from[1] - from[0]);
				return to[0] + (at < 0.0 ? 0.0 : at > 1.0 ? 1.0 : at) * (to[1] - to[0]);
			}
		};
		WidgetType type() const override { return WidgetType::Connection; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ConnectionWidget>(*this); }

		// Mqtt: a broker of the network. Gamepad: a joystick or a gamepad plugged into this computer, read only; the topic of a
		// row is then the name of an input (left_x, a, axis2, button5...). Midi: the ports of this computer named midi_in and
		// midi_out; the topic of a row is a message (cc7, note60, bend, program, with /2 for a single MIDI channel). See
		// ui/app_connections. Serial: a serial port of this computer read line by line (name=value, name:value, CSV,
		// JSON); the topic of a row is a name of the line, or the place of a figure in it (0, 1...)
		// Modbus: the points of a device of the network (hr100, ir5, co3, di2), see net/poller. Http: a JSON page of host:port
		// at `path`, read every `period`; the topic of a received row is a path in it, that of a sent row a path asked for
		// with {value} in it. Udp: datagrams of lines read like those of a serial port, sent to host:port; Osc: the topic of a
		// row is an address (/1/fader1), with :2 for its second argument. Both listen on the port `listen`.
		// Websocket: the text messages of ws://host:port/path; a received row is a name or a JSON path of a message, a sent
		// row a name (sent as {"name": value}) or a whole message with {value} or {on} in it
		enum class Protocol { Mqtt, Gamepad, Midi, Serial, Modbus, Http, Udp, Osc, Websocket, ModbusRtu, SerialBinary, Hid, Ble, File, Database };
		// Database: `driver` names the module (connectors/evisto-db-<driver>), `file` the base, a file of the folder of the
		// presentation, read every `period`; the topic of a row is a SELECT, its field a column (empty: the first)
		// File: a file of the folder of the presentation. Text: its content in the channels received, the channels sent
		// written into it. Log: a dated line with the values sent, at each change or at each rise of `trigger`. Json: the
		// topic of a row is a key of the file ("limits.max"), read for the rows received and written for the rows sent
		enum class FileMode { Text, Log, Json };
		std::string driver = "sqlite";
		// A server (every module but sqlite): host, port, file (the name of the base), user and password are saved only
		// sealed with the passphrase of the presentation, in `secret`; `locked` until it is given
		std::string db_user, db_password, secret;
		bool locked = false;
		bool server() const { return protocol == Protocol::Database && driver != "sqlite"; }
		bool unlock();								// false: not the passphrase which sealed them
		void seal();								// after a change; without a passphrase nothing is kept
		std::string file;
		FileMode file_mode = FileMode::Text;
		std::string trigger;
		Protocol protocol = Protocol::Mqtt;
		int device = 0;								// Gamepad: the place of the device, 0 for the first one plugged in
		std::string midi_in_bus, midi_out_bus;
		std::string midi_in, midi_out;				// Midi: the names of the ports, empty for none
		std::string serial_port;					// Serial: COM3, /dev/ttyUSB0...
		int baud = 115200;
		// SerialBinary (see net/binary): frames of frame_length bytes which start with frame_header (hexadecimal); the topic
		// of a received row is a field (2:u16), that of a sent row a message (AA 01 {u8})
		std::string frame_header = "AA 55";
		int frame_length = 8;
		int frame_check = 0;						// 0 none, 1 sum, 2 xor, 3 CRC-16
		// Hid: the device as vendor:product; the rows as SerialBinary, on the reports
		std::string hid_device;
		// Ble: the address of a paired device; a received row is a characteristic (2a19, 2a37/1:u8), a sent row a
		// characteristic and the bytes written to it (ff01 01 {u8}); read every `period` when it does not notify
		std::string ble_device;
		bool even_parity = false;					// ModbusRtu; its points are those of Modbus
		int unit = 1;								// Modbus: the unit identifier
		std::string path = "/";					// Http: the page read
		double period = 1.0;						// Modbus, Http: seconds between two readings
		std::string host = "localhost";
		int port = 1883;
		bool secure = false;						// Mqtt, Http: over TLS
		int qos = 0;								// Mqtt: quality of service, 0 or 1
		int listen = 8000;							// Udp, Osc: the port of this computer that receives, 0 for none
		std::string client_id;						// empty: one is made up
		// A recording played in place of the device, in assets/: lines of "seconds,channel,value"; empty: the device
		std::string replay;
		std::vector<Row> rows;
		bool read_only = false;						// nothing is sent to the device
		double silence = 0.0;						// seconds without a message after which the device is silent; 0: never
		bool shown = false;							// drawn during the talk; always in the creation mode
		std::string label;

		// The broker, as the preferences name its credentials: host:port
		std::string broker() const { return host + ":" + std::to_string(port); }

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
