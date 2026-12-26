// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Clock and camera

#pragma once
#include "model/widget.h"

namespace model
{
	// The time of the day, on a dial or in figures, or a countdown or a stopwatch, which start when the talk reaches the
	// slide and start again each time it comes back
	class ClockWidget : public Widget
	{
	public:
		enum class Kind { Analog, Digital, Countdown, Stopwatch, FrameRate };
		WidgetType type() const override { return WidgetType::Clock; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ClockWidget>(*this); }

		Kind kind = Kind::Digital;
		std::string channel;						// FrameRate: written with the frames per second, empty: none
		float seconds = 300.0f;						// countdown: its duration
		bool show_seconds = true;
		uint32_t color = 0xFFFFFFFFu;				// figures, dial and hands
		uint32_t accent = 0xE8A33DFFu;				// hand of the seconds, ring of the countdown, the end of the countdown
		uint32_t background = 0;					// 0xRRGGBBAA; alpha 0 = transparent
		double started = -1.0;						// not saved: when the talk reached the slide; < 0 = not running
		float elapsed = 0.0f;						// not saved: seconds since then

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	class CameraWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Camera; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<CameraWidget>(*this); }

		std::string device;							// name of the camera; empty = the one of the preferences
		std::string slide;							// title of a slide shown in place of a camera; empty = a camera
		bool mirror = true;
		bool circle = false;						// a disc in the middle of the frame, else the whole frame
		float radius = 24.0f;						// rounded corners, slide units
		float zoom = 1.0f;							// 1 = the whole picture, cropped to the proportions of the frame
		float border = 0.0f;						// width, slide units
		uint32_t border_color = 0xFFFFFFFF;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
