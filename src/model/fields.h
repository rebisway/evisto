// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Values written by the scripts (ui.data, ui.shared) and shown elsewhere in the presentation: {{name}} in the texts,
// and the condition under which a widget is shown

#pragma once
#include "common/json.h"
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace model
{
	class Fields
	{
	public:
		// The two dictionaries as JSON; a name found in both is read in `shared`
		void set(const std::string& data, const std::string& shared);
		// Values read when neither dictionary has the name: the first values of the forms, shown before the talk reaches them
		void set_defaults(json::Value defaults) { _defaults = std::move(defaults); }
		// {{name}}, {{quote.total}}, {{scores.0}}, {{total:.2f}}, {{rate:.1%}}, {{name|text when missing}}. A name missing
		// without its text stays as it is written; an empty value shows the text. False when nothing is replaced.
		bool fill(const std::string& text, std::string& out) const;
		// "name", "!name", "score >= 10", "city == Paris"; an empty condition holds
		// "lang:fr-fr,de-de" holds while the texts are shown in one of these languages
		bool holds(const std::string& condition) const;
		static inline std::string language = "en-us";		// of the texts shown, set by the application
		// Value of a name, as {{name}} reads it; null when there is none
		const json::Value* value(const std::string& name) const { return find(name); }
		const json::Value& data() const { return _data; }
		const json::Value& shared() const { return _shared; }
		const json::Value& defaults() const { return _defaults; }
		// The value of a channel; false when it has none
		using Channels = std::function<bool(const std::string&, json::Value&)>;
		// Names are then read in the channels first; the dictionaries give the lists, the objects and what has no channel
		void set_channels(Channels channels) { _channels = std::move(channels); }
		// Reserved read-only channels, shared by every presentation. Null for other names.
		static const json::Value* constant(const std::string& name);
		// Declared channels are known names, even before they have a value.
		void set_declared(std::vector<std::string> names) { _declared = std::move(names); }
		// Channel names, sorted and without repeats
		std::vector<std::string> names() const;
		// Values computed by the blocks at each frame, read before all the others and never saved
		void set_live(const std::string& name, double value);
		void clear_live() { _live = json::Value::object(); }
		// Apply channel writes immediately, with saved writes superseding temporary values.
		void write(const json::Value& values, bool saved);
		std::string shared_json() const { return json::dump(_shared, false); }
		// Drops the simple values of `values` which the channels now hold: only the lists and the objects stay here
		void release(const json::Value& values, bool saved);
		const std::set<std::string>& released(bool saved) const { return _released[saved]; }
		void forget_released() { _released[0].clear(), _released[1].clear(); }

	private:
		const json::Value* find(const std::string& path) const;
		const json::Value* kept(const std::string& path) const;		// in the dictionaries
		Channels _channels;
		mutable std::map<std::string, json::Value> _read;			// values handed out, by name
		json::Value _data, _shared, _defaults, _live = json::Value::object();
		std::string _data_text, _shared_text;
		std::vector<std::string> _declared;
		std::set<std::string> _released[2];						// names read in the channels only: ui.shared, ui.data
	};
}
