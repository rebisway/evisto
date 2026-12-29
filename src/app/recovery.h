// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Recovery of the work of a session which did not end: while a presentation has unsaved changes, a copy of it is kept
// beside the preferences, one by process, deleted when the changes are saved or given up

#pragma once
#include <string>

namespace model { class Presentation; }

namespace ui
{
	class Recovery
	{
	public:
		explicit Recovery(const std::string& folder) : _folder(folder) {}
		void tick(bool modified, const std::string& document, const model::Presentation& presentation);
		void forget();								// deletes the copy of this process
		void find();								// looks for the copy left by a process which is gone
		// Offers the copy found; gives its file when the user wants it back, else an empty text
		std::string draw();
		// The copy was read: deleted, and written again under this process at once
		void taken_over(const std::string& file);

	private:
		std::string path() const;

		std::string _folder;
		std::string _found;
		double _due = 0.0;
		bool _written = false;
	};
}
