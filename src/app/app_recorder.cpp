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
		ImGui::Checkbox(TR("RECORDER_PAUSE"), &_plot_paused);
		ImGui::SameLine();
		if (ImGui::Button(TR("LOG_CLEAR")))
			clear_recorder();
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
		ImGui::SliderFloat(TR("RECORDER_WINDOW"), &_plot_window, 1.0f, 600.0f, "%.0f s", ImGuiSliderFlags_Logarithmic);
		ImGui::SameLine();
		ImGui::Checkbox(TR("RECORDER_CURSORS"), &_plot_cursors);
		ImGui::SameLine();
		if (ImGui::Button(TR("RECORDER_EXPORT")))
			export_recorder();

		if (!ImPlot::GetCurrentContext())
			ImPlot::CreateContext();
		// the plot keeps a line below for the cursors
		const float below = _plot_cursors ? ImGui::GetTextLineHeightWithSpacing() : 0.0f;
		const double now = _plot_times.empty() ? 0.0 : _plot_times.back();
		if (!ImPlot::BeginPlot("##recorder", ImVec2(-1.0f, std::max(60.0f, ImGui::GetContentRegionAvail().y - below))))
			return;
		ImPlot::SetupAxes("s", nullptr);
		// running, the view follows the last samples; paused, it is zoomed and moved with the mouse
		if (!_plot_paused)
		{
			// the vertical scale holds what is shown, with a margin
			const size_t first = std::lower_bound(_plot_times.begin(), _plot_times.end(), now - _plot_window) - _plot_times.begin();
			double low = INFINITY, high = -INFINITY;
			for (const auto& values : _plot_values)
				for (size_t t = first; t < values.size(); t++)
					if (!std::isnan(values[t]))
						low = std::min(low, values[t]), high = std::max(high, values[t]);
			if (low > high)
				low = 0.0, high = 1.0;
			const double margin = high > low ? (high - low) * 0.1 : 1.0;
			ImPlot::SetupAxisLimits(ImAxis_X1, now - _plot_window, now, ImPlotCond_Always);
			ImPlot::SetupAxisLimits(ImAxis_Y1, low - margin, high + margin, ImPlotCond_Always);
		}
		for (size_t i = 0; i < _plot_names.size(); i++)
			ImPlot::PlotLine(_plot_names[i].c_str(), _plot_times.data(), _plot_values[i].data(), (int)_plot_times.size());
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
