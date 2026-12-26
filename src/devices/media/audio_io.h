// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "devices/media/audio_graph.h"

namespace media::audio_io
{
	struct InputInfo { bool allowed = false, running = false, error = false; };
	std::vector<std::string> input_devices();
	std::vector<std::string> output_devices();
	bool output_error(const std::string& device);
	// Size of the buffers of the devices in milliseconds, 0 for the choice of the system
	void set_buffer(int ms);
	// Estimated delay of a playing output in milliseconds; 0 when it is not playing
	float latency(const std::string& device);
	InputInfo input_info(const void* owner);
	void allow_input(const void* owner, bool allow);
	void route(std::vector<audio::Node> nodes, std::vector<audio::MidiEvent> events);
	void reset();
	void offline(bool enabled);
	void mix(float* out, int frames);
	float level(const std::string& bus);
	bool samples(const std::string& bus, std::vector<float>& out);
	float speaker_level(const void* owner);
	audio::RecordingInfo recording(const void* owner);
	bool player(const void* owner, std::shared_ptr<const std::vector<int16_t>>& pcm, float& position);
	bool select_wav(const void* owner, const std::string& path);
}
