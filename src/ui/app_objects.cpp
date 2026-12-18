// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Libraries of objects drawn for Evisto: SVG files in objects/<order>-<category>/<name>.svg, beside the program, added to a
// slide as drawings that can be tinted

#include "ui/app.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <filesystem>

namespace w = imgui_widgets;
namespace platform = imgui_app::platform;

namespace ui
{
	// The label of a category or an object: its key in capitals, else the name itself. "10-computing" -> OBJCAT_COMPUTING
	static std::string object_label(const char* prefix, std::string name)
	{
		if (const size_t dash = name.find('-'); dash != std::string::npos && dash > 0 && std::isdigit((unsigned char)name[0]))
			name = name.substr(dash + 1);
		std::string key = prefix;
		for (char c : name)
			key += c == '-' ? '_' : (char)std::toupper((unsigned char)c);
		const std::string label = i18n::tr(key);
		return label == key ? name : label;
	}

	std::string App::own_objects_root()
	{
		return platform::combine(portable::data_folder(), "objects");
	}

	static std::string to_utf8(const std::filesystem::path& path)
	{
		const std::u8string s = path.generic_u8string();
		return std::string(s.begin(), s.end());
	}

	// Reads the SVG files of the folders found in `root`
	static void read_categories(const std::string& root, bool own, std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>>& found)
	{
		std::error_code error;
		const std::u8string root8(root.begin(), root.end());
		for (const auto& dir : std::filesystem::directory_iterator(std::filesystem::path(root8), error))
		{
			if (!dir.is_directory(error))
				continue;
			std::vector<std::pair<std::string, std::string>> files;
			for (const auto& file : std::filesystem::directory_iterator(dir.path(), error))
				if (file.path().extension() == ".svg")
					files.emplace_back(to_utf8(file.path()), to_utf8(file.path().stem()));
			if (!files.empty() || own)
				found.push_back({ to_utf8(dir.path()), std::move(files) });
		}
	}

	void App::load_objects()
	{
		_objects.clear();
		std::string root;
		const std::string exe = platform::executable_folder();
		for (const char* up : { "", "../", "../../", "../../../" })
			if (platform::exists(platform::combine(exe, std::string(up) + "objects")))
			{
				root = platform::combine(exe, std::string(up) + "objects");
				break;
			}
		if (root.empty())
			return;
		std::error_code error;
		const std::u8string root8(root.begin(), root.end());
		for (const auto& dir : std::filesystem::directory_iterator(std::filesystem::path(root8), error))
		{
			if (!dir.is_directory(error))
				continue;
			ObjectCategory category;
			const std::u8string name = dir.path().filename().u8string();
			category.label = object_label("OBJCAT_", std::string(name.begin(), name.end()));
			category.order = std::string(name.begin(), name.end());
			for (const auto& file : std::filesystem::directory_iterator(dir.path(), error))
			{
				if (file.path().extension() != ".svg")
					continue;
				const std::u8string path = file.path().generic_u8string(), stem = file.path().stem().u8string();
				category.objects.push_back({ std::string(path.begin(), path.end()), object_label("OBJ_", std::string(stem.begin(), stem.end())) });
			}
			std::sort(category.objects.begin(), category.objects.end(), [](const auto& a, const auto& b) { return a.label < b.label; });
			if (!category.objects.empty())
				_objects.push_back(std::move(category));
		}
		std::sort(_objects.begin(), _objects.end(), [](const auto& a, const auto& b) { return a.order < b.order; });
	}

	// Adds a drawing of the library to the current slide
	bool App::add_object(const std::string& path)
	{
		const size_t before = _slide >= 0 && _slide < (int)_presentation.slides.size() ? _presentation.slides[_slide].widgets.size() : 0;
		add_widget(model::WidgetType::Drawing, model::ShapeWidget::Kind::Rectangle, path);
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].widgets.size() <= before)
			return false;
		// an object is a detail of the slide: a fifth of it, around the same centre
		model::Rect& f = _presentation.slides[_slide].widgets.back()->frame;
		const float side = _presentation.slide_diameter * 0.2f, k = side / std::max(f.w, f.h);
		const float cx = f.x + f.w * 0.5f, cy = f.y + f.h * 0.5f;
		f.w *= k, f.h *= k;
		f.x = cx - f.w * 0.5f, f.y = cy - f.h * 0.5f;
		touch();
		return true;
	}

	void App::objects_window()
	{
		if (!_show_objects || _presenting || !_editing)
			return;
		if (_objects.empty())
			load_objects();
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(em * 34.0f, em * 28.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("DLG_OBJECTS")) + "###objects").c_str(), &_show_objects))
		{
			ImGui::End();
			return;
		}
		ImGui::SetNextItemWidth(em * 14.0f);
		w::input("##find", _object_filter, TR("OBJECTS_FIND"));
		ImGui::SameLine();
		ImGui::TextDisabled("%s", TR("OBJECTS_HELP"));
		std::string filter = _object_filter;
		std::transform(filter.begin(), filter.end(), filter.begin(), [](unsigned char c) { return (char)std::tolower(c); });

		// the categories on the left; all of them when a search is typed
		ImGui::BeginChild("##categories", ImVec2(em * 9.0f, 0.0f), ImGuiChildFlags_Borders);
		for (int i = 0; i < (int)_objects.size(); i++)
			if (ImGui::Selectable(_objects[i].label.c_str(), filter.empty() && _object_category == i))
				_object_category = i, _object_filter.clear(), filter.clear();
		ImGui::EndChild();
		ImGui::SameLine();
		ImGui::BeginChild("##tiles", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
		const float tile = em * 5.5f, gap = ImGui::GetStyle().ItemSpacing.x;
		const int columns = std::max(1, (int)((ImGui::GetContentRegionAvail().x + gap) / (tile + gap)));
		int n = 0;
		std::string chosen;
		for (int c = 0; c < (int)_objects.size(); c++)
		{
			if (filter.empty() && c != _object_category)
				continue;
			for (const auto& object : _objects[c].objects)
			{
				std::string label = object.label;
				std::transform(label.begin(), label.end(), label.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
				if (!filter.empty() && label.find(filter) == std::string::npos)
					continue;
				if (n % columns)
					ImGui::SameLine();
				ImGui::PushID(object.path.c_str());
				const ImVec2 at = ImGui::GetCursorScreenPos();
				if (ImGui::Selectable("##tile", false, 0, ImVec2(tile, tile + em * 2.2f)))
					chosen = object.path;
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", object.label.c_str());
				ImDrawList* dl = ImGui::GetWindowDrawList();
				const float pad = em * 0.4f;
				_renderer.preview_drawing(dl, object.path, ImVec2(at.x + pad, at.y + pad), ImVec2(at.x + tile - pad, at.y + tile - pad));
				// the name under the picture, on two lines when it is long
				const ImVec2 size = ImGui::CalcTextSize(object.label.c_str(), nullptr, false, tile);
				dl->PushClipRect(at, ImVec2(at.x + tile, at.y + tile + em * 2.4f), true);
				dl->AddText(nullptr, 0.0f, ImVec2(at.x + std::max(0.0f, (tile - size.x) * 0.5f), at.y + tile - em * 0.2f), ImGui::GetColorU32(ImGuiCol_Text),
					object.label.c_str(), nullptr, tile);
				dl->PopClipRect();
				ImGui::PopID();
				n++;
			}
		}
		if (n == 0)
			ImGui::TextDisabled("%s", TR("OBJECTS_NONE"));
		ImGui::EndChild();
		ImGui::End();
		if (!chosen.empty())
			add_object(chosen);
	}
}
