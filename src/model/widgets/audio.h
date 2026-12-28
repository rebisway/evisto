// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Speaker and audio processing

#pragma once
#include "model/widget.h"

namespace model
{
	// A SVG or DXF file of the assets folder, sharp at any zoom (see drawing/drawing.h), fitted in the frame
	// A channel-controlled local speaker, playing an asset or a sustained tone.
	class SpeakerWidget : public Widget
	{
	public:
		enum class Source { File, Tone, Midi, Bus };
		WidgetType type() const override { return WidgetType::Speaker; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<SpeakerWidget>(*this); }
		Source source = Source::Bus;
		std::string file, gate = "off", pitch, volume_channel, audio_in, audio_out, device;
		double pitch_value = 440.0, volume = 35.0; // percent
		int wave = 0;
		int channels = 0;									// outputs played on: 0 stereo, 1 left, 2 right, 3 mono
		bool loop = false, sounding = false; // sounding is runtime only
		int input_count() const { return source == Source::File || source == Source::Bus ? 2 : 3; }
		std::string& input_channel(int i) { return i == 0 ? (source == Source::Bus ? audio_in : gate) : i == input_count() - 1 ? volume_channel : pitch; }
	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// Routed audio sources and processors. Native audio and MIDI ports are distinct from numeric channels.
	class AudioWidget : public Widget
	{
	public:
		enum class Kind { Player, Synth, Buzzer, Amplifier, Distortion, Echo, Delay, Reverb, Chorus, Equalizer, Recorder, AudioInput,
			Filter, Compressor, Gate, Tremolo, Flanger, Wah, Crusher, Cabinet, Saturation, Phaser, DeEsser, Convolution, Sampler, SoundFont };
		static constexpr const char* keys[] = { "AUDIO_PLAYER", "AUDIO_SYNTH", "AUDIO_BUZZER", "AUDIO_AMPLIFIER", "AUDIO_DISTORTION", "AUDIO_ECHO", "AUDIO_DELAY", "AUDIO_REVERB", "AUDIO_CHORUS", "AUDIO_EQUALIZER", "AUDIO_RECORDER", "AUDIO_INPUT",
			"AUDIO_FILTER", "AUDIO_COMPRESSOR", "AUDIO_GATE", "AUDIO_TREMOLO", "AUDIO_FLANGER", "AUDIO_WAH", "AUDIO_CRUSHER", "AUDIO_CABINET", "AUDIO_SATURATION",
			"AUDIO_PHASER", "AUDIO_DEESSER", "AUDIO_CONVOLUTION", "AUDIO_SAMPLER", "AUDIO_SOUNDFONT" };
		WidgetType type() const override { return WidgetType::Audio; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<AudioWidget>(*this); }
		Kind kind = Kind::Player;
		std::string file, audio_in, audio_out, midi_in, device, gate = "off", frequency_channel, gain_channel, drive_channel, time_channel, feedback_channel, mix_channel;
		double frequency = 440.0, gain = 35.0, drive = 12.0, delay_ms = 250.0, feedback = 35.0, mix = 50.0;
		std::string decay_channel, rate_channel, depth_channel, low_channel, mid_channel, high_channel;
		double decay = 1.5, rate = 0.8, depth = 4.0, low = 0.0, mid = 0.0, high = 0.0;
		std::string threshold_channel, ratio_channel, q_channel;
		double threshold = -24.0, ratio = 4.0, q = 0.7;		// compressor and gate (dB), ratio or bits, resonance
		int wave = 0;										// synth and buzzer: the wave; filter: its type
		std::string patch;									// synth: "cutoff=800 fm=2 ..." (core/synth.h)
		bool loop = false;
		int root = 60;										// Sampler: MIDI note recorded in the file
		int instrument = 0;									// SoundFont: instrument of the bank
		int channels = 0;									// AudioInput: 0 stereo, 1 left, 2 right, 3 mono
		double speed = 1.0;									// Player: 0.25 to 4
		std::string speed_channel, position_channel;		// Player: the position in percent of the file
		int input_count() const;
		PortType input_type(int slot) const;
		const char* input_name(int slot) const;
		std::string& input_channel(int slot);
	protected:
		void read(const json::Value& v) override;
		void write(json::Value& v) const override;
	};
}
