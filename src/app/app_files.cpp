// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The File instruments: a text, a log or a JSON file of the folder of the presentation, read into channels or written from
// them. Nothing is written until the user has allowed the file on this computer.

#include "app/app.h"
#include "app/runtime/channel_manager.h"
#include "data/table.h"
#include "app/runtime/channel_store.h"
#include "model/widgets/instrument.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace ui
{
	namespace
	{
		constexpr size_t max_read = 64 * 1024;

		std::filesystem::path file_path(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }

		// A channel as a line of a log writes it
		std::string logged(const core::Value& value)
		{
			if (const bool* b = std::get_if<bool>(&value)) return *b ? "1" : "0";
			if (const std::string* t = std::get_if<std::string>(&value)) return *t;
			std::vector<double> numbers;
			if (!std::get_if<double>(&value) && !core::numbers_of(value, numbers)) return std::string();
			if (const double* d = std::get_if<double>(&value)) numbers = { *d };
			std::string text;
			for (const double number : numbers)
			{
				char figure[32];
				std::snprintf(figure, sizeof figure, "%.10g", number);
				text += (text.empty() ? "" : ", ") + std::string(figure);
			}
			return text;
		}

		// A file inside the folder of the presentation, of a text kind; never the presentation itself
		bool usable(const std::string& file)
		{
			if (file.empty() || file.find(':') != std::string::npos || file.find("..") != std::string::npos || file[0] == '/' || file[0] == '\\')
				return false;
			std::string name = file;
			std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			const size_t dot = name.rfind('.');
			const std::string extension = dot == std::string::npos ? std::string() : name.substr(dot);
			return (extension == ".txt" || extension == ".log" || extension == ".csv" || extension == ".json")
				&& !name.ends_with("presentation.json");
		}

		// "key=channel", or a name which serves as both
		std::pair<std::string, std::string> split(const std::string& line)
		{
			const size_t equals = line.find('=');
			return equals == std::string::npos ? std::make_pair(line, line) : std::make_pair(line.substr(0, equals), line.substr(equals + 1));
		}

		// The member of an object at "a.b.c"
		const json::Value& at(const json::Value& root, const std::string& key)
		{
			const json::Value* value = &root;
			for (size_t from = 0; from <= key.size();)
			{
				const size_t to = std::min(key.find('.', from), key.size());
				value = &value->get(key.substr(from, to - from).c_str());
				from = to + 1;
			}
			return *value;
		}

		core::Value channel_of(const json::Value& v)
		{
			if (v.type == json::Value::Bool) return v.boolean;
			if (v.type == json::Value::Number) return v.number;
			if (v.type == json::Value::String) return v.string;
			std::vector<double> numbers;
			for (const json::Value& item : v.items)
				if (item.type == json::Value::Number)
					numbers.push_back(item.number);
			return numbers.empty() ? core::Value() : core::Value(numbers);
		}
	}

	bool App::file_write_allowed(const std::string& file) const
	{
		return std::find(_prefs.writable_files.begin(), _prefs.writable_files.end(), document() + "|" + file) != _prefs.writable_files.end();
	}

	void App::allow_file_write(const std::string& file, bool allow)
	{
		const std::string key = document() + "|" + file;
		std::erase(_prefs.writable_files, key);
		if (allow)
			_prefs.writable_files.push_back(key);
		save_preferences();
	}

	void App::run_file_widgets()
	{
		using Mode = model::InstrumentWidget::FileMode;
		const double now = ImGui::GetTime();
		if (_presentation.folder().empty())
			return;
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
			for (int k = 0; k < (int)_presentation.slides[s].widgets.size(); k++)
			{
				const model::Widget& widget = *_presentation.slides[s].widgets[k];
				if (widget.type() != model::WidgetType::Instrument)
					continue;
				const auto& w = static_cast<const model::InstrumentWidget&>(widget);
				if (w.kind != model::InstrumentWidget::Kind::File || !usable(w.file) || !_channels->active(widget))
					continue;
				FileState& state = _files[&widget];
				const std::string path = _presentation.path_of(w.file);
				const std::string author = std::to_string(s + 1) + "/" + std::to_string(k + 1);
				const auto snapshot = _channels->store().snapshot();
				std::vector<core::Write> writes;

				// a line of the log at each rising edge of the trigger
				if (w.file_mode == Mode::Log)
				{
					const bool high = !w.channel_y.empty() && core::truth(snapshot->get(w.channel_y));
					if (high && !state.high && file_write_allowed(w.file))
					{
						const std::time_t time = std::time(nullptr);
						char date[24];
						std::strftime(date, sizeof date, "%Y-%m-%d %H:%M:%S", std::localtime(&time));
						std::ofstream out(file_path(path), std::ios::app | std::ios::binary);
						out << date << ' ' << logged(snapshot->get(w.channel)) << '\n';
						state.next = 0.0;
					}
					state.high = high;
				}
				if (now < state.next)
					continue;
				state.next = now + 0.5;

				if (w.file_mode == Mode::JsonWrite)
				{
					json::Value root = json::Value::object();
					for (const std::string& line : w.options)
					{
						const auto [key, name] = split(line);
						const core::Value value = snapshot->get(name);
						std::vector<double> numbers;
						if (const bool* b = std::get_if<bool>(&value))
							root.set(key, json::Value::of(*b));
						else if (const double* d = std::get_if<double>(&value); d && std::isfinite(*d))
							root.set(key, json::Value::of(*d));
						else if (const std::string* t = std::get_if<std::string>(&value))
							root.set(key, json::Value::of(*t));
						else if (core::numbers_of(value, numbers))
						{
							json::Value list = json::Value::array();
							for (const double item : numbers)
								list.add(json::Value::of(item));
							root.set(key, std::move(list));
						}
					}
					const std::string text = json::dump(root) + "\n";
					if (text != state.text && !root.members.empty() && file_write_allowed(w.file)
						&& (std::ofstream(file_path(path), std::ios::binary) << text))
						state.text = text;
					continue;
				}

				// read again only when the file has changed
				std::error_code error;
				const auto time = std::filesystem::last_write_time(file_path(path), error);
				const long long stamp = error ? 0 : (long long)time.time_since_epoch().count();
				if (stamp == state.stamp)
					continue;
				state.stamp = stamp;
				std::string text;
				if (!stamp || std::filesystem::file_size(file_path(path), error) > 4 * max_read || !data::load_text(path, text))
					text.clear();
				// a log shows its end, a text its beginning
				if (text.size() > max_read)
					text = w.file_mode == Mode::Log ? text.substr(text.size() - max_read) : text.substr(0, max_read);
				state.text = text;
				if (w.file_mode == Mode::Text && !w.channel.empty())
					writes.push_back({ w.channel, core::Value(text), core::Write::Operation::Set, author });
				json::Value root;
				if (w.file_mode == Mode::JsonRead && json::parse(text, root))
					for (const std::string& line : w.options)
					{
						const auto [key, name] = split(line);
						if (const core::Value value = channel_of(at(root, key)); !std::holds_alternative<std::monostate>(value))
							writes.push_back({ name, value, core::Write::Operation::Set, author });
					}
				if (!writes.empty())
					_channels->store().post(std::move(writes));
			}
	}
}
