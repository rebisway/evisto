// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#include "devices/media/soundfont.h"
#include "devices/media/audio_graph.h"
#include "core/dsp.h"
#include "common/portable.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <queue>
#include <iterator>
#include <tuple>
#include <filesystem>
#include <fstream>

namespace media::audio
{
	void SampleQueue::push(const float* samples, int frames)
	{
		std::lock_guard lock(_mutex);
		if (frames > capacity) samples += (frames - capacity) * 2, frames = capacity;
		const int overflow = std::max(0, _count + frames - capacity);
		_first = (_first + overflow) % capacity;
		_count -= overflow;
		const int end = (_first + _count) % capacity, first = std::min(frames, capacity - end);
		std::copy_n(samples, first * 2, _samples.data() + end * 2);
		std::copy_n(samples + first * 2, (frames - first) * 2, _samples.data());
		_count += frames;
	}
	void SampleQueue::read(float* samples, int frames)
	{
		std::lock_guard lock(_mutex);
		const int count = std::min(frames, _count), first = std::min(count, capacity - _first);
		std::copy_n(_samples.data() + _first * 2, first * 2, samples);
		std::copy_n(_samples.data(), (count - first) * 2, samples + first * 2);
		std::fill(samples + count * 2, samples + frames * 2, 0.0f);
		_first = (_first + count) % capacity;
		_count -= count;
	}
	int SampleQueue::available() const { std::lock_guard lock(_mutex); return _count; }
	void SampleQueue::clear() { std::lock_guard lock(_mutex); _first = _count = 0; }
	namespace
	{
		constexpr double pi = 3.14159265358979323846;
		using Buffer = std::array<float, block_size * 2>;
		using core::synth::oscillator;
		struct Voice
		{
			uintptr_t source = 0;
			int channel = 0, note = 0;
			float velocity = 0.0f, envelope = 0.0f;
			core::synth::Tone tone;
			bool held = true, releasing = false;
			double cursor = 0.0;			// Sampler: frame of the file being played
		};
		struct Capture
		{
			std::ofstream file;
			std::string path;
			uint64_t bytes = 0, checkpoint = 0;
			bool gate = false, error = false;

			~Capture() { close(); }
			// Reserve a JUNK chunk for RF64 so even recordings above 4 GiB keep a valid WAV header.
			bool header()
			{
				if (!file.is_open()) return false;
				const bool large = bytes > UINT32_MAX - 72;
				file.clear();
				file.seekp(0);
				auto number = [&](uint64_t value, int size) {
					for (int i = 0; i < size; i++) file.put((char)(value >> (8 * i)));
				};
				file.write(large ? "RF64" : "RIFF", 4);
				number(large ? UINT32_MAX : bytes + 72, 4);
				file.write("WAVE", 4);
				file.write(large ? "ds64" : "JUNK", 4);
				number(28, 4);
				number(large ? bytes + 72 : 0, 8);
				number(large ? bytes : 0, 8);
				number(large ? bytes / 4 : 0, 8);
				number(0, 4);
				file.write("fmt ", 4);
				number(16, 4); number(1, 2); number(2, 2); number(rate, 4);
				number(rate * 4, 4); number(4, 2); number(16, 2);
				file.write("data", 4); number(large ? UINT32_MAX : bytes, 4);
				file.seekp((std::streamoff)(80 + bytes));
				file.flush();
				checkpoint = bytes;
				return !file.fail();
			}
			void close()
			{
				if (file.is_open())
				{
					if (!header()) error = true;
					file.close();
					if (file.fail()) error = true;
				}
				gate = false;
			}
			bool open(const std::string& filename)
			{
				close();
				path = filename;
				bytes = checkpoint = 0;
				file.clear();
				file.open(portable::utf8_path(path), std::ios::binary | std::ios::trunc);
				error = !file || !header();
				if (error) close();
				return !error;
			}
			void set_gate(bool on)
			{
				if (gate && !on && file.is_open() && !header()) error = true;
				gate = on;
			}
			bool recording() const { return gate && file.is_open() && !error; }
			void write(const Buffer& buf, int frames)
			{
				if (!recording()) return;
				std::array<int16_t, block_size * 2> pcm;
				for (int k = 0; k < frames * 2; k++)
					pcm[k] = (int16_t)std::lround(std::clamp(buf[k], -1.0f, 1.0f) * 32767.0f);
				const auto count = (std::streamsize)frames * 4;
				file.write(reinterpret_cast<const char*>(pcm.data()), count);
				if (!file) { error = true; close(); return; }
				bytes += count;
				// Keep the recorded part readable even during long sessions.
				if (bytes - checkpoint >= (uint64_t)rate * 4 && !header())
				{
					error = true;
					close();
				}
			}
		};
		struct State
		{
			Kind kind = Kind::Player;
			std::string file, midi;
			bool gate = false, playing = false, input_ready = false, loop = false;
			size_t delay_position = 0;
			double cursor = 0.0;				// Player: frame being played
			float seek = -1.0f;
			double phase = 0.0;
			float envelope = 0.0f;
			uint32_t noise = 0x12345678;
			std::vector<Voice> voices;
			std::map<std::pair<uintptr_t, int>, bool> sustain;
			std::map<std::pair<uintptr_t, int>, float> bend;
			std::vector<float> delay;
			std::array<std::vector<float>, 8> reverb;
			std::array<size_t, 8> reverb_position{};
			std::array<float, 2> eq_low{}, eq_high{};
			core::dsp::State effect;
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
		std::map<uintptr_t, Capture> captures;
		std::map<std::string, float> levels;
		std::map<uintptr_t, float> speaker_levels;
		std::map<std::string, std::vector<float>> scopes;
		std::map<uintptr_t, std::pair<std::shared_ptr<const std::vector<int16_t>>, float>> players;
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
			{
				std::lock_guard lock(mutex);
				std::erase_if(captures, [&](const auto& entry) {
					return std::none_of(nodes.begin(), nodes.end(), [&](const Node& n) { return n.id == entry.first && n.kind == Kind::Recorder; });
				});
			}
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
				// Finalize a running recording if its input is caught in a routing cycle.
				std::lock_guard lock(mutex);
				for (int i = 0; i < count; i++)
					if (nodes[i].kind == Kind::Recorder && degree[i] > 0)
						if (auto it = captures.find(nodes[i].id); it != captures.end()) it->second.set_gate(false);
			}
			// Cycles and dependent nodes are left silent; echo feedback is local to the effect.
			for (const Node& n : nodes)
			{
				State& s = states[n.id];
				if (s.kind != n.kind || s.midi != n.midi || s.file != n.file || (n.kind == Kind::Player && n.speaker && s.loop != n.loop))
				{
					s = State(); s.kind = n.kind; s.midi = n.midi; s.file = n.file; s.loop = n.loop;
				}
				if ((n.kind == Kind::Echo || n.kind == Kind::Delay) && s.delay.empty()) s.delay.resize(rate * 4 + 2);
				if (n.kind == Kind::Chorus && s.delay.empty()) s.delay.resize(rate / 10 * 2);
				if (n.kind == Kind::Reverb && s.reverb[0].empty())
				{
					const int lengths[] = { 1307, 1637, 1987, 2237, 1429, 1723, 2081, 2371 };
					for (int k = 0; k < 8; k++) s.reverb[k].resize(lengths[k]);
				}
				if ((n.kind == Kind::Synth || n.kind == Kind::Sampler) && s.voices.capacity() < 48) s.voices.reserve(48);
			}
		}
		void block(float* out, int frames, DeviceMix* outputs = nullptr)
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
				if (n.kind == Kind::SoundFont && n.font && !n.midi.empty())
					for (const auto& e : received)
						if (e.bus == n.midi)
						{
							const unsigned char bytes[3] = { e.bytes[0], e.bytes[1], e.bytes[2] };
							soundfont::event(n.font, n.wave, bytes);
						}
			for (const Node& n : nodes)
				if ((n.kind == Kind::Synth || n.kind == Kind::Sampler) && !n.midi.empty())
					for (const auto& e : received) if (e.bus == n.midi) event(states[n.id], e);
			for (auto& buf : buffers) buf.fill(0);
			for (int i : order)
			{
				const Node& n = nodes[i]; State& s = states[n.id]; Buffer& buf = buffers[i];
				for (int j = 0; j < (int)sources[i].size(); j++)
					for (int source : sources[i][j])
						for (int k = 0; k < frames * 2; k++)
							buf[k] += buffers[source][k] * n.inputs[j].gain * std::min(1.0f, 1.0f + (k & 1 ? n.inputs[j].pan : -n.inputs[j].pan));
				if (n.kind == Kind::Player)
				{
					if (n.gate && !s.gate) s.cursor = 0.0, s.playing = true;
					if (!n.gate && n.loop) s.playing = false;
					const size_t total = n.pcm ? n.pcm->size() / 2 : 0;
					if (total && n.seek != s.seek)
					{
						s.seek = n.seek;
						if (n.seek >= 0.0f) s.cursor = std::min(n.seek, 1.0f) * (double)(total - 1);
					}
					if (s.playing && total)
						for (int k = 0; k < frames; k++)
						{
							if (s.cursor >= (double)total)
							{
								if (!n.loop) { s.playing = false; break; }
								s.cursor = std::fmod(s.cursor, (double)total);
							}
							// between two frames of the file at a speed other than 1
							const size_t i0 = (size_t)s.cursor, i1 = i0 + 1 < total ? i0 + 1 : n.loop ? 0 : i0;
							const float f = (float)(s.cursor - (double)i0);
							for (int c = 0; c < 2; c++)
								buf[k * 2 + c] = ((*n.pcm)[i0 * 2 + c] * (1.0f - f) + (*n.pcm)[i1 * 2 + c] * f) / 32768.0f;
							s.cursor += std::clamp(n.speed, 0.25f, 4.0f);
						}
				}
				else if (n.kind == Kind::Synth)
				{
					for (auto& v : s.voices)
					{
						const auto key = std::make_pair(v.source, v.channel);
						const double frequency = 440.0 * std::pow(2.0, (v.note - 69.0 + s.bend[key]) / 12.0);
						float silent[block_size * 2] = {};			// a muted voice goes on
						core::synth::render(n.patch, v.tone, v.envelope, v.releasing, n.wave, frequency, s.phase, v.velocity * 0.18f, s.noise, n.gate ? buf.data() : silent, frames, (float)rate);
					}
					s.phase = std::fmod(s.phase + (double)n.patch.lfo * frames / rate, 1.0);
					std::erase_if(s.voices, [](const Voice& v) { return v.releasing && v.envelope <= 0.0f; });
				}
				else if (n.kind == Kind::Sampler)
				{
					// each note reads the file faster or slower than it was recorded
					const size_t total = n.pcm ? n.pcm->size() / 2 : 0;
					const float attack = 1.0f / (rate * 0.005f), release = 1.0f / (rate * 0.08f);
					for (auto& v : s.voices)
					{
						const auto key = std::make_pair(v.source, v.channel);
						const double step = std::pow(2.0, (v.note - n.wave + s.bend[key]) / 12.0);
						for (int k = 0; k < frames && total; k++)
						{
							if (v.cursor >= (double)total)
							{
								// a looped sound lasts as long as the key, the others end with the file
								if (!n.loop) { v.releasing = true, v.envelope = 0.0f; break; }
								v.cursor = std::fmod(v.cursor, (double)total);
							}
							v.envelope = std::clamp(v.envelope + (v.releasing ? -release : attack), 0.0f, 1.0f);
							const size_t i0 = (size_t)v.cursor, i1 = i0 + 1 < total ? i0 + 1 : n.loop ? 0 : i0;
							const float f = (float)(v.cursor - (double)i0), level = v.envelope * v.velocity / 32768.0f;
							if (n.gate)
								for (int c = 0; c < 2; c++)
									buf[k * 2 + c] += ((*n.pcm)[i0 * 2 + c] * (1.0f - f) + (*n.pcm)[i1 * 2 + c] * f) * level;
							v.cursor += step;
						}
					}
					std::erase_if(s.voices, [](const Voice& v) { return v.releasing && v.envelope <= 0.0f; });
				}
				else if (n.kind == Kind::SoundFont)
				{
					// rendered when muted too, so that the notes end
					if (n.font)
						soundfont::render(n.font, buf.data(), frames);
					if (!n.gate)
						buf.fill(0);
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
				else if (n.kind == Kind::AudioInput)
				{
					if (!n.gate || !n.capture) s.input_ready = false;
					else
					{
						const int available = n.capture->available();
						// Prime the queue before consuming another packet after an underrun.
						if (available < frames) s.input_ready = false;
						if (available >= block_size * 2) s.input_ready = true;
						if (s.input_ready) n.capture->read(buf.data(), frames);
						// one input of the interface, or both mixed, heard on the two sides
						if (n.channels)
							for (int k = 0; k < frames; k++)
							{
								const float v = n.channels == 1 ? buf[k * 2] : n.channels == 2 ? buf[k * 2 + 1] : (buf[k * 2] + buf[k * 2 + 1]) * 0.5f;
								buf[k * 2] = buf[k * 2 + 1] = v;
							}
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
				else if (n.kind == Kind::Reverb)
				{
					// Parallel feedback combs with different stereo lengths, calibrated to the RT60 decay time.
					std::array<float, 8> feedback{};
					for (int j = 0; j < 8; j++)
						feedback[j] = std::pow(0.001f, (float)s.reverb[j].size() / (rate * std::clamp(n.decay, 0.1f, 10.0f)));
					for (int k = 0; k < frames; k++)
						for (int ch = 0; ch < 2; ch++)
						{
							const float dry = buf[k * 2 + ch];
							float wet = 0.0f;
							for (int j = ch * 4; j < ch * 4 + 4; j++)
							{
								auto& line = s.reverb[j]; auto& pos = s.reverb_position[j];
								const float sample = line[pos];
								line[pos] = dry + sample * feedback[j];
								pos = (pos + 1) % line.size();
								wet += sample * 0.25f;
							}
							buf[k * 2 + ch] = dry * (1.0f - n.wet) + wet * n.wet;
						}
				}
				else if (n.kind == Kind::Chorus)
				{
					const size_t length = s.delay.size() / 2;
					for (int k = 0; k < frames; k++)
					{
						for (int ch = 0; ch < 2; ch++)
						{
							const float dry = buf[k * 2 + ch];
							const double delay = (15.0 + std::clamp(n.depth, 0.0f, 10.0f) * std::sin(2.0 * pi * s.phase + ch * pi * 0.5)) * rate / 1000.0;
							const size_t samples = (size_t)delay;
							const float fraction = (float)(delay - samples);
							const size_t at = (s.delay_position + length - samples) % length;
							const float wet = s.delay[at * 2 + ch] * (1.0f - fraction) + s.delay[((at + length - 1) % length) * 2 + ch] * fraction;
							s.delay[s.delay_position * 2 + ch] = dry;
							buf[k * 2 + ch] = dry * (1.0f - n.wet) + wet * n.wet;
						}
						s.delay_position = (s.delay_position + 1) % length;
						s.phase = std::fmod(s.phase + std::clamp(n.chorus_rate, 0.1f, 5.0f) / rate, 1.0);
					}
				}
				else if (n.kind == Kind::Equalizer)
				{
					// Complementary bands sum exactly to the dry signal at unity gain.
					const float low_alpha = 1.0f - (float)std::exp(-2.0 * pi * 250.0 / rate);
					const float high_alpha = 1.0f - (float)std::exp(-2.0 * pi * 4000.0 / rate);
					for (int k = 0; k < frames; k++)
						for (int ch = 0; ch < 2; ch++)
						{
							const float dry = buf[k * 2 + ch];
							s.eq_low[ch] += low_alpha * (dry - s.eq_low[ch]);
							s.eq_high[ch] += high_alpha * (dry - s.eq_high[ch]);
							const float wet = n.low * s.eq_low[ch] + n.mid * (s.eq_high[ch] - s.eq_low[ch]) + n.high * (dry - s.eq_high[ch]);
							buf[k * 2 + ch] = dry * (1.0f - n.wet) + wet * n.wet;
						}
				}

				if (n.kind >= Kind::Filter && n.kind < Kind::Sampler)
				{
					const core::dsp::Params p{ n.frequency, n.q, n.threshold, n.ratio, n.delay_ms, n.chorus_rate, n.depth, n.wet, n.wave, n.pcm.get() };
					core::dsp::process((core::dsp::Effect)((int)n.kind - (int)Kind::Filter), p, s.effect, buf.data(), frames, (float)rate);
				}

				if (n.kind == Kind::Recorder)
				{
					std::lock_guard lock(mutex);
					Capture& take = captures[n.id];
					take.set_gate(n.gate);
					take.write(buf, frames);
				}
				s.gate = n.gate;
				for (int k = 0; k < frames * 2; k++) buf[k] *= n.gain;
				if (n.is_speaker())
				{
					float* target = out;
					if (outputs)
					{
						const auto it = outputs->find(n.device);
						target = it == outputs->end() ? nullptr : it->second.data();
					}
					// on one side or in mono, the two channels are mixed first
					if (target && n.channels)
						for (int k = 0; k < frames; k++)
						{
							const float v = (buf[k * 2] + buf[k * 2 + 1]) * 0.5f;
							if (n.channels != 2) target[k * 2] += v;
							if (n.channels != 1) target[k * 2 + 1] += v;
						}
					else if (target) for (int k = 0; k < frames * 2; k++) target[k] += buf[k];
				}
			}
			std::map<std::string, float> measured;
			std::map<uintptr_t, float> speakers;
			for (int i = 0; i < (int)nodes.size(); i++)
				if (!nodes[i].output.empty() || nodes[i].is_speaker())
				{
					float peak = 0.0f;
					for (int k = 0; k < frames * 2; k++) peak = std::max(peak, std::fabs(buffers[i][k]));
					if (!nodes[i].output.empty()) measured[nodes[i].output] = std::max(measured[nodes[i].output], peak);
					if (nodes[i].is_speaker()) speakers[nodes[i].id] = peak;
				}
			std::lock_guard lock(mutex);
			// the buses which are gone lose their samples
			std::erase_if(scopes, [&](const auto& scope) { return !measured.contains(scope.first); });
			for (const auto& [bus, peak] : measured)
			{
				std::vector<float>& scope = scopes[bus];
				scope.resize(scope_size, 0.0f);
				std::rotate(scope.begin(), scope.begin() + frames, scope.end());
				std::fill(scope.end() - frames, scope.end(), 0.0f);
				for (int i = 0; i < (int)nodes.size(); i++)
					if (nodes[i].output == bus)
						for (int k = 0; k < frames; k++)
							scope[scope_size - frames + k] += (buffers[i][k * 2] + buffers[i][k * 2 + 1]) * 0.5f;
			}
			levels = std::move(measured);
			players.clear();
			for (const Node& n : nodes)
				if (n.kind == Kind::Player && n.pcm && n.pcm->size() >= 2)
					players[n.id] = { n.pcm, (float)std::min(states[n.id].cursor / (double)(n.pcm->size() / 2), 1.0) };
			speaker_levels = std::move(speakers);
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
	void Graph::mix_outputs(DeviceMix& outputs)
	{
		for (auto& [name, buffer] : outputs) buffer.fill(0);
		_impl->block(nullptr, block_size, &outputs);
	}
	void Graph::reset()
	{
		std::lock_guard lock(_impl->mutex);
		_impl->pending.clear(); _impl->nodes.clear(); _impl->events.clear(); _impl->states.clear(); _impl->levels.clear(); _impl->speaker_levels.clear(); _impl->scopes.clear(); _impl->players.clear(); _impl->captures.clear();
		_impl->order.clear(); _impl->sources.clear(); _impl->buffers.clear(); _impl->changed = false;
	}
	bool Graph::player(uintptr_t id, std::shared_ptr<const std::vector<int16_t>>& pcm, float& position) const
	{
		std::lock_guard lock(_impl->mutex);
		const auto it = _impl->players.find(id);
		if (it == _impl->players.end())
			return false;
		pcm = it->second.first, position = it->second.second;
		return true;
	}
	RecordingInfo Graph::recording(uintptr_t id) const
	{
		std::lock_guard lock(_impl->mutex);
		const auto it = _impl->captures.find(id);
		if (it == _impl->captures.end()) return {};
		const auto& take = it->second;
		return { (float)((double)take.bytes / (rate * 4)), take.recording(), take.error, take.path };
	}
	bool Graph::select_wav(uintptr_t id, const std::string& path)
	{
		std::lock_guard lock(_impl->mutex);
		auto& take = _impl->captures[id];
		if (take.recording() || path.empty()) return false;
		// Two recorders must never truncate or write the same file at the same time.
		for (const auto& [other, capture] : _impl->captures)
			if (other != id && capture.file.is_open())
			{
				std::error_code ec;
				if (std::filesystem::equivalent(portable::utf8_path(capture.path), portable::utf8_path(path), ec)) return false;
			}
		return take.open(path);
	}
	float Graph::node_level(uintptr_t id) const
	{
		std::lock_guard lock(_impl->mutex);
		const auto it = _impl->speaker_levels.find(id);
		return it == _impl->speaker_levels.end() ? 0.0f : it->second;
	}
	bool Graph::samples(const std::string& bus, std::vector<float>& out) const
	{
		std::lock_guard lock(_impl->mutex);
		const auto it = _impl->scopes.find(bus);
		if (it == _impl->scopes.end())
			return false;
		out = it->second;
		return true;
	}
	float Graph::level(const std::string& bus) const
	{
		std::lock_guard lock(_impl->mutex);
		const auto it = _impl->levels.find(bus);
		return it == _impl->levels.end() ? 0.0f : it->second;
	}
}
