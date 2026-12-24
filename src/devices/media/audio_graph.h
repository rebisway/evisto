// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace media::audio
{
	constexpr int rate = 44100, block_size = 256;
	using DeviceMix = std::map<std::string, std::array<float, block_size * 2>>;
	// MIDI events keep their source identity, so releasing one instrument never releases another.
	struct MidiEvent
	{
		std::string bus;
		uintptr_t source = 0;
		std::array<unsigned char, 3> bytes{};
		uint64_t serial = 0;
	};
	enum class Kind { Player, Synth, Buzzer, Mixer, Amplifier, Distortion, Echo, Delay, Reverb, Chorus, Equalizer, Recorder, AudioInput, Speaker };
	// Bounded stereo queue. Capture/playback callbacks never allocate or render the graph.
	class SampleQueue
	{
	public:
		void push(const float* samples, int frames);
		void read(float* samples, int frames);
		int available() const;
		void clear();
	private:
		static constexpr int capacity = 8192;
		std::array<float, capacity * 2> _samples{};
		int _first = 0, _count = 0;
		mutable std::mutex _mutex;
	};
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
		std::string output, midi, file, device;
		std::shared_ptr<SampleQueue> capture;
		std::shared_ptr<const std::vector<int16_t>> pcm; // decoded interleaved stereo PCM, shared without copying
		float gain = 1.0f, frequency = 440.0f, drive = 1.0f, wet = 0.5f, delay_ms = 250.0f, feedback = 0.35f;
		float decay = 1.5f, chorus_rate = 0.8f, depth = 4.0f, low = 1.0f, mid = 1.0f, high = 1.0f;
		bool gate = false, loop = false, speaker = false;
		bool is_speaker() const { return speaker || kind == Kind::Speaker; }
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
		void mix_outputs(DeviceMix& outputs); // one block, routed by output device
		void reset(); // with the consumer stopped
		float level(const std::string& bus) const;
		float node_level(uintptr_t id) const;
		RecordingInfo recording(uintptr_t id) const;
		bool select_wav(uintptr_t id, const std::string& path);
	private:
		struct Impl;
		std::unique_ptr<Impl> _impl;
	};
}
