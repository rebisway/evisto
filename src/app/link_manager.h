// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "model/presentation.h"
#include "editor/prose_field.h"
#include "app/window_zoom.h"
#include "imgui_md.h"
#include <functional>
#include <vector>

namespace ui
{
	// Linked presentations, return stack and external link confirmation.
	class LinkManager
	{
	public:
		struct Caller { std::string path; int slide, widget; };
		std::vector<Caller> callers;				// the last one is the one to come back to
		bool following_talk = false;				// its opening is to be played
		bool following = false;					// the presentation being opened is the next of the chain, or the previous one
		int arrive_slide = -1, arrive_widget = -1;	// shown at once when the presentation opens
		int then_slide = -1, then_widget = -1;		// reached by a flight once the opening is played
		int link_chain = 0;
		enum class Order { None, Follow, Back };
		Order link_order = Order::None;
		std::string link_target;
		bool links_trusted = false;				// files and commands of this presentation run without asking, until another is opened
		bool trust_choice = false;					// check box of the confirmation
		bool open_confirm = false;
		ImGuiMdDocument* doc = nullptr;			// the document in the reader
		std::string doc_path, doc_text;
		// doc_text cut at its display formulas; a part without a formula has its own document
		struct DocPart
		{
			std::string formula;
			ImGuiMdDocument* doc = nullptr;
		};
		std::vector<DocPart> doc_parts;
		std::string doc_parts_text;					// the text which doc_parts was made of
		const std::vector<DocPart>& split_document();
		bool doc_open = false, doc_focus = false, doc_widget = false;
		ProseField doc_field;
		WindowZoom doc_zoom;
		int confirm_slide = -1, confirm_widget = -1;					// widget awaiting confirmation
		~LinkManager();
		using KeepState = std::function<void()>;
		using Open = std::function<bool(const std::string&)>;
		using OpenMarkdown = std::function<void(const std::string&)>;
		static bool is_markdown(const std::string& target);
		static bool is_web(const std::string& target);
		static std::string linked_path(const std::string& target, int& slide, const std::string& document, const std::string& folder);
		static std::string presentation_target(const std::string& file, const std::string& document);
		void queue_follow(const std::string& target, int chain);
		bool follow_now(const std::string& target, const std::string& document, const model::Presentation& presentation, int current_slide, int current_widget, const KeepState& keep_state, const Open& open);
		bool come_back_now(const model::Presentation& presentation, const KeepState& keep_state, const Open& open);
		bool confirm(const model::Widget& widget, int slide, int index);
		static bool run_link(const model::Widget& widget, const std::string& folder, const OpenMarkdown& open_document);
	};
}
