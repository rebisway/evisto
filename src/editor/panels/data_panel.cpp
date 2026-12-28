// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "data/live.h"
#include "editor/panels/data_panel.h"
#include "editor/panels/rows.h"
#include "data/table.h"
#include "view/data_view.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

namespace w = imgui_widgets;

namespace ui
{
	using model::DataWidget;
	using View = DataWidget::View;

	const char* view_label(View v)
	{
		static const char* const keys[] = { "DATA_TABLE", "DATA_LINE", "DATA_AREA", "DATA_BARS", "DATA_SCATTER", "DATA_PIE", "DATA_HBARS", "DATA_DONUT", "DATA_COMBO",
			"DATA_HISTOGRAM", "DATA_BOX", "DATA_RADAR", "DATA_HEATMAP", "DATA_BUBBLE", "DATA_WATERFALL", "DATA_FUNNEL", "DATA_TREEMAP" };
		return TR(keys[(int)v]);
	}

	// ---- What is shown ----

	// Combo of the columns that suit: numbers only, or all of them with the number of the row first
	static bool column_combo(const char* id, const DataWidget& d, const data::Table& t, int& column, bool numbers)
	{
		auto name = [&](int i) { return i < 0 ? std::string(TR("DATA_ROW_NUMBER")) : d.names(t, i).name; };
		bool changed = false;
		if (ImGui::BeginCombo(id, name(column).c_str(), ImGuiComboFlags_HeightLarge))
		{
			for (int i = numbers ? 0 : -1; i < (int)t.columns.size(); i++)
			{
				if (numbers && !t.is_number(i))
					continue;
				ImGui::PushID(i);
				if (ImGui::Selectable(name(i).c_str(), i == column))
					column = i, changed = true;
				ImGui::PopID();
			}
			ImGui::EndCombo();
		}
		return changed;
	}

	// The properties shared by the window and the panel, inside a form. True when something has changed.
	bool view_rows(DataWidget& d, const data::Table& t)
	{
		bool changed = false;
		const float em = ImGui::GetFontSize();
		label_row("DATA_VIEW");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::BeginCombo("##view", view_label(d.view)))
		{
			for (int i = 0; i < DataWidget::views; i++)
				if (ImGui::Selectable(view_label((View)i), i == (int)d.view) && i != (int)d.view)
				{
					// a table shows any column, a chart only numbers
					d.view = (View)i, changed = true;
					if (d.view != View::Table)
						d.y.erase(std::remove_if(d.y.begin(), d.y.end(), [&](const DataWidget::Series& s) { return !t.is_number(s.column); }), d.y.end());
					for (int c = 0; c < (int)t.columns.size() && d.view != View::Table && d.y.empty(); c++)
						if (t.is_number(c) && c != d.x)
							d.y.push_back({ c, 0 });
				}
			ImGui::EndCombo();
		}
		const bool table = d.view == View::Table, pie = DataWidget::single(d.view);	// one column of values
		// each slice has its colour
		const bool sliced = d.view == View::Pie || d.view == View::Donut || d.view == View::Funnel || d.view == View::Treemap;
		if (table)
		{
			label_row("DATA_COLUMNS");
			const std::string shown = d.y.empty() ? std::string(TR("DATA_ALL_COLUMNS")) : std::to_string(d.y.size()) + " / " + std::to_string(t.columns.size());
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::BeginCombo("##shown", shown.c_str(), ImGuiComboFlags_HeightLarge))
			{
				for (int i = 0; i < (int)t.columns.size(); i++)
				{
					auto it = std::find_if(d.y.begin(), d.y.end(), [&](const DataWidget::Series& s) { return s.column == i; });
					bool on = d.y.empty() || it != d.y.end();
					ImGui::PushID(i);
					if (ImGui::Checkbox(d.names(t, i).name.c_str(), &on))
					{
						if (d.y.empty())							// all of them: from now on, the list
							for (int c = 0; c < (int)t.columns.size(); c++)
								d.y.push_back({ c, 0 });
						if (on)
							d.y.push_back({ i, 0 });
						else if (d.y.size() > 1)
							d.y.erase(std::find_if(d.y.begin(), d.y.end(), [&](const DataWidget::Series& s) { return s.column == i; }));
						std::sort(d.y.begin(), d.y.end(), [](const DataWidget::Series& p, const DataWidget::Series& q) { return p.column < q.column; });
						if (d.y.size() == t.columns.size())
							d.y.clear();
						changed = true;
					}
					ImGui::PopID();
				}
				ImGui::EndCombo();
			}
		}
		else
		{
			const bool named = pie || d.view == View::HBars || d.view == View::Box || d.view == View::Radar || d.view == View::Heatmap;
			if (d.view != View::Histogram)
			{
				label_row(named ? "DATA_NAMES" : "DATA_X");
				ImGui::SetNextItemWidth(-FLT_MIN);
				changed |= column_combo("##x", d, t, d.x, false);
			}
			label_row(named ? "DATA_VALUES" : "DATA_Y");
			int removed = -1;
			const size_t count = pie ? std::min<size_t>(d.y.size(), 1) : d.y.size();
			for (size_t i = 0; i < count; i++)
			{
				ImGui::PushID((int)i);
				if (!sliced)
				{
					uint32_t color = (d.y[i].color & 0xFF) ? d.y[i].color : view::series_color(i);
					if (color_edit("##color", color, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoAlpha))
						d.y[i].color = color | 0xFF, changed = true;
					ImGui::SameLine();
				}
				ImGui::SetNextItemWidth(pie ? -FLT_MIN : -ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
				changed |= column_combo("##y", d, t, d.y[i].column, true);
				if (!pie)
				{
					ImGui::SameLine();
					ImGui::BeginDisabled(d.y.size() < 2);
					if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
						removed = (int)i;
					ImGui::EndDisabled();
				}
				ImGui::PopID();
			}
			if (removed >= 0)
				d.y.erase(d.y.begin() + removed), changed = true;
			// the next column of numbers not shown yet
			int next = -1;
			for (int c = (int)t.columns.size() - 1; c >= 0; c--)
				if (t.is_number(c) && c != d.x && std::none_of(d.y.begin(), d.y.end(), [&](const DataWidget::Series& s) { return s.column == c; }))
					next = c;
			if ((!pie || d.y.empty()) && next >= 0 && ImGui::Button(TR("DATA_ADD_SERIES")))
				d.y.push_back({ next, 0 }), changed = true;
			if (d.y.empty() && next < 0)
				ImGui::TextDisabled("%s", TR("DATA_NO_NUMBER"));
			if (d.view == View::Combo || d.view == View::Bubble)
			{
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				ImGui::TextWrapped("%s", TR(d.view == View::Combo ? "DATA_COMBO_TIP" : "DATA_BUBBLE_TIP"));
				ImGui::PopStyleColor();
			}
		}
		label_row("PROP_TITLE");
		changed |= w::input("##title", d.title);
		if (DataWidget::has_axes(d.view))
		{
			label_row("DATA_X_TITLE");
			const std::string hint = d.x >= 0 && d.view != View::HBars && d.view != View::Box && d.view != View::Histogram ? data::Table::label(d.names(t, d.x).name, d.names(t, d.x).unit) : std::string();
			changed |= w::input("##x_title", d.x_title, hint.c_str());
			label_row("DATA_Y_TITLE");
			changed |= w::input("##y_title", d.y_title, d.y.size() == 1 ? data::Table::label(d.names(t, d.y[0].column).name, d.names(t, d.y[0].column).unit).c_str() : "");
			label_row("DATA_RANGE");
			changed |= ImGui::Checkbox("##own_range", &d.own_range);
			if (d.own_range)
			{
				const float width = (ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x * 2.0f) * 0.5f;
				for (float* v : { &d.y_min, &d.y_max })
				{
					ImGui::SameLine();
					ImGui::SetNextItemWidth(std::max(width, em * 3.0f));
					changed |= ImGui::InputFloat(v == &d.y_min ? "##min" : "##max", v, 0.0f, 0.0f, "%.6g");
				}
			}
		}
		label_row("DATA_SHOW");
		if (table || DataWidget::has_axes(d.view) || d.view == View::Radar)
			changed |= ImGui::Checkbox(TR("DATA_GRID"), &d.grid);
		if (!table && d.view != View::Histogram && d.view != View::Box && d.view != View::Heatmap && d.view != View::Waterfall && d.view != View::Treemap)
			changed |= ImGui::Checkbox(TR(d.view == View::Funnel ? "DATA_NAMES" : "DATA_LEGEND"), &d.legend);
		if (d.view == View::Line || d.view == View::Area || d.view == View::Radar)
			changed |= ImGui::Checkbox(TR("DATA_MARKERS"), &d.markers);
		if (d.view == View::Bars || d.view == View::HBars || d.view == View::Combo || d.view == View::Histogram || d.view == View::Box || d.view == View::Heatmap
			|| d.view == View::Waterfall || d.view == View::Treemap)
			changed |= ImGui::Checkbox(TR("DATA_BAR_VALUES"), &d.values);
		if ((d.view == View::Bars || d.view == View::HBars) && d.y.size() > 1)
			changed |= ImGui::Checkbox(TR("DATA_STACKED"), &d.stacked);
		return changed;
	}

	void DataPanel::draw(DataWidget& d)
	{
		label_row("PROP_FILE");
		if (path_button("data", !d.text.empty() ? TR("DATA_TYPED") : d.file))
			_host.reload_data(d, true);
		// or the whole result of a query of a database connection
		if (const std::vector<std::string> names = data::live::names(); !names.empty() && d.text.empty())
		{
			int chosen = -1;
			for (int i = 0; i < (int)names.size(); i++)
				if (d.file == data::live::prefix + names[i])
					chosen = i;
			label_row("DATA_DATABASE");
			if (w::combo("##database", names, chosen) && chosen >= 0 && chosen < (int)names.size())
				d.file = data::live::prefix + names[chosen], d.follow = false, _host.touch();
		}
		const bool live = d.file.rfind(data::live::prefix, 0) == 0;
		if (d.file.empty() && d.text.empty())
			return;
		if (!d.file.empty() && !live)
		{
			w::row("");
			if (ImGui::Button(TR("DATA_RELOAD")))
				_host.reload_data(d, false);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("DATA_RELOAD_TIP"));
		}
		if (!d.file.empty() && d.text.empty() && !live)
		{
			label_row("DATA_FOLLOW");
			if (ImGui::Checkbox("##follow", &d.follow))
				_host.touch();
			ImGui::SetItemTooltip("%s", TR("DATA_FOLLOW_TIP"));
		}
		const data::Table* t = _host.table_of(d);
		if (!t)
			return;
		w::row("");
		if (!live && ImGui::Button(TR("DATA_EDIT"), ImVec2(-FLT_MIN, 0.0f)))
			_host.request_data_editor();										// after the panel: the widget must not change while it is drawn
		label_row("DATA_COMPUTED");
		if (multiline_field("##computed", d.computed, ImVec2(-FLT_MIN, 0.0f)))
			_host.touch();
		ImGui::SetItemTooltip("%s", TR("DATA_COMPUTED_TIP"));
		label_row("DATA_JOIN");
		if (w::input("##join", d.join, "cities.csv on region"))
			_host.touch();
		ImGui::SetItemTooltip("%s", TR("DATA_JOIN_TIP"));
		label_row("DATA_FILTER");
		if (w::input("##filter", d.filter, ""))
			_host.touch();
		ImGui::SetItemTooltip("%s", TR("DATA_FILTER_TIP"));
		t = _host.table_of(d);
		if (!t)
			return;
		if (!t->warning.empty())
		{
			w::row("");
			ImGui::TextWrapped("%s", t->warning.c_str());
		}
		if (view_rows(d, *t))
			_host.touch();
		label_row("PROP_DATA_SUMMARY");
		if (w::input("##summary", d.summary, "by region: sum sales")) _host.touch();
		ImGui::SetItemTooltip("%s", TR("PROP_DATA_SUMMARY_TIP"));
		label_row("PROP_SIZE");
		if (number("##size", d.size, 0.5f, 1.0, 1000.0, "%.1f")) _host.touch();
		label_row("PROP_COLOR");
		if (color_edit("##color", d.color)) _host.touch();
		if (background_rows(d.background)) _host.touch();
	}
}
