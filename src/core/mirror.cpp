// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/mirror.h"
#include "common/json.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace core
{
	namespace
	{
		// JSON keeps 9 digits
		bool same(const Value& a, const Value& b)
		{
			const double *x = std::get_if<double>(&a), *y = std::get_if<double>(&b);
			const std::vector<double> *u = std::get_if<std::vector<double>>(&a), *v = std::get_if<std::vector<double>>(&b);
			if (u && v)
				return std::equal(u->begin(), u->end(), v->begin(), v->end(),
					[](double p, double q) { return std::abs(p - q) <= 1e-8 * std::max(std::abs(p), 1.0); });
			return x && y ? std::abs(*x - *y) <= 1e-8 * std::max(std::abs(*x), 1.0) : a == b;
		}

		// One channel by value: a container gives its text under its name, then one channel by item. A list in `arrays` came
		// from a widget: it stays a vector, without channels for its items.
		void flatten(const std::string& name, const json::Value& v, std::map<std::string, Value>& out, std::set<std::string>& containers,
			const std::set<std::string>& arrays)
		{
			if (v.type == json::Value::Array && arrays.count(name)
				&& std::all_of(v.items.begin(), v.items.end(), [](const json::Value& item) { return item.type == json::Value::Number; }))
			{
				std::vector<double> numbers;
				for (const json::Value& item : v.items)
					numbers.push_back(item.number);
				out[name] = std::move(numbers);
				return;
			}
			switch (v.type)
			{
			case json::Value::Bool: out[name] = v.boolean; break;
			case json::Value::Number: out[name] = v.number; break;
			case json::Value::String: out[name] = v.string; break;
			case json::Value::Object:
				containers.insert(name);
				out[name] = json::dump(v, false);
				for (const auto& [key, item] : v.members)
					flatten(name + "." + key, item, out, containers, arrays);
				break;
			case json::Value::Array:
			{
				containers.insert(name);
				std::string list;
				for (size_t i = 0; i < v.items.size(); i++)
				{
					flatten(name + "." + std::to_string(i), v.items[i], out, containers, arrays);
					const json::Value& item = v.items[i];
					list += (i ? ", " : "") + (item.type == json::Value::String ? item.string : json::dump(item, false));
				}
				out[name] = list;
				break;
			}
			default: break;
			}
		}

		json::Value to_json(const Value& v)
		{
			if (const bool* b = std::get_if<bool>(&v))
				return json::Value::of(*b);
			if (const double* d = std::get_if<double>(&v))
				return std::isfinite(*d) ? json::Value::of(*d) : json::Value();
			if (const std::string* s = std::get_if<std::string>(&v))
				return json::Value::of(*s);
			if (const std::vector<double>* numbers = std::get_if<std::vector<double>>(&v))
			{
				json::Value list = json::Value::array();
				for (const double number : *numbers)
					list.add(json::Value::of(std::isfinite(number) ? number : 0.0));
				return list;
			}
			return {};
		}
	}

	// A name which is, or belongs to, a list or an object of a script
	void Mirror::put(const std::string& text, bool saved)
	{
		json::Value root;
		if (!json::parse(text, root))
			return;
		std::vector<Write> writes;
		for (const auto& [name, value] : root.members)
		{
			Member member;
			if (value.type != json::Value::Null)
				flatten(name, value, member.values, member.containers, _arrays);
			if (member.values.empty())
			{
				writes.push_back({ name, {}, Write::Operation::Set, "application" });
				_scripts.erase(name), _seen.erase(name);
			}
			for (const auto& [channel, v] : member.values)
			{
				writes.push_back({ channel, v, Write::Operation::Set, "application" });
				_scripts[channel] = _seen[channel] = v;
				_named[name].insert(channel);
			}
			_containers.insert(member.containers.begin(), member.containers.end());
			if (value.type == json::Value::Null)
				_sides[saved ? 0 : 1].members.erase(name);
			else
				_sides[saved ? 0 : 1].members[name] = std::move(member);
			if (saved)
				_sides[1].members.erase(name);
			_sides[0].text.clear(), _sides[1].text.clear();
		}
		_channels.apply();					// the writes of the widgets first
		_channels.post(std::move(writes));
		_channels.apply();
	}

	bool Mirror::contained(const std::string& name) const
	{
		for (size_t dot = name.find('.'); dot != std::string::npos; dot = name.find('.', dot + 1))
			if (_containers.count(name.substr(0, dot)))
				return true;
		return _containers.count(name) > 0;
	}

	void Mirror::take(Side& side, const std::string& text, bool whole, std::set<std::string>& changed)
	{
		if (whole && !text.empty() && text == side.text)
			return;
		side.text = whole ? text : std::string();
		json::Value root;
		const bool parsed = !text.empty() && json::parse(text, root);
		std::set<std::string> given;
		if (parsed)
			for (const auto& [name, value] : root.members)
			{
				given.insert(name);
				Member member;
				if (value.type != json::Value::Null)
					flatten(name, value, member.values, member.containers, _arrays);
				const auto it = side.members.find(name);
				if (value.type == json::Value::Null)
				{
					if (it != side.members.end())
						side.members.erase(it);
					changed.insert(name);
				}
				else if (it == side.members.end() || it->second.values != member.values)
					side.members[name] = std::move(member), changed.insert(name);
			}
		if (whole)
			for (auto it = side.members.begin(); it != side.members.end();)
				if (given.count(it->first))
					++it;
				else
					changed.insert(it->first), it = side.members.erase(it);
	}

	void Mirror::sync()
	{
		std::string data, shared;
		const bool whole = _dictionaries.changes(data, shared);
		std::set<std::string> changed;
		take(_sides[0], data, whole, changed);
		take(_sides[1], shared, whole, changed);

		std::vector<Write> writes;
		for (const std::string& key : changed)
		{
			// ui.shared wins over ui.data
			std::map<std::string, Value> values;
			std::set<std::string>& named = _named[key];
			for (const std::string& name : named)
				_containers.erase(name);
			for (const Side* side : { &_sides[0], &_sides[1] })
				if (const auto it = side->members.find(key); it != side->members.end())
				{
					for (const auto& [name, value] : it->second.values)
						values.insert_or_assign(name, value);
					_containers.insert(it->second.containers.begin(), it->second.containers.end());
				}
			for (const auto& [name, value] : values)
				if (const auto it = _scripts.find(name); it == _scripts.end() || !same(it->second, value))
					writes.push_back({ name, value, Write::Operation::Set, "script" }), _scripts[name] = _seen[name] = value;
			for (const std::string& name : named)
				if (!values.count(name) && _scripts.erase(name))
					writes.push_back({ name, {}, Write::Operation::Set, "script" }), _seen.erase(name);
			named.clear();
			for (const auto& [name, value] : values)
				named.insert(name);
		}
		_channels.apply();					// the widgets first, so that the scripts come after them
		if (!writes.empty())
			_channels.post(std::move(writes)), _channels.apply();

		// the other way: what the widgets have written since both sides agreed. The threads ("@...") and the variables of the
		// programs ("program/name") stay in the core: taken as sent, they would be erased as removed by a script
		const auto snapshot = _channels.snapshot();
		if (snapshot == _done)
			return;
		const std::shared_ptr<const Snapshot> before = std::exchange(_done, snapshot);
		auto previous = before ? before->values.begin() : snapshot->values.end();
		json::Value kept = json::Value::object(), live = json::Value::object();
		for (const auto& [name, value] : snapshot->values)
		{
			// only what differs from the last time: both snapshots are sorted by name
			if (before)
			{
				while (previous != before->values.end() && previous->first < name)
					++previous;
				if (previous != before->values.end() && previous->first == name && previous->second == value)
					continue;
			}
			const bool array = std::holds_alternative<std::vector<double>>(value);
			// a list made by a script is its own; a vector of the widgets is not one of them
			if (name.empty() || name.front() == '@' || name.find('/') != std::string::npos || (contained(name) && !_arrays.count(name)))
				continue;
			// the states Z and X have no form which would come back unchanged from the dictionaries; the bytes of the MIDI
			// messages are events
			if (std::holds_alternative<Level>(value) || name.rfind(midi_prefix, 0) == 0)
				continue;
			if (array)
				_arrays.insert(name);
			const auto it = _seen.find(name);
			if (it == _seen.end() ? std::holds_alternative<std::monostate>(value) : same(it->second, value))
				continue;
			const bool saved = _saved.count(name) || _sides[0].members.count(name);
			(saved ? kept : live).set(name, to_json(value));
			_seen[name] = value;
			_scripts[name] = value;
			// the dictionary takes it without reporting it as a change
			if (std::holds_alternative<std::monostate>(value))
				_sides[saved ? 0 : 1].members.erase(name);
			else
				_sides[saved ? 0 : 1].members[name] = { { { name, value } }, {} };
			_named[name].insert(name);
		}
		if (!kept.members.empty())
			_dictionaries.write(json::dump(kept, false), true);
		if (!live.members.empty())
			_dictionaries.write(json::dump(live, false), false);
	}
}
