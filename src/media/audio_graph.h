// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace media::audio
{
	constexpr int rate = 44100, block_size = 256;
	// MIDI events keep their source identity, so releasing one instrument never releases another.
	struct MidiEvent
	{
		std::string bus;
		uintptr_t source = 0;
		std::array<unsigned char, 3> bytes{};
		uint64_t serial = 0;
	};
	enum class Kind { Player, Synth, Buzzer, Mixer, Amplifier, Distortion, Echo, Delay, Reverb, Chorus, Equalizer, Recorder, Speaker };
	struct RecordingInfo
	{
		float seconds = 0.0f;
		bool recording = false, error = false;
		std::string path;
	};
	struct Input
	{
		std::string bus;
		float gain = 1.0f;
		bool operator==(const Input&) const = default;
	};
	struct Node
	{
		uintptr_t id = 0;
		Kind kind = Kind::Player;
		std::vector<Input> inputs;
		std::string output, midi, file;
		std::shared_ptr<const std::vector<int16_t>> pcm; // decoded interleaved stereo PCM, shared without copying
		float gain = 1.0f, frequency = 440.0f, drive = 1.0f, wet = 0.5f, delay_ms = 250.0f, feedback = 0.35f;
		float decay = 1.5f, chorus_rate = 0.8f, depth = 4.0f, low = 1.0f, mid = 1.0f, high = 1.0f;
		bool gate = false, loop = false;
		int wave = 0;
		bool operator==(const Node&) const = default;
	};
	// The GUI submits immutable configurations and MIDI events. Only the consumer thread renders.
	class Graph
	{
	public:
		Graph();
		~Graph();
		void submit(std::vector<Node> nodes, std::vector<MidiEvent> events);
		void mix(float* out, int frames);
		void reset(); // with the consumer stopped
		float level(const std::string& bus) const;
		RecordingInfo recording(uintptr_t id) const;
		bool select_wav(uintptr_t id, const std::string& path);
	private:
		struct Impl;
		std::unique_ptr<Impl> _impl;
	};
}
