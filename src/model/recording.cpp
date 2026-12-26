// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/recording.h"
#include "common/portable.h"
#include "common/json.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace platform = imgui_app::platform;

namespace model
{
	static const char* const kind_names[] = { "step", "overview", "view", "media", "mouse", "button", "wheel", "key", "text", "ink" };
	static constexpr int kinds = (int)(sizeof(kind_names) / sizeof(kind_names[0]));

	double Recording::step_end(size_t index) const
	{
		for (size_t i = index + 1; i < events.size(); i++)
			if (events[i].is_step())
				return events[i].time;
		return duration;
	}

	double Recording::voice_at(double time) const
	{
		double at = -1.0, end = voice_duration;
		for (const RecordedEvent& e : events)
		{
			if (!e.is_step())
				continue;
			if (e.time > time)
			{
				if (e.voice >= 0.0)
					end = std::min(end, e.voice);
				break;
			}
			at = e.voice < 0.0 ? -1.0 : e.voice + time - e.time;
		}
		return at < end ? at : -1.0;
	}

	void Recording::set_voice(const std::string& file, double seconds)
	{
		voice_file = file;
		voice_duration = seconds;
		for (RecordedEvent& e : events)
			e.voice = e.is_step() && seconds > 0.0 ? e.time : -1.0;
	}

	void Recording::remove_voice()
	{
		set_voice("", 0.0);
	}

	void Recording::set_step_duration(size_t index, double seconds)
	{
		if (index >= events.size())
			return;
		seconds = std::clamp(seconds, 0.1, 3600.0);
		const double start = events[index].time, end = step_end(index);
		size_t next = index + 1;
		while (next < events.size() && !events[next].is_step())
			next++;
		const double last = next > index + 1 ? events[next - 1].time - start : 0.0;
		const double ratio = last > seconds ? seconds / last : 1.0;
		for (size_t i = index + 1; i < next; i++)
			events[i].time = start + (events[i].time - start) * ratio;
		const double shift = start + seconds - end;
		for (size_t i = next; i < events.size(); i++)
			events[i].time += shift;
		duration += shift;
	}

	size_t Recording::next_step(size_t index) const
	{
		size_t next = index + 1;
		while (next < events.size() && !events[next].is_step())
			next++;
		return std::min(next, events.size());
	}

	void Recording::cut(size_t first, size_t last)
	{
		if (first >= last || last > events.size() || (first == 0 && last == events.size()))
			return;
		const double start = events[first].time, end = last < events.size() ? events[last].time : duration;
		std::vector<RecordedEvent> kept(events.begin(), events.begin() + first);
		for (size_t i = first; i < last; i++)
		{
			const RecordedEvent& e = events[i];
			if (e.kind == RecordedEvent::Ink || ((e.kind == RecordedEvent::Button || e.kind == RecordedEvent::Key) && e.b == 0))
			{
				kept.push_back(e);
				kept.back().time = start;
			}
		}
		for (size_t i = last; i < events.size(); i++)
		{
			kept.push_back(events[i]);
			kept.back().time -= end - start;
		}
		events = std::move(kept);
		duration -= end - start;
	}

	void Recording::load(const std::string& folder)
	{
		*this = Recording();
		const std::string path = platform::combine(folder, file_name);
		std::string text;
		json::Value root;
		if (!platform::exists(path))
			return;
		if (!platform::read_text(path, text) || !json::parse(text, root))
		{
			Logger::error("cannot read " + path);
			return;
		}
		duration = root.num("duration");
		date = root.str("date");
		data = root.str("data");
		voice_file = platform::combine(folder, voice_name);
		voice_duration = std::clamp(root.num("voice"), 0.0, 1e6);
		const bool spoken = voice_duration > 0.0 && platform::exists(voice_file);
		for (const json::Value& title : root.get("slides").items)
			slides.push_back(title.string);
		// one array per event: time, kind, then its values
		for (const json::Value& v : root.get("events").items)
		{
			auto num = [&](size_t i) { return i < v.items.size() && std::isfinite(v.items[i].number) ? v.items[i].number : 0.0; };
			auto whole = [&](size_t i) { return (int)std::clamp(num(i), -1e6, 2e6); };
			if (v.items.size() < 2)
				continue;
			RecordedEvent e;
			e.time = std::max(num(0), events.empty() ? 0.0 : events.back().time);
			const int kind = (int)(std::find(kind_names, kind_names + kinds, v.items[1].string) - kind_names);
			if (kind == kinds)
				continue;
			e.kind = (RecordedEvent::Kind)kind;
			switch (e.kind)
			{
			case RecordedEvent::View: e.size = (float)num(4), e.angle = (float)num(5); [[fallthrough]];
			case RecordedEvent::Mouse:
			case RecordedEvent::Wheel: e.x = (float)num(2), e.y = (float)num(3); break;
			case RecordedEvent::Key: e.key = v.items.size() > 2 ? v.items[2].string : "", e.b = whole(3); break;
			case RecordedEvent::Overview: e.a = e.b = -1; break;
			case RecordedEvent::Ink:
				e.a = whole(2), e.b = whole(3), e.x = (float)num(4), e.y = (float)num(5), e.size = (float)num(6);
				e.key = v.items.size() > 7 ? v.items[7].string : "";
				break;
			default: e.a = whole(2), e.b = whole(3); break;
			}
			const size_t voice = e.kind == RecordedEvent::Overview ? 2 : 4;
			if (spoken && e.is_step() && v.items.size() > voice)
				e.voice = std::max(num(voice), -1.0);
			e.whole = e.kind == RecordedEvent::Step && num(5) != 0.0;
			if (e.kind == RecordedEvent::View && e.size <= 0.0f)
				continue;
			events.push_back(e);
		}
		if (!events.empty())
			duration = std::max(duration, events.back().time);
		if (!spoken)
			voice_file.clear(), voice_duration = 0.0;
	}

	bool Recording::save(const std::string& folder)
	{
		namespace fs = std::filesystem;
		const fs::path voice = portable::utf8_path(platform::combine(folder, voice_name));
		std::error_code error;
		if (empty() || voice_file.empty())
			fs::remove(voice, error);
		else if (!fs::equivalent(portable::utf8_path(voice_file), voice, error))
		{
			if (!fs::copy_file(portable::utf8_path(voice_file), voice, fs::copy_options::overwrite_existing, error))
				return false;
			voice_file = platform::combine(folder, voice_name);
		}
		const std::string path = platform::combine(folder, file_name);
		if (empty())
		{
			std::error_code ec;
			std::filesystem::remove(portable::utf8_path(path), ec);
			return !ec;
		}
		// a thousandth of a second, a hundredth of a unit: a line per event stays short
		auto number = [](double v, int digits) {
			char text[40];
			std::snprintf(text, sizeof(text), "%.*f", digits, v);
			return std::string(text);
		};
		std::string out = "{\n\"format\": 1,\n\"duration\": " + number(duration, 3) + ",\n\"date\": " + json::dump(json::Value::of(date))
			+ ",\n\"voice\": " + number(voice_duration, 3) + ",\n\"data\": " + json::dump(json::Value::of(data)) + ",\n\"slides\": [";
		for (size_t i = 0; i < slides.size(); i++)
			out += (i ? ", " : "") + json::dump(json::Value::of(slides[i]));
		out += "],\n\"events\": [\n";
		for (size_t i = 0; i < events.size(); i++)
		{
			const RecordedEvent& e = events[i];
			out += "[" + number(e.time, 3) + ", \"" + kind_names[e.kind] + "\"";
			switch (e.kind)
			{
			case RecordedEvent::Overview:
				if (e.voice >= 0.0)
					out += ", " + number(e.voice, 3);
				break;
			case RecordedEvent::View: out += ", " + number(e.x, 2) + ", " + number(e.y, 2) + ", " + number(e.size, 3) + ", " + number(e.angle, 5); break;
			case RecordedEvent::Mouse:
			case RecordedEvent::Wheel: out += ", " + number(e.x, 2) + ", " + number(e.y, 2); break;
			case RecordedEvent::Key: out += ", " + json::dump(json::Value::of(e.key)) + ", " + std::to_string(e.b); break;
			case RecordedEvent::Text: out += ", " + std::to_string(e.a); break;
			case RecordedEvent::Ink:
				out += ", " + std::to_string(e.a) + ", " + std::to_string(e.b);
				if (e.a == RecordedEvent::InkBegin || e.a == RecordedEvent::InkPoint)
					out += ", " + number(e.x, 2) + ", " + number(e.y, 2);
				if (e.a == RecordedEvent::InkBegin)
					out += ", " + number(e.size, 3) + ", " + json::dump(json::Value::of(e.key));
				break;
			default:
				out += ", " + std::to_string(e.a) + ", " + std::to_string(e.b);
				if (e.voice >= 0.0 || e.whole)
					out += ", " + number(e.voice, 3);
				if (e.whole)
					out += ", 1";
				break;
			}
			out += i + 1 < events.size() ? "],\n" : "]\n";
		}
		return platform::write_text(path, out + "]\n}\n");
	}
}
