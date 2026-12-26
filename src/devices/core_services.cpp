// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/core_services.h"
#include "devices/connection_manager.h"
#include "model/presentation.h"
#include "devices/media/sound.h"
#include "script/pyscript.h"
#include "common/json.h"
#include "model/widgets/form.h"
#include "model/widgets/connection.h"
#include <algorithm>

namespace ui
{
	void CoreDevices::sound(core::Place place, const media::audio::Node* node)
	{
		std::lock_guard lock(_mutex);
		if (node)
			_sounds[place] = *node;
		else
			_sounds.erase(place);
	}

	double CoreDevices::level(core::Place place)
	{
		std::lock_guard lock(_mutex);
		const auto it = _levels.find(place);
		return it == _levels.end() ? 0.0 : it->second;
	}

	std::vector<core::Exchange> CoreDevices::exchange(core::Place place, const std::vector<core::Exchange>& sent)
	{
		std::lock_guard lock(_mutex);
		Link& link = _links[place];
		link.open = true;
		link.sent = sent;
		return std::exchange(link.received, {});
	}

	void CoreDevices::close(core::Place place)
	{
		std::lock_guard lock(_mutex);
		_links.erase(place);
	}

	void CoreDevices::reset()
	{
		std::lock_guard lock(_mutex);
		_sounds.clear();
		_levels.clear();
		_links.clear();
		_places.clear();
		_cursor = 0;						// the MIDI events are numbered again
	}

	void CoreDevices::silence()
	{
		std::lock_guard lock(_mutex);
		_sounds.clear();
	}

	// The widget of the presentation at a place; null when there is none
	static const model::Widget* at(const model::Presentation& presentation, core::Place place)
	{
		if (place.slide < 0 || place.slide >= (int)presentation.slides.size())
			return nullptr;
		const auto& widgets = presentation.slides[place.slide].widgets;
		return place.widget >= 0 && place.widget < (int)widgets.size() ? widgets[place.widget].get() : nullptr;
	}

	void CoreDevices::route(const model::Presentation& presentation, int slide, bool editing)
	{
		std::vector<media::audio::Node> nodes;
		{
			std::lock_guard lock(_mutex);
			for (const auto& [place, sound] : _sounds)
			{
				const model::Widget* widget = at(presentation, place);
				if (!widget || (widget->type() == model::WidgetType::Speaker && place.slide != slide))
					continue;
				media::audio::Node node = sound;
				if (!editing && widget->unbuilt && widget->type() != model::WidgetType::Control)
				{
					// recorders and inputs keep their node, gated off, so that a take is not lost
					if (node.kind != media::audio::Kind::Recorder && node.kind != media::audio::Kind::AudioInput)
						continue;
					node.gate = false;
				}
				node.id = reinterpret_cast<uintptr_t>(widget);
				if (!node.file.empty())
					node.file = presentation.path_of(node.file);
				// a node which feeds a bus is heard through it
				_levels[place] = node.is_speaker() || node.output.empty() ? media::sound::speaker_level(widget) : media::sound::audio_level(node.output);
				nodes.push_back(std::move(node));
			}
		}
		media::sound::route(std::move(nodes), _midi.midi_since(_cursor));
	}

	void CoreDevices::connect(const model::Presentation& presentation, ConnectionManager& connections, const Preferences& prefs)
	{
		{
			std::lock_guard lock(_mutex);
			_places.clear();
			for (const auto& [place, link] : _links)
				if (const model::Widget* widget = at(presentation, place))
					_places[widget] = place;
		}
		connections.update(presentation, prefs, *this);
	}

	bool CoreDevices::active(const model::ConnectionWidget& c)
	{
		std::lock_guard lock(_mutex);
		const auto place = _places.find(&c);
		if (place == _places.end())
			return false;
		const auto link = _links.find(place->second);
		return link != _links.end() && link->second.open;
	}

	bool CoreDevices::number(const model::ConnectionWidget& c, const std::string& channel, double& out)
	{
		std::lock_guard lock(_mutex);
		const auto place = _places.find(&c);
		if (place == _places.end())
			return false;
		for (const core::Exchange& value : _links[place->second].sent)
			if (value.row >= 0 && value.row < (int)c.rows.size() && c.rows[value.row].channel == channel)
				return out = core::number_of(value.value), true;
		return false;
	}

	void CoreDevices::set_live(const model::ConnectionWidget& c, const std::string& channel, double value)
	{
		std::lock_guard lock(_mutex);
		const auto place = _places.find(&c);
		if (place == _places.end())
			return;
		for (int row = 0; row < (int)c.rows.size(); row++)
			if (!c.rows[row].send && c.rows[row].channel == channel)
			{
				_links[place->second].received.push_back({ row, value });
				return;
			}
	}

	void CoreDictionaries::read(std::string& data, std::string& shared)
	{
		if (!pyscript::values(data, shared))
			data = _data, shared = _shared;
	}

	void CoreDictionaries::write(const std::string& text, bool saved)
	{
		if (pyscript::set_values(text, saved))
			return;
		// no script runs yet: kept here
		std::string& kept = saved ? _data : _shared;
		json::Value values, target;
		if (!json::parse(text, values))
			return;
		if (!json::parse(kept, target))
			target = json::Value::object();
		for (const auto& [name, value] : values.members)
		{
			std::erase_if(target.members, [&](const auto& m) { return m.first == name; });
			if (value.type != json::Value::Null)
				target.set(name, value);
		}
		kept = json::dump(target, false);
	}

	std::set<std::string> saved_names(const model::Presentation& presentation)
	{
		std::set<std::string> names;
		for (const auto& slide : presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Form)
					for (const auto& field : static_cast<const model::FormWidget&>(*widget).fields)
						if (field.kind != model::FormWidget::Field::Kind::Copy && !field.name.empty())
							names.insert(field.name);
		return names;
	}
}
