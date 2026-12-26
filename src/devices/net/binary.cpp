// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/binary.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace net::binary
{
	namespace
	{
		struct Type { int size = 0; bool is_signed = false, real = false, big = false; };

		bool parse_type(std::string name, Type& t)
		{
			t = {};
			if (name.size() > 2 && (name.ends_with("be") || name.ends_with("le")))
				t.big = name.ends_with("be"), name.resize(name.size() - 2);
			if (name == "f32")
				return t.size = 4, t.real = true, true;
			if (name.empty() || (name[0] != 'u' && name[0] != 'i'))
				return false;
			t.is_signed = name[0] == 'i';
			const std::string bits = name.substr(1);
			t.size = bits == "8" ? 1 : bits == "16" ? 2 : bits == "32" ? 4 : 0;
			return t.size > 0;
		}
	}

	bool parse_hex(const std::string& text, std::string& out)
	{
		out.clear();
		std::istringstream words(text);
		std::string word;
		while (words >> word)
		{
			if (word.size() % 2 || word.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
				return false;
			for (size_t i = 0; i < word.size(); i += 2)
				out += (char)std::strtol(word.substr(i, 2).c_str(), nullptr, 16);
		}
		return true;
	}

	std::string to_hex(const std::string& bytes)
	{
		std::string out;
		char two[4];
		for (unsigned char c : bytes)
			std::snprintf(two, sizeof(two), "%02X ", c), out += two;
		if (!out.empty())
			out.pop_back();
		return out;
	}

	std::string checksum(const std::string& bytes, Check check)
	{
		unsigned sum = 0, x = 0, crc = 0xFFFF;
		for (unsigned char c : bytes)
		{
			sum += c, x ^= c, crc ^= c;
			for (int bit = 0; bit < 8; bit++)
				crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
		}
		switch (check)
		{
		case Check::Sum8: return { (char)sum };
		case Check::Xor8: return { (char)x };
		case Check::Crc16: return { (char)(crc & 0xFF), (char)(crc >> 8) };
		default: return {};
		}
	}

	std::vector<std::string> take_frames(std::string& buffer, const std::string& header, int length, Check check)
	{
		std::vector<std::string> frames;
		const size_t tail = checksum({}, check).size();
		if (length <= 0 || (size_t)length < header.size() + tail)
			return buffer.clear(), frames;
		size_t at = 0;
		while (true)
		{
			if (!header.empty())
			{
				const size_t found = buffer.find(header, at);
				if (found == std::string::npos)
				{
					// the end may be the start of a header
					at = std::max(at, buffer.size() - std::min(buffer.size(), header.size() - 1));
					break;
				}
				at = found;
			}
			if (buffer.size() - at < (size_t)length)
				break;
			const std::string frame = buffer.substr(at, length);
			if (frame.substr(length - tail) == checksum(frame.substr(0, length - tail), check))
				frames.push_back(frame), at += length;
			else
				at++;
		}
		buffer.erase(0, at);
		return frames;
	}

	bool field(const std::string& frame, const std::string& name, double& out)
	{
		const size_t colon = name.find(':');
		if (colon == std::string::npos || colon == 0 || name.find_first_not_of("0123456789") != colon)
			return false;
		const size_t at = (size_t)std::atoi(name.c_str());
		Type t;
		if (!parse_type(name.substr(colon + 1), t) || at + t.size > frame.size())
			return false;
		uint32_t bits = 0;
		for (int i = 0; i < t.size; i++)
			bits |= (uint32_t)(unsigned char)frame[at + i] << (8 * (t.big ? t.size - 1 - i : i));
		if (t.real)
		{
			float f;
			std::memcpy(&f, &bits, 4);
			return out = f, std::isfinite(f);
		}
		if (t.is_signed)
			out = t.size == 1 ? (double)(int8_t)bits : t.size == 2 ? (double)(int16_t)bits : (double)(int32_t)bits;
		else
			out = bits;
		return true;
	}

	bool message(const std::string& form, double value, Check check, std::string& out)
	{
		out.clear();
		size_t at = 0;
		while (at <= form.size())
		{
			const size_t open = std::min(form.find('{', at), form.size());
			std::string bytes;
			if (!parse_hex(form.substr(at, open - at), bytes))
				return false;
			out += bytes;
			if (open == form.size())
				break;
			const size_t close = form.find('}', open);
			Type t;
			if (close == std::string::npos || !parse_type(form.substr(open + 1, close - open - 1), t))
				return false;
			uint32_t bits;
			if (t.real)
			{
				const float f = (float)value;
				std::memcpy(&bits, &f, 4);
			}
			else
			{
				// held within what the type can say
				const double top = std::pow(2.0, 8 * t.size - (t.is_signed ? 1 : 0)) - 1.0, low = t.is_signed ? -top - 1.0 : 0.0;
				bits = (uint32_t)(int64_t)std::llround(std::clamp(std::isfinite(value) ? value : 0.0, low, top));
			}
			for (int i = 0; i < t.size; i++)
				out += (char)(bits >> (8 * (t.big ? t.size - 1 - i : i)));
			at = close + 1;
		}
		if (out.empty())
			return false;
		out += checksum(out, check);
		return true;
	}
}
