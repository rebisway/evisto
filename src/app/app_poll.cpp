// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Live votes: the server runs while the presentation holds a poll; the phones may answer the poll of the slide being
// presented, and their answers are counted into its widget

#include "app/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "app/fields.h"
#include "imgui_widgets.h"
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
		if (_vote_server.running() && _vote_port != _prefs.vote_port)
			_vote_server.stop();						// the preference changed: started again on the new port
		if (_vote_port != _prefs.vote_port)
			_vote_port = _prefs.vote_port, _vote_failed = false;
		if (!any)
		{
			if (_vote_server.running())
				_vote_server.stop();
			return;
		}
		if (!_vote_server.running() && !_vote_failed)
		{
			std::string error;
			if (_vote_server.start(_prefs.vote_port, error))
				Logger::log("votes: " + _vote_server.address());
			else
			{
				_vote_failed = true;
				Logger::error("votes: " + error);
				status(i18n::fmt(TR("MSG_VOTE_FAILED"), error.c_str()), true);
				return;
			}
		}
		_vote_server.set_texts(TR("VOTE_WAITING"), TR("VOTE_THANKS"), TR("VOTE_CLOSED"));
		_renderer.votes_format = TR("POLL_VOTES");
		if (asked)
			_vote_server.set_poll(asked->id, asked->question, asked->options);
		else
			_vote_server.set_poll("", "", {});
		for (const auto& [id, choice] : _vote_server.take_votes())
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

	void App::poll_properties(model::PollWidget& p)
	{
		const float em = ImGui::GetFontSize();
		label_row("PROP_POLL_QUESTION");
		if (w::input("##poll_question", p.question, TR("PROP_POLL_QUESTION"))) touch();
		label_row("PROP_POLL_OPTIONS");
		std::string lines;
		for (size_t i = 0; i < p.options.size(); i++)
			lines += (i ? "\n" : "") + p.options[i];
		if (multiline_field("##poll_options", lines, ImVec2(-FLT_MIN, em * 5.0f)))
		{
			p.options.clear();
			for (size_t start = 0; start <= lines.size();)
			{
				const size_t end = std::min(lines.find('\n', start), lines.size());
				p.options.push_back(lines.substr(start, end - start));
				start = end + 1;
			}
			p.counts.resize(p.options.size(), 0);
			touch();
		}
		ImGui::SetItemTooltip("%s", TR("PROP_POLL_OPTIONS_TIP"));
		label_row("PROP_POLL_QR");
		if (ImGui::Checkbox("##poll_qr", &p.show_qr)) touch();
		label_row("PROP_POLL_HIDE");
		if (ImGui::Checkbox("##poll_hide", &p.hide_results)) touch();
		ImGui::SetItemTooltip("%s", TR("PROP_POLL_HIDE_TIP"));
		label_row("PROP_COLOR");
		if (color_edit("##poll_color", p.color)) touch();
		label_row("PROP_CLOCK_ACCENT");
		if (color_edit("##poll_accent", p.accent)) touch();
		w::row("");
		ImGui::BeginDisabled(p.total() == 0);
		if (ImGui::Button(TR("BTN_POLL_RESET")))
		{
			std::fill(p.counts.begin(), p.counts.end(), 0);
			_vote_server.reset_poll(p.id);
			touch();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::TextDisabled("%s", _vote_server.running() ? _vote_server.address().c_str() : "");
	}
}
