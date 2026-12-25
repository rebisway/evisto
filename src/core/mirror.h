// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The channels are the only source of the values; the dictionaries of the scripts (ui.data, ui.shared) mirror them.
// A value written by a script reaches its channel, a channel written by a widget reaches the dictionaries.
// A list or an object of a script is read through one channel per item ("quote.total", "scores.0"), and through its own
// name as a text; it belongs to the script, the channels do not write it back.

#pragma once
#include "core/channels.h"
#include <set>

namespace core
{
	class Dictionaries
	{
	public:
		virtual ~Dictionaries() = default;
		// ui.data and ui.shared as JSON objects, empty when there is none
		virtual void read(std::string& data, std::string& shared) = 0;
		// Members of a JSON object written into ui.data (`saved`) or ui.shared; null removes one
		virtual void write(const std::string& json, bool saved) = 0;
	};

	class Mirror
	{
	public:
		// `saved`: names kept with the presentation, such as the fields of the forms
		Mirror(Channels& channels, Dictionaries& dictionaries, std::set<std::string> saved = {})
			: _channels(channels), _dictionaries(dictionaries), _saved(std::move(saved)) {}
		// Both directions; a script wins over a widget which wrote since the previous call. Owner thread of the channels:
		// it applies the queued writes.
		void sync();
		// Members of a JSON object which the application has just written into the dictionaries: their channels take them
		// at once. Owner thread of the channels.
		void put(const std::string& json);

	private:
		bool contained(const std::string& name) const;

		Channels& _channels;
		Dictionaries& _dictionaries;
		std::set<std::string> _saved, _data_names, _containers;
		std::set<std::string> _arrays;				// vectors of the widgets, given to the scripts as lists
		std::map<std::string, Value> _scripts;		// as last seen in the dictionaries
		std::map<std::string, Value> _seen;			// of both sides, once they agree
	};
}
