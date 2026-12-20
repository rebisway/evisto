// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Links of the widgets: Alt+click opens a URL, opens a file or runs a command; tooltips of the widgets.
// A file or a command comes from the presentation, which may come from someone else: it is confirmed first, once per opening.

#include "ui/app.h"
#include "ui/export_manager.h"
#include "ui/recording_manager.h"
#include "ui/presentation_player.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "script/pyscript.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "imgui_md.h"
#include <algorithm>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	// A Markdown file opens in the reader of Evisto instead of the program of the system
	static bool is_markdown(const std::string& target)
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
	static bool is_web(const std::string& target)
	{
		std::string start = target.substr(0, 8);
		for (char& c : start)
			c = (char)std::tolower((unsigned char)c);
		for (const char* scheme : { "http://", "https://", "mailto:" })
			if (start.rfind(scheme, 0) == 0)
				return true;
		return false;
	}

	const model::Widget* App::widget_under(const ImVec2& screen, int* slide_out, int* widget_out) const
	{
		const ImVec2 world = _camera.to_world(screen);
		const int slide = _layout.slide_at(world);
		if (slide < 0 || _layout.diameter * slide_camera(slide).scale() < (float)_prefs.slide_click_threshold)
			return nullptr;
		const int widget = _layout.widget_at(_presentation, slide, world);
		if (widget < 0)
			return nullptr;
		if (slide_out)
			*slide_out = slide;
		if (widget_out)
			*widget_out = widget;
		return _presentation.slides[slide].widgets[widget].get();
	}

	// Path of a target, looked for beside the presentation, then in its folder, and the number of its slide (0 = none)
	std::string App::linked_path(const std::string& target, int& slide) const
	{
		std::string name = target;
		slide = 0;
		const size_t mark = name.rfind('#');
		if (mark != std::string::npos && mark + 1 < name.size() && name.find_first_not_of("0123456789", mark + 1) == std::string::npos)
			slide = std::atoi(name.c_str() + mark + 1), name.resize(mark);
		if ((name.size() > 1 && (name[0] == '/' || name[0] == '\\' || name[1] == ':')) || document().empty())
			return name;
		const std::string beside = platform::combine(platform::parent_path(document()), name);
		const std::string inside = platform::combine(_presentation.folder(), name);
		return can_open(beside) || !can_open(inside) ? beside : inside;
	}

	void App::follow(const std::string& target, int chain)
	{
		if (_recording_manager->recording_now || _recording_manager->playback.playing || _export_manager->movie)
			return;											// a recording is the one of a single presentation
		// asked while the slides are drawn: the presentation is replaced at the start of the next frame
		_link_order = Pending::Follow, _link_target = target, _link_chain = chain;
	}

	bool App::chain_on(int dir)
	{
		const std::string& target = dir > 0 ? _presentation.after : _presentation.before;
		if (_editing || target.empty())
			return false;
		follow(target, dir);
		return true;
	}

	void App::follow_now(const std::string& target)
	{
		int slide;
		const std::string path = linked_path(target, slide);
		const Caller here{ document(), _slide, _widget };
		const int chain = _link_chain;
		_link_chain = 0;
		const bool editing = _editing;
		keep_talk_state();
		_following = true;
		const bool ok = open(path);
		_following = false;
		if (!ok)
			return;
		if (!here.path.empty() && chain == 0)
			_callers.push_back(here);					// a chain goes on: its way back is the one of its first presentation
		_editing = editing;
		if (slide == 0 && chain < 0)
			slide = (int)_presentation.slides.size();
		_arrive_slide = std::min(slide, (int)_presentation.slides.size()) - 1, _arrive_widget = -1;
		_following_talk = true;
	}

	void App::come_back()
	{
		if (!_callers.empty() && !_recording_manager->recording_now && !_recording_manager->playback.playing && !_export_manager->movie)
			_link_order = Pending::Back;
	}

	void App::link_order()
	{
		const Pending order = _link_order;
		_link_order = Pending::None;
		if (order != Pending::None)
			request(order, order == Pending::Follow ? _link_target : std::string());
	}

	void App::come_back_now()
	{
		if (_callers.empty())
			return;
		const Caller back = _callers.back();
		const bool editing = _editing;
		keep_talk_state();
		_following = true;
		const bool ok = open(back.path);
		_following = false;
		if (!ok)
			return;
		_callers.pop_back();
		_editing = editing;
		_arrive_slide = std::min(back.slide, (int)_presentation.slides.size() - 1), _arrive_widget = back.widget;
	}

	// The name alone when the file is in the same folder: both can then be moved together
	std::string App::presentation_target(const std::string& file) const
	{
		const std::string folder = document().empty() ? std::string() : platform::parent_path(document());
		return !folder.empty() && platform::parent_path(file) == folder ? platform::file_name(file) : file;
	}

	void App::add_presentation_button()
	{
		const std::string file = ask_presentation();
		if (file.empty())
			return;
		const size_t count = _slide >= 0 && _slide < (int)_presentation.slides.size() ? _presentation.slides[_slide].widgets.size() : 0;
		add_widget(model::WidgetType::Shape);
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].widgets.size() == count)
			return;
		auto& button = static_cast<model::ShapeWidget&>(*selected_widget());
		button.link = model::LinkKind::Presentation;
		button.target = presentation_target(file);
		button.text = platform::file_name(file);
		if (const size_t dot = button.text.rfind('.'); dot != std::string::npos && dot > 0)
			button.text.resize(dot);
		button.radius = button.frame.h * 0.2f;
		button.focusable = false;							// not a step: a click on it opens the other presentation
	}

	void App::add_presentation_thumbnail(std::string file)
	{
		if (file.empty())
			file = ask_presentation();
		if (file.empty())
			return;
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return;
		}
		_next_image = import_thumbnail(file);
		if (_next_image.empty())
		{
			status(TR("MSG_NO_THUMBNAIL"), true);
			return;
		}
		const size_t count = _slide >= 0 && _slide < (int)_presentation.slides.size() ? _presentation.slides[_slide].widgets.size() : 0;
		add_widget(model::WidgetType::Image);
		_next_image.clear();
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].widgets.size() == count)
			return;
		model::Widget& image = *selected_widget();
		image.link = model::LinkKind::Presentation;
		image.target = presentation_target(file);
		image.focusable = false;							// not a step: a click on it opens the other presentation
		static_cast<model::ImageWidget&>(image).thumbnail = true;
	}

	bool App::opens_row(std::string& target)
	{
		bool changed = false;
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("...").x - ImGui::GetStyle().FramePadding.x * 2.0f - ImGui::GetStyle().ItemSpacing.x);
		changed |= w::input("##opens", target, TR("LINK_PRESENTATION_HINT"));
		ImGui::SameLine();
		if (ImGui::Button("...##opens"))
		{
			const std::string file = ask_presentation();
			if (!file.empty())
			{
				target = presentation_target(file);
				changed = true;
			}
		}
		int slide;
		if (!target.empty() && !can_open(linked_path(target, slide)))
			ImGui::TextColored(ImVec4(0.95f, 0.5f, 0.4f, 1.0f), "%s", TR("LINK_PRESENTATION_MISSING"));
		return changed;
	}

	bool App::activate(int slide, int widget)
	{
		if (slide >= 0 && slide < (int)_presentation.slides.size() && widget < 0 && !_presentation.slides[slide].opens.empty())
		{
			follow(_presentation.slides[slide].opens);
			return true;
		}
		if (slide < 0 || slide >= (int)_presentation.slides.size() || widget < 0 || widget >= (int)_presentation.slides[slide].widgets.size())
			return false;
		const model::Widget& w = *_presentation.slides[slide].widgets[widget];
		if (w.link == model::LinkKind::None || w.target.empty())
			return false;
		if (w.link == model::LinkKind::Presentation)
		{
			follow(w.target);								// nothing to confirm: its scripts ask for their own review
			return true;
		}
		if (w.link == model::LinkKind::Action)
		{
			// nothing leaves the presentation: the scripts that allowed to run read it
			pyscript::trigger_action(w.target);
			Logger::log("action: " + w.target);
			return true;
		}
		const bool harmless = w.link == model::LinkKind::Url ? is_web(w.target)
			: w.link == model::LinkKind::File && is_markdown(w.target) && model::Presentation::inside(w.target);
		if (!harmless && !_links_trusted)
		{
			_confirm_slide = slide;
			_confirm_widget = widget;
			_open_confirm = true;
			return true;
		}
		run_link(w);
		return true;
	}

	// Follows a link once it has been confirmed
	void App::run_link(const model::Widget& w)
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
			const std::string path = absolute || _presentation.folder().empty() ? w.target : platform::combine(_presentation.folder(), w.target);
			if (is_markdown(w.target))
			{
				open_document(path);
				return;
			}
			ok = platform::open_with_system(path);
			break;
		}
		case model::LinkKind::Command:
			ok = platform::launch(w.target, _presentation.folder());
			break;
		default:
			return;
		}
		Logger::log(std::string("link ") + model::link_name(w.link) + ": " + w.target + (ok ? "" : " (failed)"));
		if (!ok)
			status(i18n::fmt(TR("MSG_LINK_FAILED"), w.target.c_str()), true);
	}

	void App::links_ui()
	{
		// tooltip of the widget under the mouse; with Alt held, a linked widget shows the hand
		const ImGuiIO& io = ImGui::GetIO();
		if (!io.WantCaptureMouse && _grab == 0 && !_pressed && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
		{
			const model::Widget* w = widget_under(io.MousePos, nullptr, nullptr);
			const int slide = io.KeyAlt ? _layout.slide_at(_camera.to_world(io.MousePos)) : -1;
			if (slide >= 0 && !_presentation.slides[slide].opens.empty() && (!w || w->link == model::LinkKind::None || w->target.empty()))
			{
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				ImGui::SetTooltip("Alt+%s : %s", TR("LINK_CLICK"), _presentation.slides[slide].opens.c_str());
			}
			else if (w)
			{
				const bool linked = w->link != model::LinkKind::None && !w->target.empty();
				if (linked && (io.KeyAlt || (!_editing && (w->link == model::LinkKind::Presentation || (w->link == model::LinkKind::File && is_markdown(w->target))))))
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				if (!w->tooltip.empty() || (linked && io.KeyAlt))
				{
					ImGui::BeginTooltip();
					if (!w->tooltip.empty())
						ImGui::TextUnformatted(w->tooltip.c_str());
					if (linked)
						ImGui::TextDisabled("Alt+%s : %s", TR("LINK_CLICK"), w->target.c_str());
					ImGui::EndTooltip();
				}
			}
		}

		// confirmation of a file or a command
		if (_open_confirm)
		{
			_open_confirm = false;
			ImGui::OpenPopup("###link_confirm");
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		const std::string title = std::string(TR("LINK_CONFIRM_TITLE")) + "###link_confirm";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
			return;
		const bool valid = _confirm_slide >= 0 && _confirm_slide < (int)_presentation.slides.size()
			&& _confirm_widget >= 0 && _confirm_widget < (int)_presentation.slides[_confirm_slide].widgets.size();
		if (!valid)
		{
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return;
		}
		const model::Widget& w = *_presentation.slides[_confirm_slide].widgets[_confirm_widget];
		ImGui::TextUnformatted(TR(w.link == model::LinkKind::Command ? "LINK_CONFIRM_COMMAND" : "LINK_CONFIRM_FILE"));
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
		ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "%s", w.target.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Checkbox(TR("LINK_TRUST"), &_trust_choice);
		ImGui::Spacing();
		if (ImGui::Button(TR("BTN_RUN")) || ImGui::IsKeyPressed(ImGuiKey_Enter))
		{
			_links_trusted = _trust_choice;
			run_link(w);
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}

namespace ui
{
	// The file of the language in use when it exists: guide.md is read as guide.fr.md in French
	static std::string localized(const std::string& path)
	{
		const std::string code = i18n::current();
		if (code.size() < 2 || path.size() < 4)
			return path;
		const std::string local = path.substr(0, path.size() - 3) + "." + code.substr(0, 2) + ".md";
		return platform::exists(local) ? local : path;
	}

	void App::open_document(const std::string& path)
	{
		const std::string file = localized(path);
		std::string text;
		if (!platform::read_text(file, text))
		{
			status(i18n::fmt(TR("MSG_LINK_FAILED"), path.c_str()), true);
			return;
		}
		if (!_doc)
			_doc = ImGuiMd::CreateDocument();
		_doc_widget = false;
		_doc_path = file;
		_doc_text = text;
		ImGuiMd::SetText(_doc, _doc_text.data(), _doc_text.data() + _doc_text.size());
		_doc_open = true;
		_doc_focus = true;
		Logger::log("document: " + file);
	}

	// The editor follows the selected text widget, like the script editor.
	void App::open_markdown_editor()
	{
		if (!_doc)
			_doc = ImGuiMd::CreateDocument();
		_doc_widget = _doc_open = _doc_focus = true;
		_in_place = false;
	}

	void App::document_window()
	{
		if (!_doc_open || !_doc)
			return;
		model::TextWidget* text = nullptr;
		if (_doc_widget)
		{
			model::Widget* widget = selected_widget();
			if (!_editing || _presenting || !widget || widget->type() != model::WidgetType::Text || selection().size() != 1)
			{
				_doc_open = false;
				return;
			}
			text = static_cast<model::TextWidget*>(widget);
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(std::min(vp->Size.x * 0.8f, ImGui::GetFontSize() * 60.0f), vp->Size.y * 0.85f), ImGuiCond_Appearing);
		zoom_begin(_doc_zoom);
		const bool focus = _doc_focus;
		if (_doc_focus)
		{
			ImGui::SetNextWindowFocus();
			_doc_focus = false;
		}
		const std::string title = (text ? std::string(TR("MENU_MARKDOWN_EDITOR")) : platform::file_name(_doc_path)) + "###document";
		if (!ImGui::Begin(title.c_str(), &_doc_open, ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::End();
			return;
		}
		zoom_button(_doc_zoom);
		if (text)
		{
			// Edit the source and update the preview in the same frame.
			_doc_field.view.read_only = is_locked(_slide, _widget);
			if (focus)
				ImGui::SetNextWindowFocus();
			if (_doc_field.edit("##source", text->markdown, ImVec2(ImGui::GetContentRegionAvail().x * 0.5f, 0), &_checker, true))
				touch();
			if (_doc_text != text->markdown)
			{
				_doc_text = text->markdown;
				ImGuiMd::SetText(_doc, _doc_text.data(), _doc_text.data() + _doc_text.size());
			}
			ImGui::SameLine();
		}
		ImGui::BeginChild("##document_text", ImVec2(0, 0), ImGuiChildFlags_None);

		// laid out in its own units at the size of the interface, so the fonts of the slides serve here at any size
		struct Context { App* app; std::string folder; bool widget; } context{ this, platform::parent_path(_doc_path), text != nullptr };
		ImGuiMdConfig config;
		config.Fonts.Regular = _window.font("text");
		config.Fonts.Bold = _font_cache.variant("", view::FontCache::Style::Bold, _presentation);
		config.Fonts.Italic = _font_cache.variant("", view::FontCache::Style::Italic, _presentation);
		config.Fonts.BoldItalic = _font_cache.variant("", view::FontCache::Style::BoldItalic, _presentation);
		config.Fonts.Code = _window.font("mono");
		config.UserData = &context;
		config.ShowTooltips = false;
		config.ImageCallback = [](const char* url, ImVec2* size, void* user) -> ImTextureID
		{
			Context& c = *(Context*)user;
			if (std::strstr(url, "://"))
				return 0;
			if (c.widget && c.app->_presentation.folder().empty())
				return 0;
			const view::Texture& tex = c.app->_textures.get(c.widget ? c.app->_presentation.path_of(url) : platform::combine(c.folder, url));
			if (!tex.valid())
				return 0;
			*size = ImVec2((float)tex.width, (float)tex.height);
			return (ImTextureID)tex.id;
		};
		ImGuiMdCanvas canvas;
		canvas.DrawList = ImGui::GetWindowDrawList();
		canvas.Origin = ImGui::GetCursorScreenPos();
		canvas.Width = std::max(ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize, 50.0f);
		canvas.FontSize = ImGui::GetFontSize() * 1.15f;
		const float height = ImGuiMd::RenderCanvas(_doc, config, canvas);
		ImGui::Dummy(ImVec2(canvas.Width, height + canvas.FontSize));
		ImGui::EndChild();
		ImGui::End();
	}
}
