// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/basic_panel.h"
#include "editor/prose_field.h"
#include "gpu/passes.h"
#include "gpu/solid.h"
#include "editor/panels/rows.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/content.h"
#include "model/widgets/drawing.h"
#include "model/widgets/form.h"
#include "model/widgets/generative.h"
#include "model/widgets/clock.h"
#include <algorithm>
#include <cfloat>
#include <string>

namespace w = imgui_widgets;

namespace ui
{
	void BasicPanel::clock(model::ClockWidget& c)
	{
		label_row("PROP_CLOCK_KIND");
		const std::vector<std::string> kinds = { TR("CLOCK_ANALOG"), TR("CLOCK_DIGITAL"), TR("CLOCK_COUNTDOWN"), TR("CLOCK_STOPWATCH"), TR("CLOCK_FRAME_RATE") };
		int kind = (int)c.kind;
		if (w::combo("##clock_kind", kinds, kind) && kind >= 0)
			c.kind = (model::ClockWidget::Kind)kind, _host.touch();
		if (c.kind == model::ClockWidget::Kind::Countdown)
		{
			label_row("PROP_CLOCK_MINUTES");
			double minutes = c.seconds / 60.0;
			if (w::number("##clock_minutes", minutes, 0.05f, 0.1, 1440.0, "%.2f min"))
				c.seconds = (float)(minutes * 60.0), _host.touch();
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("PROP_CLOCK_MINUTES_TIP"));
		}
		else if (c.kind == model::ClockWidget::Kind::FrameRate)
		{
			if (_host.channel_rows(c.channel, true)) _host.touch();
		}
		else if (c.kind != model::ClockWidget::Kind::Stopwatch)
		{
			label_row("PROP_CLOCK_SECONDS");
			if (ImGui::Checkbox("##clock_seconds", &c.show_seconds)) _host.touch();
		}
		label_row("PROP_COLOR");
		if (color_edit("##clock_color", c.color)) _host.touch();
		label_row("PROP_CLOCK_ACCENT");
		if (color_edit("##clock_accent", c.accent)) _host.touch();
		if (background_rows(c.background)) _host.touch();
	}

	void BasicPanel::generative(model::GenerativeWidget& g)
	{
		label_row("PROP_GEN_KIND");
		const std::vector<std::string> kinds = { TR("GEN_FRACTAL"), TR("GEN_NOISE"), TR("GEN_TILING"), TR("GEN_PARTICLES"), TR("GEN_REACTION"), TR("GEN_PLANT"), TR("GEN_TERRAIN"), TR("GEN_SHADER"), TR("GEN_SOLID") };
		int kind = (int)g.kind;
		if (w::combo("##gen_kind", kinds, kind) && kind >= 0)
		{
			g.kind = (model::GenerativeWidget::Kind)kind, g.state.reset(), _host.touch();
			// grass, rock and a day sky instead of the colours of the flat pictures
			if (g.kind == model::GenerativeWidget::Kind::Terrain && g.color == model::GenerativeWidget().color)
				g.color = 0x3F6B3AFF, g.accent = 0x8A7A66FF, g.background = 0x6C8FB4FF;
		}
		// the channel of a setting, under it
		auto channel = [&](std::string& name, bool written) {
			ImGui::PushID(&name);
			if (_host.channel_rows(name, written)) _host.touch();
			ImGui::PopID();
		};
		const bool terrain = g.kind == model::GenerativeWidget::Kind::Terrain;
		if (terrain)
		{
			label_row("PROP_GEN_SHAPE");
			const std::vector<std::string> shapes = { TR("GEN_MOUNTAINS"), TR("GEN_VALLEY"), TR("GEN_CANYON") };
			if (w::combo("##gen_shape", shapes, g.shape) && g.shape >= 0)
				_host.touch();
		}
		using Kind = model::GenerativeWidget::Kind;
		if (g.kind == Kind::Fractal || g.kind == Kind::Noise || g.kind == Kind::Reaction)
		{
			label_row("PROP_GEN_COMBINE");
			const std::vector<std::string> seconds = { TR("GEN_NONE"), TR("GEN_NOISE"), TR("GEN_FRACTAL"), TR("GEN_GROUND") };
			if (w::combo("##gen_combine", seconds, g.combine) && g.combine >= 0)
				_host.touch();
			if (g.combine > 0)
			{
				label_row("PROP_GEN_OPERATION");
				const std::vector<std::string> operations = { TR("GEN_MIX"), TR("GEN_MULTIPLY"), TR("GEN_DIFFERENCE"), TR("GEN_DISTORT") };
				if (w::combo("##gen_operation", operations, g.operation) && g.operation >= 0)
					_host.touch();
				label_row("PROP_GEN_AMOUNT");
				if (w::number("##gen_amount", g.amount, 0.01f, 0.0, 1.0, "%.2f"))
					_host.touch();
				channel(g.channel_amount, false);
			}
		}
		const bool body = g.kind == model::GenerativeWidget::Kind::Solid;
		// the name other widgets and the scripts read the picture by; a shader pass is read by it too
		label_row(g.kind == Kind::Shader ? "PROP_GEN_OUTPUT" : "PROP_GEN_NAME");
		if (w::input("##gen_output", g.output)) _host.touch();
		ImGui::SetItemTooltip(TR("PROP_GEN_NAME_TIP"), g.output.empty() ? "nom" : g.output.c_str());
		if (g.kind == model::GenerativeWidget::Kind::Shader || body)
		{
			const char* const standard = body ? gpu::default_solid_shader() : gpu::default_shader();
			label_row("PROP_GEN_SHADER");
			// compiled when the field is left, not at each key
			static std::string text;
			static const void* edited = nullptr;
			if (edited != &g)
				text = g.code.empty() ? standard : g.code, edited = &g;
			multiline_field("##gen_shader", text, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 10.0f));
			if (ImGui::IsItemDeactivatedAfterEdit())
				g.code = text == standard ? "" : text, _host.touch();
			else if (!ImGui::IsItemActive())
				edited = nullptr;
			label_row("PROP_GEN_IMAGE");
			if (path_button("##gen_image", g.image))
			{
				const std::string file = _host.import_image();
				if (!file.empty())
					g.image = file, _host.touch();
			}
			if (!g.image.empty())
			{
				ImGui::SameLine();
				if (ImGui::SmallButton("x##gen_image_clear"))
					g.image.clear(), _host.touch();
			}
			if (generated_row(_host, g.image))
				_host.touch();
			if (!body)
			{
				label_row("PROP_GEN_INPUT");
				if (w::input("##gen_input", g.input)) _host.touch();
			}
			const std::string error = gpu::shader_error(g.code);
			if (!error.empty())
				ImGui::TextWrapped("%s", error.c_str());
		}
		if (body)
		{
			label_row("PROP_GEN_SHAPE");
			const std::vector<std::string> solids = { TR("GEN_CUBE"), TR("GEN_SPHERE"), TR("GEN_TORUS"), TR("GEN_GROUND") };
			if (w::combo("##gen_solid", solids, g.solid) && g.solid >= 0)
				_host.touch();
		}
		label_row(body ? "PROP_GEN_TURN" : terrain ? "PROP_GEN_RELIEF" : "PROP_GEN_A");
		if (w::number("##gen_a", g.a, 0.005f, 0.0, 1.0, "%.2f")) _host.touch();
		channel(g.channel_a, false);
		label_row(body ? "PROP_GEN_TILT" : terrain ? "PROP_GEN_WATER" : "PROP_GEN_B");
		if (w::number("##gen_b", g.b, 0.005f, 0.0, 1.0, "%.2f")) _host.touch();
		channel(g.channel_b, false);
		if (!g.channel_a.empty() || !g.channel_b.empty())
		{
			label_row("PROP_GEN_RANGE");
			if (w::number("##gen_range", g.range, 0.5f, 0.001, 1000000.0, "%g")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_GEN_RANGE_TIP"));
		}
		if (terrain)
		{
			label_row("PROP_GEN_ALTITUDE");
			if (w::number("##gen_altitude", g.altitude, 0.005f, 0.0, 1.0, "%.2f")) _host.touch();
			channel(g.channel_altitude, false);
			label_row("PROP_GEN_HEADING");
			if (w::number("##gen_heading", g.heading, 0.5f, -180.0, 180.0, "%.0f")) _host.touch();
			channel(g.channel_heading, false);
			label_row("PROP_GEN_FOG");
			if (w::number("##gen_fog", g.fog, 0.005f, 0.0, 1.0, "%.2f")) _host.touch();
			channel(g.channel_fog, false);
		}
		if (body)
		{
			label_row("PROP_GEN_CAMERA");
			const std::vector<std::string> cameras = { TR("GEN_CAM_ORBIT"), TR("GEN_CAM_ISO"), TR("GEN_CAM_FPS") };
			if (w::combo("##gen_camera", cameras, g.camera) && g.camera >= 0)
				_host.touch(), g.view_state = {};
			label_row("PROP_GEN_PATH");
			multiline_field("##gen_path", g.path, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 5.0f));
			if (ImGui::IsItemDeactivatedAfterEdit()) _host.touch();
			if (!g.path.empty())
			{
				label_row("PROP_GEN_PATH_AT");
				if (w::number("##gen_path_at", g.path_at, 0.005f, 0.0, 1.0, "%.2f")) _host.touch();
				channel(g.channel_path_at, false);
				label_row("PROP_GEN_SMOOTH");
				if (w::number("##gen_smooth", g.smooth, 0.02f, 0.0, 10.0, "%.1f")) _host.touch();
			}
			label_row("PROP_GEN_DISTANCE");
			if (w::number("##gen_distance", g.distance, 0.02f, 1.0, 30.0, "%.1f")) _host.touch();
			channel(g.channel_distance, false);
		}
		label_row("PROP_GEN_DETAIL");
		if (ImGui::SliderInt("##gen_detail", &g.detail, 1, 10)) _host.touch();
		channel(g.channel_detail, false);
		label_row("PROP_GEN_SPEED");
		if (w::number("##gen_speed", g.speed, 0.02f, 0.0, 10.0, "%.2f")) _host.touch();
		channel(g.channel_speed, false);
		label_row("PROP_GEN_SEED");
		if (ImGui::InputInt("##gen_seed", &g.seed)) _host.touch();
		channel(g.channel_seed, false);
		label_row("PROP_COLOR");
		if (color_edit("##gen_color", g.color)) _host.touch();
		ImGui::SetItemTooltip("%s", TR("PROP_GEN_COLOR_TIP"));
		channel(g.channel_color, false);
		if (g.kind == model::GenerativeWidget::Kind::Plant || terrain)
		{
			label_row("PROP_CLOCK_ACCENT");
			if (color_edit("##gen_accent", g.accent)) _host.touch();
			channel(g.channel_accent, false);
		}
		if (background_rows(g.background)) _host.touch();
		channel(g.channel_background, false);
		ImGui::SeparatorText(TR("PROP_GEN_OUTPUT"));
		channel(g.channel_out, true);
		ImGui::SetItemTooltip("%s", TR("PROP_GEN_OUT_TIP"));
		label_row("PROP_GEN_DATA");
		ImGui::TextDisabled("%s", TR("PROP_GEN_DATA_TIP"));
		channel(g.channel_data, true);
	}

	void BasicPanel::qr(model::QrWidget& q)
	{
		label_row("PROP_QR_TEXT");
		if (w::input("##qr_text", q.text, "https://")) _host.touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_QR_TEXT_TIP"));
		label_row("PROP_QR_LEVEL");
		const std::vector<std::string> levels = { "7 %", "15 %", "25 %", "30 %" };
		if (w::combo("##qr_level", levels, q.level)) _host.touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_QR_LEVEL_TIP"));
		label_row("PROP_COLOR");
		if (color_edit("##qr_color", q.color)) _host.touch();
		if (background_rows(q.background)) _host.touch();
	}

	void BasicPanel::code(model::CodeWidget& c)
	{
		label_row("PROP_CODE");
		ImGui::PushFont(_host.mono_font(), ImGui::GetFontSize());
		_code.set_language(c.language);
		if (_code.edit("##code", c.code, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 12.0f), nullptr, false))
			_host.touch();
		ImGui::PopFont();
		label_row("PROP_LANGUAGE");
		static const std::vector<std::string> languages = { "c", "cpp", "csharp", "java", "javascript", "json", "python", "rust", "shell", "sql" };
		if (w::combo("##language", languages, c.language, "-"))
			_host.touch();
		label_row("PROP_SIZE");
		if (number("##size", c.size, 0.5f, 1.0, 5000.0, "%.1f")) _host.touch();
	}

	bool BasicPanel::drawing(model::DrawingWidget& d)
	{
		label_row("PROP_FILE");
		if (path_button("drawing", d.file) && _host.import_drawing(d))
			_host.touch();
		if (background_rows(d.background)) _host.touch();
		label_row("PROP_ONE_COLOR");
		bool one = (d.tint & 0xFF) != 0;
		if (ImGui::Checkbox("##one_color", &one))
			d.tint = one ? 0xFFFFFFFF : 0, _host.touch();
		if (one)
		{
			label_row("PROP_COLOR");
			if (color_edit("##tint", d.tint))
			{
				d.tint |= 1;									// fully transparent would mean its own colours
				_host.touch();
			}
		}
		label_row("PROP_THIN_LINES");
		if (number("##line_width", d.line_width, 0.05f, 0.1, 100.0, "%.1f")) _host.touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_THIN_LINES_TIP"));
		w::row("");
		const bool split = ImGui::Button(TR("BTN_SPLIT_DRAWING"), ImVec2(-FLT_MIN, 0.0f));
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_SPLIT_DRAWING_TIP"));
		return split;
	}
}
