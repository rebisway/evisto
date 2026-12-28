// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What a sound widget asks of the audio engine at one tick: data only, so that the core does not depend on the engine
// (devices/media/audio_graph.h), which renders it

#pragma once
#include <cstdint>
#include "core/synth.h"
#include <memory>
#include <string>
#include <vector>

namespace media::audio
{
	class SampleQueue;
	enum class Kind { Player, Synth, Buzzer, Mixer, Amplifier, Distortion, Echo, Delay, Reverb, Chorus, Equalizer, Recorder, AudioInput, Speaker,
		Filter, Compressor, Gate, Tremolo, Flanger, Wah, Crusher, Cabinet, Saturation, Phaser, DeEsser, Convolution,		// the effects of core/dsp.h, in its order
		Sampler,					// wave is then the note recorded in the file
		SoundFont };				// wave is then the instrument of the bank
	struct Input
	{
		std::string bus;
		float gain = 1.0f;
		float pan = 0.0f;				// -1 left to 1 right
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
		std::shared_ptr<void> font; // loaded SoundFont of this node (devices/media/soundfont.h)
		float gain = 1.0f, frequency = 440.0f, drive = 1.0f, wet = 0.5f, delay_ms = 250.0f, feedback = 0.35f;
		float decay = 1.5f, chorus_rate = 0.8f, depth = 4.0f, low = 1.0f, mid = 1.0f, high = 1.0f;
		bool gate = false, loop = false, speaker = false;
		float threshold = -24.0f, ratio = 4.0f, q = 0.7f;	// effects of core/dsp.h; ratio is also the bits of the crusher
		float speed = 1.0f;				// Player: 1 as recorded
		float seek = -1.0f;				// Player: fraction of the file to jump to when it changes; negative: none
		bool is_speaker() const { return speaker || kind == Kind::Speaker; }
		int wave = 0;
		core::synth::Patch patch;		// Synth
		int channels = 0;				// AudioInput and speakers: 0 stereo, 1 left, 2 right, 3 both in mono
		bool operator==(const Node&) const = default;
	};
}
