// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The window of the modules: those installed and those of the list of evisto-modules

#include "app/app.h"
#include "model/widgets/connection.h"
#include "app/script_manager.h"
#include "common/secret.h"
#include "common/update_check.h"
#include "data/live.h"
#include "devices/net/database.h"
#include "imgui_app_platform.h"
#include "devices/module_install.h"
#include <map>

namespace ui
{
	// The modules of a presentation are the drivers of its database connections; a missing one is offered at its opening
	void App::check_modules()
	{
		const std::vector<std::string> present = net::Database::drivers();
		_missing_modules.clear();
		data::live::clear();
		bool unlocked = false;
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Connection)
				{
					const auto& c = static_cast<const model::ConnectionWidget&>(*widget);
					unlocked = unlocked || (!c.secret.empty() && !c.locked);
				}
		if (!unlocked)
			secret::forget();
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() != model::WidgetType::Connection)
					continue;
				const auto& c = static_cast<const model::ConnectionWidget&>(*widget);
				if (c.protocol == model::ConnectionWidget::Protocol::Database && std::find(present.begin(), present.end(), c.driver) == present.end())
					_missing_modules.insert(c.driver);
			}
		if (!_missing_modules.empty())
			_open_modules = true;
	}

	void App::modules_window()
	{
		static std::string failure;		// of the last removal or installation from a file
		static std::string unsigned_package;		// waiting for the confirmation of the user
		// after the other questions of an opening, such as the review of the scripts
		if (_open_modules && !_script_manager->open_scripts_dialog && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
		{
			_open_modules = false;
			failure.clear(), unsigned_package.clear();
			modules::list();
			ImGui::OpenPopup("###modules");
		}
		const float base = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(base * 36.0f, base * 18.0f), ImGuiCond_Appearing);
		const std::string title = std::string(TR("MODULES_TITLE")) + "###modules";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_NoSavedSettings))
			return;

		// by name: the installed version and the one of the list
		std::map<std::string, std::pair<std::string, std::string>> rows;
		for (const modules::Entry& e : modules::local())
			rows[e.name].first = e.version;
		for (const modules::Entry& e : modules::catalog())
			rows[e.name].second = e.version;

		std::string missing;
		const std::vector<std::string> present = net::Database::drivers();
		for (const std::string& name : _missing_modules)
			if (std::find(present.begin(), present.end(), name) == present.end())
			{
				rows[name];
				missing += (missing.empty() ? "" : ", ") + name;
			}
		if (!missing.empty())
			ImGui::TextWrapped("%s %s", TR("MODULES_MISSING"), missing.c_str());

		const bool busy = modules::downloading();
		if (ImGui::BeginTable("##modules", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH))
		{
			ImGui::TableSetupColumn(TR("MODULES_NAME"));
			ImGui::TableSetupColumn(TR("MODULES_INSTALLED"));
			ImGui::TableSetupColumn(TR("MODULES_AVAILABLE"));
			ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, base * 14.0f);
			ImGui::TableHeadersRow();
			for (const auto& [name, versions] : rows)
			{
				const auto& [installed, available] = versions;
				ImGui::PushID(name.c_str());
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(name.c_str());
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(installed.empty() ? "-" : installed.c_str());
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(available.empty() ? "-" : available.c_str());
				ImGui::TableNextColumn();
				ImGui::BeginDisabled(busy);
				if (!available.empty() && (installed.empty() || update::newer(available, installed)))
				{
					if (ImGui::Button(TR(installed.empty() ? "BTN_INSTALL" : "BTN_UPDATE")))
						failure.clear(), modules::download(name);
					ImGui::SameLine();
				}
				if (!installed.empty() && ImGui::Button(TR("BTN_UNINSTALL")))
				{
					failure.clear();
					modules::remove(name, failure);
				}
				ImGui::EndDisabled();
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		if (busy)
			ImGui::TextUnformatted(TR("MODULE_DOWNLOADING"));
		else if (const std::string error = failure.empty() ? modules::download_error() : failure; !error.empty())
			ImGui::TextWrapped("%s", error.c_str());
		else if (rows.empty())
			ImGui::TextUnformatted(TR("MODULES_NONE"));

		ImGui::BeginDisabled(busy);
		if (ImGui::Button(TR("BTN_REFRESH_LIST")))
			failure.clear(), modules::list();
		ImGui::EndDisabled();
		ImGui::SameLine();
		// a module written by someone else: a package chosen on this computer
		if (ImGui::Button(TR("BTN_INSTALL_FILE")))
		{
			const std::string filter = std::string("Module (*.zip)") + '\0' + "*.zip" + '\0' + '\0';
			const std::string file = imgui_app::platform::open_file_dialog(filter.c_str());
			failure.clear(), unsigned_package.clear();
			if (file.empty())
				;
			else if (modules::is_signed(file))
				modules::install(file, failure);
			else
				unsigned_package = file;
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_CLOSE")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
			ImGui::CloseCurrentPopup();
		if (!unsigned_package.empty())
		{
			ImGui::Separator();
			ImGui::TextWrapped("%s\n%s", TR("MODULES_UNSIGNED"), unsigned_package.c_str());
			if (ImGui::Button(TR("BTN_INSTALL_ANYWAY")))
			{
				modules::install(unsigned_package, failure, true);
				unsigned_package.clear();
			}
			ImGui::SameLine();
			if (ImGui::Button(TR("BTN_NO_INSTALL")))
				unsigned_package.clear();
		}
		ImGui::EndPopup();
	}
}
