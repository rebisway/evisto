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
		for (const bool own : { false, true })
		{
			std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> found;
			if (own || !root.empty())
				read_categories(own ? own_objects_root() : root, own, found);
			std::vector<ObjectCategory> list;
			for (auto& [folder, files] : found)
			{
				ObjectCategory category;
				const std::string name = folder.substr(folder.find_last_of('/') + 1);
				// the user names her categories and objects herself: no translation, no order prefix
				category.label = own ? name : object_label("OBJCAT_", name);
				category.order = name;
				category.folder = folder;
				category.own = own;
				for (auto& [path, stem] : files)
					category.objects.push_back({ path, own ? stem : object_label("OBJ_", stem) });
				std::sort(category.objects.begin(), category.objects.end(), [](const auto& a, const auto& b) { return a.label < b.label; });
				if (own || !category.objects.empty())
					list.push_back(std::move(category));
			}
			std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.order < b.order; });
			for (auto& c : list)
				_objects.push_back(std::move(c));
		}
		_object_category = std::clamp(_object_category, 0, std::max((int)_objects.size() - 1, 0));
	}

	// Letters, digits, spaces, dashes and underscores: a name that is a file name on every system
	static std::string clean_name(const std::string& text)
	{
		std::string out;
		for (char c : text)
			out += std::string("\\/:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32 ? '_' : c;
		while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
			out.pop_back();
		while (!out.empty() && out.front() == ' ')
			out.erase(out.begin());
		return out;
	}

	static std::filesystem::path as_path(const std::string& utf8)
	{
		return std::filesystem::u8path(utf8);
	}

	// The SVG files of a folder become a category of the same name; a name already taken gets a number
	int App::import_object_folder(const std::string& folder)
	{
		std::error_code error;
		std::vector<std::filesystem::path> files;
		for (const auto& entry : std::filesystem::recursive_directory_iterator(as_path(folder), std::filesystem::directory_options::skip_permission_denied, error))
			if (entry.is_regular_file(error) && entry.path().extension() == ".svg" && entry.file_size(error) < 4u * 1024 * 1024)
				files.push_back(entry.path());
		if (files.empty())
			return 0;
		std::string name = clean_name(to_utf8(as_path(folder).filename()));
		if (name.empty())
			name = "objects";
		std::string target = name;
		for (int i = 2; platform::exists(platform::combine(own_objects_root(), target)); i++)
			target = name + " " + std::to_string(i);
		const std::string destination = platform::combine(own_objects_root(), target);
		platform::make_directories(destination);
		int taken = 0;
		for (const auto& file : files)
		{
			std::string stem = clean_name(to_utf8(file.stem()));
			if (stem.empty())
				stem = "object";
			std::string out = stem;
			for (int i = 2; platform::exists(platform::combine(destination, out + ".svg")); i++)
				out = stem + " " + std::to_string(i);
			std::filesystem::copy_file(file, as_path(platform::combine(destination, out + ".svg")), error);
			taken += !error;
		}
		load_objects();
		for (int i = 0; i < (int)_objects.size(); i++)
			if (_objects[i].folder == destination)
				_object_category = i;
		return taken;
	}

	// Copies SVG files into a category of the user (created if missing)
	bool App::add_own_objects(const std::vector<std::string>& files, const std::string& category)
	{
		const std::string destination = platform::combine(own_objects_root(), clean_name(category).empty() ? "objects" : clean_name(category));
		platform::make_directories(destination);
		bool any = false;
		for (const std::string& file : files)
		{
			const std::filesystem::path source = as_path(file);
			std::string stem = clean_name(to_utf8(source.stem()));
			if (stem.empty() || source.extension() != ".svg")
				continue;
			std::string out = stem;
			for (int i = 2; platform::exists(platform::combine(destination, out + ".svg")); i++)
				out = stem + " " + std::to_string(i);
			std::error_code error;
			std::filesystem::copy_file(source, as_path(platform::combine(destination, out + ".svg")), error);
			any |= !error;
		}
		load_objects();
		return any;
	}

	// Only what is in the folder of the user can be renamed or deleted
	static bool is_own(const std::string& own_root, const std::string& path)
	{
		std::error_code error;
		const std::filesystem::path root = std::filesystem::weakly_canonical(as_path(own_root), error);
		std::filesystem::path p = std::filesystem::weakly_canonical(as_path(path), error);
		if (error || p == root)
			return false;
		for (; p.has_parent_path() && p != p.parent_path(); p = p.parent_path())
			if (p.parent_path() == root)
				return true;
		return false;
	}

	bool App::rename_object_item(const std::string& path, const std::string& name)
	{
		const std::string clean = clean_name(name);
		if (clean.empty() || !is_own(own_objects_root(), path))
			return false;
		const std::filesystem::path from = as_path(path);
		const bool file = std::filesystem::is_regular_file(from);
		const std::filesystem::path to = from.parent_path() / as_path(clean + (file ? ".svg" : ""));
		std::error_code error;
		if (to == from)
			return true;
		if (std::filesystem::exists(to, error))
		{
			// only the case of the letters changes, on a system that ignores it: through another name
			if (!std::filesystem::equivalent(from, to, error))
				return false;
			const std::filesystem::path through = from.parent_path() / as_path(clean + ".renaming");
			std::filesystem::rename(from, through, error);
			if (!error)
				std::filesystem::rename(through, to, error);
			load_objects();
			return !error;
		}
		std::filesystem::rename(from, to, error);
		load_objects();
		return !error;
	}

	bool App::delete_object_item(const std::string& path)
	{
		if (!is_own(own_objects_root(), path))
			return false;
		std::error_code error;
		std::filesystem::remove_all(as_path(path), error);
		load_objects();
		return !error;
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

	// The question of a rename or of a deletion, over the window of the objects
	void App::object_question()
	{
		if (_object_ask.kind != 0 && !ImGui::IsPopupOpen("###object_ask"))
			ImGui::OpenPopup("###object_ask");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal((std::string(TR("DLG_OBJECTS")) + "###object_ask").c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
			return;
		bool done = false, ok = false;
		if (_object_ask.kind == 1)
		{
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
			if (ImGui::IsWindowAppearing())
				ImGui::SetKeyboardFocusHere();
			w::input("##new_name", _object_ask.text);
			ok = ImGui::IsKeyPressed(ImGuiKey_Enter, false);
			ImGui::Spacing();
			ok |= ImGui::Button(TR("OBJECTS_RENAME"));
		}
		else
		{
			ImGui::TextUnformatted(i18n::fmt(TR("OBJECTS_DELETE_ASK"), _object_ask.text.c_str()).c_str());
			ImGui::Spacing();
			ok = ImGui::Button(TR("BTN_DELETE"));
		}
		ImGui::SameLine();
		done = ok || ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if (ok)
		{
			if (_object_ask.kind == 1)
				rename_object_item(_object_ask.target, _object_ask.text);
			else
				delete_object_item(_object_ask.target);
		}
		if (done)
		{
			_object_ask = ObjectAsk();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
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
		bool seen_own = false;
		for (int i = 0; i < (int)_objects.size(); i++)
		{
			if (_objects[i].own && !seen_own)
				seen_own = true, ImGui::SeparatorText(TR("OBJECTS_MINE"));
			ImGui::PushID(i);
			if (ImGui::Selectable(_objects[i].label.c_str(), filter.empty() && _object_category == i))
				_object_category = i, _object_filter.clear(), filter.clear();
			if (_objects[i].own && ImGui::BeginPopupContextItem("##category_menu"))
			{
				if (ImGui::MenuItem(TR("OBJECTS_RENAME")))
					_object_ask = { 1, _objects[i].folder, _objects[i].label };
				if (ImGui::MenuItem(TR("BTN_DELETE")))
					_object_ask = { 2, _objects[i].folder, _objects[i].label };
				ImGui::EndPopup();
			}
			ImGui::PopID();
		}
		ImGui::Spacing();
		if (ImGui::Button(TR("OBJECTS_IMPORT_FOLDER"), ImVec2(-FLT_MIN, 0.0f)))
		{
			const std::string folder = platform::open_folder_dialog();
			if (!folder.empty())
				status(i18n::fmt(TR(import_object_folder(folder) > 0 ? "MSG_OBJECTS_IMPORTED" : "MSG_OBJECTS_NONE_FOUND"), platform::file_name(folder).c_str()));
		}
		ImGui::SetItemTooltip("%s", TR("OBJECTS_IMPORT_FOLDER_TIP"));
		if (ImGui::Button(TR("OBJECTS_ADD_FILE"), ImVec2(-FLT_MIN, 0.0f)))
		{
			const std::string filter_text = std::string(TR("FILTER_DRAWING")) + '\0' + "*.svg" + '\0' + '\0';
			const std::string file = platform::open_file_dialog(filter_text.c_str());
			if (!file.empty())
			{
				const bool own_selected = _object_category >= 0 && _object_category < (int)_objects.size() && _objects[_object_category].own;
				add_own_objects({ file }, own_selected ? _objects[_object_category].order : std::string(TR("OBJECTS_MINE")));
			}
		}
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
				if (_objects[c].own && ImGui::BeginPopupContextItem("##object_menu"))
				{
					if (ImGui::MenuItem(TR("OBJECTS_RENAME")))
						_object_ask = { 1, object.path, object.label };
					if (ImGui::MenuItem(TR("BTN_DELETE")))
						_object_ask = { 2, object.path, object.label };
					ImGui::EndPopup();
				}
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
		object_question();
		ImGui::End();
		if (!chosen.empty())
			add_object(chosen);
	}
}
