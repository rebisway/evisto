// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets which make or process sound: speakers, audio instruments and pedals, audio mixers

#pragma once
#include "core/widgets/source.h"
#include "core/widgets/initial.h"

namespace core
{
	// Null when the sound of the widget is not to be driven (no equipment given)
	std::unique_ptr<Widget> create_speaker(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_audio(const json::Value& widget, const Source& source);
	// A mixer of controls which has an audio output
	std::unique_ptr<Widget> create_mixer(const json::Value& widget, const Source& source, InitialValues values);
}
