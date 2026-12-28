// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/link_manager.h"
#include "view/equation.h"
#include "app/document_manager.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace platform = imgui_app::platform;

namespace ui
{
	// A Markdown file opens in the reader of Evisto instead of the program of the system
	bool LinkManager::is_markdown(const std::string& target)
	{
		const size_t dot = target.rfind('.');
		if (dot == std::string::npos)
			return false;
		std::string ext = target.substr(dot);
		for (char& c : ext)
			c = (char)std::tolower((unsigned char)c);
		return ext == ".md";
	}

	// What opens without a question: a page or an address, in the program of the system. A "URL" without one of these schemes
	// may be the path of a program
	bool LinkManager::is_web(const std::string& target)
	{
		std::string start = target.substr(0, 8);
		for (char& c : start)
			c = (char)std::tolower((unsigned char)c);
		for (const char* scheme : { "http://", "https://", "mailto:" })
			if (start.rfind(scheme, 0) == 0)
				return true;
		return false;
	}

	std::string LinkManager::linked_path(const std::string& target, int& slide, const std::string& document, const std::string& folder)
	{
		std::string name = target;
		slide = 0;
		const size_t mark = name.rfind('#');
		if (mark != std::string::npos && mark + 1 < name.size() && name.find_first_not_of("0123456789", mark + 1) == std::string::npos)
			slide = std::atoi(name.c_str() + mark + 1), name.resize(mark);
		if ((name.size() > 1 && (name[0] == '/' || name[0] == '\\' || name[1] == ':')) || document.empty())
			return name;
		const std::string beside = platform::combine(platform::parent_path(document), name);
		const std::string inside = platform::combine(folder, name);
		return DocumentManager::can_open(beside) || !DocumentManager::can_open(inside) ? beside : inside;
	}

	std::string LinkManager::presentation_target(const std::string& file, const std::string& document)
	{
		const std::string folder = document.empty() ? std::string() : platform::parent_path(document);
		return !folder.empty() && platform::parent_path(file) == folder ? platform::file_name(file) : file;
	}

	bool LinkManager::follow_now(const std::string& target, const std::string& document, const model::Presentation& presentation,
		int current_slide, int current_widget, const KeepState& keep_state, const Open& open)
	{
		int slide;
		const std::string path = linked_path(target, slide, document, presentation.folder());
		const Caller here{ document, current_slide, current_widget };
		const int chain = link_chain;
		link_chain = 0;
		keep_state();
		following = true;
		const bool ok = open(path);
		following = false;
		if (!ok)
			return false;
		if (!here.path.empty() && chain == 0)
			callers.push_back(here);					// a chain goes on: its way back is the one of its first presentation
		if (slide == 0 && chain < 0)
			slide = (int)presentation.slides.size();
		arrive_slide = std::min(slide, (int)presentation.slides.size()) - 1, arrive_widget = -1;
		following_talk = true;
		return true;
	}

	bool LinkManager::come_back_now(const model::Presentation& presentation, const KeepState& keep_state, const Open& open)
	{
		if (callers.empty())
			return false;
		const Caller back = callers.back();
		keep_state();
		following = true;
		const bool ok = open(back.path);
		following = false;
		if (!ok)
			return false;
		callers.pop_back();
		arrive_slide = std::min(back.slide, (int)presentation.slides.size() - 1), arrive_widget = back.widget;
		return true;
	}

	bool LinkManager::run_link(const model::Widget& w, const std::string& folder, const OpenMarkdown& open_document)
	{
		bool ok = false;
		switch (w.link)
		{
		case model::LinkKind::Url:
			ok = platform::open_with_system(w.target);
			break;
		case model::LinkKind::File:
		{
			const bool absolute = w.target.size() > 1 && (w.target[0] == '/' || w.target[0] == '\\' || w.target[1] == ':');
			const std::string path = absolute || folder.empty() ? w.target : platform::combine(folder, w.target);
			if (is_markdown(w.target))
			{
				open_document(path);
				return true;
			}
			ok = platform::open_with_system(path);
			break;
		}
		case model::LinkKind::Command:
			ok = platform::launch(w.target, folder);
			break;
		default:
			return true;
		}
		Logger::log(std::string("link ") + model::link_name(w.link) + ": " + w.target + (ok ? "" : " (failed)"));
		return ok;
	}

	LinkManager::~LinkManager()
	{
		if (doc)
			ImGuiMd::DestroyDocument(doc);
		for (const DocPart& part : doc_parts)
			if (part.doc)
				ImGuiMd::DestroyDocument(part.doc);
	}

	const std::vector<LinkManager::DocPart>& LinkManager::split_document()
	{
		if (doc_parts_text == doc_text)
			return doc_parts;
		for (const DocPart& part : doc_parts)
			if (part.doc)
				ImGuiMd::DestroyDocument(part.doc);
		doc_parts.clear();
		doc_parts_text = doc_text;
		for (const view::TextPart& piece : view::split_formulas(doc_text))
		{
			DocPart part;
			if (piece.formula)
				part.formula = piece.text;
			else
			{
				part.doc = ImGuiMd::CreateDocument();
				ImGuiMd::SetText(part.doc, piece.text.data(), piece.text.data() + piece.text.size());
			}
			doc_parts.push_back(part);
		}
		return doc_parts;
	}

	void LinkManager::queue_follow(const std::string& target, int chain)
	{
		link_order = Order::Follow, link_target = target, link_chain = chain;
	}

	bool LinkManager::confirm(const model::Widget& w, int slide, int index)
	{
		const bool harmless = w.link == model::LinkKind::Url ? is_web(w.target)
			: w.link == model::LinkKind::File && is_markdown(w.target) && model::Presentation::inside(w.target);
		if (!harmless && !links_trusted)
		{
			confirm_slide = slide;
			confirm_widget = index;
			open_confirm = true;
			return true;
		}
		return false;
	}
}
