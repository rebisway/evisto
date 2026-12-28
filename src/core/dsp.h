// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Audio effects on interleaved stereo blocks, without any device

#pragma once
#include "core/convolver.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace core::dsp
{
	enum class Effect { Filter, Compressor, Gate, Tremolo, Flanger, Wah, Crusher, Cabinet, Saturation, Phaser, DeEsser, Convolution };

	struct Params
	{
		float frequency = 1000.0f, q = 0.7f, threshold = -24.0f, ratio = 4.0f, release = 100.0f, rate = 4.0f, depth = 4.0f, mix = 1.0f;
		int type = 0;		// Filter: low pass, high pass, band pass, notch, peak
		const std::vector<int16_t>* impulse = nullptr;	// Convolution: interleaved stereo at the rate of the signal
	};

	struct State
	{
		float z[2][3][2] = {};		// two channels, three filters in a row, two delays each
		float envelope = 0.0f, gain = 1.0f, held[2] = {};
		double phase = 0.0;
		std::vector<float> line;
		size_t position = 0, count = 0;
		float all_pass[2][4] = {}, low[2][2] = {};	// Phaser: its stages; DeEsser: the two poles of its split
		Convolver convolver;
		const std::vector<int16_t>* loaded = nullptr;	// the impulse of the convolver
	};

	// Biquad of the Audio EQ Cookbook, transposed direct form II
	struct Biquad
	{
		float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
		float run(float x, float (&z)[2]) const
		{
			const float y = b0 * x + z[0];
			z[0] = b1 * x - a1 * y + z[1];
			z[1] = b2 * x - a2 * y;
			return y;
		}
	};

	inline Biquad biquad(int type, float frequency, float q, float rate, float boost = 12.0f)
	{
		const float w = 6.2831853f * std::clamp(frequency, 10.0f, rate * 0.45f) / rate;
		const float c = std::cos(w), alpha = std::sin(w) / (2.0f * std::clamp(q, 0.1f, 20.0f));
		float b0, b1, b2, a0 = 1.0f + alpha, a1 = -2.0f * c, a2 = 1.0f - alpha;
		switch (type)
		{
		case 1: b0 = b2 = (1.0f + c) * 0.5f, b1 = -(1.0f + c); break;
		case 2: b0 = alpha, b1 = 0.0f, b2 = -alpha; break;
		case 3: b0 = b2 = 1.0f, b1 = -2.0f * c; break;
		case 4:
		{
			const float a = std::pow(10.0f, boost / 40.0f);
			b0 = 1.0f + alpha * a, b1 = -2.0f * c, b2 = 1.0f - alpha * a;
			a0 = 1.0f + alpha / a, a2 = 1.0f - alpha / a;
			break;
		}
		default: b0 = b2 = (1.0f - c) * 0.5f, b1 = 1.0f - c; break;
		}
		return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
	}

	inline void process(Effect effect, const Params& p, State& s, float* samples, int frames, float rate)
	{
		const float mix = std::clamp(p.mix, 0.0f, 1.0f);
		const auto follow = [rate](float milliseconds) { return 1.0f - std::exp(-1000.0f / (std::max(milliseconds, 0.1f) * rate)); };
		if (effect == Effect::Flanger && s.line.empty())
			s.line.assign((size_t)(rate / 50.0f) * 2, 0.0f);		// 20 ms
		if (effect == Effect::Convolution && p.impulse && s.loaded != p.impulse)
			s.convolver.load(*p.impulse, (size_t)(rate * 4.0f)), s.loaded = p.impulse;	// 4 s at most
		const Biquad fixed = biquad(p.type, p.frequency, p.q, rate);
		const Biquad low_cut = biquad(1, 90.0f, 0.7f, rate), high_cut = biquad(0, 4500.0f, 0.8f, rate), presence = biquad(4, 2500.0f, 1.0f, rate, 4.0f);
		for (int k = 0; k < frames; k++)
		{
			float* x = samples + k * 2;
			const float dry[2] = { x[0], x[1] };
			const float peak = std::max(std::fabs(dry[0]), std::fabs(dry[1]));
			float wet[2] = { dry[0], dry[1] };
			switch (effect)
			{
			case Effect::Filter:
				for (int c = 0; c < 2; c++)
					wet[c] = fixed.run(dry[c], s.z[c][0]);
				break;
			case Effect::Compressor:
			{
				// the level is followed fast upwards, and slowly on the way down
				s.envelope += (peak - s.envelope) * follow(peak > s.envelope ? 5.0f : p.release);
				const float over = 20.0f * std::log10(s.envelope + 1e-9f) - p.threshold;
				const float gain = over > 0.0f ? std::pow(10.0f, -over * (1.0f - 1.0f / std::max(p.ratio, 1.0f)) / 20.0f) : 1.0f;
				for (int c = 0; c < 2; c++)
					wet[c] = dry[c] * gain;
				break;
			}
			case Effect::Gate:
			{
				s.envelope += (peak - s.envelope) * follow(peak > s.envelope ? 1.0f : 20.0f);
				const float open = 20.0f * std::log10(s.envelope + 1e-9f) > p.threshold ? 1.0f : 0.0f;
				s.gain += (open - s.gain) * follow(open > s.gain ? 2.0f : p.release);
				for (int c = 0; c < 2; c++)
					wet[c] = dry[c] * s.gain;
				break;
			}
			case Effect::Tremolo:
			{
				const float gain = 0.5f + 0.5f * (float)std::cos(6.283185307 * s.phase);
				for (int c = 0; c < 2; c++)
					wet[c] = dry[c] * gain;
				break;
			}
			case Effect::Flanger:
			{
				const size_t length = s.line.size() / 2;
				const float delay = (1.0f + std::clamp(p.depth, 0.0f, 10.0f) * 0.4f * (1.0f - (float)std::cos(6.283185307 * s.phase))) * rate / 1000.0f;
				const size_t whole = std::min((size_t)delay, length - 2);
				const float fraction = delay - (float)whole;
				for (int c = 0; c < 2; c++)
				{
					const float a = s.line[((s.position + length - whole) % length) * 2 + c], b = s.line[((s.position + length - whole - 1) % length) * 2 + c];
					const float late = a + (b - a) * fraction;
					s.line[s.position * 2 + c] = dry[c] + late * 0.6f;
					wet[c] = (dry[c] + late) * 0.5f;
				}
				s.position = (s.position + 1) % length;
				break;
			}
			case Effect::Wah:
			{
				// a band pass which opens with the level played
				s.envelope += (peak - s.envelope) * follow(peak > s.envelope ? 10.0f : 120.0f);
				const Biquad moving = biquad(2, 350.0f + 2500.0f * std::min(1.0f, s.envelope * std::max(p.depth, 0.1f)), p.q, rate);
				for (int c = 0; c < 2; c++)
					wet[c] = moving.run(dry[c], s.z[c][0]) * 3.0f;
				break;
			}
			case Effect::Crusher:
			{
				// fewer bits, and one sample held over several
				const float levels = std::pow(2.0f, std::clamp(p.ratio, 1.0f, 16.0f) - 1.0f);
				const size_t hold = (size_t)std::max(1.0f, 17.0f - p.ratio);
				if (s.count++ % hold == 0)
					for (int c = 0; c < 2; c++)
						s.held[c] = std::round(dry[c] * levels) / levels;
				wet[0] = s.held[0], wet[1] = s.held[1];
				break;
			}
			case Effect::Saturation:
			{
				// a biased soft clip adds even harmonics, then the offset it leaves is removed and the top is softened
				const float drive = std::clamp(p.ratio, 1.0f, 20.0f);
				for (int c = 0; c < 2; c++)
				{
					const float bent = (std::tanh(drive * dry[c] + 0.2f) - std::tanh(0.2f)) / std::tanh(drive);
					s.held[c] += (bent - s.held[c]) * 0.001f;
					wet[c] = fixed.run(bent - s.held[c], s.z[c][0]);
				}
				break;
			}
			case Effect::Phaser:
			{
				// all pass stages whose corner sweeps; added to the dry signal they dig moving notches
				const float sweep = 0.5f - 0.5f * (float)std::cos(6.283185307 * s.phase);
				const float corner = 200.0f * std::pow(2.0f, sweep * std::clamp(p.depth, 0.0f, 10.0f) * 0.5f);
				const float t = std::tan(3.14159265f * std::min(corner, rate * 0.45f) / rate), a = (t - 1.0f) / (t + 1.0f);
				for (int c = 0; c < 2; c++)
				{
					float v = dry[c];
					for (float& z : s.all_pass[c])
					{
						const float y = a * v + z;
						z = v - a * y;
						v = y;
					}
					wet[c] = (dry[c] + v) * 0.5f;
				}
				break;
			}
			case Effect::DeEsser:
			{
				// only the band above the corner is turned down, when it gets louder than the threshold
				const float a = 1.0f - std::exp(-6.2831853f * std::clamp(p.frequency, 1000.0f, rate * 0.4f) / rate);
				float low[2], high[2];
				for (int c = 0; c < 2; c++)
				{
					s.low[c][0] += a * (dry[c] - s.low[c][0]);
					s.low[c][1] += a * (s.low[c][0] - s.low[c][1]);
					low[c] = s.low[c][1], high[c] = dry[c] - low[c];
				}
				const float level = std::max(std::fabs(high[0]), std::fabs(high[1]));
				s.envelope += (level - s.envelope) * follow(level > s.envelope ? 1.0f : 60.0f);
				const float over = 20.0f * std::log10(s.envelope + 1e-9f) - p.threshold;
				const float gain = over > 0.0f ? std::pow(10.0f, -over * 0.85f / 20.0f) : 1.0f;
				for (int c = 0; c < 2; c++)
					wet[c] = low[c] + high[c] * gain;
				break;
			}
			case Effect::Convolution:
				// without a response the signal goes through
				if (s.loaded)
					s.convolver.run(dry, wet);
				break;
			case Effect::Cabinet:
				for (int c = 0; c < 2; c++)
					wet[c] = presence.run(high_cut.run(low_cut.run(dry[c], s.z[c][0]), s.z[c][1]), s.z[c][2]);
				break;
			}
			for (int c = 0; c < 2; c++)
				x[c] = dry[c] + (wet[c] - dry[c]) * mix;
			s.phase = std::fmod(s.phase + std::clamp(p.rate, 0.0f, 30.0f) / rate, 1.0);
		}
	}
}
