// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the clock, QR code, source code and drawing widgets

#pragma once
#include "editor/panels/panel_host.h"
#include "editor/prose_field.h"

namespace model
{
	class CodeWidget;
	class DrawingWidget;
	class QrWidget;
	class GenerativeWidget;
	class ClockWidget;
}

namespace ui
{
	class BasicPanel
	{
	public:
		BasicPanel(PanelHost& host, ProseField& code) : _host(host), _code(code) {}
		void clock(model::ClockWidget& c);
		void generative(model::GenerativeWidget& g);
		void qr(model::QrWidget& q);
		void code(model::CodeWidget& c);
		bool drawing(model::DrawingWidget& d);		// true: it is to be split, which removes it

	private:
		PanelHost& _host;
		ProseField& _code;
	};
}
