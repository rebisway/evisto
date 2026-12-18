// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// MIDI ports of the computer, without dependency: the multimedia API on Windows, the raw MIDI devices of ALSA on Linux
// (/dev/snd/midiC*D*), CoreMIDI on macOS. An input gathers the channel messages it receives (note, controller, pitch
// bend...); an output sends them. System exclusive messages and the clock are ignored.

#pragma once
#ifndef _MIDI_H
#define _MIDI_H

#include <array>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace net::midi
{
	// status (with its channel), first and second data bytes; the second is 0 for a message of two bytes
	using Message = std::array<unsigned char, 3>;

	// The names of the ports, in the order of the system
	std::vector<std::string> inputs();
	std::vector<std::string> outputs();

	class Input
	{
	public:
		Input();
		~Input();
		Input(const Input&) = delete;
		Input& operator=(const Input&) = delete;
		// Opens the port of that name; false when there is none
		bool open(const std::string& name);
		void close();
		bool is_open() const;
		// The messages received since the last call
		std::vector<Message> take();

		struct Impl;
	private:
		std::unique_ptr<Impl> _impl;
	};

	class Output
	{
	public:
		Output();
		~Output();
		Output(const Output&) = delete;
		Output& operator=(const Output&) = delete;
		bool open(const std::string& name);
		void close();
		bool is_open() const;
		void send(const Message& m);

		struct Impl;
	private:
		std::unique_ptr<Impl> _impl;
	};

	// Bytes of a stream into messages, with the running status of MIDI; system messages are skipped
	class Parser
	{
	public:
		void feed(unsigned char byte, std::vector<Message>& out);
	private:
		unsigned char _status = 0, _data[2] = { 0, 0 };
		int _count = 0;
		bool _sysex = false;
	};
}

#endif
