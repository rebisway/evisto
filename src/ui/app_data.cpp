// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Data widgets: the window that reads a CSV file and proposes tables and charts, the properties, the files dropped on the window

#include "ui/app.h"
#include "ui/data_manager.h"
#include "ui/fields.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "view/data_view.h"
#include "imgui_app_platform.h"
#include "media/pdf_render.h"
#include "imgui_widgets.h"
#include "imgui_internal.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	using model::DataWidget;
	using View = DataWidget::View;
	using Kind = data::Column::Kind;
	static constexpr size_t max_data_columns = 200;			// of a table changed by hand

	static const char* view_label(View v)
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
	static bool view_rows(DataWidget& d, const data::Table& t)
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

	// ---- Import window ----

	// The table of the window, read again with its format. With `fresh` the names, the view and the proposals start again.
	void App::read_import(bool fresh) { _data_manager->read_import(fresh); }

	void App::open_import(std::string source)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
		{
			status(TR("MSG_SELECT_SLIDE"), true);
			return;
		}
		if (refuse_locked(_slide))
			return;
		if (source.empty())
		{
			const std::string filter = std::string(TR("FILTER_DATA")) + '\0' + "*.csv;*.tsv;*.txt" + '\0' + '\0';
			source = platform::open_file_dialog(filter.c_str());
			if (source.empty())
				return;
		}
		std::string text;
		if (!platform::read_text(source, text))
			status(i18n::fmt(TR("MSG_DRAWING_FAILED"), platform::file_name(source).c_str(), "-"), true);
		else
			start_import(std::move(text), source);
	}

	// Opens the window on a text; false, with a message, when it is no table
	bool App::start_import(std::string text, const std::string& source)
	{
		_data_manager->current_import = std::make_unique<DataManager::DataImport>();
		_data_manager->current_import->source = source;
		_data_manager->current_import->text = std::move(text);
		read_import(true);
		if (_data_manager->current_import->error.empty())
			return true;
		const std::string name = source.empty() ? TR("DATA_CLIPBOARD") : platform::file_name(source);
		status(i18n::fmt(TR("MSG_DRAWING_FAILED"), name.c_str(), _data_manager->current_import->error.c_str()), true);
		Logger::error("Data " + name + ": " + _data_manager->current_import->error);
		_data_manager->current_import.reset();
		return false;
	}

	// ---- Data without a file ----

	void App::data_menu()
	{
		if (ImGui::MenuItem(TR("DATA_FROM_FILE")))
			open_import();
		if (ImGui::MenuItem(TR("DATA_FROM_CLIPBOARD")))
			paste_table();
		if (ImGui::MenuItem(TR("DATA_NEW_TABLE")))
			new_table();
	}

	void App::new_table()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
		{
			status(TR("MSG_SELECT_SLIDE"), true);
			return;
		}
		if (refuse_locked(_slide))
			return;
		// something to see at once, to be replaced
		if (start_import(data::join({ { TR("DATA_NAMES"), TR("DATA_VALUES") }, { "A", "10" }, { "B", "25" }, { "C", "15" } }), ""))
		{
			_data_manager->current_import->typed = true;
			_data_manager->current_import->draft.format.decimal = _data_manager->current_import->table.format.decimal = _prefs.language.rfind("en", 0) == 0 ? '.' : ',';
			_data_manager->current_import->focus_row = 0;
		}
	}

	// Cells copied from a spreadsheet: lines cut by tabs, the same number in most of them
	bool App::is_table(const std::string& text) { return DataManager::is_table(text); }

	void App::paste_table()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
		{
			status(TR("MSG_PASTE_SLIDE_FIRST"), true);
			return;
		}
		if (refuse_locked(_slide))
			return;
		const char* clip = ImGui::GetClipboardText();
		const std::string text = clip ? clip : "";
		if (text.find_first_not_of(" \t\r\n") == std::string::npos)
			status(TR("DATA_NOTHING_TO_PASTE"), true);
		else
			start_import(text, "");
	}

	// After a change of the cells. Long tables wait for the end of the typing, `now` tells it.
	void App::cells_changed(bool now) { _data_manager->cells_changed(now); }

	// The same window on a widget already there
	void App::edit_data()
	{
		const model::Widget* widget = selected_widget();
		if (!widget || widget->type() != model::WidgetType::Data || is_locked(_slide, _widget))
			return;
		auto m = std::make_unique<DataManager::DataImport>();
		m->draft = static_cast<const DataWidget&>(*widget);
		m->edited = true;
		if (!m->draft.text.empty())
			m->text = m->draft.text, m->typed = true;
		else if (m->draft.file.empty())
			return;
		else if (m->source = _presentation.path_of(m->draft.file); !platform::read_text(m->source, m->text))
		{
			status(i18n::fmt(TR("MSG_DRAWING_FAILED"), m->draft.file.c_str(), "-"), true);
			return;
		}
		_data_manager->current_import = std::move(m);
		read_import(false);
	}

	// Copies a file into the assets; empty when cancelled or failed. Its place is remembered, for the Reload button.
	std::string App::import_data_file(const std::string& source)
	{
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return "";
		}
		std::string error;
		const std::string relative = _presentation.import_asset(source, error);
		if (relative.empty())
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), source.c_str()), true);
			return "";
		}
		_prefs.remember_source(document() + "|" + relative, source);
		save_preferences();
		return relative;
	}

	void App::reload_data(DataWidget& d, bool ask)
	{
		std::string source = ask ? std::string() : _prefs.source_of(document() + "|" + d.file);
		if (source.empty() || !platform::exists(source))
		{
			const std::string filter = std::string(TR("FILTER_DATA")) + '\0' + "*.csv;*.tsv;*.txt" + '\0' + '\0';
			source = platform::open_file_dialog(filter.c_str());
			if (source.empty())
				return;
		}
		// read as before; the columns shown must still be there
		data::Table t;
		std::string error;
		bool ok = data::load(source, d.format, t, error);
		if (ok && d.x >= (int)t.columns.size())
			ok = false;
		for (const DataWidget::Series& s : d.y)
			ok = ok && s.column < (int)t.columns.size();
		if (!ok)
		{
			status(i18n::fmt(TR("MSG_DRAWING_FAILED"), platform::file_name(source).c_str(), error.empty() ? TR("DATA_COLUMNS_MISSING") : error.c_str()), true);
			return;
		}
		const std::string relative = import_data_file(source);
		if (relative.empty())
			return;
		d.file = relative;
		d.text.clear();											// the file again, without the changes made by hand
		touch();
		status(i18n::fmt(TR("DATA_RELOADED"), platform::file_name(source).c_str(), std::to_string(t.size()).c_str()));
	}

	// How the file is read, then its columns with their name, their unit and their first values
	void App::import_columns()
	{
		DataManager::DataImport& m = *_data_manager->current_import;
		const float em = ImGui::GetFontSize();
		data::Format f = m.draft.format;
		ImGui::AlignTextToFramePadding();
		int k = 0;
		if (!m.typed)											// the cells typed here are not read from a text any more
		{
			ImGui::TextUnformatted(TR("DATA_SEPARATOR"));
			ImGui::SameLine();
			static const char separators[] = { ';', ',', '\t', '|' };
			static const char* const signs[] = { ";", ",", "Tab", "|" };
			k = (int)(std::find(separators, separators + 4, f.separator) - separators) % 4;
			ImGui::SetNextItemWidth(em * 4.0f);
			if (ImGui::Combo("##separator", &k, signs, 4))
			{
				f = data::Format();									// other cells: everything is to be detected again
				f.separator = separators[k];
			}
			ImGui::SameLine();
		}
		ImGui::TextUnformatted(TR("DATA_DECIMAL"));
		ImGui::SameLine();
		k = f.decimal == ',';
		ImGui::SetNextItemWidth(em * 4.0f);
		if (ImGui::Combo("##decimal", &k, "3.14\0" "3,14\0"))
			f.decimal = k ? ',' : '.', m.own_decimal = true;
		ImGui::SameLine();
		ImGui::TextUnformatted(TR("DATA_DATES"));
		ImGui::SameLine();
		k = f.day_first != 1;
		ImGui::SetNextItemWidth(em * 7.0f);
		if (ImGui::Combo("##dates", &k, "31/12/2026\0" "12/31/2026\0"))
			f.day_first = k ? 0 : 1;
		bool titles = f.header > 0;
		if (!m.typed)
		{
			if (ImGui::Checkbox(TR("DATA_HEADER"), &titles))
				f.header = titles ? std::max(m.last_header, 1) : 0, f.units = titles ? -1 : 0;
			if (f.header > 0)
			{
				m.last_header = f.header;
				ImGui::SameLine();
				int line = f.header;
				ImGui::SetNextItemWidth(em * 6.0f);
				if (ImGui::InputInt("##header", &line))
					f.header = std::clamp(line, 1, 1000), f.units = -1;
				ImGui::SameLine();
				bool units = f.units == 1;
				if (ImGui::Checkbox(TR("DATA_UNITS_ROW"), &units))
					f.units = units;
			}
		}
		if (!(f == m.draft.format))
		{
			m.draft.format = f;
			if (m.typed)
				cells_changed(true);
			else
				read_import(true);
		}
		if (!m.error.empty())
		{
			ImGui::TextWrapped("%s", m.error.c_str());
			return;
		}
		import_cells();
	}

	// The cells, to be changed like the ones of a spreadsheet, under the name and the unit of their columns
	void App::import_cells()
	{
		DataManager::DataImport& m = *_data_manager->current_import;
		data::Table& t = m.table;
		const float em = ImGui::GetFontSize();
		if (m.draft.columns.size() < t.columns.size())
			DataManager::name_columns(m.draft, t);
		auto add_row = [&](size_t at) { t.rows.insert(t.rows.begin() + (std::ptrdiff_t)at, std::vector<std::string>(t.columns.size())); };
		auto add_column = [&](int at) {
			t.columns.insert(t.columns.begin() + at, data::Column());
			m.draft.columns.resize(t.columns.size() - 1);
			m.draft.columns.insert(m.draft.columns.begin() + at, { i18n::fmt(TR("DATA_COLUMN_N"), std::to_string(at + 1).c_str()), "" });
			for (auto& row : t.rows)
				row.insert(row.begin() + at, std::string());
			m.draft.x += m.draft.x >= at;
			for (DataWidget::Series& s : m.draft.y)
				s.column += s.column >= at;
		};
		auto remove_column = [&](int at) {
			t.columns.erase(t.columns.begin() + at);
			m.draft.columns.erase(m.draft.columns.begin() + at);
			for (auto& row : t.rows)
				row.erase(row.begin() + at);
			m.draft.x = m.draft.x == at ? -1 : m.draft.x - (m.draft.x > at);
			std::erase_if(m.draft.y, [&](const DataWidget::Series& s) { return s.column == at; });
			for (DataWidget::Series& s : m.draft.y)
				s.column -= s.column > at;
		};
		// the cells of the clipboard from a cell on; the table grows as needed
		auto paste_at = [&](size_t row, int column, const std::string& text) {
			auto cells = data::split(text, '\t', true);
			for (size_t r = 0; r < cells.size(); r++)
			{
				if (row + r >= t.rows.size())
					add_row(t.rows.size());
				for (size_t c = 0; c < cells[r].size() && column + c < max_data_columns; c++)
				{
					if (column + c >= t.columns.size())
						add_column((int)t.columns.size());
					t.rows[row + r][column + c] = cells[r][c];
				}
			}
		};

		if (ImGui::Button(TR("DATA_ADD_ROW")))
			add_row(t.rows.size()), m.focus_row = (int)t.rows.size() - 1, m.focus_column = 0, cells_changed(true);
		ImGui::SameLine();
		ImGui::BeginDisabled(t.columns.size() >= max_data_columns);
		if (ImGui::Button(TR("DATA_ADD_SERIES")))
			add_column((int)t.columns.size()), m.focus_row = 0, m.focus_column = (int)t.columns.size() - 1, cells_changed(true);
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button(TR("DATA_PASTE")))
		{
			const char* clip = ImGui::GetClipboardText();
			const std::string text = clip ? clip : "";
			const std::string before = m.text;
			const DataWidget draft = m.draft;
			m.text = text, m.draft.format = data::Format();
			read_import(true);
			if (m.error.empty())
			{
				m.source.clear(), m.typed = m.edited;			// a new widget may still change how the text is read
				m.own_decimal = false;
				ImGui::SetScrollY(0.0f);
			}
			else													// nothing to paste: as it was
			{
				status(TR("DATA_NOTHING_TO_PASTE"), true);
				m.text = before, m.draft = draft;
				read_import(false);
			}
		}
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("DATA_PASTE_TIP"));
		ImGui::SameLine();
		ImGui::TextDisabled("%s", i18n::fmt(TR("DATA_SIZE"), std::to_string(t.size()).c_str(), std::to_string(t.columns.size()).c_str()).c_str());

		static constexpr int shown_columns = 60;
		const int count = std::min((int)t.columns.size(), shown_columns);
		const float width = em * 8.5f;
		if (count == 0 || !ImGui::BeginTable("##columns", count + 1, ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit,
			ImVec2(0.0f, std::max(ImGui::GetContentRegionAvail().y * 0.34f, ImGui::GetFrameHeightWithSpacing() * 5.5f))))
			return;
		ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, em * 2.6f);
		for (int i = 0; i < count; i++)
			ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, width);
		ImGui::TableSetupScrollFreeze(1, 1);
		ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
		// what the menus ask for, done once the table is drawn
		int new_column = -1, old_column = -1, new_row = -1, old_row = -1;
		for (int i = 0; i < count; i++)
		{
			ImGui::TableSetColumnIndex(i + 1);
			ImGui::PushID(i);
			ImGui::SetNextItemWidth(width);
			w::input("##name", m.draft.columns[i].name, TR("DATA_NAME"));
			ImGui::SetNextItemWidth(em * 3.4f);
			w::input("##unit", m.draft.columns[i].unit, TR("DATA_UNIT"));
			ImGui::SameLine(0.0f, em * 0.25f);
			if (ImGui::ArrowButton("##menu", ImGuiDir_Down))
				ImGui::OpenPopup("##column_menu");
			ImGui::SameLine(0.0f, em * 0.25f);
			const Kind kind = t.columns[i].kind;
			ImGui::TextDisabled("%s", TR(kind == Kind::Number ? "DATA_NUMBER" : kind == Kind::Date ? "DATA_DATE" : "DATA_TEXT"));
			if (ImGui::BeginPopup("##column_menu"))
			{
				const bool room = t.columns.size() < max_data_columns;
				if (ImGui::MenuItem(TR("DATA_COLUMN_LEFT"), nullptr, false, room))
					new_column = i;
				if (ImGui::MenuItem(TR("DATA_COLUMN_RIGHT"), nullptr, false, room))
					new_column = i + 1;
				if (ImGui::MenuItem(TR("DATA_COLUMN_DELETE"), nullptr, false, t.columns.size() > 1))
					old_column = i;
				ImGui::EndPopup();
			}
			ImGui::PopID();
		}

		int focus = m.focus_row;
		m.focus_row = -1;
		bool changed = false, finished = false;
		ImGui::PushStyleColor(ImGuiCol_FrameBg, 0);
		ImGuiListClipper clipper;
		clipper.Begin((int)t.rows.size());
		if (focus >= 0 && focus < (int)t.rows.size())
			clipper.IncludeItemByIndex(focus);
		bool grown = false;										// rows added by a paste: the clipper no longer knows them
		while (clipper.Step())
			for (int r = clipper.DisplayStart; r < clipper.DisplayEnd && !grown; r++)
			{
				ImGui::PushID(r);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.5f, 0.5f));
				if (ImGui::Selectable(std::to_string(r + 1).c_str(), false, 0, ImVec2(0.0f, ImGui::GetFrameHeight())))
					ImGui::OpenPopup("##row_menu");
				ImGui::PopStyleVar();
				if (ImGui::BeginPopup("##row_menu"))
				{
					if (ImGui::MenuItem(TR("DATA_ROW_ABOVE")))
						new_row = r;
					if (ImGui::MenuItem(TR("DATA_ROW_BELOW")))
						new_row = r + 1;
					if (ImGui::MenuItem(TR("DATA_ROW_DELETE"), nullptr, false, t.rows.size() > 1))
						old_row = r;
					ImGui::EndPopup();
				}
				for (int i = 0; i < count && !grown; i++)
				{
					ImGui::TableSetColumnIndex(i + 1);
					ImGui::PushID(i);
					const ImGuiID id = ImGui::GetID("##cell");
					const ImGuiIO& io = ImGui::GetIO();
					if (ImGui::GetActiveID() == id && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V, false))
					{
						// several cells: they are not a text for this one
						const char* clip = ImGui::GetClipboardText();
						std::string text = clip ? clip : "";
						while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
							text.pop_back();
						if (text.find_first_of("\t\n") != std::string::npos)
						{
							ImGui::ClearActiveID();
							ImGui::GetCurrentContext()->InputTextDeactivatedState.ID = 0;	// else the text being typed comes back
							const size_t columns = t.columns.size(), rows = t.rows.size();
							paste_at((size_t)r, i, text);
							grown = t.columns.size() != columns || t.rows.size() != rows;
							changed = finished = true;
						}
					}
					if (!grown)
					{
						if (focus == r && m.focus_column == i)
							ImGui::SetKeyboardFocusHere();
						ImGui::SetNextItemWidth(width);
						changed |= w::input("##cell", t.rows[r][i]);
						if (ImGui::IsItemDeactivated())
						{
							finished |= m.stale;
							// the cell under it, like in a spreadsheet
							if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
							{
								m.focus_row = r + 1, m.focus_column = i;
								if (r + 1 == (int)t.rows.size())
									new_row = r + 1;
							}
						}
					}
					ImGui::PopID();
				}
				ImGui::PopID();
			}
		ImGui::PopStyleColor();
		ImGui::EndTable();

		if (new_column >= 0)
			add_column(new_column);
		if (old_column >= 0)
			remove_column(old_column);
		if (new_row >= 0)
			add_row((size_t)new_row);
		if (old_row >= 0)
			t.rows.erase(t.rows.begin() + old_row);
		if (new_column >= 0 || old_column >= 0 || new_row >= 0 || old_row >= 0)
			changed = finished = true;
		if (changed || finished)
			cells_changed(finished);
	}

	void App::import_window()
	{
		if (!_data_manager->current_import)
			return;
		if (_presenting || !_editing)
		{
			_data_manager->current_import.reset();
			return;
		}
		DataManager::DataImport& m = *_data_manager->current_import;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(std::min(em * 80.0f, vp->WorkSize.x * 0.96f), std::min(em * 58.0f, vp->WorkSize.y * 0.97f)), ImGuiCond_Appearing);
		if (!ImGui::IsPopupOpen("###data_import"))
			ImGui::OpenPopup("###data_import");
		const std::string title = std::string(TR("DLG_DATA")) + (m.source.empty() ? "" : " - " + platform::file_name(m.source)) + "###data_import";
		bool open = true;
		if (!ImGui::BeginPopupModal(title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings))
		{
			if (!open)
				_data_manager->current_import.reset();
			return;
		}
		import_columns();

		ImFont* font = _window.font("text");
		const bool light = _prefs.light();
		// a piece of slide, with a view of the data in it
		auto preview = [&](const DataWidget& d, const ImVec2& a, const ImVec2& b, float scale) {
			const uint32_t s = light ? 0xF4F6FAFF : _presentation.slide_color;
			ImDrawList* dl = ImGui::GetWindowDrawList();
			dl->AddRectFilled(a, b, IM_COL32(s >> 24 & 0xFF, s >> 16 & 0xFF, s >> 8 & 0xFF, 255), em * 0.3f);
			const float pad = em * 0.4f;
			const ImU32 ink = light ? IM_COL32(35, 38, 46, 255) : IM_COL32(d.color >> 24 & 0xFF, d.color >> 16 & 0xFF, d.color >> 8 & 0xFF, 255);
			view::draw_data(dl, font, d, m.table, ImVec2(a.x + pad, a.y + pad), ImVec2(b.x - pad, b.y - pad), scale, ink, light);
		};

		// the proposals; the one in use is framed
		if (m.error.empty())
		{
			ImGui::SeparatorText(TR("DATA_PROPOSALS"));
			const ImVec2 size(em * 7.5f, em * 4.6f);
			// as many per line as the window holds; the others are reached with the wheel
			const float spacing = ImGui::GetStyle().ItemSpacing.x, line = size.y + ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
			const size_t across = (size_t)std::max(1.0f, (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize + spacing) / (size.x + spacing));
			const size_t lines = (m.proposals.size() + across - 1) / across;
			// in a low window one line and the top of the next, so that the settings keep their room
			const float seen = ImGui::GetContentRegionAvail().y - line * 2.0f > em * 20.0f ? 2.0f : 1.35f;
			ImGui::BeginChild("##proposals", ImVec2(0.0f, line * std::min((float)lines, seen)));
			for (size_t i = 0; i < m.proposals.size(); i++)
			{
				const DataWidget& p = m.proposals[i];
				const bool used = p.view == m.draft.view && p.stacked == m.draft.stacked;
				if (i % across > 0)
					ImGui::SameLine();
				ImGui::PushID((int)i);
				ImGui::BeginGroup();
				const bool clicked = ImGui::InvisibleButton("##proposal", size);
				const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
				DataWidget small = p;
				small.columns = m.draft.columns;
				small.legend = false;
				small.size = em * 0.5f;
				preview(small, a, b, 1.0f);
				ImGui::GetWindowDrawList()->AddRect(a, b, ImGui::GetColorU32(used ? ImGuiCol_CheckMark : ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered : ImGuiCol_Border), em * 0.3f, 0, used ? 2.0f : 1.0f);
				ImGui::TextUnformatted(p.stacked ? TR("DATA_STACKED_BARS") : view_label(p.view));
				ImGui::EndGroup();
				ImGui::PopID();
				if (clicked)
					m.draft.view = p.view, m.draft.x = p.x, m.draft.y = p.y, m.draft.stacked = p.stacked;
			}
			ImGui::EndChild();

			const float height = std::max(ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() - ImGui::GetStyle().ItemSpacing.y, em * 8.0f);
			if (ImGui::BeginChild("##settings", ImVec2(em * 25.0f, height), ImGuiChildFlags_Borders))
				if (w::begin_form("##view_form", label_column()))
				{
					view_rows(m.draft, m.table);
					w::end_form();
				}
			ImGui::EndChild();
			ImGui::SameLine();
			// the proportions the widget has, or will have on the slide
			ImVec2 at = ImGui::GetCursorScreenPos();
			const ImVec2 room(ImGui::GetContentRegionAvail().x, height);
			const model::Widget* edited = m.edited ? selected_widget() : nullptr;
			const ImVec2 frame = edited ? ImVec2(edited->frame.w, edited->frame.h) : import_size();
			const float scale = std::min(room.x / std::max(frame.x, 1.0f), room.y / std::max(frame.y, 1.0f));
			const ImVec2 shown(frame.x * scale, frame.y * scale);
			at.x += (room.x - shown.x) * 0.5f, at.y += (room.y - shown.y) * 0.5f;
			preview(m.draft, at, ImVec2(at.x + shown.x, at.y + shown.y), scale);
			ImGui::Dummy(room);
		}

		ImGui::BeginDisabled(!m.error.empty());
		const bool accept = ImGui::Button(TR(m.edited ? "BTN_APPLY" : "BTN_INSERT"), ImVec2(em * 8.0f, 0.0f));
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool cancel = ImGui::Button(TR("BTN_CANCEL"), ImVec2(em * 8.0f, 0.0f)) || (!m.busy && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
		if (m.busy && ImGui::IsKeyPressed(ImGuiKey_Escape, false) && ImGui::GetCurrentContext()->OpenPopupStack.Size > ImGui::GetCurrentContext()->BeginPopupStack.Size)
			ImGui::ClosePopupToLevel(ImGui::GetCurrentContext()->BeginPopupStack.Size, true);	// the list only
		m.busy = ImGui::IsAnyItemActive() || !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows | ImGuiFocusedFlags_NoPopupHierarchy);
		if (accept || cancel)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		if (accept)
			accept_import();
		if (accept || cancel)
			_data_manager->current_import.reset();
	}

	// Frame of a new data widget: most of the width of the slide, as far as the disc allows
	ImVec2 App::import_size() const
	{
		const float d = _presentation.slide_diameter;
		return _presentation.slide_shape == model::SlideShape::Disc ? ImVec2(d * 0.72f, d * 0.48f) : ImVec2(d * 0.86f, d * 0.56f);
	}

	void App::accept_import()
	{
		DataManager::DataImport& m = *_data_manager->current_import;
		if (m.typed || m.source.empty())
		{
			// the cells go into the presentation, under a row of names and, if there are any, one of units
			std::vector<std::vector<std::string>> rows(2);
			bool units = false, named = false;
			const size_t count = m.table.columns.size();
			for (size_t c = 0; c < count && c < m.draft.columns.size(); c++)
			{
				rows[0].push_back(m.draft.columns[c].name), rows[1].push_back(m.draft.columns[c].unit);
				named |= !rows[0].back().empty(), units |= !rows[1].back().empty();
			}
			if (!named)											// an empty row would be skipped
				rows[0][0] = "-";
			if (!units)
				rows.pop_back();
			rows.insert(rows.end(), m.table.rows.begin(), m.table.rows.end());
			m.draft.text = data::join(rows);
			m.draft.format.separator = ';', m.draft.format.header = 1, m.draft.format.units = units;
		}
		if (m.edited)
		{
			model::Widget* widget = selected_widget();
			if (widget && widget->type() == model::WidgetType::Data)
			{
				static_cast<DataWidget&>(*widget) = m.draft;
				touch();
			}
			return;
		}
		if (m.draft.text.empty())
			m.draft.file = import_data_file(m.source);
		if ((m.draft.file.empty() && m.draft.text.empty()) || _slide < 0 || _slide >= (int)_presentation.slides.size())
			return;
		auto widget = std::make_unique<DataWidget>(m.draft);
		const ImVec2 size = import_size();
		const float d = _presentation.slide_diameter;
		widget->frame = { (d - size.x) * 0.5f, (d - size.y) * 0.5f, size.x, size.y };
		auto& widgets = _presentation.slides[_slide].widgets;
		widgets.push_back(std::move(widget));
		select(_slide, { (int)widgets.size() - 1 });
		_show_widget = true;
		touch();
	}

	// ---- Properties ----

	void App::data_properties(DataWidget& d)
	{
		label_row("PROP_FILE");
		ImGui::TextUnformatted(!d.text.empty() ? TR("DATA_TYPED") : d.file.empty() ? "-" : d.file.c_str());
		w::row("");
		if (d.file.empty() && d.text.empty())
		{
			if (ImGui::Button(TR("BTN_CHOOSE")))
				reload_data(d, true);
			return;
		}
		if (!d.file.empty())
		{
			if (ImGui::Button(TR("DATA_RELOAD")))
				reload_data(d, false);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("DATA_RELOAD_TIP"));
			ImGui::SameLine();
		}
		if (ImGui::Button(TR("BTN_CHOOSE")))
			reload_data(d, true);
		const data::Table* t = _renderer.table_of(d, _presentation);
		if (!t)
			return;
		w::row("");
		if (ImGui::Button(TR("DATA_EDIT"), ImVec2(-FLT_MIN, 0.0f)))
			_data_manager->edit_data = true;										// after the panel: the widget must not change while it is drawn
		if (view_rows(d, *t))
			touch();
		label_row("PROP_SIZE");
		if (number("##size", d.size, 0.5f, 1.0, 1000.0, "%.1f")) touch();
		label_row("PROP_COLOR");
		if (color_edit("##color", d.color)) touch();
		if (background_rows(d.background)) touch();
	}

	// ---- Files dropped on the window ----

	static std::vector<std::string> g_dropped;

	void App::accept_drops()
	{
		glfwSetDropCallback(_window.handle(), [](GLFWwindow*, int count, const char** paths) {
			for (int i = 0; i < count; i++)
				g_dropped.push_back(paths[i]);
		});
	}

	void App::drop_file(const std::string& path)
	{
		g_dropped.push_back(path);
	}

	// A presentation is opened; data and drawings go to the slide under the mouse, or to the selected one over a panel
	void App::handle_drops()
	{
		if (g_dropped.empty() || _data_manager->current_import)
			return;
		const std::string path = g_dropped.front();
		g_dropped.erase(g_dropped.begin());
		if (_presenting)
			return;
		const size_t dot = path.find_last_of('.');
		std::string ext = dot == std::string::npos ? std::string() : path.substr(dot);
		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		if (ext == ".evo")
		{
			request(Pending::Open, path);
			return;
		}
		if (ext == ".pdf" && media::pdf::available())
		{
			_editing = true;
			add_pdf(path);
			return;
		}
		if (ext == ".evw")
		{
			_editing = true;
			import_plugin(path);
			return;
		}
		if (ext == ".pptx" || ext == ".odp")
		{
			request(Pending::Import, path);
			return;
		}
		const bool table = ext == ".csv" || ext == ".tsv" || ext == ".txt", drawing = ext == ".svg" || ext == ".dxf";
		if (!table && !drawing)
		{
			status(i18n::fmt(TR("MSG_DROP_UNKNOWN"), platform::file_name(path).c_str()), true);
			return;
		}
		const int under = ImGui::GetIO().WantCaptureMouse ? -1 : _layout.slide_at(_camera.to_world(ImGui::GetIO().MousePos));
		if (under >= 0 && under != _slide)
			select(under, {});
		_editing = true;
		if (table)
			open_import(path);
		else
			add_widget(model::WidgetType::Drawing, model::ShapeWidget::Kind::Rectangle, path);
	}
}
