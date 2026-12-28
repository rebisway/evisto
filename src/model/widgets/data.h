// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Tables and charts

#pragma once
#include "model/widget.h"
#include "data/table.h"

namespace model
{
	// The content of a CSV file of the assets folder, as a table or a chart
	class DataWidget : public Widget
	{
	public:
		enum class View { Table, Line, Area, Bars, Scatter, Pie, HBars, Donut, Combo, Histogram, Box, Radar, Heatmap, Bubble, Waterfall, Funnel, Treemap };
		static constexpr int views = 17;
		// One column of numbers makes the whole drawing
		static bool single(View v)
		{
			return v == View::Pie || v == View::Donut || v == View::Histogram || v == View::Waterfall || v == View::Funnel || v == View::Treemap;
		}
		// Drawn against graduations, which may have a title and a range of their own
		static bool has_axes(View v)
		{
			return v != View::Table && v != View::Pie && v != View::Donut && v != View::Radar && v != View::Heatmap && v != View::Funnel && v != View::Treemap;
		}
		static const char* view_name(View v);
		WidgetType type() const override { return WidgetType::Data; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<DataWidget>(*this); }

		std::string file;							// relative to the folder of the presentation
		// The data themselves, as CSV: typed, pasted, or changed by hand since the file was read; empty = the ones of the file
		std::string text;
		data::Format format;						// how they are read
		bool follow = false;						// read again each time the file changes
		std::string join;							// another file added by a key (data::parse_join)
		std::string computed;						// columns added by formulas, one "name = formula" per line
		std::string filter;							// the rows shown; empty = all (data::derive)
		std::string summary;						// grouping or pivot of the rows kept (data::summarize)
		// Name and unit of the columns as shown; the ones of the file beyond the end of the list
		struct Names { std::string name, unit; };
		std::vector<Names> columns;

		View view = View::Table;
		int x = -1;									// column of the abscissas or of the categories; -1 = the number of the row
		struct Series
		{
			int column = 0;
			uint32_t color = 0;						// 0xRRGGBBAA; alpha 0 = the next one of the palette
		};
		std::vector<Series> y;						// the curves; the first one only for a pie; the columns shown of a table, none = all
		std::string title, x_title, y_title;		// the titles of the axes are made from the columns when empty
		float size = 30.0f;							// of the text, slide units
		uint32_t color = 0xFFFFFFFF;				// of the text
		uint32_t background = 0;					// 0xRRGGBBAA; alpha 0 = transparent
		bool grid = true, legend = true;
		bool markers = false;						// a dot on each point of a curve
		bool values = false;						// the numbers on the bars
		bool stacked = false;						// the bars of a row one on the other
		bool own_range = false;						// ordinates from y_min to y_max instead of the range of the data
		float y_min = 0.0f, y_max = 100.0f;

		// Name and unit of a column of the table read from the file
		Names names(const data::Table& table, int column) const;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
