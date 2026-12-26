// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Form, QR code and poll

#pragma once
#include "model/widget.h"

namespace model
{
	// A form made of fields placed with the mouse, without Python: each field reads and writes a name of ui.data, so its value
	// is read by the {{names}} of the texts, by the conditions and by the scripts
	class FormWidget : public Widget
	{
	public:
		struct Field
		{
			enum class Kind { Text, Number, Choice, Check, Slider, Button, Copy };	// Copy: a button that puts the answers in the clipboard
			static constexpr int kinds = 7;
			static const char* kind_name(Kind k);
			Kind kind = Kind::Text;
			std::string name;						// key in ui.data
			std::string label;						// shown beside the field; the name when empty
			std::vector<std::string> options;		// Choice: the values on offer
			double min = 0.0, max = 100.0, step = 1.0;	// Number and Slider
			double value = 0.0;						// first value of a Number, a Slider (and a Check: 0 or 1)
			std::string text;						// first value of a Text and a Choice
			// A button adds 1 to its name each time it is pressed
			json::Value initial() const;
		};
		WidgetType type() const override { return WidgetType::Form; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<FormWidget>(*this); }

		std::vector<Field> fields;
		float size = 28.0f;							// of the text, slide units

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A QR code, drawn as a square in the middle of the frame. The {{names}} of its text are replaced first
	class QrWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Qr; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<QrWidget>(*this); }

		std::string text;							// an address most of the time
		int level = 1;								// see qr::Level: part of the code that can be hidden
		uint32_t color = 0x000000FF;
		uint32_t background = 0xFFFFFFFF;			// with the quiet margin that the readers need; alpha 0 = none

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// The live picture of a camera (see media/camera.h), which fills its frame. The picture is never saved
	// A question the audience answers from their phones during the talk (net::VoteServer): the answers as bars, and the QR
	// code of the page of the vote
	class PollWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Poll; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<PollWidget>(*this); }

		std::string question;
		std::vector<std::string> options;
		std::vector<int> counts;					// answers received for each option, saved with the presentation
		bool show_qr = true;						// the code of the page beside the bars
		bool hide_results = false;					// only the number of answers until the slide is left
		uint32_t color = 0xFFFFFFFF;				// of the texts
		uint32_t accent = 0x5AA0FFFF;				// of the bars
		std::string id;								// given once: the phones know the question by it

		int total() const { int n = 0; for (int c : counts) n += c; return n; }

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
