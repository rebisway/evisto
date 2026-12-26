// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the speaker and audio widgets

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class SpeakerWidget;
	class AudioWidget;
}

namespace ui
{
	class SoundPanel
	{
	public:
		explicit SoundPanel(PanelHost& host) : _host(host) {}
		void speaker(model::SpeakerWidget& speaker);
		void audio(model::AudioWidget& a);

	private:
		PanelHost& _host;
	};
}
