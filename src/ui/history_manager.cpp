// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/history_manager.h"
#include "common/json.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/sha256.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <ctime>
#include <filesystem>

namespace ui
{
	namespace platform = imgui_app::platform;
	static constexpr size_t max_undo = 200, max_versions = 100;
	static constexpr double version_interval = 120.0;

	static std::string now_text(const char* format)
	{
		const std::time_t now = std::time(nullptr);
		char text[32];
		std::strftime(text, sizeof(text), format, std::localtime(&now));
		return text;
	}

	// ---- What changed between two states ----

	static std::string widget_name(const json::Value& w)
	{
		std::string key = "WIDGET_" + w.str("type");
		std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return (char)std::toupper(c); });
		return TR(key.c_str());
	}

	// Common start and end of two lists of JSON values: what lies between them changed
	template <typename Same>
	static void middle(size_t na, size_t nb, Same same, size_t& start, size_t& end_a, size_t& end_b)
	{
		start = 0;
		while (start < na && start < nb && same(start, start))
			start++;
		end_a = na, end_b = nb;
		while (end_a > start && end_b > start && same(end_a - 1, end_b - 1))
			end_a--, end_b--;
	}

	// A text held by both states under the same key, when it differs
	static void add_text(HistoryChange& change, const json::Value& a, const json::Value& b, const char* key, const char* name = "")
	{
		const std::string before = a.str(key), after = b.str(key);
		if (before != after)
			change.texts.push_back({ name, text_diff::compare(before, after) });
	}

	// Describes in words what has changed between two states of a slide
	static void slide_differences(const json::Value& a, const json::Value& b, int number, std::vector<HistoryChange>& out)
	{
		const std::string n = std::to_string(number);
		// anything but the widgets, compared below, and the number that the links give to a slide
		auto other = [](const json::Value& one, const json::Value& two) {
			return std::any_of(one.members.begin(), one.members.end(), [&](const auto& m) {
				return m.first != "widgets" && m.first != "id" && json::dump(m.second, false) != json::dump(two.get(m.first.c_str()), false);
			});
		};
		if (other(a, b) || other(b, a))
		{
			HistoryChange c{ i18n::fmt(TR("HIST_SLIDE_CHANGED"), n.c_str(), b.str("title").c_str()), {} };
			add_text(c, a, b, "title", TR("PROP_TITLE"));
			add_text(c, a, b, "notes", TR("PROP_NOTES"));
			out.push_back(std::move(c));
		}
		const auto& wa = a.get("widgets").items;
		const auto& wb = b.get("widgets").items;
		size_t start, end_a, end_b;
		middle(wa.size(), wb.size(), [&](size_t i, size_t j) { return json::dump(wa[i], false) == json::dump(wb[j], false); }, start, end_a, end_b);
		for (size_t i = start, j = start; i < end_a || j < end_b; i++, j++)
		{
			if (i < end_a && j < end_b)
			{
				// moved or resized only, or changed
				bool moved = true;
				for (const auto& m : wb[j].members)
					if (m.first != "frame" && m.first != "angle" && json::dump(m.second, false) != json::dump(wa[i].get(m.first.c_str()), false))
						moved = false;
				out.push_back({ i18n::fmt(TR(moved ? "HIST_WIDGET_MOVED" : "HIST_WIDGET_CHANGED"), n.c_str(), widget_name(wb[j]).c_str()), {} });
				if (!moved && wa[i].str("type") == wb[j].str("type"))
					for (const char* key : { "markdown", "code", "text", "data", "tooltip" })
						add_text(out.back(), wa[i], wb[j], key);
			}
			else if (j < end_b)
				out.push_back({ i18n::fmt(TR("HIST_WIDGET_ADDED"), n.c_str(), widget_name(wb[j]).c_str()), {} });
			else
				out.push_back({ i18n::fmt(TR("HIST_WIDGET_REMOVED"), n.c_str(), widget_name(wa[i]).c_str()), {} });
		}
	}

	std::vector<HistoryChange> HistoryManager::differences(const std::string& before, const std::string& after)
	{
		std::vector<HistoryChange> out;
		json::Value a, b;
		if (!json::parse(before, a) || !json::parse(after, b))
			return out;
		for (const auto& m : b.members)
			if (m.first != "slides" && json::dump(m.second, false) != json::dump(a.get(m.first.c_str()), false))
			{
				out.push_back({ TR("HIST_PROPERTIES"), {} });
				break;
			}
		const auto& sa = a.get("slides").items;
		const auto& sb = b.get("slides").items;
		size_t start, end_a, end_b;
		middle(sa.size(), sb.size(), [&](size_t i, size_t j) { return json::dump(sa[i], false) == json::dump(sb[j], false); }, start, end_a, end_b);
		const size_t changed = std::min(end_a, end_b) - start;
		for (size_t k = 0; k < changed; k++)
			slide_differences(sa[start + k], sb[start + k], (int)(start + k + 1), out);
		for (size_t j = start + changed; j < end_b; j++)
			out.push_back({ i18n::fmt(TR("HIST_SLIDE_ADDED"), std::to_string(j + 1).c_str(), sb[j].str("title").c_str()), {} });
		for (size_t i = start + changed; i < end_a; i++)
			out.push_back({ i18n::fmt(TR("HIST_SLIDE_REMOVED"), std::to_string(i + 1).c_str(), sa[i].str("title").c_str()), {} });
		return out;
	}

	// Name of a step of undo: the one announced by the action, otherwise its first difference
	std::string HistoryManager::change_label(const std::string& before, const std::string& after) const
	{
		if (!_next_label.empty())
			return _next_label;
		const std::vector<HistoryChange> list = differences(before, after);
		if (list.empty())
			return TR("HIST_CHANGE");
		return list.size() == 1 ? list[0].label : list[0].label + i18n::fmt(TR("HIST_MORE"), std::to_string(list.size() - 1).c_str());
	}


	void HistoryManager::reset(std::string state, bool saved)
	{
		_undo.clear();
		_redo.clear();
		_current = { std::move(state), TR(saved ? "HIST_OPENED" : "HIST_NEW"), now_text("%H:%M:%S") };
		_changed = false;
		_next_label.clear();
	}

	void HistoryManager::commit(std::string state)
	{
		_changed = false;
		if (state == _current.state)
		{
			_next_label.clear();
			return;
		}
		const std::string label = change_label(_current.state, state);
		_next_label.clear();
		_undo.push_back(std::move(_current));
		if (_undo.size() > max_undo)
			_undo.erase(_undo.begin());
		_redo.clear();
		_current = { std::move(state), label, now_text("%H:%M:%S") };
	}

	bool HistoryManager::undo()
	{
		if (_undo.empty()) return false;
		_redo.push_back(std::move(_current));
		_current = std::move(_undo.back());
		_undo.pop_back();
		return true;
	}

	bool HistoryManager::redo()
	{
		if (_redo.empty()) return false;
		_undo.push_back(std::move(_current));
		_current = std::move(_redo.back());
		_redo.pop_back();
		return true;
	}

	const HistoryManager::Step& HistoryManager::step(int index) const
	{
		const int present = undo_count();
		return index < present ? _undo[index] : index == present ? _current : _redo[_redo.size() - 1 - (index - present - 1)];
	}

	std::string HistoryManager::undo_label() const { return _undo.empty() ? std::string() : _current.label; }
	std::string HistoryManager::redo_label() const { return _redo.empty() ? std::string() : _redo.back().label; }

	// ---- Versions on disk ----

	std::string HistoryManager::versions_folder(const std::string& document)
	{
		if (document.empty())
			return "";
		return platform::combine(platform::combine(portable::data_folder(), "history"), sha256::hex(document).substr(0, 16));
	}

	// Keeps a dated copy of the presentation, unless it equals the latest one. `kind` tells what caused it
	bool HistoryManager::add_version(const std::string& folder, const std::string& text, const char* kind)
	{
		if (folder.empty())
			return false;
		std::vector<std::string> files = platform::list_files(folder);
		std::string latest;
		if (!files.empty() && platform::read_text(platform::combine(folder, files.back()), latest) && latest == text)
			return false;
		const std::string name = now_text("%Y%m%d-%H%M%S") + "_" + kind + ".json";
		if (!platform::write_text(platform::combine(folder, name), text))
		{
			Logger::error("cannot write the version " + name);
			return false;
		}
		files.push_back(name);
		std::error_code ec;
		for (size_t i = 0; files.size() - i > max_versions; i++)
			std::filesystem::remove(std::filesystem::u8path(platform::combine(folder, files[i])), ec);
		return true;
	}


	bool HistoryManager::version_due(double now, bool modified)
	{
		if (!modified)
			_version_due = now + version_interval;
		else if (now > _version_due)
		{
			_version_due = now + version_interval;
			return true;
		}
		return false;
	}
}
