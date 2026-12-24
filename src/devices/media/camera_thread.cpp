// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/media/camera_device.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <thread>

namespace media
{
	static std::atomic<bool> g_test{ false };

	// The threads of the cameras, joined at the end: a device takes a moment to close, which must not hold the window
	static std::mutex g_mutex;
	static std::vector<std::thread> g_threads;
	static std::map<std::string, std::shared_ptr<std::mutex>> g_devices;	// a camera opens once its former thread has closed it

	// Coloured bars, a disc that turns, and a white corner at the top left which shows a mirrored or upside-down picture
	static void run_test(Camera::State& s)
	{
		const int w = 1280, h = 720;
		std::vector<uint32_t> p((size_t)w * h);
		static const uint32_t bars[] = { 0xFFC8C8C8, 0xFFC8C83C, 0xFF3CC8C8, 0xFF3CC83C, 0xFFC83CC8, 0xFFC83C3C, 0xFF3C3CC8 };
		for (int frame = 0; !s.quit; frame++)
		{
			const double a = frame * 0.05, cx = w * 0.5 + 200.0 * std::cos(a), cy = h * 0.5 + 200.0 * std::sin(a);
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
					p[(size_t)y * w + x] = x < 160 && y < 160 ? 0xFFFFFFFF : std::hypot(x - cx, y - cy) < 60.0 ? 0xFF202020 : bars[x * 7 / w];
			s.give((const uint8_t*)p.data(), w * 4, w, h);
			std::this_thread::sleep_for(std::chrono::milliseconds(33));
		}
	}

	std::vector<std::string> Camera::list()
	{
		if (g_test)
			return { "Test picture" };
		std::vector<std::string> found, out;
		// in a thread of its own: on Windows, the one of the window lives in another kind of COM apartment
		std::thread([&] { found = device_names(); }).join();
		for (const std::string& name : found)
			if (!name.empty() && std::find(out.begin(), out.end(), name) == out.end())
				out.push_back(name);
		return out;
	}

	Camera::Camera(const std::string& name) : _state(std::make_shared<State>())
	{
		_state->name = name;
		std::lock_guard<std::mutex> lock(g_mutex);
		auto& device = g_devices[name];
		if (!device)
			device = std::make_shared<std::mutex>();
		g_threads.emplace_back([state = _state, device] {
			std::lock_guard<std::mutex> one(*device);
			if (!state->quit)
				g_test ? run_test(*state) : run_device(*state);
		});
	}

	Camera::~Camera()
	{
		_state->quit = true;
	}

	void Camera::use_test_picture()
	{
		g_test = true;
	}

	void Camera::finish()
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		for (std::thread& t : g_threads)
			t.join();
		g_threads.clear();
	}

	bool Camera::take(std::vector<uint8_t>& pixels, int& width, int& height)
	{
		std::lock_guard<std::mutex> lock(_state->mutex);
		if (!_state->fresh)
			return false;
		_state->fresh = false;
		pixels.swap(_state->pixels);
		width = _state->width, height = _state->height;
		return true;
	}

	std::string Camera::error() const
	{
		std::lock_guard<std::mutex> lock(_state->mutex);
		return _state->error;
	}
}
