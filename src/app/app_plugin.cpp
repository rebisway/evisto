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
#include "app/widget_export.h"
#include "app/widget_files.h"
#include "devices/connection_manager.h"
#include "editor/widgets_window.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/zip.h"
#include "imgui_app_platform.h"
#include "imgui_md.h"
#include "model/widgets/script.h"
#include <cfloat>
#include <filesystem>
#include <cctype>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	static constexpr const char* plugin_file = "widgets.json";
	static constexpr const char* plugin_extension = WidgetFiles::extension;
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
			ok = platform::write_text(platform::combine(folder, WidgetFiles::manifest_name), json::dump(kept.to_json()) + "\n");
		}
		if (ok && !thumbnail.empty())
		{
			std::error_code copied;
			fs::copy_file(portable::utf8_path(thumbnail), portable::utf8_path(platform::combine(folder, WidgetFiles::thumbnail_name)), fs::copy_options::overwrite_existing, copied);
			ok = !copied;
		}
		if (ok)
			ok = zip::pack(folder, file, error);
		std::error_code ignored;
		fs::remove_all(portable::utf8_path(folder), ignored);
		_widget_files->forget(file);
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
		if (!platform::read_text(platform::combine(folder, WidgetFiles::manifest_name), manifest_text) || !json::parse(manifest_text, manifest) || manifest.type != json::Value::Object)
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
		model::PluginInfo info;
		const std::string language = i18n::current();
		const auto& widgets = _presentation.slides[_slide].widgets;
		// a widget that came from a file gives back its manifest; otherwise the comment at the top of a script starts the guide
		for (int i : selected)
			if (widgets[i]->plugin.type == json::Value::Object)
			{
				info = model::PluginInfo::from_json(widgets[i]->plugin);
				break;
			}
		if (info.empty())
			for (int i : selected)
				if (widgets[i]->type() == model::WidgetType::Script)
				{
					const std::string guide = leading_comment(static_cast<const model::ScriptWidget&>(*widgets[i]).code);
					if (!guide.empty())
						info.guide[language] = guide;
					break;
				}
		_widget_export->open(info, language);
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
		_widget_export->set_picture(rgba, width, height);
	}

	// The scripts draw their controls in windows of their own: they are laid out at the size of the picture for a few frames
	// (page_windows), and the picture is taken once they have settled
	void App::plugin_capture_step()
	{
		if (!_widget_export->capturing() || _export_manager->job)
			return;
		const std::vector<int> selected = selection();
		if (selected.empty())
			return;
		if (!_widget_export->capture_due())
		{
			_export_manager->page_tight = true;
			page_windows(_slide, -1, thumbnail_side, thumbnail_side);
			_export_manager->page_tight = false;
			return;
		}
		capture_plugin_thumbnail();
		_widget_export->end_capture();
	}

	void App::plugin_export_window()
	{
		if (!_widget_export->is_open())
			return;
		if (selection().empty() || _presenting)
		{
			_widget_export->close();
			return;
		}
		const WidgetExportWindow::Choice choice = _widget_export->draw(_textures, [this](const std::string& text) { status(text, true); });
		if (choice == WidgetExportWindow::Choice::None)
			return;
		const bool keep = choice == WidgetExportWindow::Choice::Keep;
		const model::PluginInfo info = _widget_export->info();
		const std::string target = keep ? _widget_files->place_for(info, _widget_export->language()) : std::string();
		if (export_plugin(target, &info, _widget_export->picture()))
		{
			_widget_export->close();
			_widget_files->load();
			_widgets_window->reread();
			if (keep)
				_widgets_window->show_own();
		}
	}
}
