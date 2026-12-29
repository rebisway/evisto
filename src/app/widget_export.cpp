// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/widget_export.h"
#include "app/document_manager.h"
#include "app/fields.h"
#include "common/i18n.h"
#include "imgui.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "view/textures.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"
#include "stb/stb_image.h"
#include <algorithm>
#include <cfloat>
#include <iterator>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	void WidgetExportWindow::open(const model::PluginInfo& info, const std::string& language)
	{
		_open = true;
		_info = info;
		_language = language;
		_picture.clear(), _folder.clear();
		capture();
	}

	model::PluginInfo WidgetExportWindow::info() const
	{
		model::PluginInfo info = _info;
		for (auto* texts : { &info.name, &info.description, &info.guide })
			for (auto it = texts->begin(); it != texts->end();)
				it = it->second.empty() ? texts->erase(it) : std::next(it);
		return info;
	}

	void WidgetExportWindow::capture() { _capture_until = ImGui::GetFrameCount() + _settle + 1; }

	bool WidgetExportWindow::capture_due() const { return ImGui::GetFrameCount() >= _capture_until; }

	bool WidgetExportWindow::write_picture(const uint8_t* rgba, int width, int height)
	{
		if (_folder.empty())
			_folder = DocumentManager::new_work_folder();
		// a new name each time: the textures are kept by path
		const std::string file = platform::combine(_folder, "thumbnail-" + std::to_string(_serial++) + ".png");
		if (!stbi_write_png(file.c_str(), width, height, 4, rgba, width * 4))
			return false;
		_picture = file;
		return true;
	}

	void WidgetExportWindow::set_picture(const std::vector<uint8_t>& rgba, int width, int height)
	{
		write_picture(rgba.data(), width, height);
	}

	// A picture of the user as the thumbnail, written again as a PNG
	void WidgetExportWindow::choose_picture(const std::function<void(const std::string&)>& failed)
	{
		const std::string filter = std::string(TR("FILTER_IMAGES")) + '\0' + "*.png;*.jpg;*.jpeg;*.bmp" + '\0' + '\0';
		const std::string file = platform::open_file_dialog(filter.c_str());
		if (file.empty())
			return;
		int width = 0, height = 0, channels = 0;
		unsigned char* pixels = stbi_load(file.c_str(), &width, &height, &channels, 4);
		if (!pixels)
		{
			failed(i18n::fmt(TR("MSG_LINK_FAILED"), file.c_str()));
			return;
		}
		if (write_picture(pixels, width, height))
			end_capture();
		stbi_image_free(pixels);
	}

	WidgetExportWindow::Choice WidgetExportWindow::draw(view::Textures& textures, const std::function<void(const std::string&)>& failed)
	{
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(em * 44.0f, em * 36.0f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::Begin((std::string(TR("DLG_PLUGIN_EXPORT")) + "###plugin_export").c_str(), &_open, ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::End();
			return Choice::None;
		}
		// the thumbnail on the left, the texts on the right
		const float side = em * 10.0f;
		ImGui::BeginGroup();
		const ImVec2 at = ImGui::GetCursorScreenPos();
		const view::Texture& tex = _picture.empty() ? view::Texture() : textures.get(_picture);
		ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + side, at.y + side), ImGui::GetColorU32(ImGuiCol_FrameBg));
		if (tex.valid())
		{
			const float k = std::min(side / tex.width, side / tex.height), tw = tex.width * k, th = tex.height * k;
			const ImVec2 o(at.x + (side - tw) * 0.5f, at.y + (side - th) * 0.5f);
			ImGui::GetWindowDrawList()->AddImage(tex.ref(), o, ImVec2(o.x + tw, o.y + th));
		}
		ImGui::Dummy(ImVec2(side, side));
		if (ImGui::Button(TR("BTN_PLUGIN_RECAPTURE"), ImVec2(side, 0.0f)))
			capture();
		ImGui::SetItemTooltip("%s", TR("BTN_PLUGIN_RECAPTURE_TIP"));
		if (ImGui::Button(TR("BTN_PLUGIN_PICTURE"), ImVec2(side, 0.0f)))
			choose_picture(failed);
		ImGui::EndGroup();
		ImGui::SameLine();

		ImGui::BeginGroup();
		if (ImGui::BeginTable("##plugin_fields", 2, ImGuiTableFlags_SizingFixedFit))
		{
			ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
			ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
			// the texts are written for one language at a time; the file keeps every language filled in
			label_row("PROP_PLUGIN_LANGUAGE");
			const auto languages = i18n::languages();
			std::vector<std::string> names;
			int current = 0;
			for (int i = 0; i < (int)languages.size(); i++)
			{
				const bool filled = _info.name.count(languages[i].first) || _info.description.count(languages[i].first) || _info.guide.count(languages[i].first);
				names.push_back(languages[i].second + (filled ? "  \xE2\x9C\x93" : ""));
				if (languages[i].first == _language)
					current = i;
			}
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (w::combo("##plugin_language", names, current))
				_language = languages[current].first;
			ImGui::SetItemTooltip("%s", TR("PROP_PLUGIN_LANGUAGE_TIP"));
			label_row("PROP_PLUGIN_NAME");
			ImGui::SetNextItemWidth(-FLT_MIN);
			w::input("##plugin_name", _info.name[_language], TR("PROP_PLUGIN_NAME"));
			label_row("PROP_PLUGIN_DESCRIPTION");
			multiline_field("##plugin_description", _info.description[_language], ImVec2(-FLT_MIN, em * 3.5f));
			label_row("PROP_PLUGIN_GUIDE");
			multiline_field("##plugin_guide", _info.guide[_language], ImVec2(-FLT_MIN, em * 11.0f));
			ImGui::SetItemTooltip("%s", TR("PROP_PLUGIN_GUIDE_TIP"));
			label_row("PROP_PLUGIN_AUTHOR");
			ImGui::SetNextItemWidth(-FLT_MIN);
			w::input("##plugin_author", _info.author, "");
			label_row("PROP_PLUGIN_VERSION");
			ImGui::SetNextItemWidth(em * 6.0f);
			w::input("##plugin_version", _info.version, "1.0");
			ImGui::EndTable();
		}
		ImGui::EndGroup();

		// the empty texts are not kept
		for (auto* texts : { &_info.name, &_info.description, &_info.guide })
			for (auto it = texts->begin(); it != texts->end();)
				it = it->second.empty() && it->first != _language ? texts->erase(it) : std::next(it);

		ImGui::Separator();
		const bool named = !model::PluginInfo::pick(_info.name, _language).empty();
		if (!named)
			ImGui::TextDisabled("%s", TR("MSG_PLUGIN_NAME_FIRST"));
		ImGui::BeginDisabled(!named);
		const bool keep = ImGui::Button(TR("BTN_PLUGIN_KEEP"));
		ImGui::SetItemTooltip("%s", TR("BTN_PLUGIN_KEEP_TIP"));
		ImGui::SameLine();
		const bool save_as = ImGui::Button(TR("BTN_PLUGIN_SAVE_AS"));
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_CANCEL")))
			_open = false;
		ImGui::End();
		return keep ? Choice::Keep : save_as ? Choice::SaveAs : Choice::None;
	}
}
