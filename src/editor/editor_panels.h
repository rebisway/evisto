// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The panels of the properties, together: only the sources which show them include this file

#pragma once
#include "editor/panels/basic_panel.h"
#include "editor/panels/camera_panel.h"
#include "editor/panels/connection_panel.h"
#include "editor/panels/content_panel.h"
#include "editor/panels/data_panel.h"
#include "editor/panels/form_panel.h"
#include "editor/panels/gear_panel.h"
#include "editor/panels/instrument_panel.h"
#include "editor/panels/logic_panel.h"
#include "editor/panels/media_panel.h"
#include "editor/panels/physics_panel.h"
#include "editor/panels/poll_panel.h"
#include "editor/panels/project_panel.h"
#include "editor/panels/slide_panel.h"
#include "editor/panels/sound_panel.h"
#include "editor/panels/content_host.h"
#include <string>
#include <vector>

namespace ui
{
	class SlideHost;

	struct EditorPanels
	{
		EditorPanels(ContentHost& host, SlideHost& slides, ConnectionManager& connections, net::VoteServer& votes, Preferences& prefs,
			analysis::Checker& checker, ProseField& markdown_field, ProseField& code_field, std::vector<std::string>& cameras, bool& camera_preview)
			: basic(host, code_field), camera(host, cameras, camera_preview), connection(host, connections, prefs),
			  content(host, markdown_field, code_field, checker), data(host), form(host), gear(host), instrument(host), logic(host),
			  media(host), physics(host), poll(host, votes), project(host), slide(host, slides, prefs, checker), sound(host) {}

		BasicPanel basic;
		CameraPanel camera;
		ConnectionPanel connection;
		ContentPanel content;
		DataPanel data;
		FormPanel form;
		GearPanel gear;
		InstrumentPanel instrument;
		LogicPanel logic;
		MediaPanel media;
		PhysicsPanel physics;
		PollPanel poll;
		ProjectPanel project;
		SlidePanel slide;
		SoundPanel sound;
	};
}
