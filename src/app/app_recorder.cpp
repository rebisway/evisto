// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Recorder of the inspector: the chosen channels sampled at every frame, drawn against time with two cursors, saved as CSV.

#include "app/app.h"
#include "app/runtime/channel_manager.h"
#include "common/i18n.h"
#include "imgui_app_platform.h"
#include "implot.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ui
{
	namespace
	{
		constexpr size_t max_samples = 36000;		// ten minutes at 60 frames a second
	}

	void App::plot_channel(const std::string& name, bool plot)
	{
		const auto at = std::find(_plot_names.begin(), _plot_names.end(), name);
		if (plot == (at != _plot_names.end()))
			return;
		if (plot)
		{
			// the samples taken before the channel was chosen are empty
			_plot_names.push_back(name);
			_plot_values.emplace_back(_plot_times.size(), NAN);
		}
		else
		{
			_plot_values.erase(_plot_values.begin() + (at - _plot_names.begin()));
			_plot_names.erase(at);
			if (_plot_names.empty())
				_plot_times.clear();
		}
	}

	void App::sample_recorder()
	{
		if (_plot_names.empty() || _plot_paused)
			return;
		const double now = _channels->store().elapsed();
		// the channels were made again: their time starts over
		if (!_plot_times.empty() && now < _plot_times.back())
			clear_recorder();
		if (_plot_times.size() >= max_samples)
		{
			const size_t drop = max_samples / 10;
			_plot_times.erase(_plot_times.begin(), _plot_times.begin() + drop);
			for (auto& values : _plot_values)
				values.erase(values.begin(), values.begin() + drop);
		}
		_plot_times.push_back(now);
		const auto snapshot = _channels->store().snapshot();
		for (size_t i = 0; i < _plot_names.size(); i++)
		{
			const core::Value value = snapshot->get(_plot_names[i]);
			_plot_values[i].push_back(std::holds_alternative<std::monostate>(value) ? NAN : core::number_of(value));
		}
	}

	void App::clear_recorder()
	{
		_plot_times.clear();
		for (auto& values : _plot_values)
			values.clear();
	}

	void App::export_recorder()
	{
		const std::string filter = std::string("CSV") + '\0' + "*.csv" + '\0' + '\0';
		const std::string file = imgui_app::platform::save_file_dialog(filter.c_str(), "channels.csv");
		if (file.empty())
			return;
		std::string csv = "time";
		for (const std::string& name : _plot_names)
			csv += ",\"" + name + "\"";
		csv += '\n';
		char text[32];
		for (size_t t = 0; t < _plot_times.size(); t++)
		{
			std::snprintf(text, sizeof text, "%.3f", _plot_times[t]);
			csv += text;
			for (const auto& values : _plot_values)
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

	void App::recorder_contents()
	{
		if (_plot_names.empty())
		{
			ImGui::TextDisabled("%s", TR("RECORDER_EMPTY"));
			return;
		}
		if (ImGui::Checkbox(TR("RECORDER_PAUSE"), &_plot_paused) && !_plot_paused)
			_trigger_armed = _plot_times.empty() ? 0.0 : _plot_times.back();
		ImGui::SameLine();
		if (ImGui::Button(TR("LOG_CLEAR")))
			clear_recorder();
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
		ImGui::SliderFloat(TR("RECORDER_WINDOW"), &_plot_window, 0.1f, 600.0f, "%.3g s", ImGuiSliderFlags_Logarithmic);
		ImGui::SameLine();
		ImGui::Checkbox(TR("RECORDER_CURSORS"), &_plot_cursors);
		ImGui::SameLine();
		if (ImGui::Button(TR("RECORDER_EXPORT")))
			export_recorder();
		ImGui::SameLine();
		if (ImGui::Button(TR("RECORDER_SCALES")))
			ImGui::OpenPopup("##scales");
		if (ImGui::BeginPopup("##scales"))
		{
			for (const std::string& name : _plot_names)
			{
				PlotScale& scale = _plot_scales[name];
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
		if (std::find(_plot_names.begin(), _plot_names.end(), _trigger_channel) == _plot_names.end())
			_trigger_channel = _plot_names.front();
		const char* const edges[] = { TR("RECORDER_TRIG_OFF"), TR("RECORDER_TRIG_RISING"), TR("RECORDER_TRIG_FALLING") };
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9.0f);
		if (ImGui::Combo(TR("RECORDER_TRIGGER"), &_trigger_edge, edges, 3))
			_trigger_armed = _plot_times.empty() ? 0.0 : _plot_times.back();
		if (_trigger_edge != 0)
		{
			ImGui::SameLine();
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9.0f);
			if (ImGui::BeginCombo("##trigger_channel", _trigger_channel.c_str()))
			{
				for (const std::string& name : _plot_names)
					if (ImGui::Selectable(name.c_str(), name == _trigger_channel))
						_trigger_channel = name;
				ImGui::EndCombo();
			}
			ImGui::SameLine();
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0f);
			ImGui::InputDouble(TR("RECORDER_LEVEL"), &_trigger_level, 0.0, 0.0, "%.6g");
			ImGui::SameLine();
			if (ImGui::Checkbox(TR("RECORDER_SINGLE"), &_trigger_single))
				_trigger_armed = _plot_times.empty() ? 0.0 : _plot_times.back();
		}

		if (!ImPlot::GetCurrentContext())
			ImPlot::CreateContext();
		// the plot keeps a line below for the cursors
		const float below = _plot_cursors ? ImGui::GetTextLineHeightWithSpacing() : 0.0f;
		const double now = _plot_times.empty() ? 0.0 : _plot_times.back();
		if (!ImPlot::BeginPlot("##recorder", ImVec2(-1.0f, std::max(60.0f, ImGui::GetContentRegionAvail().y - below))))
			return;
		ImPlot::SetupAxes("s", nullptr);
		// running, the view follows the last samples; paused, it is zoomed and moved with the mouse
		std::vector<PlotScale> scales;
		for (const std::string& name : _plot_names)
			scales.push_back(_plot_scales[name]);
		const size_t watched = std::find(_plot_names.begin(), _plot_names.end(), _trigger_channel) - _plot_names.begin();
		if (!_plot_paused)
		{
			double start = now - _plot_window;
			if (_trigger_edge != 0)
			{
				// the last crossing followed by enough samples; a tenth of the view shows what came before it
				const std::vector<double>& values = _plot_values[watched];
				for (size_t t = values.size(); t-- > 1;)
				{
					const double before = values[t - 1], after = values[t];
					const bool crossed = _trigger_edge == 1 ? before < _trigger_level && after >= _trigger_level : before > _trigger_level && after <= _trigger_level;
					if (!crossed || _plot_times[t] + _plot_window * 0.9 > now || (_trigger_single && _plot_times[t] < _trigger_armed))
						continue;
					start = _plot_times[t] - _plot_window * 0.1;
					_plot_paused = _trigger_single;
					break;
				}
			}
			// the vertical scale holds what is shown, with a margin
			const size_t first = std::lower_bound(_plot_times.begin(), _plot_times.end(), start) - _plot_times.begin();
			double low = INFINITY, high = -INFINITY;
			for (size_t i = 0; i < _plot_values.size(); i++)
				for (size_t t = first; t < _plot_values[i].size() && _plot_times[t] <= start + _plot_window; t++)
					if (const double v = _plot_values[i][t] * scales[i].gain + scales[i].offset; !std::isnan(v))
						low = std::min(low, v), high = std::max(high, v);
			if (low > high)
				low = 0.0, high = 1.0;
			const double margin = high > low ? (high - low) * 0.1 : 1.0;
			ImPlot::SetupAxisLimits(ImAxis_X1, start, start + _plot_window, ImPlotCond_Always);
			ImPlot::SetupAxisLimits(ImAxis_Y1, low - margin, high + margin, ImPlotCond_Always);
		}
		for (size_t i = 0; i < _plot_names.size(); i++)
		{
			std::vector<double> drawn = _plot_values[i];
			for (double& v : drawn)
				v = v * scales[i].gain + scales[i].offset;
			// the legend recalls a scale of its own; the id stays the channel
			const bool own = scales[i].gain != 1.0f || scales[i].offset != 0.0f;
			char scale[48] = "", legend[200];
			if (own)
				std::snprintf(scale, sizeof scale, " (\xC3\x97%.3g %+.4g)", scales[i].gain, scales[i].offset);
			std::snprintf(legend, sizeof legend, "%s%s###%s", _plot_names[i].c_str(), scale, _plot_names[i].c_str());
			ImPlot::PlotLine(legend, _plot_times.data(), drawn.data(), (int)_plot_times.size());
		}
		// the level, dragged in the plot or typed above
		if (_trigger_edge != 0)
		{
			double level = _trigger_level * scales[watched].gain + scales[watched].offset;
			if (ImPlot::DragLineY(2, &level, ImVec4(0.9f, 0.85f, 0.3f, 0.8f)))
				_trigger_level = (level - scales[watched].offset) / scales[watched].gain;
		}
		if (_plot_cursors)
		{
			const bool together = _plot_cursor[0] == _plot_cursor[1];	// never placed
			for (int c = 0; c < 2; c++)
			{
				// a cursor out of the view comes back inside
				const ImPlotRect view = ImPlot::GetPlotLimits();
				if (together || _plot_cursor[c] < view.X.Min || _plot_cursor[c] > view.X.Max)
					_plot_cursor[c] = view.X.Min + view.X.Size() * (c ? 0.66 : 0.33);
				ImPlot::DragLineX(c, &_plot_cursor[c], c ? ImVec4(0.95f, 0.6f, 0.3f, 1.0f) : ImVec4(0.4f, 0.8f, 1.0f, 1.0f));
			}
		}
		ImPlot::EndPlot();

		if (!_plot_cursors || _plot_times.empty())
			return;
		char text[96];
		std::snprintf(text, sizeof text, "\xCE\x94t = %.3f s", _plot_cursor[1] - _plot_cursor[0]);
		std::string line = text;
		auto sample = [&](double time) {
			const size_t at = std::lower_bound(_plot_times.begin(), _plot_times.end(), time) - _plot_times.begin();
			return std::min(at, _plot_times.size() - 1);
		};
		const size_t first = sample(_plot_cursor[0]), second = sample(_plot_cursor[1]);
		for (size_t i = 0; i < _plot_names.size(); i++)
		{
			std::snprintf(text, sizeof text, "    %s : %.6g \xE2\x86\x92 %.6g", _plot_names[i].c_str(), _plot_values[i][first], _plot_values[i][second]);
			line += text;
		}
		ImGui::TextUnformatted(line.c_str());
	}
}
