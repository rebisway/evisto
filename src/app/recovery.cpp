// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/recovery.h"
#include "app/document_manager.h"
#include "common/i18n.h"
#include "common/json.h"
#include "common/logger.h"
#include "common/portable.h"
#include "imgui.h"
#include "imgui_app_platform.h"
#include "model/presentation.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <utility>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	static constexpr double interval = 20.0;		// seconds between two copies
	static const std::string prefix = "recovery-";

	std::string Recovery::path() const
	{
		return platform::combine(_folder, prefix + std::to_string(DocumentManager::this_process()) + ".json");
	}

	void Recovery::tick(bool modified, const std::string& document, const model::Presentation& presentation)
	{
		if (!modified)
		{
			_due = ImGui::GetTime() + interval;
			if (_written)
				forget();
			return;
		}
		if (ImGui::GetTime() < _due)
			return;
		_due = ImGui::GetTime() + interval;
		const json::Value copy = json::Value::object().set("document", json::Value::of(document)).set("presentation", presentation.to_json());
		// written beside then renamed: a crash while writing keeps the former copy
		const fs::path file = portable::utf8_path(path()), temporary = portable::utf8_path(path() + ".tmp");
		std::ofstream out(temporary, std::ios::binary);
		out << json::dump(copy, false);
		out.close();
		std::error_code error;
		if (out)
			fs::rename(temporary, file, error);
		if (!out || error)
			Logger::warning("cannot write " + path());
		else
			_written = true;
	}

	void Recovery::forget()
	{
		std::error_code ignored;
		fs::remove(portable::utf8_path(path()), ignored);
		_written = false;
	}

	void Recovery::taken_over(const std::string& file)
	{
		std::error_code ignored;
		fs::remove(portable::utf8_path(file), ignored);
		_due = 0.0;
	}

	void Recovery::find()
	{
		std::error_code error;
		for (fs::directory_iterator it(portable::utf8_path(_folder), error), end; !error && it != end; it.increment(error))
		{
			const std::u8string name8 = it->path().filename().u8string();
			const std::string name(name8.begin(), name8.end());
			if (name.rfind(prefix, 0) != 0 || it->path().extension() != ".json")
				continue;
			const long process = std::atol(name.c_str() + prefix.size());
			if (process > 0 && !DocumentManager::process_runs(process))
			{
				const std::u8string path = it->path().u8string();
				_found.assign(path.begin(), path.end());
				return;
			}
		}
	}

	std::string Recovery::draw()
	{
		const char* id = "###recovery";
		if (!_found.empty() && !ImGui::IsPopupOpen(id) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId))
			ImGui::OpenPopup(id);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal((std::string(TR("DLG_RECOVERY")) + id).c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			return {};
		std::string restored;
		ImGui::TextUnformatted(TR("MSG_RECOVERY"));
		ImGui::Spacing();
		if (ImGui::Button(TR("BTN_RESTORE")))
		{
			restored = std::exchange(_found, {});
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE")))
		{
			std::error_code ignored;
			fs::remove(portable::utf8_path(_found), ignored);
			_found.clear();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return restored;
	}
}
