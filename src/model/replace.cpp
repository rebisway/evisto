// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/replace.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/form.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/connection.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cctype>

namespace model
{
	std::vector<TextMatch> replace_text(Presentation& presentation, const std::string& find, const std::string* with, bool match_case)
	{
		std::vector<TextMatch> matches;
		if (find.empty())
			return matches;
		int slide = 0, widget = -1;
		auto same = [match_case](char a, char b) { return match_case ? a == b : std::tolower((unsigned char)a) == std::tolower((unsigned char)b); };
		auto visit = [&](std::string& text) {
			auto next = [&](size_t from) {
				for (;;)
				{
					const auto found = std::search(text.begin() + from, text.end(), find.begin(), find.end(), same);
					if (found == text.end())
						return std::string::npos;
					const size_t at = (size_t)(found - text.begin());
					// {{name}} is a channel: only its renaming changes it
					const size_t open = text.rfind("{{", at), close = open == std::string::npos ? open : text.find("}}", open + 2);
					if (close == std::string::npos || at >= close + 2)
						return at;
					from = close + 2;
				}
			};
			size_t at = next(0);
			if (at == std::string::npos)
				return;
			const size_t first = text.rfind('\n', at) + 1;		// npos + 1 = 0
			TextMatch match{ slide, widget, text.substr(first, text.find('\n', at) - first), 0 };
			while (at != std::string::npos)
			{
				++match.count;
				if (with)
					text.replace(at, find.size(), *with);
				at = next(at + (with ? with->size() : find.size()));
			}
			matches.push_back(std::move(match));
		};

		for (slide = 0; slide < (int)presentation.slides.size(); slide++)
		{
			Slide& s = presentation.slides[slide];
			widget = -1;
			visit(s.title), visit(s.notes);
			for (widget = 0; widget < (int)s.widgets.size(); widget++)
			{
				Widget& w = *s.widgets[widget];
				visit(w.tooltip);
				switch (w.type())
				{
				case WidgetType::Text: visit(static_cast<TextWidget&>(w).markdown); break;
				case WidgetType::Code: visit(static_cast<CodeWidget&>(w).code); break;
				case WidgetType::Shape: visit(static_cast<ShapeWidget&>(w).text); break;
				case WidgetType::Script: visit(static_cast<ScriptWidget&>(w).code); break;
				case WidgetType::Qr: visit(static_cast<QrWidget&>(w).text); break;
				case WidgetType::Instrument: visit(static_cast<InstrumentWidget&>(w).label); break;
				case WidgetType::Block: visit(static_cast<BlockWidget&>(w).label); break;
				case WidgetType::Connection: visit(static_cast<ConnectionWidget&>(w).label); break;
				case WidgetType::Control:
				{
					auto& control = static_cast<ControlWidget&>(w);
					visit(control.label);
					// those of a mixer are channels
					if (control.kind == ControlWidget::Kind::Selector)
						for (auto& option : control.options)
							visit(option);
					break;
				}
				case WidgetType::Form:
					for (auto& field : static_cast<FormWidget&>(w).fields)
					{
						visit(field.label), visit(field.text);
						for (auto& option : field.options)
							visit(option);
					}
					break;
				case WidgetType::Poll:
				{
					auto& poll = static_cast<PollWidget&>(w);
					visit(poll.question);
					for (auto& option : poll.options)
						visit(option);
					break;
				}
				case WidgetType::Data:
				{
					auto& data = static_cast<DataWidget&>(w);
					visit(data.title), visit(data.x_title), visit(data.y_title);
					break;
				}
				default:
					break;
				}
			}
		}
		return matches;
	}
}
