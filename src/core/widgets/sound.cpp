// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/sound.h"
#include "core/widgets/devices.h"
#include "core/widgets/input.h"
#include "common/json.h"
#include <algorithm>
#include <cmath>

namespace core
{
	namespace
	{
		namespace audio = media::audio;

		// A setting, taken from its channel when it has one with a value
		struct Setting
		{
			std::string channel;
			double fallback = 0.0, min = 0.0, max = 100.0;

			float read(const Context& context) const
			{
				double v = fallback;
				if (!channel.empty())
					if (const Value value = context.read(channel); !std::holds_alternative<std::monostate>(value))
						v = number_of(value);
				return (float)std::clamp(std::isfinite(v) ? v : fallback, min, max);
			}
		};

		// Gain of a level in decibels
		float decibels(float db) { return std::pow(10.0f, db / 20.0f); }

		// The widget publishes what is heard of it on "PROBE/level"
		void publish_level(Context& context, Devices& devices, const std::string& probe, Place place)
		{
			const std::string channel = probe + "/level";
			const double level = devices.level(place);
			if (context.read(channel) != Value(level))
				context.write({ channel, level });
		}

		bool on(const Context& context, const std::string& channel) { return !channel.empty() && number_of(context.read(channel)) != 0.0; }

		// Plays a bus, a file or a tone
		struct Speaker : Widget
		{
			Devices* devices = nullptr;
			Place place;
			audio::Node node;					// what does not change from a tick to the next
			std::string gate;
			Setting volume, pitch;
			bool note = false;					// the pitch is a MIDI note
			bool continuous() const override { return true; }
			std::vector<std::string> inputs() const override { return { gate, volume.channel, pitch.channel }; }

			void update(Context& context, std::any&, double) const override
			{
				audio::Node n = node;
				n.gain = volume.read(context) / 100.0f;
				if (n.kind != audio::Kind::Speaker)
					n.gate = on(context, gate);
				if (n.kind == audio::Kind::Buzzer)
				{
					// the level of a tone follows that of the files
					n.gain *= 30000.0f / (32768.0f * 0.7f);
					const float value = pitch.read(context);
					n.frequency = note ? 440.0f * std::pow(2.0f, (value - 69.0f) / 12.0f) : value;
					n.gate = n.gate && value > 0.0f;
				}
				devices->sound(place, &n);
				publish_level(context, *devices, probe, place);
			}
			void idle(Context&, std::any&) const override { devices->sound(place, nullptr); }
		};

		// An instrument, a pedal, the recorder or an input of the audio graph
		struct Audio : Widget
		{
			Devices* devices = nullptr;
			Place place;
			audio::Node node;
			std::string gate, audio_in;
			Setting frequency, gain, drive, mix, time, feedback, decay, rate, depth, low, mid, high, speed, threshold, ratio, q;
			std::string position;				// Player: channel, in percent of the file
			bool continuous() const override { return true; }
			std::vector<std::string> inputs() const override
			{
				return { gate, frequency.channel, gain.channel, drive.channel, mix.channel, time.channel, feedback.channel,
					decay.channel, rate.channel, depth.channel, low.channel, mid.channel, high.channel, speed.channel, position };
			}

			bool recorder() const { return node.kind == audio::Kind::Recorder; }
			bool capture() const { return node.kind == audio::Kind::AudioInput; }
			// The processors of a signal, which let it through when they are not enabled
			bool pedal() const { return node.kind >= audio::Kind::Distortion && node.kind < audio::Kind::Sampler && !recorder() && !capture(); }

			void send(const Context& context, bool active) const
			{
				audio::Node n = node;
				n.gate = on(context, gate);
				if (recorder())
					n.gate = n.gate && active && !audio_in.empty();
				if (capture())
					n.gate = n.gate && active && !n.output.empty();
				n.frequency = frequency.read(context);
				if (n.kind == audio::Kind::Player || n.kind == audio::Kind::Synth || n.kind == audio::Kind::Sampler || n.kind == audio::Kind::SoundFont || n.kind == audio::Kind::Buzzer || capture())
					n.gain = gain.read(context) / 100.0f;
				else
					n.inputs = { { audio_in, 1.0f } };
				if (n.kind == audio::Kind::Amplifier)
					n.gain = decibels(gain.read(context));
				n.drive = decibels(drive.read(context));
				n.wet = active ? mix.read(context) / 100.0f : 0.0f;
				n.delay_ms = time.read(context);
				n.feedback = std::min(0.95f, feedback.read(context) / 100.0f);
				n.decay = decay.read(context);
				n.chorus_rate = rate.read(context);
				n.depth = depth.read(context);
				n.low = decibels(low.read(context));
				n.mid = decibels(mid.read(context));
				n.high = decibels(high.read(context));
				if (n.kind >= audio::Kind::Filter)
				{
					n.frequency = frequency.read(context);
					n.threshold = threshold.read(context);
					n.ratio = ratio.read(context);
					n.q = q.read(context);
				}
				if (n.kind == audio::Kind::Equalizer)
					n.wet = active ? 1.0f : 0.0f;
				if (n.kind == audio::Kind::Player)
				{
					n.speed = speed.read(context);
					if (!position.empty())
						if (const Value value = context.read(position); !std::holds_alternative<std::monostate>(value))
							n.seek = (float)std::clamp(number_of(value) / 100.0, 0.0, 1.0);
				}
				devices->sound(place, &n);
			}
			void update(Context& context, std::any&, double) const override
			{
				send(context, true);
				publish_level(context, *devices, probe, place);
			}
			void idle(Context& context, std::any&) const override
			{
				// recorders and inputs keep their node, gated off, so that a take is not lost
				if (pedal() || recorder() || capture())
					send(context, false);
				else
					devices->sound(place, nullptr);
			}
		};

		// Mixes audio buses, each with the level of one of its channels
		struct Mixer : InitialValues
		{
			Devices* devices = nullptr;
			Place place;
			std::string output;
			Setting master;
			std::vector<std::pair<std::string, Setting>> strips;		// audio bus, level
			std::vector<std::string> inputs() const override
			{
				std::vector<std::string> names{ master.channel };
				// each strip also reads "name_mute", "name_solo" and "name_pan"
				for (const auto& [bus, level] : strips)
					for (const char* suffix : { "", "_mute", "_solo", "_pan" })
						names.push_back(level.channel + suffix);
				return names;
			}

			void update(Context& context, std::any& state, double dt) const override
			{
				InitialValues::update(context, state, dt);
				auto ratio = [&](const Setting& s) { return (float)((s.read(context) - s.min) / std::max(s.max - s.min, 1e-6)); };
				audio::Node n;
				n.kind = audio::Kind::Mixer;
				n.output = output;
				const auto soloed = [&](const auto& strip) { return truth(context.read(strip.second.channel + "_solo")); };
				const bool solo = std::any_of(strips.begin(), strips.end(), soloed);
				for (const auto& strip : strips)
				{
					const auto& [bus, level] = strip;
					const bool silent = truth(context.read(level.channel + "_mute")) || (solo && !soloed(strip));
					const float pan = (float)std::clamp(number_of(context.read(level.channel + "_pan")) / 100.0, -1.0, 1.0);
					n.inputs.push_back({ bus, silent ? 0.0f : ratio(level), pan });
				}
				n.gain = ratio(master);
				devices->sound(place, &n);
				publish_level(context, *devices, probe, place);
			}
			void idle(Context&, std::any&) const override { devices->sound(place, nullptr); }
		};
	}

	std::unique_ptr<Widget> create_speaker(const json::Value& w, const Source& source)
	{
		if (!source.devices)
			return std::make_unique<Widget>();
		auto speaker = std::make_unique<Speaker>();
		speaker->devices = source.devices;
		speaker->place = source.place;
		audio::Node& n = speaker->node;
		const std::string mode = w.str("source");
		n.speaker = true;
		n.device = w.str("device");
		n.channels = std::clamp((int)w.num("channels"), 0, 3);
		speaker->volume = { w.str("volume_channel"), std::clamp(w.num("volume", 35.0), 0.0, 100.0), 0.0, 100.0 };
		if (mode == "bus")
		{
			const std::string in = w.str("audio_in");
			if (in.empty())
				return std::make_unique<Widget>();
			n.kind = audio::Kind::Speaker;
			n.output = w.str("audio_out");
			n.inputs = { { in, 1.0f } };
			return speaker;
		}
		speaker->gate = w.str("gate", "off");
		if (mode == "tone" || mode == "midi")
		{
			speaker->note = mode == "midi";
			n.kind = audio::Kind::Buzzer;
			n.wave = std::clamp((int)w.num("wave"), 0, 4);
			speaker->pitch = { w.str("pitch"), w.num("pitch_value", speaker->note ? 0.0 : 440.0), 0.0, speaker->note ? 127.0 : 20000.0 };
		}
		else
		{
			n.kind = audio::Kind::Player;
			n.file = w.str("file");
			n.loop = w.flag("loop");
		}
		return speaker;
	}

	std::unique_ptr<Widget> create_audio(const json::Value& w, const Source& source)
	{
		if (!source.devices)
			return std::make_unique<Widget>();
		using K = audio::Kind;
		// in the order of the kinds of the presentation
		static constexpr K kinds[] = { K::Player, K::Synth, K::Buzzer, K::Amplifier, K::Distortion, K::Echo, K::Delay, K::Reverb, K::Chorus, K::Equalizer, K::Recorder, K::AudioInput,
			K::Filter, K::Compressor, K::Gate, K::Tremolo, K::Flanger, K::Wah, K::Crusher, K::Cabinet, K::Saturation, K::Phaser, K::DeEsser, K::Convolution, K::Sampler, K::SoundFont };
		auto a = std::make_unique<Audio>();
		a->devices = source.devices;
		a->place = source.place;
		audio::Node& n = a->node;
		n.kind = kinds[std::clamp((int)w.num("kind"), 0, (int)std::size(kinds) - 1)];
		n.output = w.str("audio_out");
		n.midi = w.str("midi_in");
		n.device = w.str("device");
		n.channels = n.kind == K::AudioInput ? std::clamp((int)w.num("channels"), 0, 3) : 0;
		n.file = n.kind == K::Player || n.kind == K::Convolution || n.kind == K::Sampler || n.kind == K::SoundFont ? w.str("file") : "";
		n.loop = w.flag("loop");
		n.wave = std::clamp((int)w.num("wave"), 0, 5);		// the wave, or the type of the filter
		n.patch = core::synth::parse(w.str("patch"));
		if (n.kind == K::Sampler)
			n.wave = std::clamp((int)w.num("root", 60.0), 0, 127);
		if (n.kind == K::SoundFont)
			n.wave = std::max((int)w.num("instrument"), 0);
		a->gate = w.str("gate", n.kind == K::Synth || n.kind == K::Sampler || n.kind == K::SoundFont || n.kind == K::AudioInput ? "on" : "off");
		a->audio_in = w.str("audio_in");
		auto setting = [&](const char* channel, const char* key, double fallback, double min, double max) {
			return Setting{ w.str(channel), w.num(key, fallback), min, max };
		};
		a->frequency = setting("frequency_channel", "frequency", 440.0, 8.0, 20000.0);
		a->gain = n.kind == K::Amplifier ? setting("gain_channel", "gain", 0.0, -60.0, 30.0) : setting("gain_channel", "gain", 35.0, 0.0, 100.0);
		a->drive = setting("drive_channel", "drive", 12.0, 0.0, 60.0);
		a->mix = setting("mix_channel", "mix", 50.0, 0.0, 100.0);
		a->time = setting("time_channel", "delay_ms", 250.0, 1.0, 2000.0);
		a->feedback = setting("feedback_channel", "feedback", 35.0, 0.0, 100.0);
		a->decay = setting("decay_channel", "decay", 1.5, 0.1, 10.0);
		a->rate = setting("rate_channel", "rate", 0.8, 0.1, 5.0);
		a->depth = setting("depth_channel", "depth", 4.0, 0.0, 10.0);
		a->low = setting("low_channel", "low", 0.0, -24.0, 24.0);
		a->mid = setting("mid_channel", "mid", 0.0, -24.0, 24.0);
		a->high = setting("high_channel", "high", 0.0, -24.0, 24.0);
		a->threshold = setting("threshold_channel", "threshold", -24.0, -60.0, 0.0);
		a->ratio = setting("ratio_channel", "ratio", 4.0, 1.0, 20.0);
		a->q = setting("q_channel", "q", 0.7, 0.1, 20.0);
		a->speed = setting("speed_channel", "speed", 1.0, 0.25, 4.0);
		a->position = w.str("position_channel");
		return a;
	}

	std::unique_ptr<Widget> create_mixer(const json::Value& w, const Source& source, InitialValues values)
	{
		auto mixer = std::make_unique<Mixer>();
		static_cast<InitialValues&>(*mixer) = std::move(values);
		mixer->devices = source.devices;
		mixer->place = source.place;
		mixer->output = w.str("audio_out");
		const double a = w.num("min", 0.0), b = w.num("max", 100.0), min = std::min(a, b), max = std::max(a, b);
		auto level = [&](const std::string& channel) { return Setting{ channel, w.num("value"), min, max }; };
		mixer->master = level(w.str("channel"));
		const auto &buses = w.get("audio_inputs").items, &strips = w.get("options").items;
		for (size_t i = 0; i < buses.size() && i < strips.size(); i++)
			mixer->strips.emplace_back(buses[i].string, level(strips[i].string));
		return mixer;
	}
}
