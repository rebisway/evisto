// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Controls of the talk

#pragma once
#include "model/widget.h"

namespace model
{
	// A control of a panel that the audience or the speaker works with the mouse during the talk: it writes its value
	// in a channel, a name of ui.data that the instruments, the texts and the scripts read
	class ControlWidget : public Widget
	{
	public:
		// Switch: 0 or 1 at each click. Button: 1 while it is held (or at each click when `latch`). Slider and Knob: a
		// number between min and max. Selector: the index of the position chosen among `options`. Stepper: a number changed by
		// its - and + buttons. Radio: a row of buttons, the index of the one pressed. Stop: an emergency stop, 1 once struck,
		// until a click releases it. Lever: a toggle switch, 0 or 1
		// Joystick: a stick dragged over a square, its across position in `channel` and its upward one in `channel_y`, both
		// between min and max; let go, it springs back to the middle
		// Keypad: figures typed on its keys, written when OK is pressed (C clears them)
		// Piano: the keys of the notes min to max (MIDI numbers, 60 = middle C); the note held is written, 0 when none
		// Mixer: a fader per channel named in `options`, then a master fader writing `channel`, all between min and max
		// Range: a slider with two grips, the low end in `channel` and the high one in `channel_y`
		enum class Kind { Switch, Button, Slider, Knob, Selector, Stepper, Radio, Stop, Lever, Joystick, Keypad, Piano, Mixer, Range };
		WidgetType type() const override { return WidgetType::Control; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ControlWidget>(*this); }

		Kind kind = Kind::Switch;
		std::string channel;						// name of the value written
		std::string channel_y;						// Joystick: the upward value; Range: the high end
		std::string midi_in_bus, midi_out_bus, audio_out;
		std::vector<std::string> audio_inputs; // mixer inputs, one per strip
		mutable std::vector<int> pressed_notes; // piano runtime, local and monitored notes
		double value = 0.0;							// the value before the first use
		double min = 0.0, max = 100.0;
		double high = 80.0;							// Range: the high end before the first use
		bool log = false;							// Slider, Knob, Range: logarithmic travel, when min is above 0
		double step = 0.0;							// 0 = continuous
		bool latch = false;							// Button: stays pressed until the next click
		std::string label, unit;
		std::string style;							// Radio: "" keys side by side, "combo" a drop-down list, "window" a button
													// which opens a selection window
		std::string icon;							// Button: drawn flat, with this icon (see view/control_icons.h)
		int decimals = 0;
		std::vector<std::string> options;			// Selector: the names of the positions; Mixer: the channels of its strips
		uint32_t color = 0xEBEBF0FFu;				// texts, marks
		uint32_t accent = 0x5AA0FFFFu;				// on, grip, pointer
		uint32_t background = 0x1C2230FFu;			// alpha 0 = none

		// A value brought into the range of the control and onto its step
		double clamp(double v) const;
		// The value at a place of the travel, 0 to 1, and the place of a value
		double at(double place) const;
		double place(double value) const;
		bool logarithmic() const { return log && min > 0.0 && max > min; }
		// Number of positions of a selector, at least 2
		int positions() const { return std::max((int)options.size(), 2); }

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
