// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Video and sound file

#pragma once
#include "model/widget.h"

namespace model
{
	// A video or a sound (see media/player.h); during the talk it plays while it is the active step
	class MediaWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Media; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<MediaWidget>(*this); }

		std::string file;							// relative to the folder of the presentation
		bool autoplay = true;						// plays when it becomes the active step, pauses when the talk moves on
		bool loop = false;
		float volume = 1.0f;						// 0..1

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
