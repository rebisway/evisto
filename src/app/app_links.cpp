// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Links of the widgets: Alt+click opens a URL, opens a file or runs a command; tooltips of the widgets.
// A file or a command comes from the presentation, which may come from someone else: it is confirmed first, once per opening.

#include "app/app.h"
#include "editor/canvas_editor.h"
#include "editor/inline_editor.h"
#include "analysis/checker.h"
#include "model/recording.h"
#include "settings/preferences.h"
#include "app/link_manager.h"
#include "app/camera_controller.h"
#include "app/export_manager.h"
#include "app/recording_manager.h"
#include "app/presentation_player.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "view/equation.h"
#include "script/pyscript.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "imgui_md.h"
#include "model/widgets/content.h"
#include <algorithm>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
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
	std::string App::linked_path(const std::string& target, int& slide) const { return LinkManager::linked_path(target, slide, document(), _presentation.folder()); }

	void App::follow(const std::string& target, int chain)
	{
		if (_recording_manager->recording_now || _recording_manager->playback.playing || _export_manager->movie)
			return;											// a recording is the one of a single presentation
		// asked while the slides are drawn: the presentation is replaced at the start of the next frame
		_link_manager->queue_follow(target, chain);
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
		const bool editing = _editing;
		if (_link_manager->follow_now(target, document(), _presentation, _slide, _widget,
			[this] { keep_talk_state(); }, [this](const std::string& path) { return open(path); }))
			_editing = editing;
	}

	void App::come_back()
	{
		if (!_link_manager->callers.empty() && !_recording_manager->recording_now && !_recording_manager->playback.playing && !_export_manager->movie)
			_link_manager->link_order = LinkManager::Order::Back;
	}

	void App::link_order()
	{
		const LinkManager::Order order = _link_manager->link_order;
		_link_manager->link_order = LinkManager::Order::None;
		if (order == LinkManager::Order::Follow)
			request(Pending::Follow, _link_manager->link_target);
		else if (order == LinkManager::Order::Back)
			request(Pending::Back);
	}

	void App::come_back_now()
	{
		const bool editing = _editing;
		if (_link_manager->come_back_now(_presentation,
			[this] { keep_talk_state(); }, [this](const std::string& path) { return open(path); }))
			_editing = editing;
	}

	// The name alone when the file is in the same folder: both can then be moved together
	std::string App::presentation_target(const std::string& file) const { return LinkManager::presentation_target(file, document()); }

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
		if (!w.active || w.link == model::LinkKind::None || w.target.empty())
			return false;
		if (w.link == model::LinkKind::Presentation)
		{
			follow(w.target);								// nothing to confirm: its scripts ask for their own review
			return true;
		}
		if (w.link == model::LinkKind::Action && w.target.rfind("lang:", 0) == 0)
		{
			// "lang:fr-fr" shows the texts in French; "lang:fr-fr|plan.evo" then opens that presentation
			const size_t bar = w.target.find('|');
			i18n::set_text_language(w.target.substr(5, bar == std::string::npos ? bar : bar - 5));
			if (bar != std::string::npos)
				follow(w.target.substr(bar + 1));
			return true;
		}
		if (w.link == model::LinkKind::Action)
		{
			// nothing leaves the presentation: the scripts that allowed to run read it
			pyscript::trigger_action(w.target);
			Logger::log("action: " + w.target);
			return true;
		}
		if (_link_manager->confirm(w, slide, widget))
			return true;
		run_link(w);
		return true;
	}

	// Follows a link once it has been confirmed
	void App::run_link(const model::Widget& w)
	{
		if (!_link_manager->run_link(w, _presentation.folder(), [this](const std::string& path) { open_document(path); }))
			status(i18n::fmt(TR("MSG_LINK_FAILED"), w.target.c_str()), true);
	}

	void App::links_ui()
	{
		// tooltip of the widget under the mouse; with Alt held, a linked widget shows the hand
		const ImGuiIO& io = ImGui::GetIO();
		if (!io.WantCaptureMouse && !_canvas->grabbing() && !_camera_controller->pressed && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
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
				if (linked && (io.KeyAlt || (!_editing && (w->link == model::LinkKind::Presentation || (w->link == model::LinkKind::File && LinkManager::is_markdown(w->target))))))
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				if (!w->tooltip.empty() || (linked && io.KeyAlt))
				{
					ImGui::BeginTooltip();
					if (!w->tooltip.empty())
						ImGui::TextUnformatted(i18n::local(w->tooltip));
					if (linked)
						ImGui::TextDisabled("Alt+%s : %s", TR("LINK_CLICK"), w->target.c_str());
					ImGui::EndTooltip();
				}
			}
		}

		// confirmation of a file or a command
		if (_link_manager->open_confirm)
		{
			_link_manager->open_confirm = false;
			ImGui::OpenPopup("###link_confirm");
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		const std::string title = std::string(TR("LINK_CONFIRM_TITLE")) + "###link_confirm";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
			return;
		const bool valid = _link_manager->confirm_slide >= 0 && _link_manager->confirm_slide < (int)_presentation.slides.size()
			&& _link_manager->confirm_widget >= 0 && _link_manager->confirm_widget < (int)_presentation.slides[_link_manager->confirm_slide].widgets.size();
		if (!valid)
		{
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return;
		}
		const model::Widget& w = *_presentation.slides[_link_manager->confirm_slide].widgets[_link_manager->confirm_widget];
		ImGui::TextUnformatted(TR(w.link == model::LinkKind::Command ? "LINK_CONFIRM_COMMAND" : "LINK_CONFIRM_FILE"));
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
		ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "%s", w.target.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Checkbox(TR("LINK_TRUST"), &_link_manager->trust_choice);
		ImGui::Spacing();
		if (ImGui::Button(TR("BTN_RUN")) || ImGui::IsKeyPressed(ImGuiKey_Enter))
		{
			_link_manager->links_trusted = _link_manager->trust_choice;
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
		if (!_link_manager->doc)
			_link_manager->doc = ImGuiMd::CreateDocument();
		_link_manager->doc_widget = false;
		_link_manager->doc_path = file;
		_link_manager->doc_text = text;
		ImGuiMd::SetText(_link_manager->doc, _link_manager->doc_text.data(), _link_manager->doc_text.data() + _link_manager->doc_text.size());
		_link_manager->doc_open = true;
		_link_manager->doc_focus = true;
		Logger::log("document: " + file);
	}

	bool App::picture_of(const model::ImageWidget& image, ImTextureID& id, ImVec2& size)
	{
		if (image.file.empty())
			return false;
		view::Texture tex;
		if (!generated_picture(image.file, tex))
			tex = _textures.get(_presentation.path_of(image.file));
		if (!tex.valid())
			return false;
		id = (ImTextureID)tex.id;
		size = ImVec2((float)tex.width, (float)tex.height);
		return true;
	}

	// The editor follows the selected text widget, like the script editor.
	void App::open_markdown_editor()
	{
		if (!_link_manager->doc)
			_link_manager->doc = ImGuiMd::CreateDocument();
		_link_manager->doc_widget = _link_manager->doc_open = _link_manager->doc_focus = true;
		_inline_editor->close();
	}

	void App::document_window()
	{
		if (!_link_manager->doc_open || !_link_manager->doc)
			return;
		model::TextWidget* text = nullptr;
		if (_link_manager->doc_widget)
		{
			model::Widget* widget = selected_widget();
			if (!_editing || _presenting || !widget || widget->type() != model::WidgetType::Text || selection().size() != 1)
			{
				_link_manager->doc_open = false;
				return;
			}
			text = static_cast<model::TextWidget*>(widget);
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(std::min(vp->Size.x * 0.8f, ImGui::GetFontSize() * 60.0f), vp->Size.y * 0.85f), ImGuiCond_Appearing);
		zoom_begin(_link_manager->doc_zoom);
		const bool focus = _link_manager->doc_focus;
		if (_link_manager->doc_focus)
		{
			ImGui::SetNextWindowFocus();
			_link_manager->doc_focus = false;
		}
		const std::string title = (text ? std::string(TR("MENU_MARKDOWN_EDITOR")) : platform::file_name(_link_manager->doc_path)) + "###document";
		if (!ImGui::Begin(title.c_str(), &_link_manager->doc_open, ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::End();
			return;
		}
		zoom_button(_link_manager->doc_zoom);
		if (text)
		{
			// Edit the source and update the preview in the same frame.
			_link_manager->doc_field.view.read_only = is_locked(_slide, _widget);
			if (_link_manager->doc_field.format_buttons(text->markdown)) touch();
			if (focus)
				ImGui::SetNextWindowFocus();
			if (_link_manager->doc_field.edit("##source", text->markdown, ImVec2(ImGui::GetContentRegionAvail().x * 0.5f, 0), _checker.get(), true))
				touch();
			if (_link_manager->doc_text != text->markdown)
			{
				_link_manager->doc_text = text->markdown;
				ImGuiMd::SetText(_link_manager->doc, _link_manager->doc_text.data(), _link_manager->doc_text.data() + _link_manager->doc_text.size());
			}
			ImGui::SameLine();
		}
		ImGui::BeginChild("##document_text", ImVec2(0, 0), ImGuiChildFlags_None);

		// laid out in its own units at the size of the interface, so the fonts of the slides serve here at any size
		struct Context { App* app; std::string folder; bool widget; } context{ this, platform::parent_path(_link_manager->doc_path), text != nullptr };
		ImGuiMdConfig config;
		config.Fonts.Regular = _window.font("text");
		config.Fonts.Bold = _font_cache.variant("", view::FontCache::Style::Bold, _presentation);
		config.Fonts.Italic = _font_cache.variant("", view::FontCache::Style::Italic, _presentation);
		config.Fonts.BoldItalic = _font_cache.variant("", view::FontCache::Style::BoldItalic, _presentation);
		config.Fonts.Code = _window.font("mono");
		config.UserData = &context;
		config.ShowTooltips = false;
		config.MathCallback = view::markdown_math;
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
		// texts and display formulas one under the other, as on a slide
		float height = 0.0f;
		for (const auto& part : _link_manager->split_document())
		{
			const float top = canvas.Origin.y;
			if (part.doc)
				canvas.Origin.y += ImGuiMd::RenderCanvas(part.doc, config, canvas);
			else
			{
				const ImVec2 size = view::equation_size(part.formula, canvas.FontSize);
				const float fit = std::min(1.0f, canvas.Width / std::max(size.x, 1.0f));
				const float w = size.x * fit, h = (size.y * fit + canvas.FontSize * 0.5f) * 1.06f;
				const float left = canvas.Origin.x + (canvas.Width - w) * 0.5f;
				view::draw_equation(canvas.DrawList, part.formula, ImVec2(left - w * 0.03f, top), ImVec2(left + w * 1.03f, top + h),
					canvas.FontSize * fit, ImGui::GetColorU32(ImGuiCol_Text));
				canvas.Origin.y += h;
			}
			height += canvas.Origin.y - top;
		}
		ImGui::Dummy(ImVec2(canvas.Width, height + canvas.FontSize));
		ImGui::EndChild();
		ImGui::End();
	}
}
