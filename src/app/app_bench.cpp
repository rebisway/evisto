// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Speed test of the drawing: the camera flies from slide to slide while the frames are timed, without waiting for the vertical
// blank. Run it with each graphics API to compare them: evisto --renderer opengl|vulkan --script bench.txt (see docs/MANUAL.en.md).

#include "app/app.h"
#include "app/export_manager.h"
#include "common/logger.h"
#include "imgui_app_render.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstdio>
#include <numeric>

namespace ui
{
	static constexpr int warmup_frames = 60;			// the fonts and the textures are made, the window settles
	static constexpr int frames_per_flight = 45;		// one camera flight lasts about this many frames at full speed

	struct App::Bench
	{
		int warmup = warmup_frames;
		int left = 0, total = 0, since_flight = 0, slide = 0;
		double last = 0.0;
		std::vector<double> times;						// seconds per frame
	};

	void App::start_benchmark(int frames)
	{
		if (_bench || _export_manager->movie || _export_manager->job || _presentation.slides.empty())
			return;
		_bench = std::make_shared<Bench>();
		_bench->total = _bench->left = std::clamp(frames, 60, 20000);
		_bench->times.reserve((size_t)_bench->total);
		imgui_app::render::set_vsync(false);
	}

	// At the start of each frame
	void App::benchmark_frame()
	{
		if (!_bench)
			return;
		Bench& b = *_bench;
		const double now = glfwGetTime();
		if (b.warmup > 0)
		{
			b.warmup--;
			b.last = now;
			return;
		}
		if (b.since_flight == 0)
		{
			b.slide = (b.slide + 1) % (int)_presentation.slides.size();
			go_to(b.slide, -1);
		}
		b.since_flight = (b.since_flight + 1) % frames_per_flight;
		b.times.push_back(now - b.last);
		b.last = now;
		if (--b.left > 0)
			return;

		std::vector<double> sorted = b.times;
		std::sort(sorted.begin(), sorted.end());
		const double total = std::accumulate(sorted.begin(), sorted.end(), 0.0), n = (double)sorted.size();
		const double average = total / n * 1000.0, p95 = sorted[(size_t)(n * 0.95)] * 1000.0, worst = sorted.back() * 1000.0;
		const std::string device = imgui_app::render::device_name();
		char text[512];
		std::snprintf(text, sizeof text, "benchmark %s%s%s: %d frames, %.0f fps, average %.2f ms, 95%% under %.2f ms, worst %.2f ms",
			imgui_app::render::api_name(), device.empty() ? "" : " - ", device.c_str(), (int)n, 1000.0 / average, average, p95, worst);
		std::printf("%s\n", text);
		std::fflush(stdout);
		Logger::log(text);
		status(text);
		imgui_app::render::set_vsync(true);
		_bench.reset();
	}
}
