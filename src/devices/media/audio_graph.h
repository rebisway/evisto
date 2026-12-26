// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "core/sound_node.h"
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
	constexpr int scope_size = 2048;				// last mono samples kept for each bus, for the analyzers
	using DeviceMix = std::map<std::string, std::array<float, block_size * 2>>;
	// MIDI events keep their source identity, so releasing one instrument never releases another.
	struct MidiEvent
	{
		std::string bus;
		uintptr_t source = 0;
		std::array<unsigned char, 3> bytes{};
		uint64_t serial = 0;
	};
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
		// The last scope_size samples of a bus, oldest first; false when nothing plays on it
		bool samples(const std::string& bus, std::vector<float>& out) const;
		RecordingInfo recording(uintptr_t id) const;
		// The samples of a player and the fraction already played; false when it has none
		bool player(uintptr_t id, std::shared_ptr<const std::vector<int16_t>>& pcm, float& position) const;
		bool select_wav(uintptr_t id, const std::string& path);
	private:
		struct Impl;
		std::unique_ptr<Impl> _impl;
	};
}
