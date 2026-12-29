// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets as plugins: the selected widgets, with their scripts and the files they use, are written into one .evw file, and
// read back into the slide of another presentation. The file is a zip:
//   widgets.json   the widgets ("format", "widgets")
//   manifest.json  name, description and guide in each language, author, version (model::PluginInfo)
//   thumbnail.png  the picture of the library
//   assets/        the files the widgets use
// The scripts of a plugin wait for the review of the user, as every script that comes from outside.

#include "app/app.h"
#include <random>
#include "model/rename.h"
#include "common/portable.h"
#include "app/link_manager.h"
#include "app/export_manager.h"
#include "app/script_manager.h"
#include "devices/connection_manager.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/zip.h"
#include "imgui_app_platform.h"
#include "imgui_md.h"
#include "imgui_widgets.h"
#include "app/fields.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"
#include "stb/stb_image.h"
#include "model/widgets/script.h"
#include <cfloat>
#include <cstring>
#include <filesystem>
#include <cctype>
#include <iterator>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;
namespace w = imgui_widgets;

namespace ui
{
	static constexpr const char* plugin_file = "widgets.json";
	static constexpr const char* manifest_file = "manifest.json";
	static constexpr const char* thumbnail_file = "thumbnail.png";
	static constexpr const char* plugin_extension = ".evw";
	static constexpr int thumbnail_side = 768;		// sharp in the large picture of the library

	static bool has_extension(const std::string& path)
	{
		const size_t n = std::char_traits<char>::length(plugin_extension);
		if (path.size() <= n)
			return false;
		std::string end = path.substr(path.size() - n);
		std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return end == plugin_extension;
	}

	static bool write_png(const std::string& path, const uint8_t* rgba, int width, int height)
	{
		return stbi_write_png(path.c_str(), width, height, 4, rgba, width * 4) != 0;
	}

	// The comment at the top of a script, without its # signs: the first draft of a guide
	static std::string leading_comment(const std::string& code)
	{
		std::string out;
		size_t at = 0;
		while (at < code.size())
		{
			const size_t end = std::min(code.find('\n', at), code.size());
			std::string line = code.substr(at, end - at);
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (line.rfind('#', 0) != 0)
				break;
			line.erase(0, line.find_first_not_of("# "));
			out += line + "\n";
			at = end + 1;
		}
		return out;
	}

	bool App::export_plugin(const std::string& path, const model::PluginInfo* info, const std::string& thumbnail)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return false;
		const std::vector<int> selected = selection();
		if (selected.empty())
		{
			status(TR("MSG_PLUGIN_SELECT"), true);
			return false;
		}
		std::string file = path;
		if (file.empty())
		{
			const std::string filter = std::string(TR("FILTER_PLUGIN")) + '\0' + "*" + plugin_extension + '\0' + '\0';
			file = platform::save_file_dialog(filter.c_str(), "widget" + std::string(plugin_extension));
			if (file.empty())
				return false;
		}
		if (!has_extension(file))
			file += plugin_extension;

		// the widgets, and a copy of the files they use in a working folder that is packed
		model::Presentation holder;
		const std::string folder = new_work_folder();
		holder.use_folder(folder);
		json::Value list = json::Value::array();
		for (int i : selected)
		{
			json::Value w = _presentation.slides[_slide].widgets[i]->to_json();
			// the manifest of the file is the one that counts: the widgets do not carry an older one
			w.members.erase(std::remove_if(w.members.begin(), w.members.end(), [](const auto& m) { return m.first == "plugin"; }), w.members.end());
			bring_files(w, _presentation.folder(), holder);
			list.add(std::move(w));
		}
		json::Value root = json::Value::object();
		root.set("format", 1).set("widgets", std::move(list));
		std::string error;
		bool ok = platform::make_directories(platform::combine(folder, model::Presentation::assets_folder))
			&& platform::write_text(platform::combine(folder, plugin_file), json::dump(root) + "\n");
		if (ok && info && !info->empty())
		{
			model::PluginInfo kept = *info;
			// a component given another name than the one it came with is a new one
			for (int i : selected)
			{
				const model::PluginInfo from = model::PluginInfo::from_json(_presentation.slides[_slide].widgets[i]->plugin);
				if (!kept.id.empty() && from.id == kept.id && from.name != kept.name)
					kept.id.clear();
			}
			if (kept.id.empty())
			{
				std::random_device random;
				char id[17];
				std::snprintf(id, sizeof id, "%08x%08x", random(), random());
				kept.id = id;
			}
			ok = platform::write_text(platform::combine(folder, manifest_file), json::dump(kept.to_json()) + "\n");
		}
		if (ok && !thumbnail.empty())
		{
			std::error_code copied;
			fs::copy_file(portable::utf8_path(thumbnail), portable::utf8_path(platform::combine(folder, thumbnail_file)), fs::copy_options::overwrite_existing, copied);
			ok = !copied;
		}
		if (ok)
			ok = zip::pack(folder, file, error);
		std::error_code ignored;
		fs::remove_all(portable::utf8_path(folder), ignored);
		_plugin_meta.erase(file);
		if (!ok)
		{
			Logger::error("Widget file: " + error);
			status(i18n::fmt(TR("MSG_PLUGIN_EXPORT_FAILED"), file.c_str()), true);
			return false;
		}
		status(i18n::fmt(TR("MSG_PLUGIN_EXPORTED"), file.c_str()));
		return true;
	}

	bool App::import_plugin(const std::string& path)
	{
		std::string file = path;
		if (file.empty())
		{
			const std::string filter = std::string(TR("FILTER_PLUGIN")) + '\0' + "*" + plugin_extension + '\0' + '\0';
			file = platform::open_file_dialog(filter.c_str());
			if (file.empty())
				return false;
		}
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
		{
			status(TR("MSG_PASTE_SLIDE_FIRST"), true);
			return false;
		}
		// the files are copied into the presentation, which must exist
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return false;
		}
		const std::string folder = new_work_folder();
		std::string error, text;
		json::Value root;
		bool ok = zip::unpack(file, folder, plugin_file, error) && platform::read_text(platform::combine(folder, plugin_file), text) && json::parse(text, root);
		if (!ok || root.get("widgets").items.empty())
		{
			std::error_code ignored;
			fs::remove_all(portable::utf8_path(folder), ignored);
			Logger::error("Widget file " + file + ": " + (error.empty() ? "not a widget file" : error));
			status(i18n::fmt(TR("MSG_PLUGIN_IMPORT_FAILED"), file.c_str()), true);
			return false;
		}
		model::bound_numbers(root);
		// each widget keeps the manifest, so that its guide is at hand once the file is gone
		json::Value manifest;
		std::string manifest_text;
		if (!platform::read_text(platform::combine(folder, manifest_file), manifest_text) || !json::parse(manifest_text, manifest) || manifest.type != json::Value::Object)
			manifest = json::Value();
		std::vector<std::unique_ptr<model::Widget>> added;
		for (json::Value w : root.get("widgets").items)
		{
			bring_files(w, folder, _presentation);
			if (auto widget = model::Widget::from_json(w))
			{
				if (manifest.type == json::Value::Object)
					widget->plugin = manifest;
				added.push_back(std::move(widget));
			}
		}
		std::error_code ignored;
		fs::remove_all(portable::utf8_path(folder), ignored);
		if (added.empty())
			return false;
		const bool scripts = has_script(root);
		if (has_connection(root))
			_connection_manager->set_allowed(false);					// asked again for the ones of others
		// each insertion of a component has ports of its own: those already taken in the presentation are renamed
		const std::set<std::string> used = channel_names();
		std::set<const model::Widget*> before;
		for (const auto& widget : _presentation.slides[_slide].widgets)
			before.insert(widget.get());
		insert_widgets(std::move(added));
		std::vector<int> inserted;
		const auto& widgets = _presentation.slides[_slide].widgets;
		for (int i = 0; i < (int)widgets.size(); i++)
			if (!before.count(widgets[i].get()))
				inserted.push_back(i);
		_channels_checked = -1.0;
		refresh_channel_rows();
		const std::map<std::string, std::string> names = fresh_names(inserted, used);
		for (int i : inserted)
			for (const auto& [from, to] : names)
				model::rename_channel(*widgets[i], from, to);
		_channels_checked = -1.0;
		_presentation.apply_styles();
		touch();
		if (scripts)
			_script_manager->scripts_allowed = _script_manager->scripts_trusted = false, _script_manager->open_scripts_dialog = true;	// the scripts of others are reviewed first
		status(i18n::fmt(TR("MSG_PLUGIN_IMPORTED"), platform::file_name(file).c_str()));
		return true;
	}

	// The manifest and the thumbnail of a widget file, read once: the thumbnail is extracted into a working folder of the session
	const App::PluginMeta& App::plugin_meta(const std::string& file)
	{
		if (const auto it = _plugin_meta.find(file); it != _plugin_meta.end())
			return it->second;
		PluginMeta& meta = _plugin_meta[file];
		if (_plugin_cache.empty())
			_plugin_cache = new_work_folder();
		const std::string stem = std::to_string(_plugin_meta.size()) + "-" + std::to_string(_plugin_serial++);
		std::string error, text;
		json::Value value;
		const std::string manifest = platform::combine(_plugin_cache, stem + ".json");
		if (zip::extract_file(file, manifest_file, manifest, error) && platform::read_text(manifest, text) && json::parse(text, value))
			meta.info = model::PluginInfo::from_json(value);
		const std::string picture = platform::combine(_plugin_cache, stem + ".png");
		if (zip::extract_file(file, thumbnail_file, picture, error))
			meta.thumbnail = picture;
		return meta;
	}

	void App::show_plugin_guide(const model::PluginInfo& info)
	{
		const std::string language = i18n::current();
		const std::string guide = model::PluginInfo::pick(info.guide, language);
		if (guide.empty())
			return;
		if (!_link_manager->doc)
			_link_manager->doc = ImGuiMd::CreateDocument();
		const std::string name = model::PluginInfo::pick(info.name, language);
		_link_manager->doc_path = platform::combine(new_work_folder(), (name.empty() ? std::string(TR("WDG_GUIDE")) : name) + " - " + TR("WDG_GUIDE"));
		_link_manager->doc_text = guide;
		ImGuiMd::SetText(_link_manager->doc, _link_manager->doc_text.data(), _link_manager->doc_text.data() + _link_manager->doc_text.size());
		_link_manager->doc_widget = false;
		_link_manager->doc_open = _link_manager->doc_focus = true;
	}

	// ---- Window of the export ----

	void App::open_plugin_export()
	{
		const std::vector<int> selected = selection();
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || selected.empty())
		{
			status(TR("MSG_PLUGIN_SELECT"), true);
			return;
		}
		_plugin_draft = PluginDraft();
		_plugin_draft.open = true;
		_plugin_draft.language = i18n::current();
		const auto& widgets = _presentation.slides[_slide].widgets;
		// a widget that came from a file gives back its manifest; otherwise the comment at the top of a script starts the guide
		for (int i : selected)
			if (widgets[i]->plugin.type == json::Value::Object)
			{
				_plugin_draft.info = model::PluginInfo::from_json(widgets[i]->plugin);
				break;
			}
		if (_plugin_draft.info.empty())
			for (int i : selected)
				if (widgets[i]->type() == model::WidgetType::Script)
				{
					const std::string guide = leading_comment(static_cast<const model::ScriptWidget&>(*widgets[i]).code);
					if (!guide.empty())
						_plugin_draft.info.guide[_plugin_draft.language] = guide;
					break;
				}
		_plugin_draft.capture_until = ImGui::GetFrameCount() + page_settle + 1;
	}

	// The picture of the first selected widget, drawn as in the talk; the scripts need a few frames to show their controls
	void App::capture_plugin_thumbnail()
	{
		const std::vector<int> selected = selection();
		if (selected.empty())
			return;
		// the proportions of the selection, at most thumbnail_side on its longer side
		float lo_x = FLT_MAX, lo_y = FLT_MAX, hi_x = -FLT_MAX, hi_y = -FLT_MAX;
		for (int i : selected)
		{
			const model::Rect& f = _presentation.slides[_slide].widgets[i]->frame;
			lo_x = std::min(lo_x, f.x), lo_y = std::min(lo_y, f.y), hi_x = std::max(hi_x, f.x + f.w), hi_y = std::max(hi_y, f.y + f.h);
		}
		const float ratio = std::max(hi_x - lo_x, 1.0f) / std::max(hi_y - lo_y, 1.0f);
		const int width = ratio >= 1.0f ? thumbnail_side : std::max(16, (int)(thumbnail_side * ratio));
		const int height = ratio >= 1.0f ? std::max(16, (int)(thumbnail_side / ratio)) : thumbnail_side;
		std::vector<uint8_t> rgba;
		_export_manager->page_tight = true;
		const bool drawn = render_page(_slide, -1, width, height, rgba);	// the whole slide, so that no widget is dimmed
		_export_manager->page_tight = false;
		if (!drawn)
			return;
		for (size_t i = 3; i < rgba.size(); i += 4)
			rgba[i] = 255;
		if (_plugin_draft.folder.empty())
			_plugin_draft.folder = new_work_folder();
		// a new name each time: the textures are kept by path
		const std::string file = platform::combine(_plugin_draft.folder, "thumbnail-" + std::to_string(_plugin_serial++) + ".png");
		if (write_png(file, rgba.data(), width, height))
			_plugin_draft.thumbnail = file;
	}

	// The scripts draw their controls in windows of their own: they are laid out at the size of the picture for a few frames
	// (page_windows), and the picture is taken once they have settled
	void App::plugin_capture_step()
	{
		PluginDraft& d = _plugin_draft;
		if (!d.open || d.capture_until < 0 || _export_manager->job)
			return;
		const std::vector<int> selected = selection();
		if (selected.empty())
			return;
		if (ImGui::GetFrameCount() < d.capture_until)
		{
			_export_manager->page_tight = true;
			page_windows(_slide, -1, thumbnail_side, thumbnail_side);
			_export_manager->page_tight = false;
			return;
		}
		capture_plugin_thumbnail();
		d.capture_until = -1;
	}

	// A picture of the user as the thumbnail, written again as a PNG
	void App::choose_plugin_thumbnail()
	{
		const std::string filter = std::string(TR("FILTER_IMAGES")) + '\0' + "*.png;*.jpg;*.jpeg;*.bmp" + '\0' + '\0';
		const std::string file = platform::open_file_dialog(filter.c_str());
		if (file.empty())
			return;
		int width = 0, height = 0, channels = 0;
		unsigned char* pixels = stbi_load(file.c_str(), &width, &height, &channels, 4);
		if (!pixels)
		{
			status(i18n::fmt(TR("MSG_LINK_FAILED"), file.c_str()), true);
			return;
		}
		if (_plugin_draft.folder.empty())
			_plugin_draft.folder = new_work_folder();
		const std::string target = platform::combine(_plugin_draft.folder, "thumbnail-" + std::to_string(_plugin_serial++) + ".png");
		if (write_png(target, pixels, width, height))
			_plugin_draft.thumbnail = target, _plugin_draft.capture_until = -1;
		stbi_image_free(pixels);
	}

	void App::plugin_export_window()
	{
		PluginDraft& d = _plugin_draft;
		if (!d.open)
			return;
		if (selection().empty() || _presenting)
		{
			d.open = false;
			return;
		}
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(em * 44.0f, em * 36.0f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::Begin((std::string(TR("DLG_PLUGIN_EXPORT")) + "###plugin_export").c_str(), &d.open, ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::End();
			return;
		}
		// the thumbnail on the left, the texts on the right
		const float side = em * 10.0f;
		ImGui::BeginGroup();
		const ImVec2 at = ImGui::GetCursorScreenPos();
		const view::Texture& tex = d.thumbnail.empty() ? view::Texture() : _textures.get(d.thumbnail);
		ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + side, at.y + side), ImGui::GetColorU32(ImGuiCol_FrameBg));
		if (tex.valid())
		{
			const float k = std::min(side / tex.width, side / tex.height), tw = tex.width * k, th = tex.height * k;
			const ImVec2 o(at.x + (side - tw) * 0.5f, at.y + (side - th) * 0.5f);
			ImGui::GetWindowDrawList()->AddImage(tex.ref(), o, ImVec2(o.x + tw, o.y + th));
		}
		ImGui::Dummy(ImVec2(side, side));
		if (ImGui::Button(TR("BTN_PLUGIN_RECAPTURE"), ImVec2(side, 0.0f)))
			d.capture_until = ImGui::GetFrameCount() + page_settle + 1;
		ImGui::SetItemTooltip("%s", TR("BTN_PLUGIN_RECAPTURE_TIP"));
		if (ImGui::Button(TR("BTN_PLUGIN_PICTURE"), ImVec2(side, 0.0f)))
			choose_plugin_thumbnail();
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
				const bool filled = d.info.name.count(languages[i].first) || d.info.description.count(languages[i].first) || d.info.guide.count(languages[i].first);
				names.push_back(languages[i].second + (filled ? "  \xE2\x9C\x93" : ""));
				if (languages[i].first == d.language)
					current = i;
			}
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (w::combo("##plugin_language", names, current))
				d.language = languages[current].first;
			ImGui::SetItemTooltip("%s", TR("PROP_PLUGIN_LANGUAGE_TIP"));
			label_row("PROP_PLUGIN_NAME");
			ImGui::SetNextItemWidth(-FLT_MIN);
			w::input("##plugin_name", d.info.name[d.language], TR("PROP_PLUGIN_NAME"));
			label_row("PROP_PLUGIN_DESCRIPTION");
			multiline_field("##plugin_description", d.info.description[d.language], ImVec2(-FLT_MIN, em * 3.5f));
			label_row("PROP_PLUGIN_GUIDE");
			multiline_field("##plugin_guide", d.info.guide[d.language], ImVec2(-FLT_MIN, em * 11.0f));
			ImGui::SetItemTooltip("%s", TR("PROP_PLUGIN_GUIDE_TIP"));
			label_row("PROP_PLUGIN_AUTHOR");
			ImGui::SetNextItemWidth(-FLT_MIN);
			w::input("##plugin_author", d.info.author, "");
			label_row("PROP_PLUGIN_VERSION");
			ImGui::SetNextItemWidth(em * 6.0f);
			w::input("##plugin_version", d.info.version, "1.0");
			ImGui::EndTable();
		}
		ImGui::EndGroup();

		// the empty texts are not kept
		for (auto* texts : { &d.info.name, &d.info.description, &d.info.guide })
			for (auto it = texts->begin(); it != texts->end();)
				it = it->second.empty() && it->first != d.language ? texts->erase(it) : std::next(it);

		ImGui::Separator();
		const bool named = !model::PluginInfo::pick(d.info.name, d.language).empty();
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
			d.open = false;
		ImGui::End();

		if (keep || save_as)
		{
			model::PluginInfo info = d.info;
			for (auto* texts : { &info.name, &info.description, &info.guide })
				for (auto it = texts->begin(); it != texts->end();)
					it = it->second.empty() ? texts->erase(it) : std::next(it);
			std::string target;
			if (keep)
			{
				// in the library, under the name of the widget
				std::string stem;
				for (char c : model::PluginInfo::pick(info.name, d.language))
					stem += std::strchr("<>:\"/\\|?*", c) || (unsigned char)c < 32 ? '-' : c;
				std::error_code ignored;
				fs::create_directories(portable::utf8_path(own_widgets_root()), ignored);
				// a new version takes the place of the previous one
				target = own_widget(info.id);
				if (target.empty())
				{
					target = platform::combine(own_widgets_root(), stem + plugin_extension);
					for (int n = 2; platform::exists(target); n++)
						target = platform::combine(own_widgets_root(), stem + "-" + std::to_string(n) + plugin_extension);
				}
			}
			if (export_plugin(target, &info, d.thumbnail))
			{
				forget_widget_file(target);
				d.open = false;
				load_own_widgets();
				if (keep)
					_widgets_origin = 2;
			}
		}
	}
}
