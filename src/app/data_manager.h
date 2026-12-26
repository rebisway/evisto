// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "model/presentation.h"
#include "model/widgets/data.h"
#include "data/table.h"
#include <memory>

namespace ui
{
	// CSV import, chart proposals and the editable table.
	class DataManager
	{
	public:
		struct DataImport
		{
			std::string source, text;				// path of the file, its content
			data::Table table;
			std::string error;
			model::DataWidget draft;				// the widget as it will be
			std::vector<model::DataWidget> proposals;
			bool edited = false;					// the window changes the selected widget
			bool busy = false;						// a list or a field was in use in the last frame: Escape only leaves that
			int last_header = 1;					// to put back the titles where they were
			bool typed = false;						// the cells were changed here: `text` no longer holds them
			bool stale = false;						// the kinds of the columns are to be found again
			bool own_decimal = false;				// chosen by the user, not detected
			int focus_row = -1, focus_column = 0;	// cell that takes the keyboard in the next frame
		};
		std::unique_ptr<DataImport> current_import;		// null while the window is closed
		bool edit_data = false;					// asked for: opened at the end of the frame
		static void name_columns(model::DataWidget& widget, const data::Table& table);
		void read_import(bool fresh);
		void cells_changed(bool now);
		static bool is_table(const std::string& text);
	};
}
