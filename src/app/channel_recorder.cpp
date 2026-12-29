// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/channel_recorder.h"
#include "core/channels.h"
#include "common/i18n.h"
#include "imgui_app_platform.h"
#include "imgui.h"
#include "implot.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include <variant>

namespace ui
{
	namespace
	{
		constexpr size_t max_samples = 36000;		// ten minutes at 60 frames a second
	}

	void ChannelRecorder::plot(const std::string& name, bool plot)
	{
		const auto at = std::find(_names.begin(), _names.end(), name);
		if (plot == (at != _names.end()))
			return;
		if (plot)
		{
			// the samples taken before the channel was chosen are empty
			_names.push_back(name);
			_values.emplace_back(_times.size(), NAN);
		}
		else
		{
			_values.erase(_values.begin() + (at - _names.begin()));
			_names.erase(at);
			if (_names.empty())
				_times.clear();
		}
	}

	bool ChannelRecorder::plots(const std::string& name) const
	{
		return std::find(_names.begin(), _names.end(), name) != _names.end();
	}

	void ChannelRecorder::rename(const std::string& from, const std::string& to)
	{
		std::replace(_names.begin(), _names.end(), from, to);
		if (auto scale = _scales.extract(from); !scale.empty())
			scale.key() = to, _scales.insert(std::move(scale));
		if (_trigger_channel == from)
			_trigger_channel = to;
	}

	void ChannelRecorder::sample(const core::Channels& store)
	{
		if (_names.empty() || _paused)
			return;
		const double now = store.elapsed();
		// the channels were made again: their time starts over
		if (!_times.empty() && now < _times.back())
			clear();
		if (_times.size() >= max_samples)
		{
			const size_t drop = max_samples / 10;
			_times.erase(_times.begin(), _times.begin() + drop);
			for (auto& values : _values)
				values.erase(values.begin(), values.begin() + drop);
		}
		_times.push_back(now);
		const auto snapshot = store.snapshot();
		for (size_t i = 0; i < _names.size(); i++)
		{
			const core::Value value = snapshot->get(_names[i]);
			_values[i].push_back(std::holds_alternative<std::monostate>(value) ? NAN : core::number_of(value));
		}
	}

	void ChannelRecorder::clear()
	{
		_times.clear();
		for (auto& values : _values)
			values.clear();
	}

	void ChannelRecorder::export_csv()
	{
		const std::string filter = std::string("CSV") + '\0' + "*.csv" + '\0' + '\0';
		const std::string file = imgui_app::platform::save_file_dialog(filter.c_str(), "channels.csv");
		if (file.empty())
			return;
		std::string csv = "time";
		for (const std::string& name : _names)
			csv += ",\"" + name + "\"";
		csv += '\n';
		char text[32];
		for (size_t t = 0; t < _times.size(); t++)
		{
			std::snprintf(text, sizeof text, "%.3f", _times[t]);
			csv += text;
			for (const auto& values : _values)
			{
				csv += ',';
				if (!std::isnan(values[t]))
				{
					std::snprintf(text, sizeof text, "%.10g", values[t]);
					csv += text;
				}
			}
			csv += '\n';
		}
		imgui_app::platform::write_text(file, csv);
	}

	void ChannelRecorder::draw()
	{
		if (_names.empty())
		{
			ImGui::TextDisabled("%s", TR("RECORDER_EMPTY"));
			return;
		}
		if (ImGui::Checkbox(TR("RECORDER_PAUSE"), &_paused) && !_paused)
			_trigger_armed = _times.empty() ? 0.0 : _times.back();
		ImGui::SameLine();
		if (ImGui::Button(TR("LOG_CLEAR")))
			clear();
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
		ImGui::SliderFloat(TR("RECORDER_WINDOW"), &_window, 0.1f, 600.0f, "%.3g s", ImGuiSliderFlags_Logarithmic);
		ImGui::SameLine();
		ImGui::Checkbox(TR("RECORDER_CURSORS"), &_cursors);
		ImGui::SameLine();
		if (ImGui::Button(TR("RECORDER_EXPORT")))
			export_csv();
		ImGui::SameLine();
		if (ImGui::Button(TR("RECORDER_SCALES")))
			ImGui::OpenPopup("##scales");
		if (ImGui::BeginPopup("##scales"))
		{
			for (const std::string& name : _names)
			{
				Scale& scale = _scales[name];
				ImGui::PushID(name.c_str());
				ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
				ImGui::DragFloat("##gain", &scale.gain, 0.01f, 0.001f, 1000.0f, "\xC3\x97 %.3g", ImGuiSliderFlags_Logarithmic);
				ImGui::SetItemTooltip("%s", TR("RECORDER_GAIN"));
				ImGui::SameLine();
				ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
				ImGui::DragFloat("##offset", &scale.offset, 0.5f, 0.0f, 0.0f, "%+.4g");
				ImGui::SetItemTooltip("%s", TR("RECORDER_OFFSET"));
				ImGui::SameLine();
				if (ImGui::SmallButton("\xE2\x86\xBA"))
					scale = {};
				ImGui::SameLine();
				ImGui::TextUnformatted(name.c_str());
				ImGui::PopID();
			}
			ImGui::EndPopup();
		}

		// the trigger: edge, channel watched, level, single capture
		if (std::find(_names.begin(), _names.end(), _trigger_channel) == _names.end())
			_trigger_channel = _names.front();
		const char* const edges[] = { TR("RECORDER_TRIG_OFF"), TR("RECORDER_TRIG_RISING"), TR("RECORDER_TRIG_FALLING") };
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9.0f);
		if (ImGui::Combo(TR("RECORDER_TRIGGER"), &_trigger_edge, edges, 3))
			_trigger_armed = _times.empty() ? 0.0 : _times.back();
		if (_trigger_edge != 0)
		{
			ImGui::SameLine();
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9.0f);
			if (ImGui::BeginCombo("##trigger_channel", _trigger_channel.c_str()))
			{
				for (const std::string& name : _names)
					if (ImGui::Selectable(name.c_str(), name == _trigger_channel))
						_trigger_channel = name;
				ImGui::EndCombo();
			}
			ImGui::SameLine();
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0f);
			ImGui::InputDouble(TR("RECORDER_LEVEL"), &_trigger_level, 0.0, 0.0, "%.6g");
			ImGui::SameLine();
			if (ImGui::Checkbox(TR("RECORDER_SINGLE"), &_trigger_single))
				_trigger_armed = _times.empty() ? 0.0 : _times.back();
		}

		if (!ImPlot::GetCurrentContext())
			ImPlot::CreateContext();
		// the plot keeps a line below for the cursors
		const float below = _cursors ? ImGui::GetTextLineHeightWithSpacing() : 0.0f;
		const double now = _times.empty() ? 0.0 : _times.back();
		if (!ImPlot::BeginPlot("##recorder", ImVec2(-1.0f, std::max(60.0f, ImGui::GetContentRegionAvail().y - below))))
			return;
		ImPlot::SetupAxes("s", nullptr);
		// running, the view follows the last samples; paused, it is zoomed and moved with the mouse
		std::vector<Scale> scales;
		for (const std::string& name : _names)
			scales.push_back(_scales[name]);
		const size_t watched = std::find(_names.begin(), _names.end(), _trigger_channel) - _names.begin();
		if (!_paused)
		{
			double start = now - _window;
			if (_trigger_edge != 0)
			{
				// the last crossing followed by enough samples; a tenth of the view shows what came before it
				const std::vector<double>& values = _values[watched];
				for (size_t t = values.size(); t-- > 1;)
				{
					const double before = values[t - 1], after = values[t];
					const bool crossed = _trigger_edge == 1 ? before < _trigger_level && after >= _trigger_level : before > _trigger_level && after <= _trigger_level;
					if (!crossed || _times[t] + _window * 0.9 > now || (_trigger_single && _times[t] < _trigger_armed))
						continue;
					start = _times[t] - _window * 0.1;
					_paused = _trigger_single;
					break;
				}
			}
			// the vertical scale holds what is shown, with a margin
			const size_t first = std::lower_bound(_times.begin(), _times.end(), start) - _times.begin();
			double low = INFINITY, high = -INFINITY;
			for (size_t i = 0; i < _values.size(); i++)
				for (size_t t = first; t < _values[i].size() && _times[t] <= start + _window; t++)
					if (const double v = _values[i][t] * scales[i].gain + scales[i].offset; !std::isnan(v))
						low = std::min(low, v), high = std::max(high, v);
			if (low > high)
				low = 0.0, high = 1.0;
			const double margin = high > low ? (high - low) * 0.1 : 1.0;
			ImPlot::SetupAxisLimits(ImAxis_X1, start, start + _window, ImPlotCond_Always);
			ImPlot::SetupAxisLimits(ImAxis_Y1, low - margin, high + margin, ImPlotCond_Always);
		}
		for (size_t i = 0; i < _names.size(); i++)
		{
			std::vector<double> drawn = _values[i];
			for (double& v : drawn)
				v = v * scales[i].gain + scales[i].offset;
			// the legend recalls a scale of its own; the id stays the channel
			const bool own = scales[i].gain != 1.0f || scales[i].offset != 0.0f;
			char scale[48] = "", legend[200];
			if (own)
				std::snprintf(scale, sizeof scale, " (\xC3\x97%.3g %+.4g)", scales[i].gain, scales[i].offset);
			std::snprintf(legend, sizeof legend, "%s%s###%s", _names[i].c_str(), scale, _names[i].c_str());
			ImPlot::PlotLine(legend, _times.data(), drawn.data(), (int)_times.size());
		}
		// the level, dragged in the plot or typed above
		if (_trigger_edge != 0)
		{
			double level = _trigger_level * scales[watched].gain + scales[watched].offset;
			if (ImPlot::DragLineY(2, &level, ImVec4(0.9f, 0.85f, 0.3f, 0.8f)))
				_trigger_level = (level - scales[watched].offset) / scales[watched].gain;
		}
		if (_cursors)
		{
			const bool together = _cursor[0] == _cursor[1];	// never placed
			for (int c = 0; c < 2; c++)
			{
				// a cursor out of the view comes back inside
				const ImPlotRect view = ImPlot::GetPlotLimits();
				if (together || _cursor[c] < view.X.Min || _cursor[c] > view.X.Max)
					_cursor[c] = view.X.Min + view.X.Size() * (c ? 0.66 : 0.33);
				ImPlot::DragLineX(c, &_cursor[c], c ? ImVec4(0.95f, 0.6f, 0.3f, 1.0f) : ImVec4(0.4f, 0.8f, 1.0f, 1.0f));
			}
		}
		ImPlot::EndPlot();

		if (!_cursors || _times.empty())
			return;
		char text[96];
		std::snprintf(text, sizeof text, "\xCE\x94t = %.3f s", _cursor[1] - _cursor[0]);
		std::string line = text;
		auto sample = [&](double time) {
			const size_t at = std::lower_bound(_times.begin(), _times.end(), time) - _times.begin();
			return std::min(at, _times.size() - 1);
		};
		const size_t first = sample(_cursor[0]), second = sample(_cursor[1]);
		for (size_t i = 0; i < _names.size(); i++)
		{
			std::snprintf(text, sizeof text, "    %s : %.6g \xE2\x86\x92 %.6g", _names[i].c_str(), _values[i][first], _values[i][second]);
			line += text;
		}
		ImGui::TextUnformatted(line.c_str());
	}
}
