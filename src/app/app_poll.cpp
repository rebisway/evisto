// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Live votes: the server runs while the presentation holds a poll; the phones may answer the poll of the slide being
// presented, and their answers are counted into its widget

#include "app/app.h"
#include "devices/net/vote_server.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "app/fields.h"
#include "imgui_widgets.h"
#include "model/widgets/form.h"
#include <algorithm>
#include <cfloat>
#include <random>

namespace w = imgui_widgets;

namespace ui
{
	std::string App::new_poll_id()
	{
		static std::mt19937_64 random{ std::random_device{}() };
		static const char digits[] = "abcdefghijklmnopqrstuvwxyz0123456789";
		std::string id;
		for (int i = 0; i < 10; i++)
			id += digits[random() % 36];
		return id;
	}

	void App::vote_update()
	{
		// the polls of the presentation, and the one of the current step of the talk
		bool any = false;
		model::PollWidget* asked = nullptr;
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
			for (auto& w : _presentation.slides[i].widgets)
				if (w->type() == model::WidgetType::Poll && w->active)
				{
					auto& p = static_cast<model::PollWidget&>(*w);
					if (p.id.empty())
						p.id = new_poll_id(), mark_used();
					any = true;
					if (_presenting && i == _slide && !asked && !w->hidden)
						asked = &p;
				}
		if (_vote_server->running() && _vote_port != _prefs.vote_port)
			_vote_server->stop();						// the preference changed: started again on the new port
		if (_vote_port != _prefs.vote_port)
			_vote_port = _prefs.vote_port, _vote_failed = false;
		if (!any)
		{
			if (_vote_server->running())
				_vote_server->stop();
			return;
		}
		if (!_vote_server->running() && !_vote_failed)
		{
			std::string error;
			if (_vote_server->start(_prefs.vote_port, error))
				Logger::log("votes: " + _vote_server->address());
			else
			{
				_vote_failed = true;
				Logger::error("votes: " + error);
				status(i18n::fmt(TR("MSG_VOTE_FAILED"), error.c_str()), true);
				return;
			}
		}
		_vote_server->set_texts(TR("VOTE_WAITING"), TR("VOTE_THANKS"), TR("VOTE_CLOSED"));
		_renderer->votes_format = TR("POLL_VOTES");
		if (asked)
			_vote_server->set_poll(asked->id, asked->question, asked->options);
		else
			_vote_server->set_poll("", "", {});
		for (const auto& [id, choice] : _vote_server->take_votes())
			for (auto& s : _presentation.slides)
				for (auto& w : s.widgets)
					if (w->type() == model::WidgetType::Poll && w->active && static_cast<model::PollWidget&>(*w).id == id)
					{
						auto& p = static_cast<model::PollWidget&>(*w);
						p.counts.resize(p.options.size(), 0);
						if (choice >= 0 && choice < (int)p.counts.size())
							p.counts[choice]++, mark_used();
					}
	}
}
