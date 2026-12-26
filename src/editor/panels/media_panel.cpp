// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/media_panel.h"
#include "editor/panels/rows.h"
#include "devices/media/player.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/media.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

namespace w = imgui_widgets;

namespace ui
{
	void MediaPanel::draw(model::MediaWidget& m)
	{
		label_row("PROP_FILE");
		if (path_button("media", m.file))
		{
			const std::string file = _host.import_media();
			if (!file.empty())
				m.file = file, _host.touch();
		}
		label_row("PROP_AUTOPLAY");
		if (ImGui::Checkbox("##autoplay", &m.autoplay))
			_host.touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_AUTOPLAY_TIP"));
		label_row("PROP_LOOP");
		if (ImGui::Checkbox("##loop", &m.loop))
			_host.touch();
		label_row("PROP_VOLUME");
		float volume = m.volume * 100.0f;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::SliderFloat("##volume", &volume, 0.0f, 100.0f, "%.0f %%"))
			m.volume = volume / 100.0f, _host.touch();

		// playback, to try it in creation mode
		label_row("PROP_PLAYBACK");
		media::Player* p = _host.media_player(m, true);
		if (!p)
		{
			const std::string error = _host.media_error(m);
			ImGui::TextColored(ImVec4(0.95f, 0.42f, 0.38f, 1.0f), "%s", error.empty() ? "-" : error.c_str());
			return;
		}
		if (ImGui::Button(p->playing() ? TR("BTN_MEDIA_PAUSE") : TR("BTN_MEDIA_PLAY")))
			p->playing() ? p->pause() : p->play();
		ImGui::SameLine();
		const double d = p->duration();
		float t = (float)p->time();
		char label[48];
		std::snprintf(label, sizeof(label), "%d:%02d / %d:%02d", (int)t / 60, (int)t % 60, (int)d / 60, (int)d % 60);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::SliderFloat("##position", &t, 0.0f, (float)std::max(d, 0.01), label))
			p->seek(t);
		if (!p->error().empty())
			ImGui::TextColored(ImVec4(0.95f, 0.42f, 0.38f, 1.0f), "%s", p->error().c_str());
	}
}
