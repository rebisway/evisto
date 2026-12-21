// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#include "media/audio_graph.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <queue>
#include <iterator>
#include <tuple>

namespace media::audio
{
	namespace
	{
		constexpr double pi = 3.14159265358979323846;
		using Buffer = std::array<float, block_size * 2>;
		float oscillator(double phase, int wave, uint32_t& noise)
		{
			switch (wave)
			{
			case 1: return phase < 0.5 ? 0.6f : -0.6f;
			case 2: return (float)(1.0 - 4.0 * std::fabs(phase - 0.5));
			case 3: noise ^= noise << 13, noise ^= noise >> 17, noise ^= noise << 5; return (float)(noise / 2147483648.0 - 1.0);
			default: return (float)std::sin(phase * 2.0 * pi);
			}
		}
		struct Voice
		{
			uintptr_t source = 0;
			int channel = 0, note = 0;
			float velocity = 0.0f, envelope = 0.0f;
			double phase = 0.0;
			bool held = true, releasing = false;
		};
		struct State
		{
			Kind kind = Kind::Player;
			std::string file, midi;
			bool gate = false, playing = false;
			size_t position = 0, delay_position = 0;
			double phase = 0.0;
			float envelope = 0.0f;
			uint32_t noise = 0x12345678;
			std::vector<Voice> voices;
			std::map<std::pair<uintptr_t, int>, bool> sustain;
			std::map<std::pair<uintptr_t, int>, float> bend;
			std::vector<float> delay;
		};
		void event(State& s, const MidiEvent& e)
		{
			const int kind = e.bytes[0] & 0xF0, channel = e.bytes[0] & 15, note = e.bytes[1] & 127, velocity = e.bytes[2] & 127;
			const auto key = std::make_pair(e.source, channel);
			if (kind == 0x90 && velocity)
			{
				for (auto& v : s.voices)
					if (v.source == e.source && v.channel == channel && v.note == note) v.held = false, v.releasing = true;
				if (s.voices.size() >= 48)
					s.voices.erase(std::min_element(s.voices.begin(), s.voices.end(), [](const Voice& a, const Voice& b) { return a.envelope < b.envelope; }));
				s.voices.push_back({ e.source, channel, note, velocity / 127.0f });
			}
			else if (kind == 0x80 || kind == 0x90)
			{
				for (auto& v : s.voices)
					if (v.source == e.source && v.channel == channel && v.note == note)
						{
						v.held = false;
						v.releasing = !s.sustain[key];
						if (v.releasing && v.envelope == 0.0f) v.envelope = 0.08f; // do not lose a short note arriving in the same block
					}
			}
			else if (kind == 0xB0 && (note == 64 || note == 120 || note == 123))
			{
				if (note == 64) s.sustain[key] = velocity >= 64;
				else s.sustain[key] = false;
				for (auto& v : s.voices)
					if (v.source == e.source && v.channel == channel && (note != 64 || (!s.sustain[key] && !v.held)))
						v.held = false, v.releasing = true;
			}
			else if (kind == 0xE0) s.bend[key] = ((note | (velocity << 7)) - 8192) / 8192.0f * 2.0f;
		}
	}
	struct Graph::Impl
	{
		mutable std::mutex mutex;
		std::vector<Node> pending, nodes;
		std::vector<MidiEvent> events;
		bool changed = false;
		std::map<uintptr_t, State> states;
		std::map<std::string, float> levels;
		std::vector<Buffer> buffers;
		std::vector<std::vector<std::vector<int>>> sources;
		std::vector<int> order;
		void configure(std::vector<Node> next)
		{
			bool topology = nodes.size() != next.size();
			if (!topology)
				for (int i = 0; i < (int)nodes.size() && !topology; i++)
				{
					const auto& a = nodes[i]; const auto& b = next[i];
					topology = a.id != b.id || a.kind != b.kind || a.output != b.output || a.inputs.size() != b.inputs.size();
					for (int j = 0; !topology && j < (int)a.inputs.size(); j++) topology = a.inputs[j].bus != b.inputs[j].bus;
				}
			nodes = std::move(next);
			for (auto it = states.begin(); it != states.end();)
				if (std::none_of(nodes.begin(), nodes.end(), [&](const Node& n) { return n.id == it->first; })) it = states.erase(it); else ++it;
			const int count = (int)nodes.size();
			if (topology)
			{
				buffers.resize(count);
				sources.assign(count, {});
				std::map<std::string, std::vector<int>> outputs;
				for (int i = 0; i < count; i++) if (!nodes[i].output.empty()) outputs[nodes[i].output].push_back(i);
				std::vector<int> degree(count, 0);
				std::vector<std::vector<int>> consumers(count);
				for (int i = 0; i < count; i++)
					for (const Input& input : nodes[i].inputs)
					{
						auto& list = sources[i].emplace_back();
						if (input.bus.empty()) continue;
						list = outputs[input.bus];
						for (int source : list) degree[i]++, consumers[source].push_back(i);
					}
				std::queue<int> ready;
				for (int i = 0; i < count; i++) if (!degree[i]) ready.push(i);
				order.clear();
				while (!ready.empty())
				{
					const int i = ready.front(); ready.pop(); order.push_back(i);
					for (int to : consumers[i]) if (--degree[to] == 0) ready.push(to);
				}
			}
			// Cycles and dependent nodes are left silent; echo feedback is local to the effect.
			for (const Node& n : nodes)
			{
				State& s = states[n.id];
				if (s.kind != n.kind || s.midi != n.midi || s.file != n.file)
				{
					s = State(); s.kind = n.kind; s.midi = n.midi; s.file = n.file;
				}
				if ((n.kind == Kind::Echo || n.kind == Kind::Delay) && s.delay.empty()) s.delay.resize(rate * 4 + 2);
				if (n.kind == Kind::Synth && s.voices.capacity() < 48) s.voices.reserve(48);
			}
		}
		void block(float* out, int frames)
		{
			std::vector<Node> next;
			std::vector<MidiEvent> received;
			bool reconfigure = false;
			{
				std::lock_guard lock(mutex);
				if (changed) next = pending, changed = false, reconfigure = true;
				received.swap(events);
			}
			if (reconfigure && next != nodes) configure(std::move(next));
			for (const Node& n : nodes)
				if (n.kind == Kind::Synth && !n.midi.empty())
					for (const auto& e : received) if (e.bus == n.midi) event(states[n.id], e);
			for (auto& buf : buffers) buf.fill(0);
			for (int i : order)
			{
				const Node& n = nodes[i]; State& s = states[n.id]; Buffer& buf = buffers[i];
				for (int j = 0; j < (int)sources[i].size(); j++)
					for (int source : sources[i][j])
						for (int k = 0; k < frames * 2; k++) buf[k] += buffers[source][k] * n.inputs[j].gain;
				if (n.kind == Kind::Player)
				{
					if (n.gate && !s.gate) s.position = 0, s.playing = true;
					if (!n.gate && n.loop) s.playing = false;
					if (s.playing && n.pcm && !n.pcm->empty())
						for (int k = 0; k < frames * 2; k++)
						{
							if (s.position >= n.pcm->size())
							{
								if (!n.loop) { s.playing = false; break; }
								s.position = 0;
							}
							buf[k] = (*n.pcm)[s.position++] / 32768.0f;
						}
				}
				else if (n.kind == Kind::Synth)
				{
					for (auto& v : s.voices)
					{
						const auto key = std::make_pair(v.source, v.channel);
						const double step = 440.0 * std::pow(2.0, (v.note - 69.0 + s.bend[key]) / 12.0) / rate;
						for (int k = 0; k < frames; k++)
						{
							v.envelope = std::clamp(v.envelope + (v.releasing ? -1.0f / (rate * 0.08f) : 1.0f / (rate * 0.005f)), 0.0f, 1.0f);
							const float sample = oscillator(v.phase, n.wave, s.noise) * v.velocity * v.envelope * 0.18f;
							v.phase = std::fmod(v.phase + step, 1.0);
							if (n.gate) buf[k*2] += sample, buf[k*2+1] += sample;
						}
					}
					std::erase_if(s.voices, [](const Voice& v) { return v.releasing && v.envelope <= 0.0f; });
				}
				else if (n.kind == Kind::Buzzer)
				{
					for (int k = 0; k < frames; k++)
					{
						s.envelope = std::clamp(s.envelope + (n.gate ? 1.0f : -1.0f) / (rate * 0.005f), 0.0f, 1.0f);
						const float v = oscillator(s.phase, n.wave, s.noise) * s.envelope * 0.7f;
						s.phase = std::fmod(s.phase + std::clamp(n.frequency, 8.0f, 20000.0f) / rate, 1.0);
						buf[k*2] = buf[k*2+1] = v;
					}
				}
				else if (n.kind == Kind::Distortion)
					for (int k = 0; k < frames * 2; k++) buf[k] = buf[k] * (1.0f - n.wet) + std::tanh(buf[k] * n.drive) * n.wet;
				else if (n.kind == Kind::Delay || n.kind == Kind::Echo)
				{
					const size_t length = s.delay.size(), delay = (size_t)std::clamp((int)(n.delay_ms * rate / 1000), 1, (int)length / 2 - 1) * 2;
					for (int k = 0; k < frames * 2; k++)
					{
						const float dry = buf[k], wet = s.delay[(s.delay_position + length - delay) % length];
						s.delay[s.delay_position] = dry + (n.kind == Kind::Echo ? wet * n.feedback : 0.0f);
						s.delay_position = (s.delay_position + 1) % length;
						buf[k] = dry * (1.0f - n.wet) + wet * n.wet;
					}
				}
				s.gate = n.gate;
				for (int k = 0; k < frames * 2; k++) buf[k] *= n.gain;
				if (n.kind == Kind::Speaker)
					for (int k = 0; k < frames * 2; k++) out[k] += buf[k];
			}
			std::map<std::string, float> measured;
			for (int i = 0; i < (int)nodes.size(); i++)
				if (!nodes[i].output.empty())
				{
					float peak = 0.0f;
					for (int k = 0; k < frames * 2; k++) peak = std::max(peak, std::fabs(buffers[i][k]));
					measured[nodes[i].output] = std::max(measured[nodes[i].output], peak);
				}
			{ std::lock_guard lock(mutex); levels = std::move(measured); }
		}
	};
	Graph::Graph() : _impl(std::make_unique<Impl>()) {}
	Graph::~Graph() = default;
	void Graph::submit(std::vector<Node> nodes, std::vector<MidiEvent> events)
	{
		std::lock_guard lock(_impl->mutex);
		if (nodes != _impl->pending) _impl->pending = std::move(nodes), _impl->changed = true;
		_impl->events.insert(_impl->events.end(), std::make_move_iterator(events.begin()), std::make_move_iterator(events.end()));
	if (_impl->events.size() > 8192) _impl->events.erase(_impl->events.begin(), _impl->events.end() - 8192);
	}
	void Graph::mix(float* out, int frames)
	{
		for (int offset = 0; offset < frames; offset += block_size) _impl->block(out + offset * 2, std::min(block_size, frames - offset));
	}
	void Graph::reset()
	{
		std::lock_guard lock(_impl->mutex);
		_impl->pending.clear(); _impl->nodes.clear(); _impl->events.clear(); _impl->states.clear(); _impl->levels.clear();
		_impl->order.clear(); _impl->sources.clear(); _impl->buffers.clear(); _impl->changed = false;
	}
	float Graph::level(const std::string& bus) const
	{
		std::lock_guard lock(_impl->mutex);
		const auto it = _impl->levels.find(bus);
		return it == _impl->levels.end() ? 0.0f : it->second;
	}
}
