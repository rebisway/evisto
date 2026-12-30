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
		virtual void read(std::string& data, std::string& shared) { data.clear(), shared.clear(); }
		// The members changed since the last call, null for a removed one. True when these are the whole dictionaries
		// instead, which is what one that does not follow its changes gives
		virtual bool changes(std::string& data, std::string& shared) { read(data, shared); return true; }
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
		// Only the members which changed are read, and only the channels which changed are written back.
		void sync();
		// Members of a JSON object which the application has just written into the dictionaries: their channels take them
		// at once. Owner thread of the channels.
		void put(const std::string& json, bool saved = false);

	private:
		bool contained(const std::string& name) const;

		// A member of a dictionary, as its channels
		struct Member
		{
			std::map<std::string, Value> values;
			std::set<std::string> containers;
		};
		struct Side
		{
			std::string text;							// of the whole dictionary, when it is read at once
			std::map<std::string, Member> members;
		};
		// The names whose member differs are added to `changed`
		void take(Side& side, const std::string& text, bool whole, std::set<std::string>& changed);

		Channels& _channels;
		Dictionaries& _dictionaries;
		std::set<std::string> _saved, _containers;
		std::set<std::string> _arrays;				// vectors of the widgets, given to the scripts as lists
		std::map<std::string, Value> _scripts;		// as last seen in the dictionaries
		std::map<std::string, Value> _seen;			// of both sides, once they agree
		Side _sides[2];								// ui.data, ui.shared
		std::map<std::string, std::set<std::string>> _named;	// the channels of each member
		std::shared_ptr<const Snapshot> _done;		// the channels already mirrored
	};
}
