// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/gpu_test.h"
#include "common/portable.h"
#include "imgui_app.h"
#include "imgui_app_platform.h"
#include "imgui_app_render.h"
#ifdef _WIN32
#include <windows.h>			// before GLFW, which defines APIENTRY when it is not
#endif
#include <GLFW/glfw3.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <thread>
#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace platform = imgui_app::platform;

namespace gpu_test
{
	namespace
	{
		constexpr double warmup = 1.0, measured = 3.0;		// seconds
		constexpr int per_frame = 16;						// pictures computed between two shown, so that showing them weighs little

		// a fixed amount of work for every pixel; param[0].x changes so that no picture is the same as the one before
		constexpr const char* heavy = R"(vec4 shade(vec2 uv)
{
    vec2 c = uv * 2.5 - vec2(1.75, 1.25), z = c + 0.001 * sin(param[0].x);
    float n = 0.0;
    for (int i = 0; i < 400; i++)
    {
        z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        z = clamp(z, -4.0, 4.0);
        n += step(dot(z, z), 4.0);
    }
    return vec4(vec3(n / 400.0), 1.0);
}
)";

		std::filesystem::path path_of(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }

		class Test : public imgui_app::Application
		{
		public:
			Test(imgui_app::Window& window, const std::string& card, const std::string& file) : _window(window), _card(card), _file(file) {}

			void frame() override
			{
				if (!_shader)
				{
					imgui_app::render::set_vsync(false);
					_shader = imgui_app::render::create_shader(heavy);
					_target = imgui_app::render::create_target(512, 512);
					_start = glfwGetTime();
				}
				const double now = glfwGetTime();
				// the card asked for, and no other one
				if (!_shader || !_target || !_target->valid() || imgui_app::render::device_name().rfind(_card, 0) != 0)
				{
					glfwSetWindowShouldClose(_window.handle(), 1);
					return;
				}
				const std::array<float, imgui_app::render::shader_params> params{ (float)now };
				for (int i = 0; i < per_frame; i++)
					_target->shade(_shader, params.data());
				ImGui::GetBackgroundDrawList()->AddImage(_target->texture(), ImVec2(0.0f, 0.0f), ImGui::GetIO().DisplaySize, _target->uv0(), _target->uv1());
				if (now - _start < warmup)
					return;
				if (_from == 0.0)
					_from = now;
				else
					_frames++;
				if (now - _from >= measured)
				{
					std::ofstream(path_of(_file)) << _frames * per_frame / (now - _from);
					glfwSetWindowShouldClose(_window.handle(), 1);
				}
			}

			void closing() override
			{
				_target.reset();
				imgui_app::render::destroy_shader(_shader);
			}

		private:
			imgui_app::Window& _window;
			std::string _card, _file;
			imgui_app::render::Shader _shader = 0;
			std::unique_ptr<imgui_app::render::Target> _target;
			double _start = 0.0, _from = 0.0;
			int _frames = 0;
		};

		std::mutex mutex;
		State current;

		// Runs the measuring process and reads its answer; 0 when it gave none
		double measure(const std::string& card)
		{
			const std::string file = platform::combine(portable::data_folder(), "gpu_test.txt");
			std::error_code error;
			std::filesystem::remove(path_of(file), error);
#ifdef _WIN32
			const std::filesystem::path program = path_of(platform::executable_folder()) / "evisto.exe";
			const std::wstring file_wide = path_of(file).wstring(), card_wide = path_of(card).wstring();
			std::wstring line = L"\"" + program.wstring() + L"\" --gpu-test \"" + card_wide + L"\" \"" + file_wide + L"\"";
			STARTUPINFOW info{ sizeof(info) };
			PROCESS_INFORMATION process{};
			if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &info, &process))
				return 0.0;
			if (WaitForSingleObject(process.hProcess, 30000) == WAIT_TIMEOUT)
				TerminateProcess(process.hProcess, 1);
			CloseHandle(process.hThread);
			CloseHandle(process.hProcess);
#else
			const std::string program = platform::combine(platform::executable_folder(), "evisto");
			const pid_t child = fork();
			if (child < 0)
				return 0.0;
			if (child == 0)
			{
				alarm(30);								// a driver which hangs does not keep the process
				execl(program.c_str(), program.c_str(), "--gpu-test", card.c_str(), file.c_str(), (char*)nullptr);
				_exit(1);
			}
			int status = 0;
			waitpid(child, &status, 0);
#endif
			double speed = 0.0;
			std::ifstream(path_of(file)) >> speed;
			std::filesystem::remove(path_of(file), error);
			return speed;
		}
	}

	int run(const std::string& card, const std::string& file)
	{
		imgui_app::Config config;
		config.title = "Evisto - " + card;
		config.width = 640, config.height = 480;
		config.renderer = imgui_app::Renderer::Vulkan;
		config.graphics_card = card;
		return imgui_app::run(config, [&](imgui_app::Window& window) { return std::make_unique<Test>(window, card, file); });
	}

	void start(const std::vector<std::string>& cards)
	{
		{
			std::lock_guard<std::mutex> lock(mutex);
			if (current.running)
				return;
			current = State{ true, cards, {} };
		}
		std::thread([cards] {
			for (const std::string& card : cards)
			{
				const double speed = measure(card);
				std::lock_guard<std::mutex> lock(mutex);
				current.speeds.push_back(speed);
			}
			std::lock_guard<std::mutex> lock(mutex);
			current.running = false;
		}).detach();
	}

	State state()
	{
		std::lock_guard<std::mutex> lock(mutex);
		return current;
	}
}
