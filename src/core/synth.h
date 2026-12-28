// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The voice of the synthesizer: an oscillator, a frequency modulator, a low pass filter and a low frequency oscillator

#pragma once
#include "core/dsp.h"
#include "core/wavetable.h"
#include <cstdint>
#include <sstream>
#include <string>

namespace core::synth
{
	// Settings written as "cutoff=800 res=4 fm=2 ratio=2 lfo=5 vibrato=0.3". A word left out keeps its value here,
	// which leaves the plain oscillator
	struct Patch
	{
		float attack = 5.0f, release = 80.0f;		// ms
		float fm = 0.0f, ratio = 2.0f;				// depth of the modulation in radians, frequency of the modulator over the note
		float cutoff = 0.0f, resonance = 0.7f;		// Hz; 0: no filter
		float lfo = 5.0f;							// Hz
		float vibrato = 0.0f, tremolo = 0.0f, sweep = 0.0f;	// semitones, share of the volume, octaves of the cutoff
		float table = 0.0f, morph = 0.0f;			// wave 5: position in the wavetable, and how far the LFO moves it
		bool operator==(const Patch&) const = default;
	};

	inline Patch parse(const std::string& text)
	{
		Patch p;
		std::istringstream words(text);
		for (std::string word; words >> word;)
		{
			const size_t equal = word.find('=');
			if (equal == std::string::npos)
				continue;
			const std::string key = word.substr(0, equal);
			const float v = (float)std::strtod(word.c_str() + equal + 1, nullptr);
			if (!std::isfinite(v))
				continue;
			if (key == "attack") p.attack = std::clamp(v, 1.0f, 5000.0f);
			else if (key == "release") p.release = std::clamp(v, 1.0f, 5000.0f);
			else if (key == "fm") p.fm = std::clamp(v, 0.0f, 20.0f);
			else if (key == "ratio") p.ratio = std::clamp(v, 0.1f, 16.0f);
			else if (key == "cutoff") p.cutoff = std::clamp(v, 0.0f, 20000.0f);
			else if (key == "res") p.resonance = std::clamp(v, 0.1f, 20.0f);
			else if (key == "lfo") p.lfo = std::clamp(v, 0.0f, 30.0f);
			else if (key == "vibrato") p.vibrato = std::clamp(v, 0.0f, 12.0f);
			else if (key == "tremolo") p.tremolo = std::clamp(v, 0.0f, 1.0f);
			else if (key == "table") p.table = std::clamp(v, 0.0f, 4.0f);
			else if (key == "morph") p.morph = std::clamp(v, 0.0f, 4.0f);
			else if (key == "sweep") p.sweep = std::clamp(v, 0.0f, 6.0f);
		}
		return p;
	}

	inline float oscillator(double phase, int wave, uint32_t& noise)
	{
		switch (wave)
		{
		case 1: return phase < 0.5 ? 0.6f : -0.6f;
		case 2: return (float)(1.0 - 4.0 * std::fabs(phase - 0.5));
		case 3: noise ^= noise << 13, noise ^= noise >> 17, noise ^= noise << 5; return (float)(noise / 2147483648.0 - 1.0);
		case 4: return (float)(phase * 1.2 - 0.6);		// saw
		default: return (float)std::sin(phase * 6.283185307179586);
		}
	}

	// What a voice keeps from a block to the next
	struct Tone
	{
		double phase = 0.0, modulator = 0.0;
		float z[2] = {};
	};

	// Adds `frames` samples of a note to the stereo `out`. `envelope` rises to 1, or falls to 0 once released;
	// `lfo` is the phase of the low frequency oscillator at the first sample, common to the voices
	inline void render(const Patch& p, Tone& tone, float& envelope, bool releasing, int wave, double frequency, double lfo, float level, uint32_t& noise, float* out, int frames, float rate)
	{
		constexpr double turn = 6.283185307179586;
		const float up = 1000.0f / (rate * p.attack), down = 1000.0f / (rate * p.release);
		// the filter is set once for the block
		const dsp::Biquad low = dsp::biquad(0, p.cutoff * std::pow(2.0f, p.sweep * (float)std::sin(turn * lfo)), p.resonance, rate);
		// the wavetable moves once a block
		const float position = p.table + p.morph * (0.5f - 0.5f * (float)std::cos(turn * lfo));
		for (int k = 0; k < frames; k++)
		{
			const float wobble = p.vibrato > 0.0f || p.tremolo > 0.0f ? (float)std::sin(turn * (lfo + k * p.lfo / rate)) : 0.0f;
			const double step = frequency * (p.vibrato > 0.0f ? std::pow(2.0, wobble * p.vibrato / 12.0) : 1.0) / rate;
			envelope = std::clamp(envelope + (releasing ? -down : up), 0.0f, 1.0f);
			double phase = tone.phase;
			if (p.fm > 0.0f)
			{
				phase += p.fm * std::sin(turn * tone.modulator) / turn;
				phase -= std::floor(phase);
				tone.modulator = std::fmod(tone.modulator + step * p.ratio, 1.0);
			}
			float sample = wave == 5 ? Wavetable::get().at(phase, position, (float)(rate * 0.45 / frequency)) : oscillator(phase, wave, noise);
			if (p.cutoff > 0.0f)
				sample = low.run(sample, tone.z);
			sample *= level * envelope * (1.0f - p.tremolo * (0.5f - 0.5f * wobble));
			tone.phase = std::fmod(tone.phase + step, 1.0);
			out[k * 2] += sample, out[k * 2 + 1] += sample;
		}
	}
}
