// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/sound_panel.h"
#include "editor/panels/rows.h"
#include "devices/media/sound.h"
#include "devices/media/soundfont.h"
#include "common/i18n.h"
#include "common/portable.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "model/widgets/audio.h"
#include <algorithm>
#include <cfloat>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	void SoundPanel::speaker(model::SpeakerWidget& speaker)
	{
		using Source = model::SpeakerWidget::Source;
		label_row("SPEAKER_DEVICE");
		const std::string device = speaker.device.empty() ? TR("SPEAKER_DEFAULT") : speaker.device;
		if (ImGui::BeginCombo("##speaker_device", device.c_str()))
		{
			auto choice = [&](const std::string& name, const char* label) {
				if (ImGui::Selectable(label, speaker.device == name) && speaker.device != name) speaker.device = name, _host.touch();
			};
			choice("", TR("SPEAKER_DEFAULT"));
			for (const auto& name : media::sound::output_devices()) choice(name, name.c_str());
			ImGui::EndCombo();
		}
		if (media::sound::output_error(speaker.device)) ImGui::TextWrapped("%s", TR("SPEAKER_DEVICE_ERROR"));
		label_row("AUDIO_CHANNELS");
		if (w::combo("##speaker_channels", { TR("CHANNELS_STEREO"), TR("CHANNELS_LEFT"), TR("CHANNELS_RIGHT"), TR("CHANNELS_MONO") }, speaker.channels)) _host.touch();
		if (const float delay = media::sound::latency(speaker.device); delay > 0.0f)
		{
			label_row("AUDIO_LATENCY");
			ImGui::Text("%.0f ms", delay);
		}
		label_row("SPEAKER_SOURCE");
		int source = (int)speaker.source;
		if (w::combo("##speaker_source", { TR("SPEAKER_FILE"), TR("SPEAKER_TONE"), TR("SPEAKER_MIDI"), TR("AUDIO_IN") }, source))
		{
			speaker.source = (Source)source;
			speaker.pitch_value = speaker.source == Source::Midi ? 0.0 : 440.0;
			_host.touch();
		}
		if (speaker.source == Source::Bus)
		{
			if (_host.typed_port_row(TR("AUDIO_IN"), speaker.audio_in, model::PortType::Audio)) _host.touch();
			if (_host.typed_port_row(TR("AUDIO_OUT"), speaker.audio_out, model::PortType::Audio)) _host.touch();
		}
		else if (speaker.source == Source::File)
		{
			label_row("PROP_FILE");
			if (path_button("speaker_sound", speaker.file)) _host.open_media_library(false, &speaker);
			label_row("SPEAKER_LOOP");
			if (ImGui::Checkbox("##speaker_loop", &speaker.loop)) _host.touch();
		}
		else
		{
			label_row("PROP_BLOCK_OP");
			if (w::combo("##speaker_wave", { TR("WAVE_SINE"), TR("WAVE_SQUARE"), TR("WAVE_TRIANGLE"), TR("WAVE_RANDOM"), TR("WAVE_SAW") }, speaker.wave)) _host.touch();
		}
		auto channel = [&](const char* key, std::string& name, double* fixed, double maximum) {
			ImGui::PushID(key);
			label_row(key);
			ImGui::SetNextItemWidth(fixed ? -ImGui::GetFontSize() * 5.5f : -ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##channel", name, TR("PROP_CHANNEL_HINT"))) _host.touch();
			_host.channel_tip(name, { fixed ? Expected::Number : Expected::Switch, 0.0, fixed ? maximum : 0.0, TR(key) });
			ImGui::SameLine();
			if (_host.pick_channel(name)) _host.touch();
			if (fixed)
			{
				ImGui::SameLine();
				ImGui::BeginDisabled(!name.empty());
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (w::number("##fixed", *fixed, 1.0f, 0.0, maximum, "%.0f")) _host.touch();
				ImGui::EndDisabled();
			}
			ImGui::PopID();
		};
		if (speaker.source != Source::Bus) channel("SPEAKER_GATE", speaker.gate, nullptr, 1.0);
		if (speaker.source != Source::File && speaker.source != Source::Bus)
			channel(speaker.source == Source::Midi ? "SPEAKER_NOTE" : "SPEAKER_FREQUENCY", speaker.pitch, &speaker.pitch_value, speaker.source == Source::Midi ? 127.0 : 20000.0);
		channel("SPEAKER_VOLUME", speaker.volume_channel, &speaker.volume, 100.0);
	}

	void SoundPanel::audio(model::AudioWidget& a)
	{
		using K = model::AudioWidget::Kind;
		label_row("PROP_BLOCK_KIND");
		std::vector<std::string> kinds;
		for (const char* key : model::AudioWidget::keys) kinds.emplace_back(TR(key));
		int kind = (int)a.kind;
		if (w::combo("##audio_kind", kinds, kind))
		{
			a.kind = (K)kind; a.gain = a.kind == K::Amplifier ? 0.0 : 35.0; a.gate = a.kind == K::Synth || a.kind >= K::Sampler || a.kind == K::AudioInput ? "on" : "off"; _host.touch();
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
						if (a.device != device) media::sound::allow_input(&a, false), a.device = device, _host.touch();
					}
				};
				choice("", TR("MIC_DEFAULT"));
				for (const auto& device : media::sound::input_devices()) choice(device, device.c_str());
				ImGui::EndCombo();
			}
			label_row("AUDIO_CHANNELS");
			if (w::combo("##input_channels", { TR("CHANNELS_STEREO"), TR("CHANNELS_LEFT"), TR("CHANNELS_RIGHT"), TR("CHANNELS_MONO") }, a.channels)) _host.touch();
			const auto info = media::sound::input_info(&a);
			label_row("AUDIO_INPUT_ACCESS");
			if (ImGui::Button(TR(info.allowed ? "AUDIO_INPUT_DISCONNECT" : "AUDIO_INPUT_CONNECT")))
				media::sound::allow_input(&a, !info.allowed);
			if (info.error) ImGui::TextWrapped("%s", TR("AUDIO_INPUT_ERROR"));
		}
		if (a.kind == K::Player)
		{
			label_row("PROP_FILE");
			if (path_button("audio_file", a.file)) _host.open_media_library(false, &a);
			label_row("SPEAKER_LOOP");
			if (ImGui::Checkbox("##loop", &a.loop)) _host.touch();
			label_row("PROP_PLAY_SPEED");
			ImGui::SetNextItemWidth(-FLT_MIN);
			const double slowest = 0.25, fastest = 4.0;
			if (ImGui::SliderScalar("##speed", ImGuiDataType_Double, &a.speed, &slowest, &fastest, "%.2f \xc3\x97")) _host.touch();
			if (_host.channel_rows(a.speed_channel, false, "PROP_PLAY_SPEED_CHANNEL", { Expected::Number, 0.25, 4.0 })) _host.touch();
			if (_host.channel_rows(a.position_channel, false, "PROP_PLAY_POSITION_CHANNEL", { Expected::Number, 0.0, 100.0 })) _host.touch();
		}
		if (a.kind == K::Sampler)
		{
			label_row("PROP_FILE");
			if (path_button("sample_file", a.file)) _host.open_media_library(false, &a);
			label_row("AUDIO_ROOT_NOTE");
			ImGui::SetNextItemWidth(-FLT_MIN);
			const int lowest = 0, highest = 127;
			if (ImGui::SliderScalar("##root", ImGuiDataType_S32, &a.root, &lowest, &highest)) _host.touch();
			ImGui::SetItemTooltip("%s", TR("AUDIO_ROOT_NOTE_TIP"));
			label_row("SPEAKER_LOOP");
			if (ImGui::Checkbox("##sample_loop", &a.loop)) _host.touch();
		}
		if (a.kind == K::SoundFont)
		{
			label_row("PROP_FILE");
			if (path_button("soundfont_file", a.file))
			{
				// the bank is copied beside the presentation, which must have a folder
				if (_host.presentation().folder().empty())
					_host.status(TR("MSG_SOUNDFONT_SAVE_FIRST"), true);
				else
				{
					const std::string filter = std::string("SoundFont (*.sf2)") + '\0' + "*.sf2" + '\0' + '\0';
					if (const std::string source = platform::open_file_dialog(filter.c_str()); !source.empty())
					{
						std::string error;
						if (const std::string copied = _host.presentation().import_asset(source, error); !copied.empty())
							a.file = copied, a.instrument = 0, _host.touch();
						else
							_host.status(error, true);
					}
				}
			}
			if (!a.file.empty())
			{
				const auto& names = media::soundfont::instruments(_host.presentation().path_of(a.file));
				label_row("AUDIO_INSTRUMENT");
				if (w::combo("##instrument", names, a.instrument)) _host.touch();
				if (names.empty()) ImGui::TextWrapped("%s", TR("AUDIO_SOUNDFONT_ERROR"));
			}
		}
		if (a.kind == K::Convolution)
		{
			label_row("AUDIO_IMPULSE");
			if (path_button("impulse_file", a.file)) _host.open_media_library(false, &a);
			ImGui::SetItemTooltip("%s", TR("AUDIO_IMPULSE_TIP"));
		}
		if (a.kind == K::Synth || a.kind == K::Buzzer)
		{
			label_row("PROP_BLOCK_OP");
			// only the synthesizer has a wavetable
			std::vector<std::string> waves = { TR("WAVE_SINE"), TR("WAVE_SQUARE"), TR("WAVE_TRIANGLE"), TR("WAVE_RANDOM"), TR("WAVE_SAW") };
			if (a.kind == K::Synth)
				waves.emplace_back(TR("WAVE_TABLE"));
			if (w::combo("##wave", waves, a.wave)) _host.touch();
			if (a.kind == K::Synth)
			{
				label_row("PROP_SYNTH_PATCH");
				if (w::input("##patch", a.patch, "cutoff=800 res=4 fm=2")) _host.touch();
				ImGui::SetItemTooltip("%s", "attack release fm ratio cutoff res lfo vibrato tremolo sweep table morph");
			}
		}
		if (a.kind == K::Filter)
		{
			label_row("PROP_BLOCK_OP");
			if (w::combo("##filter_type", { TR("FILTER_LOW"), TR("FILTER_HIGH"), TR("FILTER_BAND"), TR("FILTER_NOTCH"), TR("FILTER_PEAK") }, a.wave)) _host.touch();
		}
		for (int i = 0; i < a.input_count(); i++)
		{
			const auto type = a.input_type(i);
			std::string& name = a.input_channel(i);
			if (type != model::PortType::Control)
			{
				if (_host.typed_port_row(TR(type == model::PortType::Midi ? "MIDI_IN_BUS" : "AUDIO_IN"), name, type)) _host.touch();
				continue;
			}
			double* fixed = nullptr, min = 0, max = 100;
			const char* label = a.kind == K::Recorder ? "AUDIO_RECORD_GATE" : "SPEAKER_GATE";
			if (&name == &a.frequency_channel) fixed = &a.frequency, min = 8, max = 20000, label = a.kind == K::Saturation ? "AUDIO_TONE" : "SPEAKER_FREQUENCY";
			else if (&name == &a.gain_channel)
			{
				fixed = &a.gain; label = a.kind == K::Amplifier ? "AUDIO_GAIN" : "SPEAKER_VOLUME";
				if (a.kind == K::Amplifier) min = -60, max = 24;
			}
			else if (&name == &a.threshold_channel) fixed = &a.threshold, min = -60, max = 0, label = "AUDIO_THRESHOLD";
			else if (&name == &a.ratio_channel) fixed = &a.ratio, min = 1, max = a.kind == K::Crusher ? 16 : 20, label = a.kind == K::Crusher ? "AUDIO_BITS" : a.kind == K::Saturation ? "AUDIO_DRIVE" : "AUDIO_RATIO";
			else if (&name == &a.q_channel) fixed = &a.q, min = 0.1, max = 20, label = "AUDIO_RESONANCE";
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
			if (w::input("##audio_control", name, TR("PROP_CHANNEL_HINT"))) _host.touch();
			_host.channel_tip(name, { fixed ? Expected::Number : Expected::Switch, fixed ? min : 0.0, fixed ? max : 0.0, TR(label) });
			ImGui::SameLine(); if (_host.pick_channel(name)) _host.touch();
			if (fixed)
			{
				ImGui::SameLine(); ImGui::BeginDisabled(!name.empty()); ImGui::SetNextItemWidth(-FLT_MIN);
				const bool fractional = &name == &a.decay_channel || &name == &a.rate_channel || &name == &a.depth_channel || &name == &a.q_channel;
				if (w::number("##fixed", *fixed, fractional ? 0.1f : 1.0f, min, max, fractional ? "%.1f" : "%.0f")) _host.touch();
				ImGui::EndDisabled();
			}
			ImGui::PopID();
		}
		if (_host.typed_port_row(TR("AUDIO_OUT"), a.audio_out, model::PortType::Audio)) _host.touch();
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
					if (media::sound::select_wav(&a, file)) _host.status(file);
					else _host.status(i18n::fmt(TR("MSG_SAVE_FAILED"), file.c_str()), true);
			}
			ImGui::EndDisabled();
		}
	}
}
