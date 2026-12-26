// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/data_manager.h"
#include "common/i18n.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cmath>

namespace ui
{
	using model::DataWidget;
	using View = DataWidget::View;
	using Kind = data::Column::Kind;
	// Names of the columns of the file; the ones without a title get a number
	void DataManager::name_columns(DataWidget& d, const data::Table& t)
	{
		d.columns.clear();
		for (size_t i = 0; i < t.columns.size(); i++)
			d.columns.push_back({ t.columns[i].name.empty() ? i18n::fmt(TR("DATA_COLUMN_N"), std::to_string(i + 1).c_str()) : t.columns[i].name, t.columns[i].unit });
	}

	static bool increasing(const std::vector<double>& v)
	{
		for (size_t i = 0; i < v.size(); i++)
			if (std::isnan(v[i]) || (i > 0 && v[i] <= v[i - 1]))
				return false;
		return v.size() > 1;
	}

	// The views that suit the data, the best one first: curves over dates or growing numbers, bars and pie over names, points for
	// two measures, the spread of many values; then the others that can be drawn, and always the table
	static std::vector<DataWidget> proposals(const data::Table& t)
	{
		static constexpr size_t max_curves = 6;
		std::vector<int> numbers;
		int dates = -1, words = -1;
		for (int i = 0; i < (int)t.columns.size(); i++)
		{
			const Kind k = t.columns[i].kind;
			if (k == Kind::Number)
				numbers.push_back(i);
			else if (int& first = k == Kind::Date ? dates : words; first < 0)
				first = i;
		}
		const bool growing = dates < 0 && numbers.size() > 1 && numbers[0] == 0 && increasing(t.columns[0].values);
		const int x = dates >= 0 ? dates : growing ? numbers[0] : words;
		std::vector<DataWidget> out;
		auto add = [&](View view, int abscissa, size_t from, size_t count, bool any_unit = false) {
			DataWidget d;
			d.view = view, d.x = abscissa;
			// only quantities of the same unit share an axis
			for (size_t i = from; i < numbers.size() && d.y.size() < count; i++)
				if (numbers[i] != abscissa && (d.y.empty() || any_unit || t.columns[numbers[i]].unit == t.columns[d.y[0].column].unit))
					d.y.push_back({ numbers[i], 0 });
			if (!d.y.empty())
				out.push_back(d);
			return d.y.size();
		};
		auto positive = [&](size_t count) {
			size_t seen = 0;
			for (int i : numbers)
				if (i != x && seen++ < count)
					for (double v : t.columns[i].values)
						if (v < 0.0)
							return false;
			return true;
		};
		const bool scale = dates >= 0 || growing;
		// the first measure: all its values, and how they follow each other
		std::vector<double> first;
		for (int i : numbers)
			if (i != x)
			{
				first = t.columns[i].values;
				break;
			}
		const size_t measures = numbers.size() - (x >= 0 && t.is_number(x) ? 1 : 0);
		const bool falling = first.size() >= 3 && first.back() > 0.0 && std::is_sorted(first.rbegin(), first.rend()) && first.front() > first.back();
		const bool mixed = std::any_of(first.begin(), first.end(), [](double v) { return v < 0.0; }) && std::any_of(first.begin(), first.end(), [](double v) { return v > 0.0; });
		if (scale)
		{
			add(View::Line, x, 0, max_curves);
			add(View::Area, x, 0, 1);
		}
		if (t.size() <= 60 && (x >= 0 || t.size() <= 24))
		{
			add(View::Bars, x, 0, max_curves);
			if (!out.empty() && out.back().view == View::Bars && out.back().y.size() > 1 && positive(max_curves))
			{
				out.push_back(out.back());
				out.back().stacked = true;
			}
		}
		if (words >= 0 && x == words && t.size() <= 30)
			add(View::HBars, words, 0, max_curves);
		if (measures > 1 && t.size() <= 60 && x >= 0)
		{
			// a measure of another unit, as a curve over the others
			size_t other = 0;
			std::vector<int> shown;
			for (int i : numbers)
				if (i != x)
					shown.push_back(i);
			while (other < shown.size() && t.columns[shown[other]].unit == t.columns[shown[0]].unit)
				other++;
			if (other < shown.size() && other <= max_curves)
				add(View::Combo, x, 0, other + 1, true);
		}
		if (words >= 0 && t.size() <= 12 && positive(1))
			add(View::Pie, words, 0, 1);
		if (words >= 0 && x == words && mixed && t.size() <= 24)
			add(View::Waterfall, words, 0, 1);
		if (words >= 0 && x == words && falling && t.size() <= 8)
			add(View::Funnel, words, 0, 1);
		if (words >= 0 && x == words && t.size() >= 5 && t.size() <= 60 && positive(1))
			add(View::Treemap, words, 0, 1);
		if (words >= 0 && x == words && measures > 1 && t.size() >= 3 && t.size() <= 12 && positive(max_curves))
			add(View::Radar, words, 0, max_curves);
		if (measures > 2 && x >= 0 && t.size() <= 40)
			add(View::Heatmap, x, 0, 24);
		// two measures of the same things
		if (!scale && numbers.size() > 1 && t.size() >= 8)
			add(View::Scatter, numbers[0], 1, 1);
		if (!scale && numbers.size() > 2 && t.size() >= 5 && t.size() <= 200)
			add(View::Bubble, numbers[0], 1, 2, true);
		if (t.size() >= 20 && !growing)
			add(View::Histogram, -1, 0, 1);
		if (t.size() >= 10 && !growing)
			add(View::Box, words, 0, max_curves);
		if (!scale)
			add(View::Line, t.size() <= 60 ? x : -1, 0, max_curves);
		// the rest, for the user to choose from
		auto more = [&](View view, bool possible, size_t count, bool any_unit = false) {
			if (possible && std::none_of(out.begin(), out.end(), [&](const DataWidget& d) { return d.view == view; }))
				add(view, x, 0, count, any_unit);
		};
		const bool few = t.size() <= 60, whole = few && positive(1);	// parts of a whole cannot be negative
		more(View::Area, few, 1);
		more(View::HBars, few, max_curves);
		more(View::Pie, whole, 1);
		more(View::Donut, whole, 1);
		more(View::Radar, few && t.size() >= 3 && positive(max_curves), max_curves);
		more(View::Combo, few && measures > 1, max_curves, true);
		more(View::Waterfall, few, 1);
		more(View::Funnel, whole, 1);
		more(View::Treemap, whole, 1);
		more(View::Heatmap, few && measures > 1, 24);
		more(View::Scatter, t.size() <= 2000, 1);
		more(View::Bubble, few && measures > 1, 2, true);
		more(View::Histogram, t.size() >= 3, 1);
		more(View::Box, t.size() >= 3, max_curves);
		DataWidget table;
		if (numbers.empty())
			out.insert(out.begin(), table);
		else
			out.push_back(table);
		return out;
	}

	void DataManager::read_import(bool fresh)
	{
		DataImport& m = *current_import;
		m.error.clear();
		if (!data::read(m.text, m.draft.format, m.table, m.error))
		{
			m.table = data::Table();
			return;
		}
		m.draft.format = m.table.format;
		m.proposals = proposals(m.table);
		if (!fresh)
			return;
		name_columns(m.draft, m.table);
		const DataWidget& best = m.proposals.front();
		m.draft.view = best.view, m.draft.x = best.x, m.draft.y = best.y, m.draft.stacked = best.stacked;
	}

	void DataManager::cells_changed(bool now)
	{
		DataImport& m = *current_import;
		m.typed = m.stale = true;
		if (!now && m.table.size() > 2000)
			return;
		m.stale = false;
		m.table.format = m.draft.format;
		if (!m.own_decimal && !m.edited && m.draft.format.separator != ';')
			m.table.format.decimal = 0;
		data::measure(m.table);
		m.draft.format = m.table.format;
		m.proposals = proposals(m.table);
		// the only column shown was deleted: the first one left
		for (int c = 0; c < (int)m.table.columns.size() && m.draft.view != View::Table && m.draft.y.empty(); c++)
			if (m.table.is_number(c) && c != m.draft.x)
				m.draft.y.push_back({ c, 0 });
	}

	bool DataManager::is_table(const std::string& text)
	{
		const size_t end = text.find('\n');
		if (end == std::string::npos || end + 1 >= text.size() || text.find('\t') > end)
			return false;
		const auto rows = data::split(text.substr(0, 4000), '\t');
		return rows.size() > 1 && rows[0].size() > 1 && rows[1].size() == rows[0].size();
	}
}
