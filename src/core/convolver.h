// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Convolution of a stereo signal with a recorded impulse response, by uniform partitions in the frequency domain
// (overlap-save). The result comes out one partition later, about 11 ms.

#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace core::dsp
{
	class Convolver
	{
	public:
		static constexpr size_t block = 512, size = block * 2;

		// `impulse` is interleaved stereo; it is cut at `longest` frames and scaled to a unit energy
		void load(const std::vector<int16_t>& impulse, size_t longest)
		{
			const size_t frames = std::min(impulse.size() / 2, longest), count = (frames + block - 1) / block;
			double energy = 0.0;
			for (size_t i = 0; i < frames * 2; i++)
				energy += (impulse[i] / 32767.0) * (impulse[i] / 32767.0);
			const float scale = energy > 0.0 ? (float)(1.0 / std::sqrt(energy / 2.0)) / 32767.0f : 0.0f;
			for (int c = 0; c < 2; c++)
			{
				Channel& channel = _channels[c];
				channel = Channel();
				for (size_t k = 0; k < count; k++)
				{
					Spectrum h(size);
					for (size_t i = 0; i < block && k * block + i < frames; i++)
						h[i] = impulse[(k * block + i) * 2 + c] * scale;
					transform(h, false);
					channel.response.push_back(std::move(h));
				}
				channel.past.assign(count, Spectrum(size));
				channel.in.assign(size, 0.0f);
				channel.out.assign(block, 0.0f);
			}
			_fill = _position = 0;
		}

		// One frame in, one frame out
		void run(const float (&in)[2], float (&out)[2])
		{
			const size_t count = _channels[0].response.size();
			for (int c = 0; c < 2; c++)
			{
				out[c] = count ? _channels[c].out[_fill] : 0.0f;
				if (count)
					_channels[c].in[block + _fill] = in[c];
			}
			if (!count || ++_fill < block)
				return;
			_fill = 0;
			for (Channel& channel : _channels)
			{
				Spectrum& x = channel.past[_position];
				for (size_t i = 0; i < size; i++)
					x[i] = channel.in[i];
				transform(x, false);
				Spectrum y(size);
				for (size_t k = 0; k < count; k++)
				{
					const Spectrum &a = channel.past[(_position + count - k) % count], &h = channel.response[k];
					for (size_t i = 0; i <= size / 2; i++)
						y[i] += a[i] * h[i];
				}
				// real signals: the upper half mirrors the lower one
				for (size_t i = size / 2 + 1; i < size; i++)
					y[i] = std::conj(y[size - i]);
				transform(y, true);
				for (size_t i = 0; i < block; i++)
					channel.out[i] = y[block + i].real() / size;
				std::copy(channel.in.begin() + block, channel.in.end(), channel.in.begin());
			}
			_position = (_position + 1) % count;
		}

	private:
		using Spectrum = std::vector<std::complex<float>>;
		struct Channel
		{
			std::vector<Spectrum> response, past;		// partitions of the impulse, spectra of the last blocks played
			std::vector<float> in, out;
		};

		// Radix 2 FFT in place, without the division of the inverse
		static void transform(Spectrum& v, bool inverse)
		{
			for (size_t i = 1, j = 0; i < size; i++)
			{
				size_t bit = size >> 1;
				for (; j & bit; bit >>= 1)
					j ^= bit;
				j ^= bit;
				if (i < j)
					std::swap(v[i], v[j]);
			}
			for (size_t length = 2; length <= size; length <<= 1)
			{
				const float angle = (inverse ? 6.2831853f : -6.2831853f) / length;
				const std::complex<float> step(std::cos(angle), std::sin(angle));
				for (size_t i = 0; i < size; i += length)
				{
					std::complex<float> w(1.0f);
					for (size_t k = 0; k < length / 2; k++, w *= step)
					{
						const std::complex<float> a = v[i + k], b = v[i + k + length / 2] * w;
						v[i + k] = a + b, v[i + k + length / 2] = a - b;
					}
				}
			}
		}

		Channel _channels[2];
		size_t _fill = 0, _position = 0;
	};
}
