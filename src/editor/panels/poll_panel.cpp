// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/poll_panel.h"
#include "editor/panels/rows.h"
#include "devices/net/vote_server.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/form.h"
#include <algorithm>
#include <cfloat>

namespace w = imgui_widgets;

namespace ui
{
	void PollPanel::draw(model::PollWidget& p)
	{
		const float em = ImGui::GetFontSize();
		label_row("PROP_POLL_QUESTION");
		if (w::input("##poll_question", p.question, TR("PROP_POLL_QUESTION"))) _host.touch();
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
			_host.touch();
		}
		ImGui::SetItemTooltip("%s", TR("PROP_POLL_OPTIONS_TIP"));
		label_row("PROP_POLL_QR");
		if (ImGui::Checkbox("##poll_qr", &p.show_qr)) _host.touch();
		label_row("PROP_POLL_HIDE");
		if (ImGui::Checkbox("##poll_hide", &p.hide_results)) _host.touch();
		ImGui::SetItemTooltip("%s", TR("PROP_POLL_HIDE_TIP"));
		label_row("PROP_COLOR");
		if (color_edit("##poll_color", p.color)) _host.touch();
		label_row("PROP_CLOCK_ACCENT");
		if (color_edit("##poll_accent", p.accent)) _host.touch();
		w::row("");
		ImGui::BeginDisabled(p.total() == 0);
		if (ImGui::Button(TR("BTN_POLL_RESET")))
		{
			std::fill(p.counts.begin(), p.counts.end(), 0);
			_votes.reset_poll(p.id);
			_host.touch();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::TextDisabled("%s", _votes.running() ? _votes.address().c_str() : "");
	}
}
