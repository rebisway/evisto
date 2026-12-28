// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The wavetable of the synthesizer: five single cycles, from a sine to a vowel like tone, that a position slides through.
// Each one is kept with 1, 2, 4... 512 harmonics, so that a high note has none above half the sampling rate

#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace core::synth
{
	class Wavetable
	{
	public:
		static constexpr int frames = 5, size = 2048, levels = 10;

		static const Wavetable& get()
		{
			static const Wavetable table;
			return table;
		}

		// `position` from 0 to frames - 1; `harmonics` is the most the note can carry
		float at(double phase, float position, float harmonics) const
		{
			const int level = std::clamp((int)std::log2(std::max(harmonics, 1.0f)), 0, levels - 1);
			const float p = std::clamp(position, 0.0f, (float)(frames - 1));
			const int frame = std::min((int)p, frames - 2);
			const double x = (phase - std::floor(phase)) * size;
			const int i = (int)x & (size - 1), j = (i + 1) & (size - 1);
			const float f = (float)(x - std::floor(x));
			auto read = [&](int k) {
				const float* wave = _samples.data() + (size_t)(k * levels + level) * size;
				return wave[i] + (wave[j] - wave[i]) * f;
			};
			const float a = read(frame);
			return a + (read(frame + 1) - a) * (p - frame);
		}

	private:
		// Strength of harmonic `h` in a frame: sine, rounded, sawtooth, square, vowel
		static float strength(int frame, int h)
		{
			switch (frame)
			{
			case 0: return h == 1 ? 1.0f : 0.0f;
			case 1: return 1.0f / (h * h);
			case 2: return 1.0f / h;
			case 3: return h % 2 ? 1.0f / h : 0.0f;
			default: return (h == 1 ? 1.0f : 0.0f) + 0.6f * std::exp(-(h - 8) * (h - 8) / 9.0f);
			}
		}

		Wavetable() : _samples((size_t)frames * levels * size)
		{
			std::vector<float> sine(size);
			for (int i = 0; i < size; i++)
				sine[i] = (float)std::sin(i * 6.283185307179586 / size);
			for (int k = 0; k < frames; k++)
			{
				std::vector<float> sum(size, 0.0f);
				int h = 1;
				for (int level = 0; level < levels; level++)
				{
					for (; h <= 1 << level; h++)
						if (const float a = strength(k, h); a != 0.0f)
							for (int i = 0; i < size; i++)
								sum[i] += a * sine[(size_t)i * h & (size - 1)];
					std::copy(sum.begin(), sum.end(), _samples.begin() + (size_t)(k * levels + level) * size);
				}
				// the same peak for every frame, taken on the fullest one
				float peak = 0.0f;
				for (const float v : sum)
					peak = std::max(peak, std::fabs(v));
				for (size_t i = (size_t)k * levels * size; i < (size_t)(k + 1) * levels * size; i++)
					_samples[i] *= 0.6f / peak;
			}
		}

		std::vector<float> _samples;
	};
}
