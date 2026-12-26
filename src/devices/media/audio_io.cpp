// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#include "devices/media/audio_io.h"
#include "miniaudio.h"
#include "common/logger.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <map>
#include <set>
#include <thread>

namespace media::audio_io
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		struct Context
		{
			ma_context value{};
			bool initialized = false;
			bool open()
			{
				if (!initialized) initialized = ma_context_init(nullptr, 0, nullptr, &value) == MA_SUCCESS;
				return initialized && value.backend != ma_backend_null;
			}
			~Context() { if (initialized) ma_context_uninit(&value); }
		};
		Context context;
		audio::Graph graph;
		bool offline_mode = false;
		int buffer_ms = 0;						// of the devices; 0: the choice of the system
		std::thread worker;
		std::atomic<bool> quitting = false;

		bool disabled() { return offline_mode || std::getenv("EVISTO_NO_AUDIO") != nullptr; }
		void capture_callback(ma_device* device, void*, const void* input, ma_uint32 frames)
		{
			if (input) static_cast<audio::SampleQueue*>(device->pUserData)->push(static_cast<const float*>(input), (int)frames);
		}
		void playback_callback(ma_device* device, void* out, const void*, ma_uint32 frames)
		{
			static_cast<audio::SampleQueue*>(device->pUserData)->read(static_cast<float*>(out), (int)frames);
		}
		struct Playback
		{
			ma_device device{};
			audio::SampleQueue samples;
			bool opened = false, error = false;
			Clock::time_point retry{};
			~Playback() { stop(); }
			void stop()
			{
				if (opened) ma_device_uninit(&device), opened = false;
				samples.clear();
			}
			void start(const std::string& name)
			{
				retry = Clock::now() + std::chrono::seconds(2);
				error = true;
				if (!context.open()) return;
				ma_device_id selected{};
				auto config = ma_device_config_init(ma_device_type_playback);
				if (!name.empty())
				{
					ma_device_info* list = nullptr; ma_uint32 count = 0;
					if (ma_context_get_devices(&context.value, &list, &count, nullptr, nullptr) != MA_SUCCESS) return;
					bool found = false;
					for (ma_uint32 i = 0; i < count; i++)
						if (name == list[i].name) { selected = list[i].id; found = true; break; }
					if (!found) return;
					config.playback.pDeviceID = &selected;
				}
				config.playback.format = ma_format_f32;
				config.playback.channels = 2;
				config.sampleRate = audio::rate;
				config.periodSizeInMilliseconds = (ma_uint32)buffer_ms;
				config.dataCallback = playback_callback;
				config.pUserData = &samples;
				if (ma_device_init(&context.value, &config, &device) != MA_SUCCESS) return;
				opened = true;
				if (ma_device_start(&device) != MA_SUCCESS) { stop(); return; }
				error = false;
			}
			bool running() const { return opened && ma_device_get_state(&device) == ma_device_state_started; }
			// Frames mixed ahead: two periods of the device and 20 ms, the time a sleep of the mixing thread can oversleep
			int ahead() const { return audio::rate / 50 + std::max(audio::block_size * 4, opened ? (int)device.playback.internalPeriodSizeInFrames * 2 : 0); }
		};
		std::map<std::string, std::unique_ptr<Playback>> playbacks;
		struct Capture
		{
			ma_device device{};
			std::shared_ptr<audio::SampleQueue> samples = std::make_shared<audio::SampleQueue>();
			std::string name;
			bool allowed = false, opened = false, error = false;
			Clock::time_point retry{};
			~Capture() { stop(); }
			void stop()
			{
				if (opened) ma_device_uninit(&device), opened = false;
				samples->clear();
			}
			void start()
			{
				error = true;
				retry = Clock::now() + std::chrono::seconds(2);
				if (!context.open()) return;
				ma_device_id selected{};
				ma_device_config config = ma_device_config_init(ma_device_type_capture);
				if (!name.empty())
				{
					ma_device_info* list = nullptr; ma_uint32 count = 0;
					if (ma_context_get_devices(&context.value, nullptr, nullptr, &list, &count) != MA_SUCCESS) return;
					bool found = false;
					for (ma_uint32 i = 0; i < count; i++)
						if (name == list[i].name) { selected = list[i].id; found = true; break; }
					if (!found) return;
					config.capture.pDeviceID = &selected;
				}
				config.capture.format = ma_format_f32;
				config.capture.channels = 2;
				config.sampleRate = audio::rate;
				config.periodSizeInMilliseconds = (ma_uint32)buffer_ms;
				config.dataCallback = capture_callback;
				config.pUserData = samples.get();
				if (ma_device_init(&context.value, &config, &device) != MA_SUCCESS) return;
				opened = true;
				if (ma_device_start(&device) != MA_SUCCESS) { stop(); return; }
				error = false;
			}
			void configure(const audio::Node& node, bool run)
			{
				if (name != node.device)
				{
					stop(); name = node.device; allowed = false; retry = {};
				}
				if (!allowed || !node.gate || !run || disabled())
				{
					if (opened) stop();
					error = false; retry = {};
					return;
				}
				if (opened && ma_device_get_state(&device) != ma_device_state_started) stop();
				if (!opened && Clock::now() >= retry) start();
			}
		};
		std::map<uintptr_t, std::unique_ptr<Capture>> captures;
		Capture& capture(uintptr_t id)
		{
			auto& item = captures[id];
			if (!item) item = std::make_unique<Capture>();
			return *item;
		}

		void stop_worker()
		{
			quitting = true;
			if (worker.joinable()) worker.join();
		}
		void stop_stream()
		{
			stop_worker();
			playbacks.clear();
		}
		void start_stream(const std::set<std::string>& devices)
		{
			if (disabled()) return;
			bool changed = !worker.joinable() || devices.size() != playbacks.size();
			for (const auto& name : devices)
			{
				const auto it = playbacks.find(name);
				if (it == playbacks.end() || (!it->second->running() && Clock::now() >= it->second->retry)) changed = true;
			}
			if (!changed) return;
			stop_worker();
			std::erase_if(playbacks, [&](const auto& item) { return !devices.count(item.first); });
			for (const auto& name : devices)
			{
				auto& playback = playbacks[name];
				if (!playback) playback = std::make_unique<Playback>();
				if (!playback->running() && Clock::now() >= playback->retry)
				{
					playback->stop();
					playback->start(name);
				}
			}
			quitting = false;
			worker = std::thread([] {
				audio::DeviceMix buffers;
				Playback* clock = nullptr;
				for (const auto& [name, playback] : playbacks)
					if (playback->running())
					{
						buffers[name] = {};
						if (!clock) clock = playback.get();
					}
				auto next = Clock::now();
				const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>((double)audio::block_size / audio::rate));
				while (!quitting)
				{
					if (clock && clock->samples.available() >= clock->ahead())
					{
						std::this_thread::sleep_for(std::chrono::milliseconds(2));
						continue;
					}
					graph.mix_outputs(buffers);
					for (auto& [name, buf] : buffers)
					{
						for (float& sample : buf) sample = std::clamp(sample, -1.0f, 1.0f);
						playbacks.at(name)->samples.push(buf.data(), audio::block_size);
					}
					if (!clock)
					{
						next = std::max(next + period, Clock::now());
						std::this_thread::sleep_until(next);
					}
				}
			});
		}
	}

	static std::vector<std::string> devices(bool capture)
	{
		std::vector<std::string> names;
		if (disabled() || !context.open()) return names;
		ma_device_info* list = nullptr; ma_uint32 count = 0;
		if (ma_context_get_devices(&context.value, capture ? nullptr : &list, capture ? nullptr : &count, capture ? &list : nullptr, capture ? &count : nullptr) == MA_SUCCESS)
			for (ma_uint32 i = 0; i < count; i++)
				if (std::find(names.begin(), names.end(), list[i].name) == names.end()) names.emplace_back(list[i].name);
		return names;
	}
	std::vector<std::string> input_devices() { return devices(true); }
	std::vector<std::string> output_devices() { return devices(false); }
	bool output_error(const std::string& name)
	{
		const auto it = playbacks.find(name);
		return it != playbacks.end() && it->second->error;
	}
	InputInfo input_info(const void* owner)
	{
		const auto it = captures.find(reinterpret_cast<uintptr_t>(owner));
		if (it == captures.end()) return {};
		const auto& c = *it->second;
		return { c.allowed, c.opened, c.error };
	}
	void allow_input(const void* owner, bool allow)
	{
		auto& c = capture(reinterpret_cast<uintptr_t>(owner));
		c.allowed = allow; c.retry = {}; c.error = false;
		if (!allow) c.stop();
	}
	void set_buffer(int ms)
	{
		if (ms == buffer_ms)
			return;
		// the devices are opened again with the new size
		stop_stream();
		for (auto& [id, capture] : captures)
			capture->stop(), capture->retry = {};
		buffer_ms = ms;
	}
	float latency(const std::string& name)
	{
		const auto it = playbacks.find(name);
		if (it == playbacks.end() || !it->second->running())
			return 0.0f;
		const auto& device = it->second->device;
		const double frames = (double)device.playback.internalPeriodSizeInFrames * device.playback.internalPeriods;
		return (float)((it->second->ahead() + frames * audio::rate / std::max<ma_uint32>(device.playback.internalSampleRate, 1)) * 1000.0 / audio::rate);
	}
	void route(std::vector<audio::Node> nodes, std::vector<audio::MidiEvent> events)
	{
		std::set<std::string> speakers;
		for (const auto& n : nodes) if (n.is_speaker()) speakers.insert(n.device);
		const bool recorder = std::any_of(nodes.begin(), nodes.end(), [](const auto& n) { return n.kind == audio::Kind::Recorder; });
		const bool monitored = std::any_of(nodes.begin(), nodes.end(), [](const auto& n) { return n.kind == audio::Kind::AudioInput && n.gate && !n.output.empty(); });
		const bool run = !speakers.empty() || recorder || monitored;
		std::erase_if(captures, [&](const auto& item) {
			return std::none_of(nodes.begin(), nodes.end(), [&](const auto& n) { return n.id == item.first && n.kind == audio::Kind::AudioInput; });
		});
		for (auto& n : nodes)
		{
			if (n.kind == audio::Kind::AudioInput)
			{
				auto& c = capture(n.id);
				c.configure(n, run);
				n.capture = c.samples;
				n.gate = n.gate && c.opened;
			}

		}
		if (!run)
		{
			stop_stream();
			graph.reset();
			return;
		}
		graph.submit(std::move(nodes), std::move(events));
		start_stream(speakers);
	}
	void reset()
	{
		stop_stream();
		captures.clear();
		graph.reset();
	}
	void offline(bool enabled) { reset(); offline_mode = enabled; }
	void mix(float* out, int frames) { if (offline_mode) graph.mix(out, frames); }
	float level(const std::string& bus) { return graph.level(bus); }
	bool samples(const std::string& bus, std::vector<float>& out) { return graph.samples(bus, out); }
	float speaker_level(const void* owner) { return graph.node_level(reinterpret_cast<uintptr_t>(owner)); }
	bool player(const void* owner, std::shared_ptr<const std::vector<int16_t>>& pcm, float& position) { return graph.player(reinterpret_cast<uintptr_t>(owner), pcm, position); }
	audio::RecordingInfo recording(const void* owner) { return graph.recording(reinterpret_cast<uintptr_t>(owner)); }
	bool select_wav(const void* owner, const std::string& path) { return graph.select_wav(reinterpret_cast<uintptr_t>(owner), path); }
}
