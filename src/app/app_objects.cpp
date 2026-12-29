// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Media library: the objects drawn for Evisto (objects/<order>-<category>/<name>.svg, beside the program), the images and
// drawings the user keeps, and any file of the computer. Images are added as images, SVG and DXF files as drawings.

#include "app/app.h"
#include "view/renderer.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <filesystem>
#include <cctype>
#include <cfloat>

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

	static constexpr const char* media_filter = "*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tga;*.svg;*.dxf";

	static std::string lower_extension(const std::filesystem::path& path)
	{
		std::string ext = to_utf8(path.extension());
		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return ext;
	}

	static bool is_drawing_file(const std::filesystem::path& path)
	{
		const std::string ext = lower_extension(path);
		return ext == ".svg" || ext == ".dxf";
	}

	static bool is_media_file(const std::filesystem::path& path)
	{
		const std::string ext = lower_extension(path);
		return is_drawing_file(path) || ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".gif" || ext == ".tga";
	}

	// The file name of `stem` with the extension `ext` that is still free in the folder `folder`
	static std::string free_name(const std::string& folder, const std::string& stem, const std::string& ext)
	{
		std::string out = stem + ext;
		for (int i = 2; platform::exists(platform::combine(folder, out)); i++)
			out = stem + " " + std::to_string(i) + ext;
		return out;
	}

	// Reads the media files of the folders found in `root`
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
				if (is_media_file(file.path()))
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
			std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { const int na = std::atoi(a.order.c_str()), nb = std::atoi(b.order.c_str()); return na != nb ? na < nb : a.order < b.order; });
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
		return portable::utf8_path(utf8);
	}

	// The media files of a folder become a category of the same name; a name already taken gets a number
	int App::import_object_folder(const std::string& folder)
	{
		std::error_code error;
		std::vector<std::filesystem::path> files;
		for (const auto& entry : std::filesystem::recursive_directory_iterator(as_path(folder), std::filesystem::directory_options::skip_permission_denied, error))
			if (entry.is_regular_file(error) && is_media_file(entry.path()) && entry.file_size(error) < 16u * 1024 * 1024)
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
			std::filesystem::copy_file(file, as_path(platform::combine(destination, free_name(destination, stem, lower_extension(file)))), error);
			taken += !error;
		}
		load_objects();
		for (int i = 0; i < (int)_objects.size(); i++)
			if (_objects[i].folder == destination)
				_object_category = i;
		return taken;
	}

	// Copies media files into a category of the user (created if missing)
	bool App::add_own_objects(const std::vector<std::string>& files, const std::string& category)
	{
		const std::string destination = platform::combine(own_objects_root(), clean_name(category).empty() ? "objects" : clean_name(category));
		platform::make_directories(destination);
		bool any = false;
		for (const std::string& file : files)
		{
			const std::filesystem::path source = as_path(file);
			std::string stem = clean_name(to_utf8(source.stem()));
			if (stem.empty() || !is_media_file(source))
				continue;
			std::error_code error;
			std::filesystem::copy_file(source, as_path(platform::combine(destination, free_name(destination, stem, lower_extension(source)))), error);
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
		const std::filesystem::path to = from.parent_path() / as_path(clean + (file ? lower_extension(from) : ""));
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

	// Adds a file of the computer to the current slide, as an image or as a drawing according to its type
	bool App::add_media(const std::string& path)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].locked || !is_media_file(as_path(path)))
			return false;
		const size_t before = _presentation.slides[_slide].widgets.size();
		if (is_drawing_file(as_path(path)))
			add_widget(model::WidgetType::Drawing, model::ShapeWidget::Kind::Rectangle, path);
		else
		{
			// the image is copied into the folder of the presentation, which must exist
			if (_presentation.folder().empty())
			{
				status(TR("MSG_SAVE_FIRST"));
				if (!save_as())
					return false;
			}
			std::string error;
			_next_image = _presentation.import_asset(path, error);
			if (_next_image.empty())
			{
				Logger::error(error);
				status(i18n::fmt(TR("MSG_IMPORT_FAILED"), path.c_str()), true);
				return false;
			}
			add_widget(model::WidgetType::Image);
		}
		return _presentation.slides[_slide].widgets.size() > before;
	}

	// Adds an element of the library to the current slide
	bool App::add_object(const std::string& path)
	{
		const size_t before = _slide >= 0 && _slide < (int)_presentation.slides.size() ? _presentation.slides[_slide].widgets.size() : 0;
		if (!add_media(path) || _presentation.slides[_slide].widgets.size() <= before)
			return false;
		// an image of the user keeps the size of any image
		if (_presentation.slides[_slide].widgets.back()->type() != model::WidgetType::Drawing)
			return true;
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
		if (_objects_once == 1)							// just asked for: in front
			ImGui::SetNextWindowFocus(), _objects_once = 2;
		if (!ImGui::Begin((std::string(TR("DLG_OBJECTS")) + "###objects").c_str(), &_show_objects))
		{
			ImGui::End();
			return;
		}
		std::string browsed;
		if (ImGui::Button(TR("OBJECTS_BROWSE")))
		{
			const std::string types = std::string(TR("FILTER_MEDIA")) + '\0' + media_filter + '\0' + '\0';
			browsed = platform::open_file_dialog(types.c_str());
		}
		ImGui::SameLine();
		ImGui::Checkbox(TR("OBJECTS_KEEP"), &_objects_keep);
		ImGui::Separator();
		ImGui::SetNextItemWidth(em * 14.0f);
		w::input("##find", _object_filter, TR("OBJECTS_FIND"));
		ImGui::SameLine();
		ImGui::TextDisabled("%s", TR("OBJECTS_HELP"));
		std::string filter = _object_filter;
		std::transform(filter.begin(), filter.end(), filter.begin(), [](unsigned char c) { return (char)std::tolower(c); });

		// the categories on the left; all of them when a search is typed
		// never narrower than its buttons, and widened by its right edge
		const float buttons = std::max(ImGui::CalcTextSize(TR("OBJECTS_IMPORT_FOLDER")).x, ImGui::CalcTextSize(TR("OBJECTS_ADD_FILE")).x);
		const float narrowest = std::max(em * 9.0f, buttons + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().WindowPadding.x * 2.0f + ImGui::GetStyle().ScrollbarSize);
		ImGui::SetNextWindowSizeConstraints(ImVec2(narrowest, 0.0f), ImVec2(std::max(narrowest, ImGui::GetContentRegionAvail().x - em * 8.0f), FLT_MAX));
		ImGui::BeginChild("##categories", ImVec2(narrowest, ImGui::GetContentRegionAvail().y), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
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
			const std::string filter_text = std::string(TR("FILTER_MEDIA")) + '\0' + media_filter + '\0' + '\0';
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
				if (is_drawing_file(as_path(object.path)))
					_renderer->preview_drawing(dl, object.path, ImVec2(at.x + pad, at.y + pad), ImVec2(at.x + tile - pad, at.y + tile - pad));
				else if (ImGui::IsRectVisible(at, ImVec2(at.x + tile, at.y + tile)))
				{
					// fitted in its tile, in its proportions
					const view::Texture& picture = _textures.get(object.path);
					if (picture.valid())
					{
						const float side = tile - pad * 2.0f, k = side / (float)std::max(std::max(picture.width, picture.height), 1);
						const ImVec2 size(picture.width * k, picture.height * k), o(at.x + (tile - size.x) * 0.5f, at.y + (tile - size.y) * 0.5f);
						dl->AddImage(picture.ref(), o, ImVec2(o.x + size.x, o.y + size.y));
					}
				}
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
		bool added = false;
		if (!browsed.empty())
		{
			if (_objects_keep)
			{
				const bool own_selected = _object_category >= 0 && _object_category < (int)_objects.size() && _objects[_object_category].own;
				add_own_objects({ browsed }, own_selected ? _objects[_object_category].order : std::string(TR("OBJECTS_MINE")));
			}
			added = add_media(browsed);
		}
		else if (!chosen.empty())
			added = add_object(chosen);
		// opened to insert one element: done
		if (added && _objects_once)
			_show_objects = false, _objects_once = 0;
	}
}
