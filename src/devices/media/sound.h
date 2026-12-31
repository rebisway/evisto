// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Short sounds of the scripts and routed audio: miniaudio, with Media Foundation as a Windows decoder fallback.

#pragma once
#include "devices/media/audio_graph.h"
#include "devices/media/audio_io.h"
#include <string>
#include <vector>

namespace media::sound
{
	enum class Wave { Sine, Square, Triangle, Noise };
	struct Note
	{
		double frequency = 0.0;						// hertz; 0 = rest
		double duration = 0.0;						// seconds
	};

	// `owner` is the script that plays. A looping sound already played by its owner only takes the new volume, pan and pitch.
	// `pan` goes from -1 (left) to 1 (right); `pitch` is the speed of the sound: 2 is an octave higher.
	void play_file(const void* owner, const std::string& path, float volume, bool loop, float pan = 0.0f, float pitch = 1.0f);
	void play_notes(const void* owner, const std::vector<Note>& notes, Wave wave, float volume, bool loop);
	void play_tone(const void* owner, double frequency, Wave wave, float volume);
	void set_volume(const void* owner, float volume);
	bool playing(const void* owner);
	void stop(const void* owner);
	void stop_file(const void* owner, const std::string& path);
	void stop_all();
	// The owner is in front of the audience at this frame: its loops go on
	void keep(const void* owner);
	// Once a frame: starts the files decoded, drops the sounds finished and the loops no longer kept
	void update();
	// Out of real time, for the export of a video: nothing is heard, the sounds move on by mix()
	void set_offline(bool offline);
	// Adds the next `frames` samples to `out` (interleaved stereo at 44100 Hz)
	void mix(float* out, int frames);
	// Dedicated routed audio; decoded assets are attached before submitting to the consumer.
	void route(std::vector<audio::Node> nodes, std::vector<audio::MidiEvent> events);
	float audio_level(const std::string& bus);
	float speaker_level(const void* owner);
	std::vector<std::string> output_devices();
	bool output_error(const std::string& device);
	inline void set_buffer(int ms) { audio_io::set_buffer(ms); }
	inline float latency(const std::string& device) { return audio_io::latency(device); }
	audio::RecordingInfo recording(const void* owner);
	// The peaks of the file of a player, 0 to 1, and the fraction already played; false when it has not sounded yet
	bool waveform(const void* owner, std::vector<float>& peaks, float& position);
	bool select_wav(const void* owner, const std::string& path);
	using InputInfo = audio_io::InputInfo;
	std::vector<std::string> input_devices();
	InputInfo input_info(const void* owner);
	void allow_input(const void* owner, bool allow);
	// Before the end of the application
	void close();
}
