// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Standard MIDI files: the channel messages of a file, in seconds

#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace core::midi
{
	struct Message
	{
		double time = 0.0;						// seconds from the start
		uint8_t status = 0, first = 0, second = 0;
	};

	// Format 0 or 1, the tracks merged and the changes of tempo applied. False when the text is not such a file
	inline bool read(const std::string& bytes, std::vector<Message>& out)
	{
		const auto* data = reinterpret_cast<const uint8_t*>(bytes.data());
		const size_t size = bytes.size();
		auto number = [&](size_t at, int length) {
			uint32_t v = 0;
			for (int i = 0; i < length; i++)
				v = v << 8 | (at + i < size ? data[at + i] : 0);
			return v;
		};
		if (size < 14 || bytes.compare(0, 4, "MThd") != 0)
			return false;
		const uint32_t division = number(12, 2);
		struct Event { uint64_t tick; uint32_t tempo; Message message; };		// tempo: 0 for a channel message
		std::vector<Event> events;
		for (size_t chunk = 8 + (size_t)number(4, 4); chunk + 8 <= size && events.size() < 500000;)
		{
			const size_t end = std::min(size, chunk + 8 + (size_t)number(chunk + 4, 4));
			const bool track = bytes.compare(chunk, 4, "MTrk") == 0;
			size_t at = chunk + 8;
			chunk = end;
			uint64_t tick = 0;
			uint8_t running = 0;
			auto variable = [&] {
				uint32_t v = 0;
				for (int i = 0; i < 4 && at < end; i++)
				{
					const uint8_t b = data[at++];
					v = v << 7 | (b & 0x7F);
					if (!(b & 0x80))
						break;
				}
				return v;
			};
			while (track && at < end)
			{
				tick += variable();
				if (at >= end)
					break;
				uint8_t status = data[at];
				if (status & 0x80)
					at++;
				else
					status = running;
				if (status == 0xFF)
				{
					const uint8_t type = at < end ? data[at++] : 0x2F;
					const uint32_t length = variable();
					if (type == 0x51 && length == 3)
						events.push_back({ tick, number(at, 3), {} });
					at += length;
					if (type == 0x2F)
						break;
				}
				else if (status == 0xF0 || status == 0xF7)
					at += variable();
				else if (status >= 0x80 && status < 0xF0)
				{
					running = status;
					const bool one = (status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0;
					const uint8_t first = at < end ? data[at++] : 0;
					const uint8_t second = !one && at < end ? data[at++] : 0;
					events.push_back({ tick, 0, { 0.0, status, first, second } });
				}
				else
					break;					// not a file we understand: the rest of the track is left out
			}
		}
		std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) { return a.tick < b.tick; });
		// ticks per quarter note, or frames per second and ticks per frame
		const bool timecode = (division & 0x8000) != 0;
		const double per_second = timecode ? (double)(256 - (division >> 8)) * (division & 0xFF) : 0.0;
		const double per_quarter = std::max(1u, division & 0x7FFF);
		double seconds = 0.0, tempo = 500000.0;
		uint64_t last = 0;
		out.clear();
		for (const Event& e : events)
		{
			const double ticks = double(e.tick - last);
			seconds += timecode ? ticks / std::max(per_second, 1.0) : ticks * tempo * 1e-6 / per_quarter;
			last = e.tick;
			if (e.tempo)
				tempo = e.tempo;
			else if (out.push_back(e.message); true)
				out.back().time = seconds;
		}
		return true;
	}

	// A file of format 0, at 120 quarter notes a minute
	inline std::string write(const std::vector<Message>& messages)
	{
		constexpr int division = 480;
		auto big = [](std::string& to, uint32_t v, int length) {
			for (int i = length - 1; i >= 0; i--)
				to += char(v >> (8 * i) & 0xFF);
		};
		auto variable = [](std::string& to, uint32_t v) {
			char bytes[5];
			int n = 0;
			do bytes[n++] = char(v & 0x7F), v >>= 7; while (v);
			while (n--)
				to += char(bytes[n] | (n ? 0x80 : 0));
		};
		std::string track("\x00\xFF\x51\x03\x07\xA1\x20", 7);
		uint32_t last = 0;
		for (const Message& m : messages)
		{
			const uint32_t tick = std::max(last, (uint32_t)(m.time * 2.0 * division + 0.5));
			variable(track, tick - last);
			last = tick;
			track += char(m.status), track += char(m.first & 0x7F);
			if ((m.status & 0xF0) != 0xC0 && (m.status & 0xF0) != 0xD0)
				track += char(m.second & 0x7F);
		}
		track.append("\x00\xFF\x2F\x00", 4);
		std::string file = "MThd";
		big(file, 6, 4), big(file, 0, 2), big(file, 1, 2), big(file, division, 2);
		file += "MTrk";
		big(file, (uint32_t)track.size(), 4);
		return file + track;
	}
}
