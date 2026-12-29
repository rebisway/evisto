// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Inspector of the channels: their value, their declaration, the widgets which write and read them and what looks wrong.

#include "app/app.h"
#include "core/sequence.h"
#include "settings/preferences.h"
#include "app/runtime/channel_manager.h"
#include "common/i18n.h"
#include "common/json.h"
#include "core/load.h"
#include "model/fields.h"
#include "model/rename.h"
#include "model/widgets/logic.h"
#include <cstdlib>
#include <algorithm>
#include <set>
#include <map>
#include <cstdio>

namespace ui
{
	namespace
	{
		std::string shown(const core::Value& value)
		{
			char text[32];
			if (const bool* b = std::get_if<bool>(&value))
				return *b ? "true" : "false";
			if (const double* d = std::get_if<double>(&value))
			{
				std::snprintf(text, sizeof text, "%.6g", *d);
				return text;
			}
			if (const std::string* s = std::get_if<std::string>(&value))
				return s->substr(0, std::min(s->find('\n'), size_t(80)));
			if (const core::Level* level = std::get_if<core::Level>(&value))
				return *level == core::Level::HighZ ? "Z" : "X";
			if (const std::vector<double>* v = std::get_if<std::vector<double>>(&value))
			{
				std::string list = "[" + std::to_string(v->size()) + "]";
				for (size_t i = 0; i < v->size() && i < 6; i++)
				{
					std::snprintf(text, sizeof text, " %.4g", (*v)[i]);
					list += text;
				}
				return list;
			}
			return "";
		}

		const char* type_key(const core::Value& value, core::ChannelInfo::Type declared)
		{
			using T = core::ChannelInfo::Type;
			if (declared == T::Switch || (declared == T::Any && std::holds_alternative<bool>(value)))
				return "CHANNELS_SWITCH";
			if (declared == T::Number || (declared == T::Any && std::holds_alternative<double>(value)))
				return "CHANNELS_NUMBER";
			if (declared == T::Text || (declared == T::Any && std::holds_alternative<std::string>(value)))
				return "CHANNELS_TEXT";
			if (std::holds_alternative<std::vector<double>>(value))
				return "CHANNELS_VECTOR";
			return nullptr;
		}

		// What is typed to force a channel: a switch, else a number, else a text
		core::Value typed(const std::string& text)
		{
			if (text == "true" || text == "false")
				return text == "true";
			char* end = nullptr;
			const double number = std::strtod(text.c_str(), &end);
			if (!text.empty() && !*end)
				return number;
			return text;
		}
	}

	// The label of the widget "slide/widget" from 1 which wrote, else the author as it is
	std::string App::writer_label(const std::string& author) const
	{
		int slide = 0, widget = 0;
		if (std::sscanf(author.c_str(), "%d/%d", &slide, &widget) != 2 || slide < 1 || slide > (int)_presentation.slides.size())
			return author;
		const auto& widgets = _presentation.slides[slide - 1].widgets;
		if (widget < 1 || widget > (int)widgets.size())
			return author;
		return std::to_string(slide) + " \xC2\xB7 " + widget_label(*widgets[widget - 1]);
	}

	// Ports of the widgets and declarations of the core, read again twice a second
	namespace
	{
		// The output follows the inputs at once: a loop of such widgets has no defined value
		bool immediate(const model::Widget& widget)
		{
			if (widget.type() == model::WidgetType::TruthTable)
				return true;
			if (widget.type() != model::WidgetType::Block)
				return false;
			using Kind = model::BlockWidget::Kind;
			const Kind kind = static_cast<const model::BlockWidget&>(widget).kind;
			return kind == Kind::Compare || kind == Kind::Logic || kind == Kind::Math || kind == Kind::Formula || kind == Kind::Saturation || kind == Kind::DeadZone
				|| kind == Kind::Multiplexer || kind == Kind::Interpolation || kind == Kind::Noise || kind == Kind::Array;
		}

		// `from` leads back to itself
		bool loops(const std::map<std::string, std::set<std::string>>& next, const std::string& from)
		{
			std::set<std::string> seen;
			std::vector<std::string> pending{ from };
			while (!pending.empty())
			{
				const std::string name = std::move(pending.back());
				pending.pop_back();
				const auto found = next.find(name);
				if (found == next.end())
					continue;
				for (const std::string& target : found->second)
				{
					if (target == from)
						return true;
					if (seen.insert(target).second)
						pending.push_back(target);
				}
			}
			return false;
		}
	}

	void App::refresh_channel_rows()
	{
		const double now = ImGui::GetTime();
		if (now - _channels_checked < 0.5)
			return;
		_channels_checked = now;

		json::Value slides = json::Value::array();
		for (const auto& slide : _presentation.slides)
		{
			json::Value widgets = json::Value::array();
			for (const auto& widget : slide.widgets)
				widgets.add(widget->to_json());
			slides.add(json::Value::object().set("widgets", std::move(widgets)));
		}
		std::string source = json::dump(json::Value::object().set("slides", std::move(slides)), false);
		if (source != _channels_source)
		{
			_channels_source = std::move(source);
			core::Loaded loaded;
			core::load(_channels_source, loaded);
			*_channel_infos = std::move(loaded.channels);
		}

		std::map<std::string, ChannelRow> rows;
		const std::vector<ChannelPort> ports = channel_ports();
		std::map<std::pair<int, int>, std::pair<std::vector<std::string>, std::vector<std::string>>> immediates;	// inputs, outputs
		std::set<std::tuple<std::string, int, int>> sources;
		for (const ChannelPort& port : ports)
		{
			if (port.name.empty() || model::Fields::constant(port.name))
				continue;
			ChannelRow& row = rows[port.name];
			row.mixed |= (!row.writers.empty() || !row.readers.empty()) && row.port != port.type;
			row.port = port.type;
			auto& list = port.output ? row.writers : row.readers;
			const auto& widget = *_presentation.slides[port.slide].widgets[port.widget];
			if (immediate(widget))
				(port.output ? immediates[{ port.slide, port.widget }].second : immediates[{ port.slide, port.widget }].first).push_back(port.name);
			const bool program = widget.type() == model::WidgetType::Algorithm;
			if (port.output && sources.emplace(port.name, program ? -1 : port.slide, program ? -1 : port.widget).second)
				++row.sources;
			const std::string label = std::to_string(port.slide + 1) + " \xC2\xB7 " + widget_label(widget);
			if (list.find(label) != std::string::npos)
				continue;
			list += list.empty() ? label : ", " + label;
			if (row.slide < 0 || port.output)
				row.slide = port.slide, row.widget = port.widget;
		}
		std::map<std::string, std::set<std::string>> next;
		for (const auto& [widget, names] : immediates)
			for (const std::string& input : names.first)
				next[input].insert(names.second.begin(), names.second.end());
		for (auto& [name, row] : rows)
			row.loop = loops(next, name);
		// the channels written without a port: scripts, programs, the application
		for (const auto& [name, value] : _channels->store().snapshot()->values)
			if (!name.empty() && name.front() != '@' && !std::holds_alternative<std::monostate>(value))
				rows[name];
		_channel_rows.assign(rows.begin(), rows.end());
	}

	void App::write_initial(const std::string& channel, const std::string& value)
	{
		_channels->store().post({ { channel, typed(value), core::Write::Operation::Set, core::reset_author } });
		_channels->store().apply();
	}

	bool App::taken(const std::string& name) const
	{
		return std::any_of(_channel_rows.begin(), _channel_rows.end(), [&](const auto& row) { return row.first == name; });
	}

	bool App::rename_selected_channels(const std::string& find, const std::string& replace)
	{
		const std::vector<int> selected = selection();
		_channels_checked = -1.0;
		refresh_channel_rows();
		std::map<std::string, std::string> names;
		std::set<std::string> given;
		for (const ChannelPort& port : channel_ports())
		{
			if (port.type != model::PortType::Control || port.slide != _slide || names.count(port.name) || !model::channel_name(port.name)
				|| model::Fields::constant(port.name) || std::find(selected.begin(), selected.end(), port.widget) == selected.end())
				continue;
			std::string name = find.empty() ? replace + port.name : port.name;
			for (size_t at = 0; !find.empty() && (at = name.find(find, at)) != std::string::npos; at += replace.size())
				name.replace(at, find.size(), replace);
			if (name != port.name)
				names[port.name] = name;
		}
		// all or nothing: no name may merge two channels
		for (const auto& [from, to] : names)
			if (!model::channel_name(to) || model::Fields::constant(to) || !given.insert(to).second || (taken(to) && !names.count(to)))
				return false;
		if (names.empty())
			return false;
		keep_script_data(true);
		// through passing names, so that one renaming cannot catch the result of another
		int n = 0;
		for (const auto& [from, to] : names)
			model::rename_channel(_presentation, from, "rename__" + std::to_string(n++));
		n = 0;
		for (const auto& [from, to] : names)
		{
			model::rename_channel(_presentation, "rename__" + std::to_string(n++), to);
			std::replace(_plot_names.begin(), _plot_names.end(), from, to);
			if (auto scale = _plot_scales.extract(from); !scale.empty())
				scale.key() = to, _plot_scales.insert(std::move(scale));
			if (_trigger_channel == from)
				_trigger_channel = to;
			if (_wire_filter == from)
				_wire_filter = to;
		}
		_channel_selected.clear();
		_restart_simulation = true;
		_channels_checked = -1.0;
		touch();
		return true;
	}

	bool App::rename_channel(const std::string& from, const std::string& to)
	{
		if (from == to || !model::channel_name(from) || !model::channel_name(to) || model::Fields::constant(from) || model::Fields::constant(to))
			return false;
		// a name already taken would merge two channels
		_channels_checked = -1.0;
		refresh_channel_rows();
		const auto all = model::renamed_with(_presentation, from, to);
		if (all.empty() || std::any_of(all.begin(), all.end(), [&](const auto& pair) { return taken(pair.second); }))
			return false;
		keep_script_data(true);
		// scripts trusted for good stay so: only the names of their channels change
		const bool trusted = _prefs.trusts(scripts_hash());
		if (!model::rename_channel(_presentation, from, to))
			return false;
		if (trusted)
			trust_scripts(), save_preferences();
		for (const auto& [before, after] : all)
		{
			std::replace(_plot_names.begin(), _plot_names.end(), before, after);
			if (auto scale = _plot_scales.extract(before); !scale.empty())
				scale.key() = after, _plot_scales.insert(std::move(scale));
			if (_trigger_channel == before)
				_trigger_channel = after;
			if (_wire_filter == before)
				_wire_filter = after;
		}
		_channel_selected = to;
		_restart_simulation = true;		// the channels take the new names
		_channels_checked = -1.0;
		touch();
		return true;
	}

	void App::arbitration_row(const std::string& channel)
	{
		auto& store = _channels->store();
		const auto found = _presentation.channel_rules.find(channel);
		const std::string rule = found == _presentation.channel_rules.end() ? std::string() : found->second;
		const bool priority = rule.starts_with("priority:");
		const std::string kept[] = { "", "priority:", "min", "max", "sum" };
		const char* labels[] = { TR("ARBITER_LAST"), TR("ARBITER_PRIORITY"), TR("ARBITER_MIN"), TR("ARBITER_MAX"), TR("ARBITER_SUM") };
		int mode = priority ? 1 : rule == "min" ? 2 : rule == "max" ? 3 : rule == "sum" ? 4 : 0;
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9.0f);
		if (ImGui::Combo("##arbiter", &mode, labels, IM_ARRAYSIZE(labels)))
		{
			if (mode == 0)
				_presentation.channel_rules.erase(channel);
			else
				_presentation.channel_rules[channel] = kept[mode];
			touch();
		}
		ImGui::SetItemTooltip("%s", TR("ARBITER_TIP"));
		ImGui::SameLine();
		if (ImGui::Button(TR("ARBITER_SOURCES")))
			ImGui::OpenPopup("##sources");
		if (!ImGui::BeginPopup("##sources"))
			return;
		// those of the priority list first, in its order, then the others
		std::vector<std::string> order;
		for (size_t at = 9; priority && at < rule.size();)
		{
			const size_t end = std::min(rule.find(',', at), rule.size());
			order.push_back(rule.substr(at, end - at));
			at = end + 1;
		}
		for (const auto& source : store.sources(channel))
			if (std::find(order.begin(), order.end(), source.first) == order.end())
				order.push_back(source.first);
		if (order.empty())
			ImGui::TextUnformatted(TR("ARBITER_NONE"));
		for (size_t i = 0; i < order.size(); i++)
		{
			ImGui::PushID((int)i);
			if (priority)
			{
				ImGui::BeginDisabled(i == 0);
				if (ImGui::ArrowButton("##up", ImGuiDir_Up))
				{
					std::swap(order[i], order[i - 1]);
					std::string listed = "priority:";
					for (const std::string& author : order)
						listed += (listed.back() == ':' ? "" : ",") + author;
					_presentation.channel_rules[channel] = listed;
					touch();
				}
				ImGui::EndDisabled();
				ImGui::SameLine();
			}
			std::string value;
			for (const auto& source : store.sources(channel))
				if (source.first == order[i])
					value = shown(source.second);
			ImGui::AlignTextToFramePadding();
			ImGui::Text("%s : %s", order[i].c_str(), value.c_str());
			ImGui::PopID();
		}
		ImGui::EndPopup();
	}

	void App::limit_row(const std::string& channel)
	{
		const auto found = _presentation.channel_limits.find(channel);
		core::Limit limit = found == _presentation.channel_limits.end() ? core::Limit{} : found->second;
		bool changed = false;
		const char* labels[] = { TR("LIMIT_RATE"), TR("LIMIT_THRESHOLD") };
		for (int i = 0; i < 2; i++)
		{
			ImGui::PushID(i);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(labels[i]);
			ImGui::SameLine();
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
			changed |= ImGui::InputDouble("##limit", &limit[i], 0.0, 0.0, "%g");
			ImGui::SetItemTooltip("%s", TR("LIMIT_TIP"));
			ImGui::SameLine();
			ImGui::PopID();
		}
		ImGui::NewLine();
		if (!changed)
			return;
		limit = { std::max(limit[0], 0.0), std::max(limit[1], 0.0) };
		if (limit == core::Limit{})
			_presentation.channel_limits.erase(channel);
		else
			_presentation.channel_limits[channel] = limit;
		touch();
	}

	void App::channels_contents(bool docked)
	{
		simulation_row();
		if (ImGui::RadioButton(TR("CHANNELS_TABLE"), !_channels_curves))
			_channels_curves = false;
		ImGui::SameLine();
		if (ImGui::RadioButton(TR("CHANNELS_CURVES"), _channels_curves))
			_channels_curves = true;
		ImGui::SameLine();
		if (_channels_curves)
		{
			panel_buttons(docked, _prefs.channels_docked, _show_channels);
			ImGui::Separator();
			recorder_contents();
			return;
		}
		refresh_channel_rows();
		_channels_filter.Draw(TR("LOG_FILTER"), ImGui::GetFontSize() * 16.0f);
		ImGui::SameLine();
		ImGui::Checkbox(TR("CHANNELS_PROBLEMS"), &_channels_problems);
		panel_buttons(docked, _prefs.channels_docked, _show_channels);
		ImGui::Separator();

		auto& store = _channels->store();
		if (!_channel_selected.empty())
		{
			// forcing: the channel keeps the typed value until it is released
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(_channel_selected.c_str());
			ImGui::SameLine();
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
			char buffer[128];
			std::snprintf(buffer, sizeof buffer, "%s", _channel_forced_text.c_str());
			const bool entered = ImGui::InputText("##forced", buffer, sizeof buffer, ImGuiInputTextFlags_EnterReturnsTrue);
			_channel_forced_text = buffer;
			ImGui::SameLine();
			if (ImGui::Button(TR("CHANNELS_FORCE")) || entered)
				store.force(_channel_selected, typed(_channel_forced_text)), store.apply();
			ImGui::SameLine();
			ImGui::BeginDisabled(!store.held(_channel_selected));
			if (ImGui::Button(TR("CHANNELS_RELEASE")))
				store.release(_channel_selected);
			ImGui::EndDisabled();
			// the value of the opening, and the return to it
			ImGui::SameLine();
			const auto initial = _presentation.initial_values.find(_channel_selected);
			char first[128];
			std::snprintf(first, sizeof first, "%s", initial == _presentation.initial_values.end() ? "" : initial->second.c_str());
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
			if (ImGui::InputTextWithHint("##initial", TR("CHANNELS_INITIAL"), first, sizeof first))
			{
				if (*first)
					_presentation.initial_values[_channel_selected] = first;
				else
					_presentation.initial_values.erase(_channel_selected);
				touch();
			}
			ImGui::SetItemTooltip("%s", TR("CHANNELS_INITIAL_TIP"));
			ImGui::SameLine();
			ImGui::BeginDisabled(!*first);
			if (ImGui::Button("\xE2\x86\xBA##initial"))
				write_initial(_channel_selected, first);
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("%s", TR("CHANNELS_RESET"));
			ImGui::SameLine();
			arbitration_row(_channel_selected);
			ImGui::SameLine();
			if (ImGui::Button("\xE2\x9C\x8E##rename"))
				_channel_rename = _channel_selected, ImGui::OpenPopup("##rename_channel");
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("CHANNELS_RENAME"));
			if (ImGui::BeginPopup("##rename_channel"))
			{
				ImGui::TextUnformatted(TR("CHANNELS_RENAME"));
				char buffer[128];
				std::snprintf(buffer, sizeof buffer, "%s", _channel_rename.c_str());
				if (ImGui::IsWindowAppearing())
					ImGui::SetKeyboardFocusHere();
				const bool done = ImGui::InputText("##new_name", buffer, sizeof buffer, ImGuiInputTextFlags_EnterReturnsTrue);
				_channel_rename = buffer;
				if (done && rename_channel(_channel_selected, _channel_rename))
					ImGui::CloseCurrentPopup();
				else if (_channel_rename != _channel_selected && (taken(_channel_rename) || !model::channel_name(_channel_rename)))
					ImGui::TextDisabled("%s", TR("CHANNELS_RENAME_REFUSED"));
				ImGui::EndPopup();
			}
			limit_row(_channel_selected);
			ImGui::SameLine();
			bool plotted = std::find(_plot_names.begin(), _plot_names.end(), _channel_selected) != _plot_names.end();
			if (ImGui::Checkbox(TR("CHANNELS_PLOT"), &plotted))
				plot_channel(_channel_selected, plotted);
			ImGui::SameLine();
			bool isolated = _wire_filter == _channel_selected;
			if (ImGui::Checkbox(TR("CHANNELS_ISOLATE"), &isolated))
				_wire_filter = isolated ? _channel_selected : std::string();
		}
		// the history of the selected channel takes the bottom third
		const float history = _channel_selected.empty() ? 0.0f : std::floor(ImGui::GetContentRegionAvail().y * 0.35f);
		if (!ImGui::BeginTable("##channels", 8, ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV, ImVec2(0.0f, history > 0.0f ? -history : 0.0f)))
			return;
		ImGui::TableSetupScrollFreeze(0, 1);
		static constexpr const char* headers[] = { "CHANNELS_NAME", "CHANNELS_VALUE", "CHANNELS_TYPE", "CHANNELS_UNIT", "CHANNELS_WRITERS", "CHANNELS_READERS", "CHANNELS_STATE", "CHANNELS_AGE" };
		static constexpr float widths[] = { 1.2f, 1.0f, 0.7f, 0.4f, 1.6f, 1.6f, 1.0f, 0.5f };
		for (int i = 0; i < 8; i++)
			ImGui::TableSetupColumn(TR(headers[i]), ImGuiTableColumnFlags_WidthStretch, widths[i]);
		ImGui::TableHeadersRow();

		const auto snapshot = _channels->store().snapshot();
		for (const auto& [name, row] : _channel_rows)
		{
			const core::Value value = snapshot->get(name);
			const auto found = _channel_infos->find(name);
			const core::ChannelInfo info = found == _channel_infos->end() ? core::ChannelInfo() : found->second;
			core::Trace trace;
			const bool written = _channels->store().trace(name, trace);
			const bool control = row.port == model::PortType::Control;

			std::string state;
			bool problem = true;
			if (control && !info.fits(value))
				state = TR("CHANNELS_BAD_TYPE");
			else if (control && row.writers.empty() && !written)
				state = TR("CHANNELS_NO_SOURCE");
			else if (row.mixed)
				state = TR("CHANNELS_MIXED");
			else if (row.loop)
				state = TR("CHANNELS_LOOP");
			else if (control && row.sources > 1)
				state = std::string(TR("CHANNELS_SOURCES")) + " " + std::to_string(row.sources);
			else if (written && trace.conflicts)
				state = std::string(TR("CHANNELS_CONFLICTS")) + " " + std::to_string(trace.conflicts);
			else
			{
				problem = false;
				if (row.readers.empty())
					state = TR("CHANNELS_UNUSED");
			}
			if (store.held(name))
				state = TR("CHANNELS_FORCED"), problem = true;
			std::string writers = row.writers;
			if (written && row.writers.empty())
				writers = writer_label(trace.author);
			if ((_channels_problems && !problem)
				|| !_channels_filter.PassFilter((name + " " + writers + " " + row.readers).c_str()))
				continue;

			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			// a double click shows the widget which writes the channel, else one which reads it
			ImGui::PushID(name.c_str());
			if (ImGui::Selectable(name.c_str(), name == _channel_selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
			{
				if (_channel_selected != name)
					_channel_selected = name, _channel_forced_text = shown(value);
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && row.slide >= 0)
					go_to(row.slide, row.widget);
			}
			ImGui::PopID();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(shown(value).c_str());
			ImGui::TableNextColumn();
			const char* type = row.port == model::PortType::Audio ? "CHANNELS_AUDIO" : row.port == model::PortType::Midi ? "CHANNELS_MIDI" : type_key(value, info.type);
			ImGui::TextUnformatted(type ? TR(type) : "");
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(info.unit.c_str());
			for (const std::string* text : { static_cast<const std::string*>(&writers), &row.readers })
			{
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(text->c_str());
				if (!text->empty() && ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", text->c_str());
			}
			ImGui::TableNextColumn();
			if (problem)
				ImGui::TextColored(_prefs.light() ? ImVec4(0.65f, 0.42f, 0.0f, 1.0f) : ImVec4(0.95f, 0.75f, 0.35f, 1.0f), "%s", state.c_str());
			else
				ImGui::TextDisabled("%s", state.c_str());
			ImGui::TableNextColumn();
			if (written)
				ImGui::Text("%.1f s", std::max(0.0, store.elapsed() - trace.time));
		}
		ImGui::EndTable();

		if (_channel_selected.empty() || !ImGui::BeginTable("##history", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV))
			return;
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn(TR("CHANNELS_AGE"), ImGuiTableColumnFlags_WidthStretch, 0.5f);
		ImGui::TableSetupColumn(TR("CHANNELS_VALUE"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
		ImGui::TableSetupColumn(TR("CHANNELS_AUTHOR"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
		ImGui::TableHeadersRow();
		const std::vector<core::Change> journal = store.journal();
		const double now = store.elapsed();
		int lines = 0;
		for (auto change = journal.rbegin(); change != journal.rend() && lines < 100; ++change)
			if (change->channel == _channel_selected)
			{
				++lines;
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::Text("%.1f s", std::max(0.0, now - change->time));
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(shown(change->value).c_str());
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(writer_label(change->author).c_str());
			}
		ImGui::EndTable();
	}
}
