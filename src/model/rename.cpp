// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/rename.h"
#include "common/json.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/audio.h"
#include "model/widgets/form.h"
#include "model/widgets/generative.h"
#include "model/widgets/clock.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/connection.h"
#include <cctype>

namespace model
{
	namespace
	{
		struct Rename
		{
			const std::string& from, & to;
			int count = 0;

			void name(std::string& text)
			{
				if (text == from)
					text = to, ++count;
			}
			// "name", "!name", "name >= 10"
			void condition(std::string& text)
			{
				size_t first = text.find_first_not_of(" \t");
				if (first == std::string::npos)
					return;
				first += text[first] == '!';
				size_t end = text.find_first_of("=<>!", first);
				if (end == std::string::npos)
					end = text.size();
				trimmed(text, first, end);
			}
			// Replaces the name between `first` and `end`, spaces aside; returns the change of length
			int trimmed(std::string& text, size_t first, size_t end)
			{
				while (first < end && std::isspace((unsigned char)text[first]))
					++first;
				while (end > first && std::isspace((unsigned char)text[end - 1]))
					--end;
				if (text.compare(first, end - first, from) != 0 || end - first != from.size())
					return 0;
				text.replace(first, from.size(), to);
				++count;
				return (int)to.size() - (int)from.size();
			}
			// {{name}}, {{name:.2f}}, {{name|text}}
			void substitutions(std::string& text)
			{
				for (size_t open = text.find("{{"); open != std::string::npos; open = text.find("{{", open + 2))
				{
					size_t close = text.find("}}", open + 2);
					if (close == std::string::npos)
						break;
					trimmed(text, open + 2, std::min(close, text.find_first_of("|:", open + 2)));
				}
			}
			// $name in the expressions of the algorithms
			void expression(std::string& text)
			{
				for (size_t at = text.find('$'); at != std::string::npos; at = text.find('$', at + 1))
				{
					size_t end = at + 1;
					while (end < text.size() && (std::isalnum((unsigned char)text[end]) || text[end] == '_' || text[end] == '.'))
						++end;
					trimmed(text, at + 1, end);
				}
			}
			// The scripts name their channels in string literals
			void script(std::string& code)
			{
				for (const char quote : { '"', '\'' })
				{
					const std::string literal = quote + from + quote;
					for (size_t at = code.find(literal); at != std::string::npos; at = code.find(literal, at + to.size() + 2))
						code.replace(at + 1, from.size(), to), ++count;
				}
			}
			void widget(Widget& w)
			{
				condition(w.visible_if);
				condition(w.enabled_if);
				switch (w.type())
				{
				case WidgetType::Form:
					for (auto& field : static_cast<FormWidget&>(w).fields)
						name(field.name);
					break;
				case WidgetType::Algorithm:
				{
					auto& a = static_cast<AlgorithmWidget&>(w);
					name(a.output), name(a.left_channel), name(a.right_channel);
					for (std::string* text : { &a.left, &a.right, &a.argument, &a.return_value, &a.increment })
						expression(*text);
					break;
				}
				case WidgetType::Script:
					script(static_cast<ScriptWidget&>(w).code);
					break;
				case WidgetType::Control:
				{
					auto& c = static_cast<ControlWidget&>(w);
					name(c.channel), name(c.channel_y);
					// the options of the other kinds are labels
					if (c.kind == ControlWidget::Kind::Mixer)
						for (auto& option : c.options)
							name(option);
					break;
				}
				case WidgetType::Clock: name(static_cast<ClockWidget&>(w).channel); break;
				case WidgetType::Generative:
				{
					auto& g = static_cast<GenerativeWidget&>(w);
					for (std::string* channel : { &g.channel_a, &g.channel_b, &g.channel_detail, &g.channel_speed, &g.channel_seed, &g.channel_color, &g.channel_accent, &g.channel_background, &g.channel_out, &g.channel_data, &g.channel_altitude, &g.channel_heading, &g.channel_fog, &g.channel_distance, &g.channel_path_at, &g.channel_amount })
						name(*channel);
					break;
				}
				case WidgetType::Instrument:
				{
					auto& i = static_cast<InstrumentWidget&>(w);
					name(i.channel), name(i.channel_y), name(i.bus);
					// "key=channel": the channel is renamed, the key of the file stays
					if (i.kind == InstrumentWidget::Kind::File)
						for (auto& option : i.options)
						{
							const size_t equals = option.find('=');
							std::string channel = option.substr(equals == std::string::npos ? 0 : equals + 1);
							const std::string before = channel;
							name(channel);
							if (channel != before)
								option = (equals == std::string::npos ? before : option.substr(0, equals)) + "=" + channel;
						}
					if (i.kind == InstrumentWidget::Kind::Table || i.kind == InstrumentWidget::Kind::Chronogram || i.kind == InstrumentWidget::Kind::AlarmMap)
						for (auto& option : i.options)
							name(option);
					break;
				}
				case WidgetType::Block:
				{
					auto& b = static_cast<BlockWidget&>(w);
					for (auto& input : b.inputs)
						name(input.channel);
					name(b.output), name(b.output_not), name(b.output_third);
					for (auto& output : b.bit_outputs)
						name(output);
					break;
				}
				case WidgetType::Speaker:
				{
					auto& s = static_cast<SpeakerWidget&>(w);
					name(s.gate), name(s.pitch), name(s.volume_channel);
					break;
				}
				case WidgetType::Audio:
				{
					auto& audio = static_cast<AudioWidget&>(w);
					for (int i = 0; i < audio.input_count(); i++)
						if (audio.input_type(i) == PortType::Control)
							name(audio.input_channel(i));
					name(audio.speed_channel), name(audio.position_channel);
					break;
				}
				case WidgetType::TruthTable:
				{
					auto& table = static_cast<TruthTableWidget&>(w);
					for (auto& input : table.inputs)
						name(input);
					for (auto& output : table.outputs)
						name(output);
					break;
				}
				case WidgetType::Gear:
				{
					auto& gear = static_cast<GearWidget&>(w);
					name(gear.channel), name(gear.mesh), name(gear.output);
					break;
				}
				case WidgetType::Connection:
					for (auto& row : static_cast<ConnectionWidget&>(w).rows)
						name(row.channel);
					break;
				case WidgetType::Text:
					substitutions(static_cast<TextWidget&>(w).markdown);
					break;
				case WidgetType::Shape:
					substitutions(static_cast<ShapeWidget&>(w).text);
					break;
				case WidgetType::Qr:
					substitutions(static_cast<QrWidget&>(w).text);
					break;
				default:
					break;
				}
			}
		};
	}

	bool channel_name(const std::string& name)
	{
		return !name.empty() && name.front() != '@' && name.find_first_of(" \t\r\n=<>!{}|:$\"'\\") == std::string::npos;
	}

	int rename_channel(Widget& widget, const std::string& from, const std::string& to)
	{
		Rename rename{ from, to };
		rename.widget(widget);
		return rename.count;
	}

	namespace
	{
		// The channels a project publishes under its prefix
		constexpr const char* project_suffixes[] = { "_progress", "_remaining", "_late", "_work", "_milestones" };

		int rename_one(Presentation& presentation, const std::string& from, const std::string& to);
	}

	std::vector<std::pair<std::string, std::string>> renamed_with(const Presentation& presentation, const std::string& from, const std::string& to)
	{
		for (const Project& project : presentation.projects)
			for (const char* suffix : project_suffixes)
				if (!project.channel_prefix.empty() && from == project.channel_prefix + suffix)
				{
					// only the prefix can change: the others follow it
					std::vector<std::pair<std::string, std::string>> all;
					if (to.ends_with(suffix) && to.size() > std::string(suffix).size())
						for (const char* other : project_suffixes)
							all.emplace_back(project.channel_prefix + other, to.substr(0, to.size() - std::string(suffix).size()) + other);
					return all;
				}
		return { { from, to } };
	}

	int rename_channel(Presentation& presentation, const std::string& from, const std::string& to)
	{
		const auto all = renamed_with(presentation, from, to);
		int count = 0;
		for (const auto& [before, after] : all)
			count += rename_one(presentation, before, after);
		for (Project& project : presentation.projects)
			if (all.size() > 1 && all.front().first == project.channel_prefix + project_suffixes[0])
			{
				project.channel_prefix = all.front().second.substr(0, all.front().second.size() - std::string(project_suffixes[0]).size());
				++count;
				break;
			}
		return count;
	}

	namespace
	{
	int rename_one(Presentation& presentation, const std::string& from, const std::string& to)
	{
		Rename rename{ from, to };
		for (auto& slide : presentation.slides)
			for (auto& widget : slide.widgets)
				rename.widget(*widget);
		if (auto node = presentation.initial_values.extract(from); !node.empty())
		{
			node.key() = to;
			presentation.initial_values.insert(std::move(node));
			++rename.count;
		}
		if (auto node = presentation.channel_rules.extract(from); !node.empty())
		{
			node.key() = to;
			presentation.channel_rules.insert(std::move(node));
			++rename.count;
		}
		if (auto node = presentation.channel_limits.extract(from); !node.empty())
		{
			node.key() = to;
			presentation.channel_limits.insert(std::move(node));
			++rename.count;
		}
		json::Value data;
		if (json::parse(presentation.script_data, data))
		{
			bool changed = false;
			for (auto& member : data.members)
				if (member.first == from)
					member.first = to, changed = true, ++rename.count;
			if (changed)
				presentation.script_data = json::dump(data, false);
		}
		return rename.count;
	}
	}
}
