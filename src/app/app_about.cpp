// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Icon of the windows and the About box

#include "app/app.h"
#include "common/i18n.h"
#include "common/version.h"
#include "script/pyhost.h"
#include "imgui_app_platform.h"
#include "imgui_app_render.h"
#include "stb/stb_image.h"
#include <GLFW/glfw3.h>
#include <vector>

namespace platform = imgui_app::platform;

namespace ui
{
	static std::string icon_file(int size)
	{
		return platform::combine(platform::combine(platform::executable_folder(), "icons"), "evisto-" + std::to_string(size) + ".png");
	}

	// On Windows the executable takes its icon from evisto.rc; the window needs its own, as on Linux
	void App::set_icon(GLFWwindow* window)
	{
		std::vector<unsigned char*> pixels;
		std::vector<GLFWimage> images;
		for (int size : { 16, 32, 48, 256 })
		{
			int w, h, n;
			unsigned char* data = stbi_load(icon_file(size).c_str(), &w, &h, &n, 4);
			if (data)
			{
				pixels.push_back(data);
				images.push_back({ w, h, data });
			}
		}
		if (!images.empty())
			glfwSetWindowIcon(window, (int)images.size(), images.data());
		for (unsigned char* p : pixels)
			stbi_image_free(p);
	}

	void App::about_window()
	{
		if (_open_about)
		{
			_open_about = false;
			ImGui::OpenPopup("###about");
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		const std::string title = std::string(TR("ABOUT_TITLE")) + "###about";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
			return;
		const float base = ImGui::GetFontSize();
		const view::Texture& icon = _textures.get(icon_file(256));
		if (icon.valid())
		{
			ImGui::Image(icon.ref(), ImVec2(base * 4.5f, base * 4.5f));
			ImGui::SameLine();
		}
		ImGui::BeginGroup();
		ImGui::Spacing();
		ImGui::PushFont(nullptr, base * 1.8f);
		ImGui::TextUnformatted("Evisto");
		ImGui::PopFont();
		ImGui::Text("%s", i18n::fmt(TR("ABOUT_VERSION"), EVISTO_VERSION, __DATE__).c_str());
		if (ImGui::IsWindowAppearing())
		{
			std::string error;
			pyhost::initialize(error);
		}
		const std::string python = pyhost::version();
		if (!python.empty())
			ImGui::TextDisabled("Python %s", python.c_str());
		else
			ImGui::TextDisabled("%s", TR("ABOUT_PYTHON_MISSING"));
		const std::string device = imgui_app::render::device_name();
		ImGui::TextDisabled("%s%s%s", imgui_app::render::api_name(), device.empty() ? "" : " - ", device.c_str());
		ImGui::EndGroup();
		ImGui::Spacing();
		ImGui::PushTextWrapPos(base * 30.0f);
		ImGui::Text("\xC2\xA9 2026 %s - %s", EVISTO_AUTHOR, EVISTO_URL);
		ImGui::TextDisabled("%s", TR("ABOUT_LICENSE"));
		ImGui::Separator();
		ImGui::TextUnformatted(TR("ABOUT_COMPONENTS"));
		ImGui::TextDisabled("Dear ImGui and ImPlot (MIT), GLFW (zlib), volk (MIT), VulkanMemoryAllocator (MIT), Vulkan-Headers (Apache 2.0), md4c (MIT), imgui-md and imgui-prose (MIT), Hunspell (MPL/GPL/LGPL), "
			"grammar-engine and Grammalecte lexicon (MPL 2.0), stb (public domain)");
		ImGui::TextDisabled("DejaVu fonts (free license), Roboto (Apache 2.0)");
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		const float w = base * 8.0f;
		ImGui::SetCursorPosX((ImGui::GetWindowWidth() - w) * 0.5f);
		if (ImGui::Button(TR("BTN_CLOSE"), ImVec2(w, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}
