// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Media widgets: one player per widget, opened when the widget is seen large enough, closed when it has not been seen
// for a while. During the talk a media widget plays while it is the active step.

#include "ui/app.h"
#include "ui/fields.h"
#include "ui/channel_manager.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cfloat>
#include <cctype>
#include <filesystem>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace
{
	constexpr float open_width = 40.0f;				// pixels on screen from which a player is opened
	constexpr double pause_after = 0.5;				// seconds without being drawn before a player is paused
	constexpr double forget_after = 30.0;			// ... and closed
}

namespace ui
{
	media::Player* App::media_player(const model::MediaWidget& m, bool open)
	{
		if (!m.active)
			return nullptr;
		auto it = _media.find(&m);
		if (it != _media.end() && it->second.file != m.file)
		{
			_media.erase(it);								// another file
			it = _media.end();
		}
		if (it == _media.end())
		{
			if (!open || m.file.empty())
				return nullptr;
			MediaEntry entry;
			entry.file = m.file;
			std::string error;
			entry.player = media::Player::open(_presentation.path_of(m.file), error);
			if (!entry.player)
				entry.error = error;
			it = _media.emplace(&m, std::move(entry)).first;
		}
		MediaEntry& e = it->second;
		e.used = ImGui::GetTime();
		if (e.player)
		{
			e.player->set_volume(m.volume);
			e.player->set_loop(m.loop);
			if (e.error.empty() && !e.player->error().empty())
				e.error = e.player->error();
		}
		if (!e.error.empty() && !e.reported)
		{
			Logger::error("Media " + m.file + ": " + e.error);
			e.reported = true;
		}
		return e.player.get();
	}

	// Build the routed audio configuration after the controls have published their values and MIDI events.
	void App::audio_frame()
	{
		using A = model::AudioWidget;
		using K = media::audio::Kind;
		for (auto it = _pianos.begin(); it != _pianos.end();)
		{
			if (it->second.frame == ImGui::GetFrameCount()) ++it;
			else
			{
				_channels->midi_release(it->first);
				if (_piano_keyboard == it->first) _piano_keyboard = nullptr;
				it = _pianos.erase(it);
			}
		}
		auto number = [&](const std::string& channel, double fallback, double lo, double hi) {
			double v = fallback;
			if (!channel.empty()) _channels->number(channel, v);
			return (float)std::clamp(std::isfinite(v) ? v : fallback, lo, hi);
		};
		auto percent = [&](const std::string& channel, double fallback) { return number(channel, fallback, 0.0, 100.0) / 100.0f; };
		std::vector<media::audio::Node> nodes;
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
			for (const auto& w : _presentation.slides[i].widgets)
			{
				if (w->type() == model::WidgetType::Control)
				{
					auto& c = static_cast<model::ControlWidget&>(*w);
					if (c.kind == model::ControlWidget::Kind::Piano)
					{
						c.pressed_notes = _channels->midi_notes(c.midi_in_bus);
						if (const auto it = _pianos.find(&c); it != _pianos.end()) c.pressed_notes.insert(c.pressed_notes.end(), it->second.notes.begin(), it->second.notes.end());
					}
					if (!w->active || c.kind != model::ControlWidget::Kind::Mixer || c.audio_out.empty()) continue;
					media::audio::Node node; node.id = reinterpret_cast<uintptr_t>(w.get()); node.kind = K::Mixer; node.output = c.audio_out;
					auto level = [&](const std::string& channel) {
						const double min = std::min(c.min, c.max), max = std::max(c.min, c.max);
						return (float)((number(channel, c.value, min, max) - min) / std::max(max - min, 1e-6));
					};
					for (int j = 0; j < (int)c.audio_inputs.size() && j < (int)c.options.size(); j++) node.inputs.push_back({ c.audio_inputs[j], level(c.options[j]) });
					node.gain = level(c.channel); nodes.push_back(std::move(node));
					continue;
				}
				if (w->type() == model::WidgetType::Speaker) static_cast<model::SpeakerWidget&>(*w).sounding = false;
				const bool pedal = w->type() == model::WidgetType::Audio && static_cast<const A&>(*w).kind >= A::Kind::Distortion;
				const bool recorder = w->type() == model::WidgetType::Audio && static_cast<const A&>(*w).kind == A::Kind::Recorder;
				const bool input = w->type() == model::WidgetType::Audio && static_cast<const A&>(*w).kind == A::Kind::AudioInput;
				if (!recorder && !input && ((!w->active && !pedal) || (!_editing && w->unbuilt))) continue;
				media::audio::Node node; node.id = reinterpret_cast<uintptr_t>(w.get());
				if (w->type() == model::WidgetType::Speaker)
				{
					auto& s = static_cast<model::SpeakerWidget&>(*w);
					if (i != _slide) continue;
					using Source = model::SpeakerWidget::Source;
					node.speaker = true; node.device = s.device; node.gain = percent(s.volume_channel, s.volume);
					if (s.source == Source::Bus)
					{
						if (s.audio_in.empty()) continue;
						node.kind = K::Speaker; node.output = s.audio_out; node.inputs.push_back({ s.audio_in, 1.0f });
					}
					else
					{
						node.gate = number(s.gate, 0, -1e12, 1e12) != 0.0f;
						if (s.source == Source::File)
						{
							node.kind = K::Player; node.file = s.file.empty() ? "" : _presentation.path_of(s.file); node.loop = s.loop;
						}
						else
						{
							node.kind = K::Buzzer; node.wave = s.wave; node.gain *= 30000.0f / (32768.0f * 0.7f);
							const float pitch = number(s.pitch, s.pitch_value, 0, s.source == Source::Midi ? 127 : 20000);
							node.frequency = s.source == Source::Midi ? 440.0f * std::pow(2.0f, (pitch - 69.0f) / 12.0f) : pitch;
							node.gate = node.gate && pitch > 0;
						}
					}
					s.sounding = media::sound::speaker_level(&s) > 0.001f;
				}
				else if (w->type() == model::WidgetType::Audio)
				{
					const auto& a = static_cast<const A&>(*w);
					const int kind = (int)a.kind;
					node.kind = (K)(kind < 3 ? kind : kind + 1);
					node.output = a.audio_out;
					node.midi = a.midi_in;
					node.device = a.device;
					node.file = a.kind == A::Kind::Player && !a.file.empty() ? _presentation.path_of(a.file) : "";
					node.gate = number(a.gate, 0, -1e12, 1e12) != 0.0f;
					if (recorder) node.gate = node.gate && w->active && !w->unbuilt && !a.audio_in.empty();
					if (input) node.gate = node.gate && w->active && !w->unbuilt && !a.audio_out.empty();
					node.loop = a.loop; node.wave = a.wave;
					node.frequency = number(a.frequency_channel, a.frequency, 8, 20000);
					if (kind < 3 || input) node.gain = percent(a.gain_channel, a.gain);
					else node.inputs.push_back({ a.audio_in, 1.0f });
					if (a.kind == A::Kind::Amplifier) node.gain = std::pow(10.0f, number(a.gain_channel, a.gain, -60, 30) / 20.0f);
					node.drive = std::pow(10.0f, number(a.drive_channel, a.drive, 0, 60) / 20.0f);
					node.wet = w->active ? percent(a.mix_channel, a.mix) : 0.0f;
					node.delay_ms = number(a.time_channel, a.delay_ms, 1, 2000);
					node.feedback = std::min(0.95f, percent(a.feedback_channel, a.feedback));
					node.decay = number(a.decay_channel, a.decay, 0.1, 10);
					node.chorus_rate = number(a.rate_channel, a.rate, 0.1, 5);
					node.depth = number(a.depth_channel, a.depth, 0, 10);
					node.low = std::pow(10.0f, number(a.low_channel, a.low, -24, 24) / 20.0f);
					node.mid = std::pow(10.0f, number(a.mid_channel, a.mid, -24, 24) / 20.0f);
					node.high = std::pow(10.0f, number(a.high_channel, a.high, -24, 24) / 20.0f);
					if (a.kind == A::Kind::Equalizer) node.wet = w->active ? 1.0f : 0.0f;
				}
				else continue;
				nodes.push_back(std::move(node));
			}
		media::sound::route(std::move(nodes), _channels->midi_since(_audio_midi_cursor));
	}

	// State of a video or a sound for the renderer; the file is only opened when the widget is large enough on screen
	view::MediaView App::media_view(const model::MediaWidget& m)
	{
		view::MediaView v;
		const float width = m.frame.w * _camera.scale() * _layout.largest;
		media::Player* p = media_player(m, width >= open_width);
		auto it = _media.find(&m);
		v.failed = it != _media.end() && !it->second.error.empty();
		if (!p)
			return v;
		p->update();
		v.texture = p->texture();
		v.width = p->width();
		v.height = p->height();
		v.playing = p->playing();
		const double d = p->duration();
		v.progress = d > 0.0 ? (float)(p->time() / d) : -1.0f;
		return v;
	}

	// The media widget of the active step plays (when it plays by itself); the one left pauses
	void App::media_frame()
	{
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Media && !widget->active)
				{
					const auto it = _media.find(static_cast<const model::MediaWidget*>(widget.get()));
					if (it != _media.end() && it->second.player && it->second.player->playing())
						it->second.player->pause();
				}
		const model::MediaWidget* focus = nullptr;
		if (!_editing && _slide >= 0 && _slide < (int)_presentation.slides.size() && _widget >= 0
			&& _widget < (int)_presentation.slides[_slide].widgets.size()
			&& _presentation.slides[_slide].widgets[_widget]->type() == model::WidgetType::Media
			&& _presentation.slides[_slide].widgets[_widget]->active)
			focus = static_cast<const model::MediaWidget*>(_presentation.slides[_slide].widgets[_widget].get());
		if (focus != _media_focus)
		{
			auto left = _media.find(_media_focus);
			if (left != _media.end() && left->second.player)
				left->second.player->pause();
			_media_focus = focus;
			if (focus && focus->autoplay)
				if (media::Player* p = media_player(*focus, true))
					p->play();
		}
		// players not drawn for a while: their widget is out of view or deleted; paused, then closed
		const double now = ImGui::GetTime();
		for (auto it = _media.begin(); it != _media.end();)
		{
			const double idle = it->first == _media_focus ? 0.0 : now - it->second.used;
			if (idle > forget_after)
				it = _media.erase(it);
			else
			{
				if (idle > pause_after && it->second.player && it->second.player->playing())
					it->second.player->pause();
				++it;
			}
		}
	}

	void App::media_clear()
	{
		media::sound::stop_all();
		_media_library_selection.clear();
		_media_remove_pending = false;
		_media_library_target = nullptr;
		_media_library_textures.clear();
		_media.clear();
		_media_focus = nullptr;
	}

	bool App::media_toggle(const model::Widget& widget)
	{
		if (widget.type() != model::WidgetType::Media)
			return false;
		media::Player* p = media_player(static_cast<const model::MediaWidget&>(widget), true);
		if (!p)
			return false;
		if (p->playing())
			p->pause();
		else
			p->play();
		return true;
	}

	// Properties of a media widget in the widget window
	void App::media_properties(model::MediaWidget& m)
	{
		label_row("PROP_FILE");
		if (path_button("media", m.file))
		{
			const std::string file = import_media();
			if (!file.empty())
				m.file = file, touch();
		}
		label_row("PROP_AUTOPLAY");
		if (ImGui::Checkbox("##autoplay", &m.autoplay))
			touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_AUTOPLAY_TIP"));
		label_row("PROP_LOOP");
		if (ImGui::Checkbox("##loop", &m.loop))
			touch();
		label_row("PROP_VOLUME");
		float volume = m.volume * 100.0f;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::SliderFloat("##volume", &volume, 0.0f, 100.0f, "%.0f %%"))
			m.volume = volume / 100.0f, touch();

		// playback, to try it in creation mode
		label_row("PROP_PLAYBACK");
		media::Player* p = media_player(m, true);
		auto it = _media.find(&m);
		if (!p)
		{
			ImGui::TextColored(ImVec4(0.95f, 0.42f, 0.38f, 1.0f), "%s", it != _media.end() && !it->second.error.empty() ? it->second.error.c_str() : "-");
			return;
		}
		if (ImGui::Button(p->playing() ? TR("BTN_MEDIA_PAUSE") : TR("BTN_MEDIA_PLAY")))
			p->playing() ? p->pause() : p->play();
		ImGui::SameLine();
		const double d = p->duration();
		float t = (float)p->time();
		char label[48];
		std::snprintf(label, sizeof(label), "%d:%02d / %d:%02d", (int)t / 60, (int)t % 60, (int)d / 60, (int)d % 60);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::SliderFloat("##position", &t, 0.0f, (float)std::max(d, 0.01), label))
			p->seek(t);
		if (!p->error().empty())
			ImGui::TextColored(ImVec4(0.95f, 0.42f, 0.38f, 1.0f), "%s", p->error().c_str());
	}

	void App::speaker_properties(model::SpeakerWidget& speaker)
	{
		using Source = model::SpeakerWidget::Source;
		label_row("SPEAKER_DEVICE");
		const std::string device = speaker.device.empty() ? TR("SPEAKER_DEFAULT") : speaker.device;
		if (ImGui::BeginCombo("##speaker_device", device.c_str()))
		{
			auto choice = [&](const std::string& name, const char* label) {
				if (ImGui::Selectable(label, speaker.device == name) && speaker.device != name) speaker.device = name, touch();
			};
			choice("", TR("SPEAKER_DEFAULT"));
			for (const auto& name : media::sound::output_devices()) choice(name, name.c_str());
			ImGui::EndCombo();
		}
		if (media::sound::output_error(speaker.device)) ImGui::TextWrapped("%s", TR("SPEAKER_DEVICE_ERROR"));
		label_row("SPEAKER_SOURCE");
		int source = (int)speaker.source;
		if (w::combo("##speaker_source", { TR("SPEAKER_FILE"), TR("SPEAKER_TONE"), TR("SPEAKER_MIDI"), TR("AUDIO_IN") }, source))
		{
			speaker.source = (Source)source;
			speaker.pitch_value = speaker.source == Source::Midi ? 0.0 : 440.0;
			touch();
		}
		if (speaker.source == Source::Bus)
		{
			if (typed_port_row(TR("AUDIO_IN"), speaker.audio_in, model::PortType::Audio)) touch();
			if (typed_port_row(TR("AUDIO_OUT"), speaker.audio_out, model::PortType::Audio)) touch();
		}
		else if (speaker.source == Source::File)
		{
			label_row("PROP_FILE");
			if (path_button("speaker_sound", speaker.file)) open_media_library(false, &speaker);
			label_row("SPEAKER_LOOP");
			if (ImGui::Checkbox("##speaker_loop", &speaker.loop)) touch();
		}
		else
		{
			label_row("PROP_BLOCK_OP");
			if (w::combo("##speaker_wave", { TR("WAVE_SINE"), TR("WAVE_SQUARE"), TR("WAVE_TRIANGLE"), TR("WAVE_RANDOM") }, speaker.wave)) touch();
		}
		auto channel = [&](const char* key, std::string& name, double* fixed, double maximum) {
			ImGui::PushID(key);
			label_row(key);
			ImGui::SetNextItemWidth(fixed ? -ImGui::GetFontSize() * 5.5f : -ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##channel", name, TR("PROP_CHANNEL_HINT"))) touch();
			ImGui::SameLine();
			if (channel_picker(_channels->fields(), name)) touch();
			if (fixed)
			{
				ImGui::SameLine();
				ImGui::BeginDisabled(!name.empty());
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (w::number("##fixed", *fixed, 1.0f, 0.0, maximum, "%.0f")) touch();
				ImGui::EndDisabled();
			}
			ImGui::PopID();
		};
		if (speaker.source != Source::Bus) channel("SPEAKER_GATE", speaker.gate, nullptr, 1.0);
		if (speaker.source != Source::File && speaker.source != Source::Bus)
			channel(speaker.source == Source::Midi ? "SPEAKER_NOTE" : "SPEAKER_FREQUENCY", speaker.pitch, &speaker.pitch_value, speaker.source == Source::Midi ? 127.0 : 20000.0);
		channel("SPEAKER_VOLUME", speaker.volume_channel, &speaker.volume, 100.0);
	}

	void App::audio_properties(model::AudioWidget& a)
	{
		using K = model::AudioWidget::Kind;
		label_row("PROP_BLOCK_KIND");
		std::vector<std::string> kinds;
		for (const char* key : model::AudioWidget::keys) kinds.emplace_back(TR(key));
		int kind = (int)a.kind;
		if (w::combo("##audio_kind", kinds, kind))
		{
			a.kind = (K)kind; a.gain = a.kind == K::Amplifier ? 0.0 : 35.0; a.gate = a.kind == K::Synth || a.kind == K::AudioInput ? "on" : "off"; touch();
		}
		if (a.kind == K::AudioInput)
		{
			label_row("AUDIO_INPUT_DEVICE");
			const std::string name = a.device.empty() ? TR("MIC_DEFAULT") : a.device;
			if (ImGui::BeginCombo("##audio_device", name.c_str()))
			{
				auto choice = [&](const std::string& device, const char* label) {
					if (ImGui::Selectable(label, a.device == device))
					{
						if (a.device != device) media::sound::allow_input(&a, false), a.device = device, touch();
					}
				};
				choice("", TR("MIC_DEFAULT"));
				for (const auto& device : media::sound::input_devices()) choice(device, device.c_str());
				ImGui::EndCombo();
			}
			const auto info = media::sound::input_info(&a);
			label_row("AUDIO_INPUT_ACCESS");
			if (ImGui::Button(TR(info.allowed ? "AUDIO_INPUT_DISCONNECT" : "AUDIO_INPUT_CONNECT")))
				media::sound::allow_input(&a, !info.allowed);
			if (info.error) ImGui::TextWrapped("%s", TR("AUDIO_INPUT_ERROR"));
		}
		if (a.kind == K::Player)
		{
			label_row("PROP_FILE");
			if (path_button("audio_file", a.file)) open_media_library(false, &a);
			label_row("SPEAKER_LOOP");
			if (ImGui::Checkbox("##loop", &a.loop)) touch();
		}
		if (a.kind == K::Synth || a.kind == K::Buzzer)
		{
			label_row("PROP_BLOCK_OP");
			if (w::combo("##wave", { TR("WAVE_SINE"), TR("WAVE_SQUARE"), TR("WAVE_TRIANGLE"), TR("WAVE_RANDOM") }, a.wave)) touch();
		}
		for (int i = 0; i < a.input_count(); i++)
		{
			const auto type = a.input_type(i);
			std::string& name = a.input_channel(i);
			if (type != model::PortType::Control)
			{
				if (typed_port_row(TR(type == model::PortType::Midi ? "MIDI_IN_BUS" : "AUDIO_IN"), name, type)) touch();
				continue;
			}
			double* fixed = nullptr, min = 0, max = 100;
			const char* label = a.kind == K::Recorder ? "AUDIO_RECORD_GATE" : "SPEAKER_GATE";
			if (&name == &a.frequency_channel) fixed = &a.frequency, min = 8, max = 20000, label = "SPEAKER_FREQUENCY";
			else if (&name == &a.gain_channel)
			{
				fixed = &a.gain; label = a.kind == K::Amplifier ? "AUDIO_GAIN" : "SPEAKER_VOLUME";
				if (a.kind == K::Amplifier) min = -60, max = 24;
			}
			else if (&name == &a.drive_channel) fixed = &a.drive, max = 60, label = "AUDIO_DRIVE";
			else if (&name == &a.time_channel) fixed = &a.delay_ms, min = 1, max = 2000, label = "AUDIO_TIME";
			else if (&name == &a.feedback_channel) fixed = &a.feedback, max = 95, label = "AUDIO_FEEDBACK";
			else if (&name == &a.mix_channel) fixed = &a.mix, label = "AUDIO_MIX";
			else if (&name == &a.decay_channel) fixed = &a.decay, min = 0.1, max = 10, label = "AUDIO_DECAY";
			else if (&name == &a.rate_channel) fixed = &a.rate, min = 0.1, max = 5, label = "AUDIO_RATE";
			else if (&name == &a.depth_channel) fixed = &a.depth, max = 10, label = "AUDIO_DEPTH";
			else if (&name == &a.low_channel) fixed = &a.low, min = -24, max = 24, label = "AUDIO_LOW";
			else if (&name == &a.mid_channel) fixed = &a.mid, min = -24, max = 24, label = "AUDIO_MID";
			else if (&name == &a.high_channel) fixed = &a.high, min = -24, max = 24, label = "AUDIO_HIGH";
			ImGui::PushID(i);
			label_row(label);
			ImGui::SetNextItemWidth(fixed ? -ImGui::GetFontSize() * 5.5f : -ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##audio_control", name, TR("PROP_CHANNEL_HINT"))) touch();
			ImGui::SameLine(); if (channel_picker(_channels->fields(), name)) touch();
			if (fixed)
			{
				ImGui::SameLine(); ImGui::BeginDisabled(!name.empty()); ImGui::SetNextItemWidth(-FLT_MIN);
				const bool fractional = &name == &a.decay_channel || &name == &a.rate_channel || &name == &a.depth_channel;
				if (w::number("##fixed", *fixed, fractional ? 0.1f : 1.0f, min, max, fractional ? "%.1f" : "%.0f")) touch();
				ImGui::EndDisabled();
			}
			ImGui::PopID();
		}
		if (typed_port_row(TR("AUDIO_OUT"), a.audio_out, model::PortType::Audio)) touch();
		if (a.kind == K::Recorder)
		{
			const auto take = media::sound::recording(&a);
			label_row("AUDIO_RECORD_DURATION");
			ImGui::Text("%.1f s", take.seconds);
			if (take.error) ImGui::TextWrapped("%s", TR("AUDIO_RECORD_ERROR"));
			label_row("AUDIO_RECORD_FILE");
			ImGui::BeginDisabled(take.recording);
			if (path_button("recording_file", take.path))
			{
				const std::string filter = std::string("WAV (*.wav)") + '\0' + "*.wav" + '\0' + '\0';
				std::string file = platform::save_file_dialog(filter.c_str(), take.path.empty() ? "recording.wav" : platform::file_name(take.path));
				while (!file.empty() && portable::utf8_path(file).extension() != ".wav")
				{
					file += ".wav";
					if (platform::exists(file)) file = platform::save_file_dialog(filter.c_str(), platform::file_name(file));
				}
				if (!file.empty())
					if (media::sound::select_wav(&a, file)) status(file);
					else status(i18n::fmt(TR("MSG_SAVE_FAILED"), file.c_str()), true);
			}
			ImGui::EndDisabled();
		}
	}

	void App::open_media_library(bool images, const model::Widget* target)
	{
		media::sound::stop(&_media_library_selection);
		_show_media_library = _media_library_focus = true;
		_media_library_images = images;
		_media_library_target = target;
		_media_library_selection.clear();
		_media_remove_pending = false;
	}

	void App::media_library_window()
	{
		const void* preview = &_media_library_selection;
		if (!_show_media_library || _presenting)
		{
			if (media::sound::playing(preview)) media::sound::stop(preview);
			_show_media_library = false;
			_media_library_target = nullptr;
			_media_library_textures.clear();
			return;
		}
		namespace fs = std::filesystem;
		auto utf8 = [](const fs::path& path) {
			const auto s = path.generic_u8string();
			return std::string(s.begin(), s.end());
		};
		const float em = ImGui::GetFontSize();
		const bool focus = _media_library_focus;
		if (focus) ImGui::SetNextWindowFocus();
		_media_library_focus = false;
		ImGui::SetNextWindowSize(ImVec2(em * 50.0f, em * 30.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("MEDIA_LIBRARY")) + "###media_library").c_str(), &_show_media_library))
		{
			ImGui::End();
			return;
		}
		bool images = _media_library_images;
		if (ImGui::BeginTabBar("##media_kinds"))
		{
			for (int i = 0; i < 2; i++)
				if (ImGui::BeginTabItem(TR(i ? "MEDIA_IMAGES" : "MEDIA_SOUNDS"), nullptr,
					focus && (bool)i == _media_library_images ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
				{
					if (!focus || (bool)i == _media_library_images) images = i != 0;
					ImGui::EndTabItem();
				}
			ImGui::EndTabBar();
		}
		if (images != _media_library_images)
		{
			media::sound::stop(preview);
			_media_library_selection.clear();
			_media_remove_pending = false;
			_media_library_images = images;
		}
		const fs::path root = portable::utf8_path(platform::combine(portable::data_folder(), images ? "images" : "sounds"));
		auto supported = [&](const fs::path& path) {
			std::string ext = utf8(path.extension());
			std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			if (images) return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".gif" || ext == ".tga";
			return ext == ".wav" || ext == ".mp3" || ext == ".m4a" || ext == ".aac" || ext == ".wma" || ext == ".flac";
		};
		std::error_code ec;
		fs::create_directories(root, ec);
		if (ImGui::Button(TR(images ? "MEDIA_ADD_IMAGE" : "SOUND_ADD")))
		{
			const std::string filter = std::string(TR(images ? "FILTER_IMAGES" : "SPEAKER_FILE")) + '\0'
				+ (images ? "*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tga" : "*.wav;*.mp3;*.m4a;*.aac;*.wma;*.flac") + '\0' + '\0';
			const std::string path = platform::open_file_dialog(filter.c_str());
			if (!path.empty())
			{
				const fs::path source = portable::utf8_path(path);
				fs::path target = root / source.filename();
				for (int n = 2; fs::exists(target, ec); n++)
					target = root / portable::utf8_path(utf8(source.stem()) + "-" + std::to_string(n) + utf8(source.extension()));
				if (supported(source) && fs::copy_file(source, target, fs::copy_options::none, ec))
				{
					media::sound::stop(preview);
					_media_library_selection = utf8(target.filename());
					_media_library_textures.clear();
				}
				else status(i18n::fmt(TR("MSG_IMPORT_FAILED"), path.c_str()), true);
				_media_remove_pending = false;
			}
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("SOUND_FOLDER"))) platform::open_with_system(utf8(root));
		std::vector<std::string> files;
		for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
			if (it->is_regular_file(ec) && supported(it->path())) files.push_back(utf8(it->path().filename()));
		std::sort(files.begin(), files.end());
		const float height = std::max(em * 5.0f, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing());
		const float width = ImGui::GetContentRegionAvail().x;
		ImGui::BeginChild("##media_files", ImVec2(images ? width * 0.46f : width, height), ImGuiChildFlags_Borders);
		for (const auto& name : files)
			if (ImGui::Selectable(name.c_str(), name == _media_library_selection))
			{
				media::sound::stop(preview);
				_media_library_selection = name;
				_media_remove_pending = false;
			}
		ImGui::EndChild();
		const bool selected = std::find(files.begin(), files.end(), _media_library_selection) != files.end();
		const std::string path = utf8(root / portable::utf8_path(_media_library_selection));
		if (images)
		{
			ImGui::SameLine();
			ImGui::BeginChild("##image_preview", ImVec2(0, height), ImGuiChildFlags_Borders);
			if (selected)
			{
				const view::Texture& tex = _media_library_textures.get(path);
				if (tex.valid())
				{
					const ImVec2 room = ImGui::GetContentRegionAvail();
					const float scale = std::min(room.x / tex.width, room.y / tex.height);
					if (scale > 0) ImGui::Image(tex.ref(), ImVec2(tex.width * scale, tex.height * scale));
				}
			}
			ImGui::EndChild();
		}
		ImGui::BeginDisabled(!selected);
		if (!images)
		{
			if (ImGui::Button(TR(media::sound::playing(preview) ? "SOUND_STOP" : "SOUND_PREVIEW")))
			{
				if (media::sound::playing(preview)) media::sound::stop(preview);
				else media::sound::play_file(preview, path, 0.35f, false);
			}
			ImGui::SameLine();
		}
		model::Widget* target = selected_widget();
		const auto type = images ? model::WidgetType::Image : model::WidgetType::Audio;
		const bool replace = target && target == _media_library_target && (target->type() == type || (!images && target->type() == model::WidgetType::Speaker));
		const bool can_use = _editing && _slide >= 0 && _slide < (int)_presentation.slides.size() && !is_locked(_slide, replace ? _widget : -1);
		ImGui::BeginDisabled(!can_use);
		auto use = [&](const std::string& relative) {
			if (relative.empty()) return;
			if (replace)
			{
				if (images)
				{
					auto& image = static_cast<model::ImageWidget&>(*target);
					image.file = relative;
					image.pdf.clear();
					image.thumbnail = false;
				}
				else if (target->type() == model::WidgetType::Audio) static_cast<model::AudioWidget&>(*target).file = relative;
				else
				{
					auto& speaker = static_cast<model::SpeakerWidget&>(*target);
					speaker.file = relative;
					speaker.source = model::SpeakerWidget::Source::File;
				}
				touch();
				_show_media_library = false;
			}
			else add_widget(type, model::ShapeWidget::Kind::Rectangle, relative);
			media::sound::stop(preview);
		};
		if (ImGui::Button(TR(replace ? "MEDIA_USE" : "BTN_INSERT")))
		{
			if (!_presentation.folder().empty() || save_as())
			{
				std::string error;
				const std::string relative = _presentation.import_asset(path, error);
				if (!relative.empty()) use(relative);
				else status(i18n::fmt(TR("MSG_IMPORT_FAILED"), path.c_str()), true);
			}
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button(TR(_media_remove_pending ? "SOUND_CONFIRM_REMOVE" : "SOUND_REMOVE")))
		{
			if (_media_remove_pending)
			{
				media::sound::stop(preview);
				if (fs::remove(portable::utf8_path(path), ec)) _media_library_selection.clear();
				else status(ec.message(), true);
				_media_library_textures.clear();
				_media_remove_pending = false;
			}
			else _media_remove_pending = true;
		}
		ImGui::EndDisabled();
		if (images && replace)
		{
			ImGui::SameLine();
			ImGui::BeginDisabled(!can_use);
			if (ImGui::Button(TR("BTN_CHOOSE"))) use(import_image());
			ImGui::EndDisabled();
		}
		ImGui::End();
	}

	std::string App::import_media()
	{
		// the file is copied into the folder of the presentation, which must exist
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return "";
		}
		const std::string filter = std::string(TR("FILTER_MEDIA")) + '\0' + "*.mp4;*.m4v;*.mov;*.wmv;*.avi;*.mkv;*.webm;*.mp3;*.wav;*.m4a;*.aac;*.wma;*.flac" + '\0'
			+ TR("FILTER_ALL") + '\0' + "*.*" + '\0' + '\0';
		const std::string source = platform::open_file_dialog(filter.c_str());
		if (source.empty())
			return "";
		std::string error;
		const std::string relative = _presentation.import_asset(source, error);
		if (relative.empty())
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), source.c_str()), true);
		}
		return relative;
	}
}
