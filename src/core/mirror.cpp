// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/mirror.h"
#include "common/json.h"
#include <algorithm>
#include <cmath>

namespace core
{
	namespace
	{
		// JSON keeps 9 digits
		bool same(const Value& a, const Value& b)
		{
			const double *x = std::get_if<double>(&a), *y = std::get_if<double>(&b);
			return x && y ? std::abs(*x - *y) <= 1e-8 * std::max(std::abs(*x), 1.0) : a == b;
		}

		// One channel by value: a container gives its text under its name, then one channel by item
		void flatten(const std::string& name, const json::Value& v, std::map<std::string, Value>& out, std::set<std::string>& containers)
		{
			switch (v.type)
			{
			case json::Value::Bool: out[name] = v.boolean; break;
			case json::Value::Number: out[name] = v.number; break;
			case json::Value::String: out[name] = v.string; break;
			case json::Value::Object:
				containers.insert(name);
				out[name] = json::dump(v, false);
				for (const auto& [key, item] : v.members)
					flatten(name + "." + key, item, out, containers);
				break;
			case json::Value::Array:
			{
				containers.insert(name);
				std::string list;
				for (size_t i = 0; i < v.items.size(); i++)
				{
					flatten(name + "." + std::to_string(i), v.items[i], out, containers);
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
			return {};
		}
	}

	// A name which is, or belongs to, a list or an object of a script
	void Mirror::put(const std::string& text)
	{
		json::Value root;
		if (!json::parse(text, root))
			return;
		std::map<std::string, Value> values;
		for (const auto& [name, value] : root.members)
			if (value.type == json::Value::Null)
				values[name] = {};
			else
				flatten(name, value, values, _containers);
		std::vector<Write> writes;
		for (const auto& [name, value] : values)
		{
			writes.push_back({ name, value, Write::Operation::Set, "application" });
			if (std::holds_alternative<std::monostate>(value))
				_scripts.erase(name), _seen.erase(name);
			else
				_scripts[name] = _seen[name] = value;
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

	void Mirror::sync()
	{
		std::string data, shared;
		_dictionaries.read(data, shared);
		std::map<std::string, Value> values;
		_containers.clear();
		_data_names.clear();
		// ui.shared wins over ui.data
		for (const std::string* text : { &data, &shared })
		{
			json::Value root;
			if (text->empty() || !json::parse(*text, root))
				continue;
			for (const auto& [name, value] : root.members)
			{
				flatten(name, value, values, _containers);
				if (text == &data)
					_data_names.insert(name);
			}
		}
		std::vector<Write> writes;
		for (const auto& [name, value] : values)
			if (const auto it = _scripts.find(name); it == _scripts.end() || !same(it->second, value))
				writes.push_back({ name, value, Write::Operation::Set, "script" }), _seen[name] = value;
		for (const auto& [name, value] : _scripts)
			if (!values.count(name))
				writes.push_back({ name, {}, Write::Operation::Set, "script" }), _seen.erase(name);
		_scripts = std::move(values);
		_channels.apply();					// the widgets first, so that the scripts come after them
		if (!writes.empty())
			_channels.post(std::move(writes)), _channels.apply();

		// the other way: what the widgets have written since both sides agreed. The threads ("@...") and the variables of the
		// programs ("program/name") stay in the core: taken as sent, they would be erased as removed by a script
		const auto snapshot = _channels.snapshot();
		json::Value kept = json::Value::object(), live = json::Value::object();
		for (const auto& [name, value] : snapshot->values)
		{
			if (name.empty() || name.front() == '@' || name.find('/') != std::string::npos || contained(name))
				continue;
			// a vector and the states Z and X have no form which would come back unchanged from the dictionaries
			if (std::holds_alternative<Level>(value) || std::holds_alternative<std::vector<double>>(value))
				continue;
			const auto it = _seen.find(name);
			if (it == _seen.end() ? std::holds_alternative<std::monostate>(value) : same(it->second, value))
				continue;
			const bool saved = _saved.count(name) || _data_names.count(name);
			(saved ? kept : live).set(name, to_json(value));
			_seen[name] = value;
			_scripts[name] = value;
		}
		if (!kept.members.empty())
			_dictionaries.write(json::dump(kept, false), true);
		if (!live.members.empty())
			_dictionaries.write(json::dump(live, false), false);
	}
}
