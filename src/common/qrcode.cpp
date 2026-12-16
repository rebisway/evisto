// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/qrcode.h"
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <cstring>

namespace qr
{
	// Tables of the standard, by level then version (from 1): error correction codewords of a block, number of blocks
	static const uint8_t check_words[4][40] = {
		{ 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28, 28, 28, 30, 30, 26, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30 },
		{ 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26, 26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28 },
		{ 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30, 28, 30, 30, 30, 30, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30 },
		{ 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28, 30, 24, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30 } };
	static const uint8_t block_counts[4][40] = {
		{ 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8, 8, 9, 9, 10, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25 },
		{ 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49 },
		{ 1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20, 23, 23, 25, 27, 29, 34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68 },
		{ 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25, 25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81 } };
	static const char alphabet[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

	// Centres of the alignment patterns on an axis
	static std::vector<int> alignment(int version)
	{
		if (version == 1)
			return {};
		const int n = version / 7 + 2, last = version * 4 + 10;
		const int step = version == 32 ? 26 : (version * 4 + n * 2 + 1) / (n * 2 - 2) * 2;
		std::vector<int> out(n, 6);
		for (int i = n - 1, p = last; i > 0; i--, p -= step)
			out[i] = p;
		return out;
	}

	// Modules left for the data and the error correction once the fixed patterns are placed
	static int raw_modules(int version)
	{
		const int size = version * 4 + 17, n = version == 1 ? 0 : version / 7 + 2;
		int out = size * size - 3 * 64 - 31 - 2 * (size - 16);		// finders with their margin, formats, timings
		if (n)
			out -= (n * n - 3) * 25 - (n - 2) * 2 * 5;				// alignments, the ones on a timing line share 5 modules
		return version >= 7 ? out - 36 : out;
	}

	static int data_words(int version, int level)
	{
		return raw_modules(version) / 8 - check_words[level][version - 1] * block_counts[level][version - 1];
	}

	// ---- Reed-Solomon, in the field of 256 elements of polynomial 0x11D ----

	static uint8_t times(uint8_t a, uint8_t b)
	{
		int r = 0;
		for (int i = 7; i >= 0; i--)
			r = (r << 1 ^ (r >> 7) * 0x11D) ^ (b >> i & 1) * a;
		return (uint8_t)r;
	}

	// Coefficients of the generator, without the first one, which is 1
	static std::vector<uint8_t> generator(int degree)
	{
		std::vector<uint8_t> g(degree, 0);
		g.back() = 1;
		uint8_t root = 1;
		for (int i = 0; i < degree; i++)
		{
			for (int k = 0; k < degree; k++)
				g[k] = times(g[k], root) ^ (k + 1 < degree ? g[k + 1] : 0);
			root = times(root, 2);
		}
		return g;
	}

	static std::vector<uint8_t> remainder(const uint8_t* data, int count, const std::vector<uint8_t>& g)
	{
		std::vector<uint8_t> r(g.size(), 0);
		for (int i = 0; i < count; i++)
		{
			const uint8_t f = data[i] ^ r[0];
			r.erase(r.begin());
			r.push_back(0);
			for (size_t k = 0; k < g.size(); k++)
				r[k] ^= times(g[k], f);
		}
		return r;
	}

	// ---- Data ----

	struct Bits
	{
		std::vector<uint8_t> v;
		void add(uint32_t value, int count)
		{
			for (int i = count - 1; i >= 0; i--)
				v.push_back(value >> i & 1);
		}
	};

	// Mode (1 numeric, 2 alphanumeric, 4 bytes) and bits of the length field for a version
	static int length_bits(int mode, int version)
	{
		const int group = version < 10 ? 0 : version < 27 ? 1 : 2;
		return mode == 1 ? 10 + 2 * group : mode == 2 ? 9 + 2 * group : group ? 16 : 8;
	}

	static int mode_of(const std::string& t)
	{
		int mode = 1;
		for (const char c : t)
		{
			if (c >= '0' && c <= '9')
				continue;
			if (!c || !std::strchr(alphabet, c))
				return 4;
			mode = 2;
		}
		return mode;
	}

	static Bits content(const std::string& t, int mode)
	{
		Bits b;
		if (mode == 1)
			for (size_t i = 0; i < t.size(); i += 3)
			{
				const std::string part = t.substr(i, 3);
				b.add((uint32_t)std::atoi(part.c_str()), (int)part.size() * 3 + 1);
			}
		else if (mode == 2)
			for (size_t i = 0; i < t.size(); i += 2)
			{
				const int a = (int)(std::strchr(alphabet, t[i]) - alphabet);
				if (i + 1 < t.size())
					b.add(a * 45 + (int)(std::strchr(alphabet, t[i + 1]) - alphabet), 11);
				else
					b.add(a, 6);
			}
		else
			for (const char c : t)
				b.add((uint8_t)c, 8);
		return b;
	}

	// Blocks with their error correction, interleaved
	static std::vector<uint8_t> codewords(const std::vector<uint8_t>& data, int version, int level)
	{
		const int blocks = block_counts[level][version - 1], check = check_words[level][version - 1], total = raw_modules(version) / 8;
		const int short_blocks = blocks - total % blocks, length = total / blocks - check;	// of the data of a short block
		const std::vector<uint8_t> g = generator(check);
		std::vector<std::vector<uint8_t>> parts, checks;
		for (int i = 0, at = 0; i < blocks; i++)
		{
			const int n = length + (i >= short_blocks);
			parts.emplace_back(data.begin() + at, data.begin() + at + n);
			checks.push_back(remainder(data.data() + at, n, g));
			at += n;
		}
		std::vector<uint8_t> out;
		for (int i = 0; i <= length; i++)
			for (const auto& p : parts)
				if (i < (int)p.size())
					out.push_back(p[i]);
		for (int i = 0; i < check; i++)
			for (const auto& c : checks)
				out.push_back(c[i]);
		return out;
	}

	// ---- Modules ----

	struct Grid
	{
		Code code;
		std::vector<uint8_t> fixed;					// modules of the patterns, which the mask leaves alone

		explicit Grid(int version)
		{
			code.size = version * 4 + 17;
			code.dark.assign((size_t)code.size * code.size, 0);
			fixed = code.dark;
		}
		void put(int x, int y, bool dark)
		{
			code.dark[(size_t)y * code.size + x] = dark;
			fixed[(size_t)y * code.size + x] = 1;
		}
	};

	static void patterns(Grid& g, int version)
	{
		const int n = g.code.size;
		for (int i = 0; i < n; i++)
			g.put(6, i, i % 2 == 0), g.put(i, 6, i % 2 == 0);
		const int corners[3][2] = { { 3, 3 }, { n - 4, 3 }, { 3, n - 4 } };
		for (const auto& c : corners)
			for (int dy = -4; dy <= 4; dy++)
				for (int dx = -4; dx <= 4; dx++)
				{
					const int x = c[0] + dx, y = c[1] + dy, d = std::max(std::abs(dx), std::abs(dy));
					if (x >= 0 && y >= 0 && x < n && y < n)
						g.put(x, y, d != 2 && d != 4);
				}
		const std::vector<int> a = alignment(version);
		const int last = (int)a.size() - 1;
		for (int i = 0; i <= last; i++)
			for (int k = 0; k <= last; k++)
				if (!((i == 0 && k == 0) || (i == 0 && k == last) || (i == last && k == 0)))
					for (int dy = -2; dy <= 2; dy++)
						for (int dx = -2; dx <= 2; dx++)
							g.put(a[i] + dx, a[k] + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
		if (version >= 7)
		{
			int r = version;
			for (int i = 0; i < 12; i++)
				r = r << 1 ^ (r >> 11) * 0x1F25;
			const int bits = version << 12 | r;
			for (int i = 0; i < 18; i++)
			{
				const int p = n - 11 + i % 3, q = i / 3;
				g.put(p, q, bits >> i & 1), g.put(q, p, bits >> i & 1);
			}
		}
	}

	static void format(Grid& g, int level, int mask)
	{
		static const int numbers[4] = { 1, 0, 3, 2 };		// of the levels in the standard
		const int data = numbers[level] << 3 | mask, n = g.code.size;
		int r = data;
		for (int i = 0; i < 10; i++)
			r = r << 1 ^ (r >> 9) * 0x537;
		const int bits = (data << 10 | r) ^ 0x5412;
		auto bit = [&](int i) { return (bits >> i & 1) != 0; };
		for (int i = 0; i < 6; i++)
			g.put(8, i, bit(i));
		g.put(8, 7, bit(6)), g.put(8, 8, bit(7)), g.put(7, 8, bit(8));
		for (int i = 9; i < 15; i++)
			g.put(14 - i, 8, bit(i));
		for (int i = 0; i < 8; i++)
			g.put(n - 1 - i, 8, bit(i));
		for (int i = 8; i < 15; i++)
			g.put(8, n - 15 + i, bit(i));
		g.put(8, n - 8, true);
	}

	// In columns of two modules, up and down, from the bottom right corner
	static void place(Grid& g, const std::vector<uint8_t>& words)
	{
		const int n = g.code.size;
		size_t i = 0;
		for (int right = n - 1; right >= 1; right -= 2)
		{
			if (right == 6)
				right = 5;									// the vertical timing line is skipped
			for (int v = 0; v < n; v++)
				for (int k = 0; k < 2; k++)
				{
					const int x = right - k, y = ((right + 1) & 2) == 0 ? n - 1 - v : v;
					if (!g.fixed[(size_t)y * n + x] && i < words.size() * 8)
						g.code.dark[(size_t)y * n + x] = words[i >> 3] >> (7 - (i & 7)) & 1, i++;
				}
		}
	}

	static void apply(Grid& g, int mask)
	{
		const int n = g.code.size;
		for (int y = 0; y < n; y++)
			for (int x = 0; x < n; x++)
			{
				bool on = false;
				switch (mask)
				{
				case 0: on = (x + y) % 2 == 0; break;
				case 1: on = y % 2 == 0; break;
				case 2: on = x % 3 == 0; break;
				case 3: on = (x + y) % 3 == 0; break;
				case 4: on = (x / 3 + y / 2) % 2 == 0; break;
				case 5: on = x * y % 2 + x * y % 3 == 0; break;
				case 6: on = (x * y % 2 + x * y % 3) % 2 == 0; break;
				case 7: on = ((x + y) % 2 + x * y % 3) % 2 == 0; break;
				}
				if (on && !g.fixed[(size_t)y * n + x])
					g.code.dark[(size_t)y * n + x] ^= 1;
			}
	}

	// How hard a mask makes the code to read: long runs, blocks, shapes like a finder, too much of one colour
	static int penalty(const Code& c)
	{
		const int n = c.size;
		int score = 0, dark = 0;
		for (int axis = 0; axis < 2; axis++)
			for (int i = 0; i < n; i++)
			{
				auto at = [&](int k) { return axis ? c.at(i, k) : c.at(k, i); };
				for (int k = 0, run = 0; k < n; k++)
				{
					run = k && at(k) == at(k - 1) ? run + 1 : 1;
					score += run == 5 ? 3 : run > 5 ? 1 : 0;
				}
				for (int k = 0; k + 11 <= n; k++)
				{
					int bits = 0;
					for (int b = 0; b < 11; b++)
						bits = bits << 1 | (int)at(k + b);
					if (bits == 0x5D0 || bits == 0x05D)
						score += 40;
				}
			}
		for (int y = 0; y < n; y++)
			for (int x = 0; x < n; x++)
			{
				dark += c.at(x, y);
				if (x + 1 < n && y + 1 < n && c.at(x, y) == c.at(x + 1, y) && c.at(x, y) == c.at(x, y + 1) && c.at(x, y) == c.at(x + 1, y + 1))
					score += 3;
			}
		return score + std::abs(dark * 20 - n * n * 10) / (n * n) * 10;
	}

	Code encode(const std::string& text, Level wanted)
	{
		if (text.empty() || text.size() > 8000)
			return {};
		const int mode = mode_of(text);
		const Bits body = content(text, mode);
		int level = (int)wanted, version = 1;
		auto fits = [&](int l) {
			const int field = length_bits(mode, version);
			return text.size() < (size_t)1 << field && 4 + field + body.v.size() <= (size_t)data_words(version, l) * 8;
		};
		while (version <= 40 && !fits(level))
			version++;
		if (version > 40)
			return {};
		while (level < 3 && fits(level + 1))				// a better protection costs nothing in the same version
			level++;

		Bits b;
		b.add(mode, 4);
		b.add((uint32_t)text.size(), length_bits(mode, version));
		b.v.insert(b.v.end(), body.v.begin(), body.v.end());
		const size_t room = (size_t)data_words(version, level) * 8;
		b.add(0, (int)std::min<size_t>(4, room - b.v.size()));
		b.add(0, (int)((8 - b.v.size() % 8) % 8));
		for (uint32_t pad = 0xEC; b.v.size() < room; pad ^= 0xEC ^ 0x11)
			b.add(pad, 8);
		std::vector<uint8_t> data(b.v.size() / 8, 0);
		for (size_t i = 0; i < b.v.size(); i++)
			data[i >> 3] |= b.v[i] << (7 - (i & 7));

		Grid g(version);
		patterns(g, version);
		format(g, level, 0);								// keeps its modules from the data
		place(g, codewords(data, version, level));
		int best = 0, least = INT_MAX;
		for (int mask = 0; mask < 8; mask++)
		{
			apply(g, mask);
			format(g, level, mask);
			const int p = penalty(g.code);
			if (p < least)
				least = p, best = mask;
			apply(g, mask);									// a second time takes it off
		}
		apply(g, best);
		format(g, level, best);
		return g.code;
	}
}
