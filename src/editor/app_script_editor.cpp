// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Window of the code of a script, in creation mode: line numbers, the line at fault underlined, and the test beside it
// with the line run highlighted. The slide runs the code as it is typed.

#include "common/portable.h"
#include "app/app.h"
#include "app/document_manager.h"
#include "app/script_manager.h"
#include "app/runtime/core_simulation.h"
#include "script/pyscript.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "model/widgets/script.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <filesystem>
#include <cfloat>

namespace platform = imgui_app::platform;

namespace ui
{
	// The members of ui and io offered by the editor
	static const std::vector<Completion>& script_members()
	{
		static const std::vector<Completion> members = [] {
			std::vector<Completion> list = {
				{ "ui", "data", "dictionary saved with the presentation, common to its scripts" },
				{ "ui", "shared", "dictionary of the session, common to the scripts" },
				{ "io", "read", "read(channel, default=None): the value of a channel" },
				{ "io", "take", "take(channel): the next event received, True if it has no value, None if there is none" },
				{ "io", "write", "write(channel, value): sets a channel" },
				{ "io", "add", "add(channel, value): adds to a channel" },
				{ "io", "emit", "emit(channel, value=None): sends an event" },
				{ "io", "log", "log(*values): a line in the log of the application" } };
			for (const auto& [name, help] : pyscript::api())
				list.push_back({ "ui", name, help });
			std::sort(list.begin(), list.end(), [](const Completion& a, const Completion& b) { return a.name < b.name; });
			return list;
		}();
		return members;
	}

	struct Snippet
	{
		const char* label;
		const char* code;
	};
	static const Snippet snippets[] = {
		{ "SNIPPET_DRAW", "def draw(ui):\n    ui.text(\"Hello\")\n" },
		{ "SNIPPET_STEP", "def step(io):\n    io.write(\"result\", io.read(\"value\", 0.0) * 2)\n" },
		{ "SNIPPET_EVENT", "def step(io):\n    while (event := io.take(\"bang\")) is not None:\n        io.add(\"count\", 1)\n" },
		{ "SNIPPET_BUTTON", "def draw(ui):\n    if ui.button(\"Send\"):\n        ui.shared[\"sent\"] = ui.shared.get(\"sent\", 0) + 1\n" },
		{ "SNIPPET_CHART", "def draw(ui):\n    if ui.begin_chart(\"Signal\"):\n        ui.line(\"y\", [0, 1, 4, 9, 16])\n        ui.end_chart()\n" },
		{ "SNIPPET_PROPERTY", "def draw(ui):\n    gain = ui.property(\"gain\", 1.0)\n    ui.text(f\"Gain: {gain}\")\n" } };

	void App::open_script_editor()
	{
		_script_manager->show_script_editor = true;
		_script_manager->script_editor_focus = 2;
	}

	void App::insert_script_file(std::string source)
	{
		// the file is copied into the folder of the presentation, which must exist
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return;
		}
		if (source.empty())
		{
			const std::string filter = std::string(TR("FILTER_SCRIPT_FILE")) + '\0' + "*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tga;*.mp3;*.wav;*.m4a;*.aac;*.wma;*.flac" + '\0'
				+ TR("FILTER_ALL") + '\0' + "*.*" + '\0' + '\0';
			source = platform::open_file_dialog(filter.c_str());
		}
		if (source.empty())
			return;
		std::string error;
		const std::string relative = _presentation.import_asset(source, error);
		if (relative.empty())
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), source.c_str()), true);
			return;
		}
		_script_field.insert("\"" + relative + "\"");
		_script_manager->script_editor_focus = 1;
	}

	static std::filesystem::path module_path(const std::string& folder, const std::string& name)
	{
		return portable::utf8_path(folder) / "packages" / portable::utf8_path(name);
	}

	void App::close_module()
	{
		_script_manager->module_file.clear();
		_script_manager->module_text.clear();
		_script_manager->module_dirty = false;
	}

	void App::open_module(const std::string& name)
	{
		// what was typed in the file left is kept
		if (_script_manager->module_dirty && !write_module())
			return;
		close_module();
		if (name.empty())
			return;
		// the folder of the presentation holds the packages: it must exist
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return;
		}
		std::string relative = name;
		std::replace(relative.begin(), relative.end(), '\\', '/');
		if (relative.size() < 3 || relative.compare(relative.size() - 3, 3, ".py") != 0)
			relative += ".py";
		if (!model::Presentation::inside("packages/" + relative))
		{
			status(i18n::fmt(TR("MSG_SAVE_FAILED"), relative.c_str()), true);
			return;
		}
		const std::filesystem::path path = module_path(_presentation.folder(), relative);
		std::error_code ec;
		const bool exists = std::filesystem::exists(path, ec);
		if (exists)
		{
			std::ifstream in(path, std::ios::binary);
			if (!in)
			{
				status(i18n::fmt(TR("MSG_IMPORT_FAILED"), relative.c_str()), true);
				return;
			}
			_script_manager->module_text.assign(std::istreambuf_iterator<char>(in), {});
		}
		_script_manager->module_file = relative;
		_script_manager->module_folder = _presentation.folder();
		_script_manager->module_dirty = !exists;		// a new file is to be saved
		_script_manager->script_editor_focus = 1;
	}

	bool App::write_module()
	{
		const std::filesystem::path path = module_path(_script_manager->module_folder, _script_manager->module_file);
		std::error_code ec;
		std::filesystem::create_directories(path.parent_path(), ec);
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		out << _script_manager->module_text;
		out.close();
		if (!out)
		{
			status(i18n::fmt(TR("MSG_SAVE_FAILED"), _script_manager->module_file.c_str()), true);
			return false;
		}
		// a compiled copy of the same second and size would be taken for the new source
		std::filesystem::remove_all(path.parent_path() / "__pycache__", ec);
		_script_manager->module_dirty = false;
		// the scripts import it again
		pyscript::set_packages(std::string());
		pyscript::forget_all();
		_restart_simulation = true;
		return true;
	}

	void App::save_module()
	{
		if (!write_module())
			return;
		// a .evo file only holds the module once packed again
		if (DocumentManager::has_extension(document()))
			save();
		else
			status(i18n::fmt(TR("MSG_SAVED"), _script_manager->module_file.c_str()));
	}

	void App::script_modules()
	{
		const float em = ImGui::GetFontSize();
		const std::string current = _script_manager->module_file;
		ImGui::SetNextItemWidth(em * 16.0f);
		if (ImGui::BeginCombo("##module", current.empty() ? TR("SCRIPT_MAIN") : current.c_str(), ImGuiComboFlags_HeightLarge))
		{
			if (ImGui::Selectable(TR("SCRIPT_MAIN"), current.empty()))
				open_module("");
			// read only while the list is open: installed packages hold many files
			std::vector<std::string> files;
			if (!_presentation.folder().empty())
			{
				const std::filesystem::path root = portable::utf8_path(_presentation.folder()) / "packages";
				std::error_code ec;
				for (std::filesystem::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
					if (it->is_regular_file(ec) && it->path().extension() == ".py")
					{
						const std::u8string name = it->path().lexically_relative(root).generic_u8string();
						files.emplace_back(name.begin(), name.end());
					}
			}
			std::sort(files.begin(), files.end());
			for (const std::string& file : files)
				if (ImGui::Selectable(file.c_str(), file == current))
					open_module(file);
			ImGui::Separator();
			static char name[128] = "";
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::InputTextWithHint("##new", TR("SCRIPT_MODULE_NEW"), name, sizeof name, ImGuiInputTextFlags_EnterReturnsTrue) && name[0])
			{
				open_module(name);
				name[0] = '\0';
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndCombo();
		}
		if (!_script_manager->module_file.empty())
		{
			ImGui::SameLine();
			ImGui::BeginDisabled(!_script_manager->module_dirty);
			if (ImGui::Button(TR("BTN_MODULE_SAVE")))
				save_module();
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("%s", TR("BTN_MODULE_SAVE_TIP"));
		}
	}

	void App::script_editor()
	{
		if (!_script_manager->show_script_editor || !_editing || _presenting)
			return;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - em, vp->WorkPos.y + vp->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(std::min(em * 62.0f, vp->WorkSize.x * 0.65f), std::min(em * 40.0f, vp->WorkSize.y * 0.85f)), ImGuiCond_FirstUseEver);
		if (_script_manager->script_editor_focus == 2)
			ImGui::SetNextWindowFocus();
		zoom_begin(_script_manager->script_zoom);
		const std::string title = std::string(TR("DLG_SCRIPT_EDITOR")) + "###script_editor";
		if (!ImGui::Begin(title.c_str(), &_script_manager->show_script_editor))
		{
			ImGui::End();
			return;
		}

		// the scripts of the presentation: choosing one selects its widget
		model::Widget* widget = selected_widget();
		model::ScriptWidget* script = widget && widget->type() == model::WidgetType::Script ? static_cast<model::ScriptWidget*>(widget) : nullptr;
		auto name = [&](int slide, int element) {
			const std::string& t = _presentation.slides[slide].title;
			return std::to_string(slide + 1) + "." + std::to_string(element + 1) + (t.empty() ? "" : "  " + t);
		};
		ImGui::SetNextItemWidth(em * 22.0f);
		if (ImGui::BeginCombo("##script", script ? name(_slide, _widget).c_str() : TR("SCRIPT_CHOOSE"), ImGuiComboFlags_HeightLarge))
		{
			for (int i = 0; i < (int)_presentation.slides.size(); i++)
				for (int k = 0; k < (int)_presentation.slides[i].widgets.size(); k++)
				{
					model::Widget* w = _presentation.slides[i].widgets[k].get();
					if (w->type() != model::WidgetType::Script)
						continue;
					ImGui::PushID(w);
					if (ImGui::Selectable(name(i, k).c_str(), w == script))
					{
						go_to(i, k);								// in view, so that it runs
						script = static_cast<model::ScriptWidget*>(w);
						_script_manager->script_editor_focus = 1;
					}
					ImGui::PopID();
				}
			ImGui::EndCombo();
		}
		zoom_button(_script_manager->script_zoom);
		if (!script)
		{
			ImGui::End();
			return;
		}
		// the module opened belongs to the presentation it was read from
		if (!_script_manager->module_file.empty() && _script_manager->module_folder != _presentation.folder())
			close_module();
		ImGui::SameLine();
		script_modules();
		const bool module = !_script_manager->module_file.empty();
		std::string& code = module ? _script_manager->module_text : script->code;
		const bool read_only = !module && is_locked(_slide, _widget);
		ImGui::SameLine();
		ImGui::BeginDisabled(read_only);
		if (ImGui::Button(TR("BTN_SCRIPT_FILE")))
			insert_script_file("");
		ImGui::SetItemTooltip("%s", TR("BTN_SCRIPT_FILE_TIP"));
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_SNIPPETS")))
			ImGui::OpenPopup("##snippets");
		if (ImGui::BeginPopup("##snippets"))
		{
			for (const Snippet& snippet : snippets)
				if (ImGui::MenuItem(TR(snippet.label)))
				{
					// on a line of its own
					_script_field.insert((_script_field.caret().second > 1 ? "\n" : "") + std::string(snippet.code));
					_script_manager->script_editor_focus = 1;
				}
			ImGui::EndPopup();
		}
		ImGui::EndDisabled();

		// the syntax is read as it is typed; the other errors come from the last run
		int line = 0;
		std::string message;
		for (const pyscript::Finding& f : script_findings(code))
			if (f.kind == "syntax")
			{
				line = f.line;
				message = i18n::fmt(TR("RISK_SYNTAX"), f.detail.c_str());
			}
		if (message.empty() && !module && _script_manager->scripts_allowed)
			line = pyscript::error_line(script, message);

		const std::vector<pyscript::Step>* steps = !module && _script_manager->step_key == script ? pyscript::steps(script) : nullptr;
		const float status = ImGui::GetFrameHeightWithSpacing();
		ImGui::BeginChild("##test", ImVec2(em * 17.0f, -status), ImGuiChildFlags_ResizeX | ImGuiChildFlags_Borders);
		script_test(*script, false);
		ImGui::EndChild();
		ImGui::SameLine();

		_script_field.set_language("python");
		_script_field.view.on = true;
		_script_field.view.read_only = read_only;
		_script_field.view.current = steps && !steps->empty() ? (*steps)[std::clamp(_script_manager->step, 0, (int)steps->size() - 1)].line : 0;
		_script_field.view.error = line;
		_script_field.view.message = message;
		_script_field.view.completions = &script_members();
		_script_field.view.breakpoints = module ? nullptr : &_script_manager->breakpoints[script];
		ImGui::PushFont(_window.font("mono"), em);
		if (_script_manager->script_editor_focus > 0)
			_script_manager->script_editor_focus--, ImGui::SetNextWindowFocus();
		if (_script_field.edit("##code", code, ImVec2(-1.0f, -status), nullptr, false))
		{
			touch();
			if (module)
				_script_manager->module_dirty = true;
			else
				_script_manager->step_key = nullptr;								// the lines recorded are no longer these ones
		}
		ImGui::PopFont();

		// state of the script; a click goes to the line at fault
		if (message.empty())
			ImGui::TextDisabled("%s", TR("SCRIPT_OK"));
		else
		{
			const std::string text = (line > 0 ? std::string(TR("SCRIPT_LINE")) + " " + std::to_string(line) + " : " : std::string()) + message;
			ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg).x > 0.5f ? ImVec4(0.70f, 0.12f, 0.10f, 1.0f) : ImVec4(0.95f, 0.42f, 0.38f, 1.0f));
			if (ImGui::Selectable(text.c_str(), false, 0, ImVec2(ImGui::GetContentRegionAvail().x - em * 14.0f, 0.0f)) && line > 0)
			{
				_script_field.go_to_line(line);
				_script_manager->script_editor_focus = 1;
			}
			ImGui::PopStyleColor();
			if (line > 0 && ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("SCRIPT_GO_ERROR"));
		}
		const auto [row, column] = _script_field.caret();
		std::string place = i18n::fmt(TR("SCRIPT_CARET"), std::to_string(row).c_str(), std::to_string(column).c_str());
		// the time the script takes, before the place of the caret
		for (const auto& [key, ms] : { std::pair{ "SCRIPT_TIME_STEP", _simulation->step_time(script->code) }, std::pair{ "SCRIPT_TIME_DRAW", pyscript::draw_time(script) } })
			if (ms >= 0.0)
			{
				char value[24];
				std::snprintf(value, sizeof value, "%.2f", ms);
				place = i18n::fmt(TR(key), value) + "    " + place;
			}
		ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize(place.c_str()).x);
		ImGui::TextDisabled("%s", place.c_str());
		ImGui::End();
	}
}
