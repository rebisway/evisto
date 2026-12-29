// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Library of widgets: one window that lists the widgets Evisto brings and the widget files (.evw) of the user, kept in the
// folder "widgets" of the data. The user finds a widget by category or by name, reads what it does and adds it to the slide.

#include "model/widgets/generative.h"
#include "app/app.h"
#include "settings/preferences.h"
#include "devices/net/midi.h"
#include "devices/net/serial.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/zip.h"
#include "devices/media/pdf_render.h"
#include "app/window_zoom.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/audio.h"
#include "model/widgets/drawing.h"
#include "model/widgets/form.h"
#include "model/widgets/clock.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/connection.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <sstream>
#include <cctype>
#include <cfloat>

namespace ui
{
	namespace platform = imgui_app::platform;
	namespace w = imgui_widgets;
	namespace fs = std::filesystem;

	namespace
	{
		// by type, so that a dashboard or a simulation is built from single pieces; the last one holds the widget files delivered with Evisto
		enum class Category { Content, Media, Interactive, Data, Instruments, Controls, Simulation, Logic, Audio, Connections, Examples, Algorithm, Flowchart, Grafcet, Project, Gpu };
		constexpr int category_count = 14;
		// the kinds of instruments, controls and blocks are entries of their own: id = base + kind
		constexpr int instrument_base = 100, control_base = 200, block_base = 300, logic_base = 350, flip_base = 360, audio_base = 400, more_blocks = 500, gpu_base = 700, algo_base = 800, project_base = 830, flow_base = 850;
		constexpr int algo_count = (int)model::AlgorithmWidget::Kind::Output + 1;
		constexpr int grafcet_base = 880;	// initial step, step, transition, action

		// The box of an entry of the grafcet category
		void set_grafcet(model::AlgorithmWidget& a, int entry)
		{
			using Kind = model::AlgorithmWidget::Kind;
			a.kind = entry < 2 ? Kind::GrafcetStep : entry == 2 ? Kind::GrafcetTransition : Kind::GrafcetAction;
			a.operation = entry == 0;
			a.program = "grafcet";
			a.left = "1", a.right = "0";
		}
		// ready-made instruments of a trade, from instrument_base + 50 on: a kind, a unit and a scale
		constexpr int preset_base = instrument_base + 50;
		struct Preset
		{
			model::InstrumentWidget::Kind kind;
			const char* name;
			const char* unit;
			double min, max, value;
			int decimals;
			double warn, alarm;				// NAN: no zone
		};
		using IK = model::InstrumentWidget::Kind;
		const Preset presets[] = {
			{ IK::Panel, "PRESET_VOLTMETER", "V", 0.0, 30.0, 12.0, 1, NAN, NAN },
			{ IK::Panel, "PRESET_AMMETER", "A", 0.0, 10.0, 3.2, 2, NAN, NAN },
			{ IK::Dial, "PRESET_WATTMETER", "W", 0.0, 3000.0, 1250.0, 0, 2400.0, 2800.0 },
			{ IK::Dial, "PRESET_PRESSURE", "bar", 0.0, 10.0, 4.5, 1, 7.0, 9.0 },
			{ IK::Dial, "PRESET_TACHOMETER", "rpm", 0.0, 8000.0, 3200.0, 0, 6000.0, 7000.0 },
			{ IK::Dial, "PRESET_SPEEDOMETER", "km/h", 0.0, 200.0, 90.0, 0, NAN, NAN },
			{ IK::Ring, "PRESET_HYGROMETER", "%", 0.0, 100.0, 48.0, 0, NAN, NAN },
			{ IK::Tank, "PRESET_TANK_LEVEL", "%", 0.0, 100.0, 62.0, 0, 80.0, 95.0 },
			{ IK::Compass, "PRESET_WIND", "\xc2\xb0", 0.0, 360.0, 225.0, 0, NAN, NAN },
			{ IK::Vu, "PRESET_VU", "dB", -40.0, 3.0, -8.0, 0, -6.0, 0.0 },
		};

		// The kind of a control entry, and for a ready-made one its range and its texts; `tall`: its frame is upright
		void apply_control(model::ControlWidget& c, int id, bool& tall)
		{
			using CK = model::ControlWidget::Kind;
			tall = false;
			switch (id - control_base)
			{
			case 50: c.kind = CK::Slider, c.min = 0.0, c.max = 100.0, c.value = 60.0, c.unit = "%", c.label = i18n::tr("PRESET_DIMMER"); break;
			case 51: c.kind = CK::Knob, c.min = 5.0, c.max = 30.0, c.step = 0.5, c.decimals = 1, c.value = 20.0, c.unit = "\xc2\xb0" "C", c.label = i18n::tr("PRESET_THERMOSTAT"); break;
			case 52: c.kind = CK::Slider, c.min = -60.0, c.max = 0.0, c.value = -12.0, c.unit = "dB", c.label = i18n::tr("PRESET_FADER"), tall = true; break;
			case 53: c.kind = CK::Radio, c.options = { i18n::tr("PRESET_MODE_OFF"), i18n::tr("PRESET_MODE_AUTO"), i18n::tr("PRESET_MODE_MANUAL") }, c.value = 1.0, c.label = i18n::tr("PRESET_MODE"); break;
			case 54: c.kind = CK::Stepper, c.min = 0.0, c.max = 10.0, c.step = 1.0, c.value = 3.0, c.label = i18n::tr("PRESET_SETPOINT"); break;
			default:
				c.kind = (CK)(id - control_base);
				if ((c.kind == CK::Selector || c.kind == CK::Radio) && c.options.empty())
					c.options = { i18n::tr("CONTROL_SAMPLE_OFF"), "1", "2", "3" };
				if (c.kind == CK::Stepper)
					c.min = 0.0, c.max = 10.0, c.step = 1.0;
				if (c.kind == CK::Joystick)
					c.min = -100.0, c.max = 100.0, c.value = 0.0;
				if (c.kind == CK::Range)
					c.value = 20.0, c.high = 80.0;
				if (c.kind == CK::Keypad)
					c.min = 0.0, c.max = 9999.0, c.value = 1234.0, tall = true;
				if (c.kind == CK::Piano)
					c.min = 48.0, c.max = 72.0, c.value = 0.0, c.label = "Piano";
				if (c.kind == CK::Mixer)
					c.min = 0.0, c.max = 100.0, c.value = 75.0, c.options = { "drums", "bass", "keys", "voice" };
				break;
			}
			c.value = c.clamp(c.value);
		}

		// The fixed inputs a new block starts with: a pendulum of 1 m let go from 30 degrees, a spring of 20 N/m with 1 kg
		void block_defaults(model::BlockWidget& b)
		{
			using BK = model::BlockWidget::Kind;
			if (b.lab())
				b.reset_lab();
			if (b.kind == BK::Pendulum)
				b.inputs[0].value = 1.0, b.inputs[1].value = 0.1, b.amplitude = 30.0;
			else if (b.kind == BK::Spring)
				b.inputs[0].value = 20.0, b.inputs[1].value = 1.0, b.inputs[2].value = 0.3, b.amplitude = 50.0;
			else if (b.kind == BK::BinaryCounter) b.inputs[0].value = 1.0;
			else if (b.kind == BK::Decoder) b.inputs[1].value = 1.0;
			else if (b.kind == BK::Quartz) b.inputs[0].value = 1.0, b.gain = 1.0, b.amplitude = 50.0;
			else if (b.kind == BK::PresetCounter) b.inputs[2].value = 10.0;
			else if (b.kind == BK::Schedule) b.inputs[0].value = 1.0;
			else if (b.kind == BK::Transfer) b.data = "1 / 1 1";
			else if (b.kind == BK::Envelope) b.data = "0.1 0.2 0.7 0.5";
			else if (b.kind == BK::DeadZone) b.threshold = 5.0;
			else if (b.kind == BK::Ramp) b.gain = 10.0;
			else if (b.kind == BK::Average || b.kind == BK::Delay || b.kind == BK::Rms || b.kind == BK::Window) b.period = 1.0;
			else if (b.kind == BK::Noise) b.amplitude = 5.0;
			else if (b.kind == BK::Debounce) b.period = 0.05;
		}

		// The kind of an instrument entry, and for a ready-made one its unit, scale and name
		void apply_instrument(model::InstrumentWidget& m, int id)
		{
			if (id < preset_base)
			{
				m.kind = (model::InstrumentWidget::Kind)(id - instrument_base);
				if (m.kind == IK::Led)
					m.value = 1.0;
				else if (m.kind == IK::Compass)
					m.max = 360.0, m.unit = "\xc2\xb0", m.value = 225.0;
				else if (m.kind == IK::Xy)
					m.min = -100.0, m.max = 100.0, m.value = 0.0;
				else if (m.kind == IK::Light)
					m.max = 2.0, m.value = 0.0;
				else if (m.kind == IK::Pipe || m.kind == IK::Pump || m.kind == IK::Valve)
					m.value = 60.0;
				else if (m.kind == IK::Plot)
					m.min = -10.0, m.max = 10.0, m.value = 5.0;
				else if (m.kind == IK::Pendulum)
					m.min = -90.0, m.max = 90.0, m.value = 25.0;
				else if (m.kind == IK::Crank)
					m.value = 60.0, m.format = "radius=20 length=60", m.unit = "\xc2\xb0";
				else if (m.kind == IK::Cam)
					m.value = 90.0, m.format = "lift=20 rise=120 dwell=60 fall=120", m.unit = "\xc2\xb0";
				else if (m.kind == IK::Rack)
					m.min = -100.0, m.max = 100.0, m.value = 25.0, m.format = "radius=10";
				else if (m.kind == IK::Belt)
					m.value = 30.0, m.format = "d1=40 d2=80", m.unit = "\xc2\xb0";
				else if (m.kind == IK::Screw)
					m.value = 40.0, m.format = "pitch=5";
				else if (m.kind == IK::Cylinder)
					m.value = 60.0;
				else if (m.kind == IK::Formatted)
					m.value = 12.5, m.decimals = 1, m.format = "{} m/s";
				else if (m.kind == IK::Positions)
					m.value = 1.0, m.options = { i18n::tr("PRESET_MODE_OFF"), i18n::tr("PRESET_MODE_AUTO"), i18n::tr("PRESET_MODE_MANUAL") };
				else if (m.kind == IK::Equation)
					m.format = "x = \\frac{-b \\pm \\sqrt{b^2 - 4ac}}{2a}";
				else if (m.kind == IK::Table)
					m.decimals = 1, m.options = { "speed", "temperature", "pressure" };
				else if (m.kind == IK::Spring)
					m.min = -100.0, m.max = 100.0, m.value = 0.0;
				else if (m.kind == IK::Alarms)
					m.use_warn = m.use_alarm = true, m.value = 95.0;
				return;
			}
			const Preset& p = presets[std::clamp(id - preset_base, 0, (int)std::size(presets) - 1)];
			m.kind = p.kind, m.unit = p.unit, m.min = p.min, m.max = p.max, m.value = p.value, m.decimals = p.decimals;
			m.label = i18n::tr(p.name);
			m.use_warn = !std::isnan(p.warn), m.use_alarm = !std::isnan(p.alarm);
			if (m.use_warn)
				m.warn = p.warn;
			if (m.use_alarm)
				m.alarm = p.alarm;
		}

		// The ready-made shaders of the library; an empty one is the shader of Evisto
		const char* gpu_shaders[] = { "",
			R"(vec4 shade(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(param[0].y / param[0].z, 1.0);
    float ring = 0.5 + 0.5 * sin(length(p) * (20.0 + 80.0 * param[1].x) - 3.0 * param[0].x);
    return vec4(mix(param[4].rgb, param[2].rgb, ring), 1.0);
}
)",
			R"(vec4 shade(vec2 uv)
{
    vec2 p = uv * vec2(param[0].y / param[0].z, 1.0) * (10.0 + 40.0 * param[1].x);
    vec2 cell = floor(p + vec2(param[0].x * (0.5 + 2.0 * param[1].y), 0.0));
    float seed = fract(sin(dot(cell, vec2(12.99, 78.23)) + param[0].w) * 43758.55);
    vec2 d = fract(p + vec2(param[0].x * (0.5 + 2.0 * param[1].y), 0.0)) - 0.5;
    float star = step(0.93, seed) * smoothstep(0.35, 0.0, length(d));
    return vec4(param[4].rgb + param[2].rgb * star, 1.0);
}
)" };

		// The entries after the shaders are solids
		void apply_gpu(model::GenerativeWidget& g, int entry)
		{
			using Kind = model::GenerativeWidget::Kind;
			if (entry < 3)
				g.kind = Kind::Shader, g.code = gpu_shaders[entry];
			else
				g.kind = Kind::Solid, g.solid = entry == 3 ? 0 : entry == 4 ? 2 : 3, g.b = 0.65;
		}

		// A widget delivered with Evisto; `button` and `tip` are existing language keys, so the library and the old buttons say the same
		struct Entry
		{
			int id;
			Category category;
			const char* button;
			const char* tip;
		};

		const Entry entries[] = {
			{ 0, Category::Content, "BTN_ADD_TEXT", "WDG_TEXT_TIP" },
			{ 1, Category::Content, "BTN_ADD_IMAGE", "WDG_IMAGE_TIP" },
			{ 2, Category::Content, "BTN_ADD_CODE", "WDG_CODE_TIP" },
			{ 3, Category::Content, "BTN_ADD_SHAPE", "WDG_SHAPE_TIP" },
			{ 4, Category::Content, "BTN_ADD_PDF", "BTN_ADD_PDF_TIP" },
			{ 5, Category::Media, "BTN_ADD_MEDIA", "BTN_ADD_MEDIA_TIP" },
			{ 28, Category::Audio, "WIDGET_SPEAKER", "SPEAKER_TIP" },
			{ audio_base + 0, Category::Audio, "AUDIO_PLAYER", "AUDIO_TIP" },
			{ audio_base + 1, Category::Audio, "AUDIO_SYNTH", "AUDIO_TIP" },
			{ audio_base + 2, Category::Audio, "AUDIO_BUZZER", "AUDIO_TIP" },
			{ audio_base + 3, Category::Audio, "AUDIO_AMPLIFIER", "AUDIO_TIP" },
			{ audio_base + 4, Category::Audio, "AUDIO_DISTORTION", "AUDIO_TIP" },
			{ audio_base + 5, Category::Audio, "AUDIO_ECHO", "AUDIO_TIP" },
			{ audio_base + 6, Category::Audio, "AUDIO_DELAY", "AUDIO_TIP" },
			{ audio_base + 7, Category::Audio, "AUDIO_REVERB", "AUDIO_TIP" },
			{ audio_base + 8, Category::Audio, "AUDIO_CHORUS", "AUDIO_TIP" },
			{ audio_base + 9, Category::Audio, "AUDIO_EQUALIZER", "AUDIO_TIP" },
			{ audio_base + 10, Category::Audio, "AUDIO_RECORDER", "AUDIO_TIP" },
			{ audio_base + 11, Category::Audio, "AUDIO_INPUT", "AUDIO_TIP" },
			{ audio_base + 12, Category::Audio, "AUDIO_FILTER", "AUDIO_FILTER_TIP" },
			{ audio_base + 13, Category::Audio, "AUDIO_COMPRESSOR", "AUDIO_COMPRESSOR_TIP" },
			{ audio_base + 14, Category::Audio, "AUDIO_GATE", "AUDIO_GATE_TIP" },
			{ audio_base + 15, Category::Audio, "AUDIO_TREMOLO", "AUDIO_TREMOLO_TIP" },
			{ audio_base + 16, Category::Audio, "AUDIO_FLANGER", "AUDIO_FLANGER_TIP" },
			{ audio_base + 17, Category::Audio, "AUDIO_WAH", "AUDIO_WAH_TIP" },
			{ audio_base + 18, Category::Audio, "AUDIO_CRUSHER", "AUDIO_CRUSHER_TIP" },
			{ audio_base + 19, Category::Audio, "AUDIO_CABINET", "AUDIO_CABINET_TIP" },
			{ audio_base + 20, Category::Audio, "AUDIO_SATURATION", "AUDIO_SATURATION_TIP" },
			{ audio_base + 21, Category::Audio, "AUDIO_PHASER", "AUDIO_PHASER_TIP" },
			{ audio_base + 22, Category::Audio, "AUDIO_DEESSER", "AUDIO_DEESSER_TIP" },
			{ audio_base + 23, Category::Audio, "AUDIO_CONVOLUTION", "AUDIO_CONVOLUTION_TIP" },
			{ audio_base + 24, Category::Audio, "AUDIO_SAMPLER", "AUDIO_SAMPLER_TIP" },
			{ audio_base + 25, Category::Audio, "AUDIO_SOUNDFONT", "AUDIO_SOUNDFONT_TIP" },
			{ 6, Category::Media, "BTN_ADD_DRAWING", "BTN_ADD_DRAWING_TIP" },
			{ 7, Category::Media, "BTN_ADD_OBJECT", "BTN_ADD_OBJECT_TIP" },
			{ 8, Category::Media, "BTN_ADD_CAMERA", "BTN_ADD_CAMERA_TIP" },
			{ 29, Category::Media, "WIDGET_GENERATIVE", "GEN_TIP" },
			{ gpu_base + 0, Category::Gpu, "GPU_PLASMA", "GPU_TIP" },
			{ gpu_base + 1, Category::Gpu, "GPU_RINGS", "GPU_TIP" },
			{ gpu_base + 2, Category::Gpu, "GPU_STARS", "GPU_TIP" },
			{ gpu_base + 3, Category::Gpu, "GEN_CUBE", "GPU_SOLID_TIP" },
			{ gpu_base + 4, Category::Gpu, "GEN_TORUS", "GPU_SOLID_TIP" },
			{ gpu_base + 5, Category::Gpu, "GEN_GROUND", "GPU_SOLID_TIP" },
			{ 30, Category::Instruments, "CLOCK_FRAME_RATE", "CLOCK_FRAME_RATE_TIP" },
			{ 9, Category::Interactive, "BTN_ADD_SCRIPT", "BTN_ADD_SCRIPT_TIP" },
			{ 10, Category::Interactive, "BTN_ADD_FORM", "BTN_ADD_FORM_TIP" },
			{ 11, Category::Interactive, "BTN_ADD_POLL", "BTN_ADD_POLL_TIP" },
			{ 12, Category::Interactive, "BTN_ADD_CLOCK", "BTN_ADD_CLOCK_TIP" },
			{ 13, Category::Interactive, "BTN_ADD_PRESENTATION", "BTN_ADD_PRESENTATION_TIP" },
			{ 14, Category::Interactive, "BTN_ADD_THUMBNAIL", "BTN_ADD_THUMBNAIL_TIP" },
			{ 15, Category::Data, "BTN_ADD_DATA", "BTN_ADD_DATA_TIP" },
			{ 16, Category::Data, "BTN_ADD_QR", "BTN_ADD_QR_TIP" },
			{ instrument_base + 0, Category::Instruments, "INSTRUMENT_DIAL", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 1, Category::Instruments, "INSTRUMENT_DIGITAL", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 2, Category::Instruments, "INSTRUMENT_THERMOMETER", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 3, Category::Instruments, "INSTRUMENT_BAR", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 4, Category::Instruments, "INSTRUMENT_RING", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 5, Category::Instruments, "INSTRUMENT_LED", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 6, Category::Instruments, "INSTRUMENT_METER", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 7, Category::Instruments, "INSTRUMENT_PANEL", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 8, Category::Instruments, "INSTRUMENT_TANK", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 9, Category::Instruments, "INSTRUMENT_TREND", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 10, Category::Instruments, "INSTRUMENT_COMPASS", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 11, Category::Instruments, "INSTRUMENT_VU", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 12, Category::Instruments, "INSTRUMENT_SEGMENTS", "BTN_ADD_INSTRUMENT_TIP" },
			{ instrument_base + 13, Category::Instruments, "INSTRUMENT_XY", "INSTRUMENT_XY_TIP" },
			{ instrument_base + 14, Category::Instruments, "INSTRUMENT_LIGHT", "INSTRUMENT_LIGHT_TIP" },
			{ instrument_base + 15, Category::Instruments, "INSTRUMENT_PIPE", "INSTRUMENT_PIPE_TIP" },
			{ instrument_base + 16, Category::Instruments, "INSTRUMENT_PUMP", "INSTRUMENT_PUMP_TIP" },
			{ instrument_base + 17, Category::Instruments, "INSTRUMENT_VALVE", "INSTRUMENT_VALVE_TIP" },
			{ instrument_base + 18, Category::Instruments, "INSTRUMENT_ALARMS", "INSTRUMENT_ALARMS_TIP" },
			{ instrument_base + 19, Category::Simulation, "INSTRUMENT_PLOT", "INSTRUMENT_PLOT_TIP" },
			{ instrument_base + 20, Category::Simulation, "INSTRUMENT_PENDULUM", "INSTRUMENT_PENDULUM_TIP" },
			{ instrument_base + 21, Category::Simulation, "INSTRUMENT_SPRING", "INSTRUMENT_SPRING_TIP" },
			{ instrument_base + 22, Category::Instruments, "INSTRUMENT_FORMATTED", "INSTRUMENT_FORMATTED_TIP" },
			{ instrument_base + 23, Category::Instruments, "INSTRUMENT_POSITIONS", "INSTRUMENT_POSITIONS_TIP" },
			{ instrument_base + 24, Category::Instruments, "INSTRUMENT_TABLE", "INSTRUMENT_TABLE_TIP" },
			{ instrument_base + 25, Category::Instruments, "INSTRUMENT_ANALYZER", "INSTRUMENT_ANALYZER_TIP" },
			{ instrument_base + 26, Category::Instruments, "INSTRUMENT_VECTOR", "INSTRUMENT_VECTOR_TIP" },
			{ instrument_base + 27, Category::Instruments, "INSTRUMENT_SCOPE", "INSTRUMENT_SCOPE_TIP" },
			{ instrument_base + 28, Category::Instruments, "INSTRUMENT_SPECTROGRAM", "INSTRUMENT_SPECTROGRAM_TIP" },
			{ instrument_base + 29, Category::Connections, "INSTRUMENT_FILE", "INSTRUMENT_FILE_TIP" },
			{ instrument_base + 30, Category::Instruments, "INSTRUMENT_CHRONOGRAM", "INSTRUMENT_CHRONOGRAM_TIP" },
			{ instrument_base + 31, Category::Instruments, "INSTRUMENT_KPI", "INSTRUMENT_KPI_TIP" },
			{ instrument_base + 32, Category::Instruments, "INSTRUMENT_ALARM_MAP", "INSTRUMENT_ALARM_MAP_TIP" },
			{ instrument_base + 33, Category::Instruments, "INSTRUMENT_HORIZON", "INSTRUMENT_HORIZON_TIP" },
			{ instrument_base + 34, Category::Instruments, "INSTRUMENT_EQUATION", "INSTRUMENT_EQUATION_TIP" },
			{ instrument_base + 35, Category::Instruments, "INSTRUMENT_CALENDAR", "INSTRUMENT_CALENDAR_TIP" },
			{ instrument_base + 36, Category::Simulation, "INSTRUMENT_CRANK", "INSTRUMENT_CRANK_TIP" },
			{ instrument_base + 37, Category::Simulation, "INSTRUMENT_CAM", "INSTRUMENT_CAM_TIP" },
			{ instrument_base + 38, Category::Simulation, "INSTRUMENT_RACK", "INSTRUMENT_RACK_TIP" },
			{ instrument_base + 39, Category::Simulation, "INSTRUMENT_BELT", "INSTRUMENT_BELT_TIP" },
			{ instrument_base + 40, Category::Simulation, "INSTRUMENT_SCREW", "INSTRUMENT_SCREW_TIP" },
			{ instrument_base + 41, Category::Simulation, "INSTRUMENT_CYLINDER", "INSTRUMENT_CYLINDER_TIP" },
			{ preset_base + 0, Category::Instruments, "PRESET_VOLTMETER", "PRESET_TIP" },
			{ preset_base + 1, Category::Instruments, "PRESET_AMMETER", "PRESET_TIP" },
			{ preset_base + 2, Category::Instruments, "PRESET_WATTMETER", "PRESET_TIP" },
			{ preset_base + 3, Category::Instruments, "PRESET_PRESSURE", "PRESET_TIP" },
			{ preset_base + 4, Category::Instruments, "PRESET_TACHOMETER", "PRESET_TIP" },
			{ preset_base + 5, Category::Instruments, "PRESET_SPEEDOMETER", "PRESET_TIP" },
			{ preset_base + 6, Category::Instruments, "PRESET_HYGROMETER", "PRESET_TIP" },
			{ preset_base + 7, Category::Instruments, "PRESET_TANK_LEVEL", "PRESET_TIP" },
			{ preset_base + 8, Category::Instruments, "PRESET_WIND", "PRESET_TIP" },
			{ preset_base + 9, Category::Instruments, "PRESET_VU", "PRESET_TIP" },
			{ control_base + 0, Category::Controls, "CONTROL_SWITCH", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 1, Category::Controls, "CONTROL_BUTTON", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 2, Category::Controls, "CONTROL_SLIDER", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 3, Category::Controls, "CONTROL_KNOB", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 4, Category::Controls, "CONTROL_SELECTOR", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 5, Category::Controls, "CONTROL_STEPPER", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 6, Category::Controls, "CONTROL_RADIO", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 7, Category::Controls, "CONTROL_STOP", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 8, Category::Controls, "CONTROL_LEVER", "BTN_ADD_CONTROL_TIP" },
			{ control_base + 9, Category::Controls, "CONTROL_JOYSTICK", "CONTROL_JOYSTICK_TIP" },
			{ control_base + 10, Category::Controls, "CONTROL_KEYPAD", "CONTROL_KEYPAD_TIP" },
			{ control_base + 11, Category::Audio, "CONTROL_PIANO", "CONTROL_PIANO_TIP" },
			{ control_base + 12, Category::Audio, "CONTROL_MIXER", "CONTROL_MIXER_TIP" },
			{ control_base + 13, Category::Controls, "CONTROL_RANGE", "CONTROL_RANGE_TIP" },
			{ control_base + 50, Category::Controls, "PRESET_DIMMER", "PRESET_CONTROL_TIP" },
			{ control_base + 51, Category::Controls, "PRESET_THERMOSTAT", "PRESET_CONTROL_TIP" },
			{ control_base + 52, Category::Controls, "PRESET_FADER", "PRESET_CONTROL_TIP" },
			{ control_base + 53, Category::Controls, "PRESET_MODE", "PRESET_CONTROL_TIP" },
			{ control_base + 54, Category::Controls, "PRESET_SETPOINT", "PRESET_CONTROL_TIP" },
			{ block_base + 0, Category::Simulation, "BLOCK_GENERATOR", "BLOCK_GENERATOR_TIP" },
			{ block_base + 1, Category::Simulation, "BLOCK_COMPARE", "BLOCK_COMPARE_TIP" },
			{ logic_base + 0, Category::Logic, "LOGIC_AND", "BLOCK_LOGIC_TIP" },
			{ logic_base + 1, Category::Logic, "LOGIC_OR", "BLOCK_LOGIC_TIP" },
			{ logic_base + 2, Category::Logic, "LOGIC_XOR", "BLOCK_LOGIC_TIP" },
			{ logic_base + 3, Category::Logic, "LOGIC_NOT", "BLOCK_LOGIC_TIP" },
			{ logic_base + 4, Category::Logic, "LOGIC_NAND", "BLOCK_LOGIC_TIP" },
			{ logic_base + 5, Category::Logic, "LOGIC_NOR", "BLOCK_LOGIC_TIP" },
			{ logic_base + 6, Category::Logic, "LOGIC_XNOR", "BLOCK_LOGIC_TIP" },
			{ logic_base + 7, Category::Logic, "LOGIC_BUF", "BLOCK_LOGIC_TIP" },
			{ block_base + 3, Category::Simulation, "BLOCK_MATH", "BLOCK_MATH_TIP" },
			{ block_base + 4, Category::Simulation, "BLOCK_TIMER", "BLOCK_TIMER_TIP" },
			{ block_base + 5, Category::Simulation, "BLOCK_SMOOTH", "BLOCK_SMOOTH_TIP" },
			{ block_base + 6, Category::Simulation, "BLOCK_INTEGRATOR", "BLOCK_INTEGRATOR_TIP" },
			{ block_base + 7, Category::Simulation, "BLOCK_COUNTER", "BLOCK_COUNTER_TIP" },
			{ block_base + 8, Category::Simulation, "BLOCK_PID", "BLOCK_PID_TIP" },
			{ block_base + 9, Category::Simulation, "BLOCK_FORMULA", "BLOCK_FORMULA_TIP" },
			{ block_base + 10, Category::Simulation, "BLOCK_STOPWATCH", "BLOCK_STOPWATCH_TIP" },
			{ block_base + 11, Category::Simulation, "BLOCK_PENDULUM", "BLOCK_PENDULUM_TIP" },
			{ block_base + 12, Category::Simulation, "BLOCK_SPRING", "BLOCK_SPRING_TIP" },
			{ block_base + 13, Category::Logic, "BLOCK_RELAY", "BLOCK_RELAY_TIP" },
			{ block_base + 17, Category::Simulation, "BLOCK_SATURATION", "BLOCK_SATURATION_TIP" },
			{ block_base + 18, Category::Simulation, "BLOCK_DEAD_ZONE", "BLOCK_DEAD_ZONE_TIP" },
			{ block_base + 19, Category::Simulation, "BLOCK_RAMP", "BLOCK_RAMP_TIP" },
			{ block_base + 20, Category::Simulation, "BLOCK_DERIVATIVE", "BLOCK_DERIVATIVE_TIP" },
			{ block_base + 21, Category::Simulation, "BLOCK_AVERAGE", "BLOCK_AVERAGE_TIP" },
			{ block_base + 22, Category::Simulation, "BLOCK_EXTREMUM", "BLOCK_EXTREMUM_TIP" },
			{ block_base + 23, Category::Logic, "BLOCK_EDGE", "BLOCK_EDGE_TIP" },
			{ block_base + 24, Category::Logic, "BLOCK_DEBOUNCE", "BLOCK_DEBOUNCE_TIP" },
			{ block_base + 25, Category::Simulation, "BLOCK_DELAY", "BLOCK_DELAY_TIP" },
			{ block_base + 26, Category::Simulation, "BLOCK_RMS", "BLOCK_RMS_TIP" },
			{ block_base + 27, Category::Logic, "BLOCK_SAMPLE_HOLD", "BLOCK_SAMPLE_HOLD_TIP" },
			{ block_base + 28, Category::Logic, "BLOCK_MULTIPLEXER", "BLOCK_MULTIPLEXER_TIP" },
			{ block_base + 29, Category::Simulation, "BLOCK_INTERPOLATION", "BLOCK_INTERPOLATION_TIP" },
			{ block_base + 30, Category::Simulation, "BLOCK_WINDOW", "BLOCK_WINDOW_TIP" },
			{ block_base + 31, Category::Simulation, "BLOCK_NOISE", "BLOCK_NOISE_TIP" },
			{ block_base + 32, Category::Simulation, "BLOCK_COLLECT", "BLOCK_COLLECT_TIP" },
			{ block_base + 33, Category::Simulation, "BLOCK_ARRAY", "BLOCK_ARRAY_TIP" },
			{ block_base + 34, Category::Simulation, "BLOCK_CONVERT", "BLOCK_CONVERT_TIP" },
			{ block_base + 35, Category::Simulation, "BLOCK_QUALITY", "BLOCK_QUALITY_TIP" },
			{ block_base + 36, Category::Logic, "BLOCK_ADDER", "BLOCK_ADDER_TIP" },
			{ block_base + 37, Category::Logic, "BLOCK_COMPARATOR", "BLOCK_COMPARATOR_TIP" },
			{ block_base + 38, Category::Logic, "BLOCK_REGISTER", "BLOCK_REGISTER_TIP" },
			{ block_base + 39, Category::Logic, "BLOCK_RAM", "BLOCK_RAM_TIP" },
			{ block_base + 40, Category::Logic, "BLOCK_ROM", "BLOCK_ROM_TIP" },
			{ block_base + 41, Category::Logic, "BLOCK_ALU", "BLOCK_ALU_TIP" },
			{ block_base + 42, Category::Logic, "BLOCK_ENCODER", "BLOCK_ENCODER_TIP" },
			{ block_base + 43, Category::Logic, "BLOCK_DECODER", "BLOCK_DECODER_TIP" },
			{ block_base + 44, Category::Logic, "BLOCK_BUS_MERGE", "BLOCK_BUS_MERGE_TIP" },
			{ block_base + 45, Category::Logic, "BLOCK_BUS_SPLIT", "BLOCK_BUS_SPLIT_TIP" },
			{ block_base + 46, Category::Logic, "BLOCK_QUARTZ", "BLOCK_QUARTZ_TIP" },
			{ block_base + 47, Category::Logic, "BLOCK_PRESET_COUNTER", "BLOCK_PRESET_COUNTER_TIP" },
			{ block_base + 48, Category::Logic, "BLOCK_STATE_MACHINE", "BLOCK_STATE_MACHINE_TIP" },
			{ block_base + 49, Category::Logic, "BLOCK_SCHEDULE", "BLOCK_SCHEDULE_TIP" },
			{ more_blocks + 0, Category::Simulation, "BLOCK_TRANSFER", "BLOCK_TRANSFER_TIP" },
			{ more_blocks + 1, Category::Simulation, "BLOCK_ENVELOPE", "BLOCK_ENVELOPE_TIP" },
			{ more_blocks + 2, Category::Simulation, "BLOCK_CIRCUIT", "BLOCK_CIRCUIT_TIP" },
			{ more_blocks + 3, Category::Simulation, "BLOCK_MOTOR", "BLOCK_MOTOR_TIP" },
			{ more_blocks + 4, Category::Simulation, "BLOCK_SENSOR", "BLOCK_SENSOR_TIP" },
			{ more_blocks + 5, Category::Simulation, "BLOCK_GRAFCET", "BLOCK_GRAFCET_TIP" },
			{ more_blocks + 6, Category::Simulation, "BLOCK_CAM", "BLOCK_CAM_TIP" },
			{ more_blocks + 7, Category::Simulation, "BLOCK_RACK", "BLOCK_RACK_TIP" },
			{ more_blocks + 8, Category::Simulation, "BLOCK_BELT", "BLOCK_BELT_TIP" },
			{ more_blocks + 9, Category::Logic, "BLOCK_TRISTATE", "BLOCK_TRISTATE_TIP" },
			{ more_blocks + 10, Category::Logic, "BLOCK_BUS_RESOLVE", "BLOCK_BUS_RESOLVE_TIP" },
			{ more_blocks + 11, Category::Simulation, "BLOCK_TOTALIZER", "BLOCK_TOTALIZER_TIP" },
			{ more_blocks + 12, Category::Audio, "BLOCK_MIDI_MONITOR", "BLOCK_MIDI_MONITOR_TIP" },
			{ more_blocks + 13, Category::Audio, "BLOCK_MIDI_TRANSPOSE", "BLOCK_MIDI_TRANSPOSE_TIP" },
			{ more_blocks + 14, Category::Audio, "BLOCK_MIDI_FILTER", "BLOCK_MIDI_FILTER_TIP" },
			{ more_blocks + 15, Category::Audio, "BLOCK_MIDI_SCALE", "BLOCK_MIDI_SCALE_TIP" },
			{ more_blocks + 16, Category::Audio, "BLOCK_ARPEGGIATOR", "BLOCK_ARPEGGIATOR_TIP" },
			{ more_blocks + 17, Category::Audio, "BLOCK_DRUM_MACHINE", "BLOCK_DRUM_MACHINE_TIP" },
			{ more_blocks + 18, Category::Audio, "BLOCK_MIDI_NOTE", "BLOCK_MIDI_NOTE_TIP" },
			{ more_blocks + 19, Category::Logic, "BLOCK_MIDI_PLAYER", "BLOCK_MIDI_PLAYER_TIP" },
			{ more_blocks + 20, Category::Logic, "BLOCK_MIDI_RECORDER", "BLOCK_MIDI_RECORDER_TIP" },
			{ more_blocks + 21, Category::Logic, "BLOCK_MIDI_CLOCK", "BLOCK_MIDI_CLOCK_TIP" },
			{ more_blocks + 22, Category::Audio, "BLOCK_MIDI_QUANTIZE", "BLOCK_MIDI_QUANTIZE_TIP" },
			{ more_blocks + 23, Category::Audio, "BLOCK_MIDI_LEARN", "BLOCK_MIDI_LEARN_TIP" },
			{ more_blocks + 24, Category::Simulation, "BLOCK_CRANK", "BLOCK_CRANK_TIP" },
			{ more_blocks + 25, Category::Simulation, "BLOCK_SCREW", "BLOCK_SCREW_TIP" },
			{ more_blocks + 26, Category::Simulation, "BLOCK_CYLINDER", "BLOCK_CYLINDER_TIP" },
			{ 27, Category::Logic, "WIDGET_TRUTH_TABLE", "TRUTH_TABLE_TIP" },
			{ flip_base + 0, Category::Logic, "FLIP_RS", "BLOCK_FLIP_FLOP_TIP" },
			{ flip_base + 1, Category::Logic, "FLIP_D", "BLOCK_FLIP_FLOP_TIP" },
			{ flip_base + 2, Category::Logic, "FLIP_JK", "BLOCK_FLIP_FLOP_TIP" },
			{ flip_base + 3, Category::Logic, "FLIP_T", "BLOCK_FLIP_FLOP_TIP" },
			{ block_base + 15, Category::Logic, "BLOCK_SHIFT_REGISTER", "BLOCK_SHIFT_REGISTER_TIP" },
			{ block_base + 16, Category::Logic, "BLOCK_BINARY_COUNTER", "BLOCK_BINARY_COUNTER_TIP" },
			{ algo_base + 0, Category::Algorithm, "ALGO_START", "ALGO_TIP" },
			{ algo_base + 1, Category::Algorithm, "ALGO_END", "ALGO_TIP" },
			{ algo_base + 2, Category::Algorithm, "ALGO_ASSIGN", "ALGO_TIP" },
			{ algo_base + 3, Category::Algorithm, "ALGO_CONDITION", "ALGO_TIP" },
			{ algo_base + 4, Category::Algorithm, "ALGO_LOOP", "ALGO_TIP" },
			{ algo_base + 5, Category::Algorithm, "ALGO_LOOP_END", "ALGO_TIP" },
			{ algo_base + 6, Category::Algorithm, "ALGO_CONTROLLER", "ALGO_TIP" },
			{ algo_base + 7, Category::Algorithm, "ALGO_FUNCTION", "ALGO_TIP" },
			{ algo_base + 8, Category::Algorithm, "ALGO_CALL", "ALGO_TIP" },
			{ algo_base + 9, Category::Algorithm, "ALGO_RETURN", "ALGO_TIP" },
			{ algo_base + 19, Category::Algorithm, "ALGO_INPUT", "ALGO_TIP" },
			{ algo_base + 20, Category::Algorithm, "ALGO_OUTPUT", "ALGO_TIP" },
			{ flow_base + 0, Category::Flowchart, "ALGO_START", "FLOW_TIP" },
			{ flow_base + 1, Category::Flowchart, "ALGO_END", "FLOW_TIP" },
			{ flow_base + 2, Category::Flowchart, "ALGO_ASSIGN", "FLOW_TIP" },
			{ flow_base + 3, Category::Flowchart, "ALGO_CONDITION", "FLOW_TIP" },
			{ flow_base + 19, Category::Flowchart, "ALGO_INPUT", "FLOW_TIP" },
			{ flow_base + 20, Category::Flowchart, "ALGO_OUTPUT", "FLOW_TIP" },
			{ flow_base + 6, Category::Flowchart, "ALGO_CONTROLLER", "FLOW_TIP" },
			{ grafcet_base + 0, Category::Grafcet, "GRAFCET_INITIAL", "GRAFCET_TIP" },
			{ grafcet_base + 1, Category::Grafcet, "GRAFCET_STEP", "GRAFCET_TIP" },
			{ grafcet_base + 2, Category::Grafcet, "GRAFCET_TRANSITION", "GRAFCET_TIP" },
			{ grafcet_base + 3, Category::Grafcet, "GRAFCET_ACTION", "GRAFCET_TIP" },
			{ project_base + 0, Category::Project, "PROJECT_GANTT", "PROJECT_TIP" },
			{ project_base + 1, Category::Project, "PROJECT_KANBAN", "PROJECT_TIP" },
			{ algo_base + 10, Category::Algorithm, "ALGO_DELAY", "ALGO_TIP" },
			{ algo_base + 11, Category::Algorithm, "ALGO_WAIT", "ALGO_TIP" },
			{ algo_base + 12, Category::Algorithm, "ALGO_FOR", "ALGO_TIP" },
			{ algo_base + 13, Category::Algorithm, "ALGO_REPEAT", "ALGO_TIP" },
			{ algo_base + 14, Category::Algorithm, "ALGO_BREAK", "ALGO_TIP" },
			{ algo_base + 15, Category::Algorithm, "ALGO_CONTINUE", "ALGO_TIP" },
			{ algo_base + 16, Category::Algorithm, "ALGO_LIST", "ALGO_TIP" },
			{ algo_base + 17, Category::Algorithm, "ALGO_APPEND", "ALGO_TIP" },
			{ algo_base + 18, Category::Algorithm, "ALGO_LIST_SET", "ALGO_TIP" },
			{ 20, Category::Simulation, "BTN_ADD_GEAR", "BTN_ADD_GEAR_TIP" },
			{ 21, Category::Connections, "BTN_ADD_CONNECTION", "BTN_ADD_CONNECTION_TIP" },
			{ 22, Category::Connections, "BTN_ADD_GAMEPAD", "BTN_ADD_GAMEPAD_TIP" },
			{ 23, Category::Connections, "BTN_ADD_MIDI", "BTN_ADD_MIDI_TIP" },
			{ 24, Category::Connections, "BTN_ADD_SERIAL", "BTN_ADD_SERIAL_TIP" },
			{ 25, Category::Connections, "BTN_ADD_MODBUS", "BTN_ADD_MODBUS_TIP" },
			{ 26, Category::Connections, "BTN_ADD_HTTP", "BTN_ADD_HTTP_TIP" },
		};

		const char* category_key(Category c)
		{
			switch (c)
			{
			case Category::Content: return "WDG_CAT_CONTENT";
			case Category::Media: return "WDG_CAT_MEDIA";
			case Category::Interactive: return "WDG_CAT_INTERACTIVE";
			case Category::Instruments: return "WDG_CAT_INSTRUMENTS";
			case Category::Controls: return "WDG_CAT_CONTROLS";
			case Category::Simulation: return "WDG_CAT_SIMULATION";
			case Category::Logic: return "WDG_CAT_LOGIC";
			case Category::Algorithm: return "WDG_CAT_ALGORITHM";
			case Category::Flowchart: return "WDG_CAT_FLOWCHART";
			case Category::Grafcet: return "WDG_CAT_GRAFCET";
			case Category::Project: return "PROJECT_CATEGORY";
			case Category::Audio: return "WDG_CAT_AUDIO";
			case Category::Gpu: return "WDG_CAT_GPU";
			case Category::Connections: return "WDG_CAT_CONNECTIONS";
			case Category::Examples: return "WDG_CAT_EXAMPLES";
			default: return "WDG_CAT_DATA";
			}
		}

		// The name of a button without its "+ " sign
		std::string plain(const char* key)
		{
			std::string s = i18n::tr(key);
			return s.rfind("+ ", 0) == 0 ? s.substr(2) : s;
		}

		std::string lower(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			return s;
		}

		bool is_evw(const fs::path& path)
		{
			return lower(path.extension().string()) == ".evw";
		}

		std::string to_utf8(const fs::path& path)
		{
			const std::u8string s = path.generic_u8string();
			return std::string(s.begin(), s.end());
		}

		std::string stem_of(const std::string& path)
		{
			return to_utf8(fs::path(std::u8string(path.begin(), path.end())).stem());
		}


		fs::path from_utf8(const std::string& path)
		{
			return fs::path(std::u8string(path.begin(), path.end()));
		}

		// A widget of the delivered sample presentations that shows what a type looks like; false when none fits
		bool find_sample(int id, std::unique_ptr<model::Widget>& widget, std::string& folder, float& diameter)
		{
			using model::WidgetType;
			auto fits = [id](const model::Widget& w) {
				switch (id)
				{
				// a PDF page and a thumbnail are pictures too
				case 1:
				case 4:
				case 14: return w.type() == WidgetType::Image && w.link == model::LinkKind::None;
				case 6: return w.type() == WidgetType::Drawing;
				case 17: return w.type() == WidgetType::Instrument;
				case 18: return w.type() == WidgetType::Control;
				case 19: return w.type() == WidgetType::Block;
				case 20: return w.type() == WidgetType::Gear;
				case 21: return w.type() == WidgetType::Connection;
				case 27: return w.type() == WidgetType::TruthTable;
				case 15: return w.type() == WidgetType::Data && static_cast<const model::DataWidget&>(w).view != model::DataWidget::View::Table;
				default: return false;
				}
			};
			for (const std::string& dir : delivered_folders("samples"))
			{
				model::Presentation p;
				std::string error;
				if (!p.load(dir, error))
					continue;
				for (const model::Slide& slide : p.slides)
					for (const auto& candidate : slide.widgets)
						if (fits(*candidate))
						{
							widget = candidate->clone();
							folder = dir;
							diameter = p.slide_diameter;
							return true;
						}
			}
			return false;
		}

		// A bar between two panes: a drag changes `width`, the width of the pane on its left (sign 1) or on its right (sign -1)
		void splitter(const char* id, float& width, float sign, float low, float high)
		{
			ImGui::InvisibleButton(id, ImVec2(5.0f, ImGui::GetContentRegionAvail().y));
			const bool active = ImGui::IsItemActive();
			if (ImGui::IsItemHovered() || active)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			if (active)
				width = std::clamp(width + sign * ImGui::GetIO().MouseDelta.x, low, std::max(low, high));
			const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const float x = (a.x + b.x) * 0.5f;
			ImGui::GetWindowDrawList()->AddLine(ImVec2(x, a.y), ImVec2(x, b.y),
				ImGui::GetColorU32(active ? ImGuiCol_SeparatorActive : ImGui::IsItemHovered() ? ImGuiCol_SeparatorHovered : ImGuiCol_Separator), 2.0f);
		}
	}

	void App::clear_widgets_picture()
	{
		_widgets_model.reset();
		_widgets_model_key.clear();
		if (!_widgets_work.empty())
		{
			std::error_code ignored;
			fs::remove_all(from_utf8(_widgets_work), ignored);
			_widgets_work.clear();
		}
	}

	// The picture of a delivered widget, large in the detail pane
	void App::sample_widgets_picture(int id)
	{
		clear_widgets_picture();
		_widgets_model_key = "b" + std::to_string(id);
		_widgets_model = widgets_picture(id);
	}

	// A sample of a delivered widget alone on a slide; none for the ones that need a file and have no sample
	std::unique_ptr<App::SlideModel> App::widgets_picture(int id)
	{
		using model::WidgetType;
		const float d = _presentation.slide_diameter;
		std::unique_ptr<model::Widget> widget, extra;
		model::Rect size{ 0.0f, 0.0f, d * 0.5f, d * 0.3f };
		if (id >= instrument_base && id < instrument_base + 100)
		{
			widget = model::Widget::create(WidgetType::Instrument);
			auto& m = static_cast<model::InstrumentWidget&>(*widget);
			m.value = 62.0;
			apply_instrument(m, id);
			const bool wide = m.kind == IK::Trend || m.kind == IK::Vu || m.kind == IK::Panel || m.kind == IK::Chronogram;
			size = { 0.0f, 0.0f, d * (wide ? 0.5f : 0.4f), d * (wide ? 0.3f : 0.4f) };
		}
		else if (id >= control_base && id < control_base + 100)
		{
			widget = model::Widget::create(WidgetType::Control);
			auto& c = static_cast<model::ControlWidget&>(*widget);
			c.value = 60.0;
			bool tall = false;
			apply_control(c, id, tall);
			if (c.kind == model::ControlWidget::Kind::Switch || c.kind == model::ControlWidget::Kind::Lever || c.kind == model::ControlWidget::Kind::Selector)
				c.value = c.kind == model::ControlWidget::Kind::Selector ? 2.0 : 1.0;
			const bool wide = c.kind == model::ControlWidget::Kind::Radio || c.kind == model::ControlWidget::Kind::Stepper;
			if (c.kind == model::ControlWidget::Kind::Piano || c.kind == model::ControlWidget::Kind::Mixer)
				c.value = c.kind == model::ControlWidget::Kind::Piano ? 0.0 : 75.0, c.channel = c.kind == model::ControlWidget::Kind::Mixer ? "master" : "note";
			size = c.kind == model::ControlWidget::Kind::Piano ? model::Rect{ 0.0f, 0.0f, d * 0.7f, d * 0.24f } : c.kind == model::ControlWidget::Kind::Mixer ? model::Rect{ 0.0f, 0.0f, d * 0.55f, d * 0.45f } : tall ? model::Rect{ 0.0f, 0.0f, d * 0.2f, d * 0.5f } : wide ? model::Rect{ 0.0f, 0.0f, d * 0.5f, d * 0.22f } : model::Rect{ 0.0f, 0.0f, d * 0.4f, d * 0.34f };
		}
		else if ((id >= logic_base && id < logic_base + 8) || (id >= flip_base && id < flip_base + 4))
		{
			widget = model::Widget::create(WidgetType::Block);
			auto& b = static_cast<model::BlockWidget&>(*widget);
			b.kind = id >= flip_base ? model::BlockWidget::Kind::FlipFlop : model::BlockWidget::Kind::Logic;
			b.op = id >= flip_base ? id - flip_base : id - logic_base;
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.32f };
		}
		else if ((id >= block_base && id < block_base + 50) || (id >= more_blocks && id < more_blocks + 50))
		{
			widget = model::Widget::create(WidgetType::Block);
			auto& b = static_cast<model::BlockWidget&>(*widget);
			b.kind = (model::BlockWidget::Kind)(id >= more_blocks ? 50 + id - more_blocks : id - block_base);
			block_defaults(b);
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.32f };
		}
		if (!widget && id == instrument_base + 29)
		{
			widget = model::Widget::create(WidgetType::Connection);
			auto& c = static_cast<model::ConnectionWidget&>(*widget);
			c.protocol = model::ConnectionWidget::Protocol::File, c.file = "notes.txt", c.shown = true;
			model::ConnectionWidget::Row row;
			row.channel = "notes";
			c.rows.push_back(row);
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.22f };
		}
		if (!widget && (id == 25 || id == 26))
		{
			widget = model::Widget::create(WidgetType::Connection);
			auto& c = static_cast<model::ConnectionWidget&>(*widget);
			c.protocol = id == 25 ? model::ConnectionWidget::Protocol::Modbus : model::ConnectionWidget::Protocol::Http;
			c.host = "192.168.1.20", c.port = id == 25 ? 502 : 80;
			for (const char* name : id == 25 ? std::initializer_list<const char*>{ "hr0", "co1" } : std::initializer_list<const char*>{ "apower", "temperature.tC" })
			{
				model::ConnectionWidget::Row row;
				row.topic = name, row.channel = id == 25 ? "plc" : "power";
				c.rows.push_back(row);
			}
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.22f };
		}
		if (!widget && id == 24)
		{
			widget = model::Widget::create(WidgetType::Connection);
			auto& c = static_cast<model::ConnectionWidget&>(*widget);
			c.protocol = model::ConnectionWidget::Protocol::Serial, c.serial_port = "COM3";
			for (const char* name : { "temperature", "light" })
			{
				model::ConnectionWidget::Row row;
				row.topic = name, row.channel = name;
				c.rows.push_back(row);
			}
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.22f };
		}
		if (!widget && id == 23)
		{
			widget = model::Widget::create(WidgetType::Connection);
			auto& c = static_cast<model::ConnectionWidget&>(*widget);
			c.protocol = model::ConnectionWidget::Protocol::Midi, c.midi_in = "MIDI";
			for (const char* message : { "cc1", "note60" })
			{
				model::ConnectionWidget::Row row;
				row.topic = message, row.channel = std::string("midi_") + message;
				c.rows.push_back(row);
			}
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.22f };
		}
		if (id >= audio_base && id < audio_base + (int)std::size(model::AudioWidget::keys))
		{
			widget = model::Widget::create(WidgetType::Audio);
			static_cast<model::AudioWidget&>(*widget).kind = (model::AudioWidget::Kind)(id - audio_base);
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.34f };
		}
		if (!widget && (id == project_base || id == project_base + 1)) { widget=model::Widget::create(id==project_base?WidgetType::Gantt:WidgetType::Kanban); size={0,0,d*0.85f,d*0.65f}; }
		if (!widget && id >= grafcet_base && id < grafcet_base + 4)
		{
			widget = model::Widget::create(WidgetType::Algorithm);
			auto& a = static_cast<model::AlgorithmWidget&>(*widget);
			set_grafcet(a, id - grafcet_base);
			a.name = "node";
			size = { 0.0f, 0.0f, d * 0.4f, d * 0.12f };
		}
		if (!widget && ((id >= algo_base && id < algo_base + algo_count) || (id >= flow_base && id < flow_base + algo_count)))
		{
			widget = model::Widget::create(WidgetType::Algorithm);
			auto& a = static_cast<model::AlgorithmWidget&>(*widget);
			a.kind = (model::AlgorithmWidget::Kind)(id >= flow_base ? id - flow_base : id - algo_base);
			a.flowchart = id >= flow_base;
			a.name = "node";
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.25f };
		}
		if (!widget && id == 22)
		{
			widget = model::Widget::create(WidgetType::Connection);
			auto& c = static_cast<model::ConnectionWidget&>(*widget);
			c.protocol = model::ConnectionWidget::Protocol::Gamepad;
			for (const char* input : { "left_x", "left_y", "a" })
			{
				model::ConnectionWidget::Row row;
				row.topic = input, row.channel = std::string("pad_") + input;
				c.rows.push_back(row);
			}
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.26f };
		}
		switch (widget ? -1 : id)
		{
		case 28:
			widget = model::Widget::create(WidgetType::Speaker);
			size = { 0.0f, 0.0f, d * 0.40f, d * 0.36f };
			break;
		case 27:
			widget = model::Widget::create(WidgetType::TruthTable);
			size = { 0.0f, 0.0f, d * 0.46f, d * 0.5f };
			break;
		case 0:
			widget = model::Widget::create(WidgetType::Text);
			static_cast<model::TextWidget&>(*widget).markdown = TR("NEW_TEXT");
			size = { 0.0f, 0.0f, d * 0.7f, d * 0.2f };
			break;
		case 2:
			widget = model::Widget::create(WidgetType::Code);
			static_cast<model::CodeWidget&>(*widget).code = "def hello():\n    print(\"Evisto\")";
			static_cast<model::CodeWidget&>(*widget).language = "python";
			size = { 0.0f, 0.0f, d * 0.7f, d * 0.3f };
			break;
		case 3:
			widget = model::Widget::create(WidgetType::Shape);
			static_cast<model::ShapeWidget&>(*widget).set_kind(model::ShapeWidget::Kind::Rectangle);
			static_cast<model::ShapeWidget&>(*widget).text = plain("BTN_ADD_SHAPE");
			break;
		case 5:
		{
			// a card with the sign of a player
			widget = model::Widget::create(WidgetType::Shape);
			auto& card = static_cast<model::ShapeWidget&>(*widget);
			card.set_kind(model::ShapeWidget::Kind::Rectangle);
			card.radius = d * 0.03f;
			extra = model::Widget::create(WidgetType::Shape);
			static_cast<model::ShapeWidget&>(*extra).set_kind(model::ShapeWidget::Kind::Triangle);
			extra->angle = 90.0f;
			size = { 0.0f, 0.0f, d * 0.6f, d * 0.34f };
			break;
		}
		case 13:
		{
			// a button: a shape with the name of the presentation
			widget = model::Widget::create(WidgetType::Shape);
			auto& button = static_cast<model::ShapeWidget&>(*widget);
			button.set_kind(model::ShapeWidget::Kind::Rectangle);
			button.text = plain("BTN_ADD_PRESENTATION");
			button.radius = d * 0.03f;
			size = { 0.0f, 0.0f, d * 0.4f, d * 0.12f };
			break;
		}
		case 8:
			widget = model::Widget::create(WidgetType::Camera);
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.28f };
			break;
		case 9:
			// a script is not run here: its code is shown
			widget = model::Widget::create(WidgetType::Code);
			static_cast<model::CodeWidget&>(*widget).code =
				"freq = 1.0\n\n"
				"def draw(ui):\n"
				"    global freq\n"
				"    freq = ui.slider(\"Frequency\", freq, 0.2, 5.0)\n"
				"    xs = [i / 50 * math.pi for i in range(101)]\n"
				"    ui.plot([math.sin(freq * x) for x in xs], xs)";
			static_cast<model::CodeWidget&>(*widget).language = "python";
			size = { 0.0f, 0.0f, d * 0.75f, d * 0.4f };
			break;
		case 10:
		{
			widget = model::Widget::create(WidgetType::Form);
			model::FormWidget::Field name, agree, level;
			name.kind = model::FormWidget::Field::Kind::Text, name.name = "name", name.label = TR("FORM_SAMPLE_NAME");
			level.kind = model::FormWidget::Field::Kind::Slider, level.name = "level", level.label = TR("FORM_SAMPLE_LEVEL"), level.max = 10.0, level.value = 5.0;
			agree.kind = model::FormWidget::Field::Kind::Check, agree.name = "agree", agree.label = TR("FORM_SAMPLE_AGREE");
			static_cast<model::FormWidget&>(*widget).fields = { name, level, agree };
			break;
		}
		case 11:
		{
			widget = model::Widget::create(WidgetType::Poll);
			auto& p = static_cast<model::PollWidget&>(*widget);
			p.question = TR("POLL_QUESTION");
			p.options = { TR("POLL_OPTION_A"), TR("POLL_OPTION_B"), TR("POLL_OPTION_C") };
			p.counts = { 6, 3, 1 };
			size = { 0.0f, 0.0f, d * 0.7f, d * 0.42f };
			break;
		}
		case 12:
			widget = model::Widget::create(WidgetType::Clock);
			static_cast<model::ClockWidget&>(*widget).kind = model::ClockWidget::Kind::Countdown;
			size = { 0.0f, 0.0f, d * 0.35f, d * 0.35f };
			break;
		case 30:
			widget = model::Widget::create(WidgetType::Clock);
			static_cast<model::ClockWidget&>(*widget).kind = model::ClockWidget::Kind::FrameRate;
			size = { 0.0f, 0.0f, d * 0.24f, d * 0.1f };
			break;
		case 29:
			widget = model::Widget::create(WidgetType::Generative);
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.34f };
			break;
		case gpu_base + 0:
		case gpu_base + 1:
		case gpu_base + 2:
		case gpu_base + 3:
		case gpu_base + 4:
		case gpu_base + 5:
		{
			widget = model::Widget::create(WidgetType::Generative);
			auto& g = static_cast<model::GenerativeWidget&>(*widget);
			apply_gpu(g, id - gpu_base);
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.34f };
			break;
		}
		case 16:
			widget = model::Widget::create(WidgetType::Qr);
			static_cast<model::QrWidget&>(*widget).text = "https://example.com";
			size = { 0.0f, 0.0f, d * 0.35f, d * 0.35f };
			break;
		default:
			break;
		}
		std::string folder;
		float diameter = d;
		if (!widget && id == 7)
		{
			// the first drawing of the first category of objects
			if (_objects.empty())
				load_objects();
			for (const auto& category : _objects)
				if (!category.objects.empty())
				{
					widget = model::Widget::create(WidgetType::Drawing);
					static_cast<model::DrawingWidget&>(*widget).file = platform::file_name(category.objects[0].path);
					folder = platform::parent_path(category.objects[0].path);
					break;
				}
			size = { 0.0f, 0.0f, d * 0.4f, d * 0.4f };
		}
		else if (!widget && find_sample(id, widget, folder, diameter))
		{
			// the sizes of another slide are brought to this one
			const float k = d / std::max(diameter, 1.0f);
			size = { 0.0f, 0.0f, widget->frame.w * k, widget->frame.h * k };
			for (float* length : widget->lengths())
				*length *= k;
		}
		if (!widget)
			return nullptr;
		// centred, and small enough to stay in the disc of the slide
		const float fit = std::min(1.0f, d * 0.7f / std::max(size.w, size.h));
		if (fit < 1.0f)
		{
			size.w *= fit, size.h *= fit;
			for (float* length : widget->lengths())
				*length *= fit;
		}
		widget->frame = { (d - size.w) * 0.5f, (d - size.h) * 0.5f, size.w, size.h };
		auto m = std::make_unique<SlideModel>();
		m->look.slide_diameter = d;
		if (!folder.empty())
			m->look.use_folder(folder);
		m->look.slides.emplace_back();
		m->look.slides[0].widgets.push_back(std::move(widget));
		if (extra)
		{
			// the sign of a player, in the middle of its card
			const float s = size.h * 0.4f;
			extra->frame = { (d - s) * 0.5f, (d - s) * 0.5f, s, s };
			m->look.slides[0].widgets.push_back(std::move(extra));
		}
		adopt(*m);
		return m;
	}

	std::string App::own_widgets_root()
	{
		return platform::combine(portable::data_folder(), "widgets");
	}

	// The .evw files of the user, sorted by name
	void App::load_own_widgets()
	{
		_own_widgets.clear();
		_delivered_widgets.clear();
		_plugin_meta.clear();
		std::error_code error;
		// the ones delivered, in templates/widgets beside the program
		const std::string exe = platform::executable_folder();
		for (const char* up : { "", "../", "../../", "../../../" })
		{
			const std::string root = platform::combine(exe, std::string(up) + "templates/widgets");
			if (!platform::exists(root))
				continue;
			for (const auto& file : fs::directory_iterator(from_utf8(root), error))
				if (file.is_regular_file(error) && is_evw(file.path()))
					_delivered_widgets.push_back(to_utf8(file.path()));
			break;
		}
		std::sort(_delivered_widgets.begin(), _delivered_widgets.end());
		for (const auto& file : fs::directory_iterator(from_utf8(own_widgets_root()), error))
			if (file.is_regular_file(error) && is_evw(file.path()))
				_own_widgets.push_back(to_utf8(file.path()));
		std::sort(_own_widgets.begin(), _own_widgets.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
		_widgets_loaded = true;
	}

	std::string App::own_widget(const std::string& id)
	{
		if (!id.empty())
		{
			load_own_widgets();
			for (const std::string& file : _own_widgets)
				if (plugin_meta(file).info.id == id)
					return file;
		}
		return {};
	}

	// Its name, picture and preview are read again
	void App::forget_widget_file(const std::string& file)
	{
		_plugin_meta.erase(file);
		_widgets_preview = WidgetPreview();
		_widgets_model_key.clear();
	}

	// Copies a widget file into the library: a new version of a component replaces it, another one of the same name gets a number
	bool App::keep_widget_file(const std::string& file)
	{
		if (!platform::make_directories(own_widgets_root()))
			return false;
		const fs::path source = from_utf8(file);
		const std::string previous = own_widget(plugin_meta(file).info.id);
		forget_widget_file(file);				// the file may be read again once changed
		fs::path target = from_utf8(previous);
		if (previous.empty())
		{
			target = from_utf8(platform::combine(own_widgets_root(), source.filename().string()));
			for (int n = 2; fs::exists(target); n++)
				target = from_utf8(platform::combine(own_widgets_root(), source.stem().string() + "-" + std::to_string(n) + ".evw"));
		}
		std::error_code error;
		if (!fs::equivalent(source, target, error))
		{
			error.clear();
			fs::copy_file(source, target, fs::copy_options::overwrite_existing, error);
			if (error)
			{
				Logger::error("Widget library: " + error.message());
				return false;
			}
			forget_widget_file(previous);
		}
		load_own_widgets();
		return true;
	}

	// What a widget file holds, read without touching the presentation; its files stay in a working folder for the picture
	void App::read_widget_preview(const std::string& file)
	{
		clear_widgets_picture();
		_widgets_preview = WidgetPreview();
		_widgets_preview.file = file;
		_widgets_model_key = "f" + file;
		const std::string folder = new_work_folder();
		std::string error, text;
		json::Value root;
		if (zip::unpack(file, folder, "widgets.json", error) && platform::read_text(platform::combine(folder, "widgets.json"), text) && json::parse(text, root))
		{
			model::bound_numbers(root);
			auto m = std::make_unique<SlideModel>();
			m->look.slide_diameter = _presentation.slide_diameter;
			m->look.use_folder(folder);
			m->look.slides.emplace_back();
			for (const json::Value& item : root.get("widgets").items)
				if (auto widget = model::Widget::from_json(item))
				{
					_widgets_preview.items.push_back(widget_label(*widget));
					m->look.slides[0].widgets.push_back(std::move(widget));
				}
			_widgets_preview.script = has_script(root);
			if (!m->look.slides[0].widgets.empty())
			{
				adopt(*m);
				_widgets_model = std::move(m);
				_widgets_work = folder;
				return;
			}
		}
		std::error_code ignored;
		fs::remove_all(from_utf8(folder), ignored);
	}

	// Adds a widget delivered with Evisto to the selected slide
	void App::add_builtin_widget(int id)
	{
		using model::WidgetType;
		if (id == project_base || id == project_base + 1) { add_widget(id==project_base?WidgetType::Gantt:WidgetType::Kanban); return; }
		if (id >= grafcet_base && id < grafcet_base + 4)
		{
			if (_slide < 0 || _slide >= (int)_presentation.slides.size() || refuse_locked(_slide)) return;
			add_widget(WidgetType::Algorithm);
			if (auto* w = selected_widget(); w && w->type() == WidgetType::Algorithm)
			{
				auto& a = static_cast<model::AlgorithmWidget&>(*w);
				set_grafcet(a, id - grafcet_base);
				const float d = _presentation.slide_diameter;
				a.frame.w = d * 0.3f, a.frame.h = d * 0.09f;
				// s1, t2, a3: the names which are wired together
				const char* prefix = a.kind == model::AlgorithmWidget::Kind::GrafcetStep ? "s" : a.kind == model::AlgorithmWidget::Kind::GrafcetTransition ? "t" : "a";
				a.name = prefix + std::to_string(_presentation.slides[_slide].widgets.size());
				touch();
			}
			return;
		}
		if ((id >= algo_base && id < algo_base + algo_count) || (id >= flow_base && id < flow_base + algo_count))
		{
			if (_slide < 0 || _slide >= (int)_presentation.slides.size() || refuse_locked(_slide)) return;
			add_widget(WidgetType::Algorithm);
			if (auto* w = selected_widget(); w && w->type() == WidgetType::Algorithm)
			{
				auto& a = static_cast<model::AlgorithmWidget&>(*w);
				a.kind = (model::AlgorithmWidget::Kind)(id >= flow_base ? id - flow_base : id - algo_base);
			a.flowchart = id >= flow_base;
				const float d = _presentation.slide_diameter;
				if (a.kind == model::AlgorithmWidget::Kind::Controller) a.frame.w = d * 0.36f, a.frame.h = d * 0.24f;
				a.name = "node" + std::to_string(_presentation.slides[_slide].widgets.size());
				touch();
			}
			return;
		}
		switch (id)
		{
		case 0: add_widget(WidgetType::Text); break;
		case 1: _show_objects = true, _objects_once = 1; break;
		case 2: add_widget(WidgetType::Code); break;
		case 4: add_pdf(); break;
		case 5: add_widget(WidgetType::Media); break;
		case 6: add_widget(WidgetType::Drawing); break;
		case 7: _show_objects = true, _objects_once = 0; break;
		case 8: add_widget(WidgetType::Camera); break;
		case 9: add_widget(WidgetType::Script); break;
		case 10: add_widget(WidgetType::Form); break;
		case 11: add_widget(WidgetType::Poll); break;
		case 12: add_widget(WidgetType::Clock); break;
		case 13: add_presentation_button(); break;
		case 14: add_presentation_thumbnail(); break;
		case 16: add_widget(WidgetType::Qr); break;
		case 17: add_widget(WidgetType::Instrument); break;
		case 18: add_widget(WidgetType::Control); break;
		case 19: add_widget(WidgetType::Block); break;
		case 20: add_widget(WidgetType::Gear); break;
		case 21: add_widget(WidgetType::Connection); break;
		case 27: add_widget(WidgetType::TruthTable); break;
		case 28: add_widget(WidgetType::Speaker); break;
		case 29: add_widget(WidgetType::Generative); break;
		case gpu_base + 0:
		case gpu_base + 1:
		case gpu_base + 2:
		case gpu_base + 3:
		case gpu_base + 4:
		case gpu_base + 5:
		{
			add_widget(WidgetType::Generative);
			if (model::Widget* added = selected_widget(); added && added->type() == WidgetType::Generative)
			{
				auto& g = static_cast<model::GenerativeWidget&>(*added);
				apply_gpu(g, id - gpu_base);
				touch();
			}
			break;
		}
		case 30:
		{
			add_widget(WidgetType::Clock);
			if (model::Widget* added = selected_widget(); added && added->type() == WidgetType::Clock)
			{
				static_cast<model::ClockWidget&>(*added).kind = model::ClockWidget::Kind::FrameRate;
				added->frame.h = added->frame.w * 0.4f;
				touch();
			}
			break;
		}
		case instrument_base + 29:
			// a file of the folder of the presentation, read as a text
			add_widget(WidgetType::Connection);
			if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Connection)
			{
				auto& c = static_cast<model::ConnectionWidget&>(*w);
				c.protocol = model::ConnectionWidget::Protocol::File;
				c.file = "notes.txt", c.shown = true;
				c.rows.clear();
				model::ConnectionWidget::Row row;
				row.channel = new_channel_name("notes");
				c.rows.push_back(row);
			}
			break;
		case 25:
		case 26:
		{
			// Modbus: a first holding register; HTTP: the power of a Shelly plug
			const bool modbus = id == 25;
			add_widget(WidgetType::Connection);
			if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Connection)
			{
				auto& c = static_cast<model::ConnectionWidget&>(*w);
				c.protocol = modbus ? model::ConnectionWidget::Protocol::Modbus : model::ConnectionWidget::Protocol::Http;
				c.host = "192.168.1.20", c.port = modbus ? 502 : 80;
				c.path = "/rpc/Switch.GetStatus?id=0";
				c.rows.clear();
				model::ConnectionWidget::Row row;
				row.topic = modbus ? "hr0" : "apower";
				row.channel = new_channel_name(modbus ? "modbus" : "power");
				c.rows.push_back(row);
			}
			break;
		}
		case 24:
			// a serial port: the first one present, at the speed of most boards
			add_widget(WidgetType::Connection);
			if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Connection)
			{
				auto& c = static_cast<model::ConnectionWidget&>(*w);
				c.protocol = model::ConnectionWidget::Protocol::Serial;
				const auto ports = net::SerialPort::ports();
				c.serial_port = ports.empty() ? "" : ports[0];
				c.rows.clear();
			}
			break;
		case 23:
			// MIDI: the first ports of this computer and a first controller
			add_widget(WidgetType::Connection);
			if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Connection)
			{
				auto& c = static_cast<model::ConnectionWidget&>(*w);
				c.protocol = model::ConnectionWidget::Protocol::Midi;
				const auto ins = net::midi::inputs(), outs = net::midi::outputs();
				c.midi_in = ins.empty() ? "" : ins[0];
				c.midi_out = outs.empty() ? "" : outs[0];
				c.rows.clear();
				model::ConnectionWidget::Row row;
				row.topic = "cc1", row.channel = new_channel_name("midi_cc1_");
				c.rows.push_back(row);
			}
			break;
		case 22:
			// a gamepad: its left stick and its A button, ready to be wired
			add_widget(WidgetType::Connection);
			if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Connection)
			{
				auto& c = static_cast<model::ConnectionWidget&>(*w);
				c.protocol = model::ConnectionWidget::Protocol::Gamepad;
				c.rows.clear();
				for (const char* input : { "left_x", "left_y", "a" })
				{
					model::ConnectionWidget::Row row;
					row.topic = input, row.channel = new_channel_name(std::string("pad_") + input + "_");
					c.rows.push_back(row);
				}
			}
			break;
		default:
			// a kind of instrument, control or block: the widget of its type, then its kind
			if (id >= instrument_base && id < instrument_base + 100)
			{
				add_widget(WidgetType::Instrument);
				if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Instrument)
				{
					auto& m = static_cast<model::InstrumentWidget&>(*w);
					apply_instrument(m, id);
					if (m.kind == IK::Trend || m.kind == IK::Vu || m.kind == IK::Panel || m.kind == IK::Chronogram)
						m.frame.h *= 0.6f;
				}
			}
			else if (id >= audio_base && id < audio_base + (int)std::size(model::AudioWidget::keys))
			{
				add_widget(WidgetType::Audio);
				if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Audio)
				{
					auto& a = static_cast<model::AudioWidget&>(*w);
					a.kind = (model::AudioWidget::Kind)(id - audio_base);
					if (a.kind == model::AudioWidget::Kind::Synth || a.kind >= model::AudioWidget::Kind::Sampler || a.kind == model::AudioWidget::Kind::AudioInput) a.gate = "on";
					if (a.kind == model::AudioWidget::Kind::Amplifier) a.gain = 0.0;
					if (a.kind == model::AudioWidget::Kind::Gate) a.threshold = -40.0, a.delay_ms = 80.0, a.mix = 100.0;
					if (a.kind == model::AudioWidget::Kind::Compressor || a.kind == model::AudioWidget::Kind::Filter || a.kind == model::AudioWidget::Kind::Cabinet) a.mix = 100.0;
					if (a.kind == model::AudioWidget::Kind::Filter) a.frequency = 1000.0;
					if (a.kind == model::AudioWidget::Kind::Crusher) a.ratio = 6.0;
					if (a.kind == model::AudioWidget::Kind::Saturation) a.frequency = 6000.0, a.mix = 100.0;
					if (a.kind == model::AudioWidget::Kind::Phaser) a.rate = 0.5, a.depth = 6.0;
					if (a.kind == model::AudioWidget::Kind::DeEsser) a.frequency = 5000.0, a.threshold = -30.0, a.mix = 100.0;
					if (a.kind == model::AudioWidget::Kind::Convolution) a.mix = 35.0;
				}
			}
			else if (id >= control_base && id < control_base + 100)
			{
				add_widget(WidgetType::Control);
				if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Control)
				{
					auto& c = static_cast<model::ControlWidget&>(*w);
					bool tall = false;
					apply_control(c, id, tall);
					if (c.kind == model::ControlWidget::Kind::Piano) c.midi_out_bus = new_typed_channel(model::PortType::Midi, "midi");
					if (c.kind == model::ControlWidget::Kind::Mixer) { c.audio_inputs.resize(c.options.size()); c.audio_out = new_typed_channel(model::PortType::Audio, "mix"); }
					if (c.kind == model::ControlWidget::Kind::Joystick)
						c.channel_y = c.channel + "_y";
					if (c.kind == model::ControlWidget::Kind::Range)
						c.channel_y = c.channel + "_max";
					if (tall)
						c.frame.x += c.frame.w * 0.3f, c.frame.w *= 0.4f, c.frame.h *= 1.8f;
					else if (c.kind == model::ControlWidget::Kind::Radio || c.kind == model::ControlWidget::Kind::Stepper)
						c.frame.y += c.frame.h * 0.25f, c.frame.w *= 1.4f, c.frame.h *= 0.5f;
					else if (c.kind == model::ControlWidget::Kind::Piano)
						c.frame.w *= 1.8f, c.frame.h *= 0.7f;
					else if (c.kind == model::ControlWidget::Kind::Mixer)
						c.frame.w *= 1.4f, c.frame.h *= 1.3f;
				}
			}
			else if ((id >= logic_base && id < logic_base + 8) || (id >= flip_base && id < flip_base + 4))
			{
				add_widget(WidgetType::Block);
				if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Block)
				{
					auto& b = static_cast<model::BlockWidget&>(*w);
					b.kind = id >= flip_base ? model::BlockWidget::Kind::FlipFlop : model::BlockWidget::Kind::Logic;
					b.op = id >= flip_base ? id - flip_base : id - logic_base;
					if (b.kind == model::BlockWidget::Kind::FlipFlop)
					{
						b.output_not = new_channel_name("not_q");
						b.frame.h *= 1.5f;
					}
				}
			}
			else if ((id >= block_base && id < block_base + 50) || (id >= more_blocks && id < more_blocks + 50))
			{
				add_widget(WidgetType::Block);
				if (model::Widget* w = selected_widget(); w && w->type() == WidgetType::Block)
				{
					auto& b = static_cast<model::BlockWidget&>(*w);
					b.kind = (model::BlockWidget::Kind)(id >= more_blocks ? 50 + id - more_blocks : id - block_base);
					block_defaults(b);
					if (b.lab())
					{
						for (int i = 0; i < b.output_count(); i++)
							b.output_channel(i) = new_channel_name("lab");
						b.frame.h *= 1.5f;
					}
					if (b.arithmetic())
					{
						for (int i = 1; i < b.output_count(); i++)
							b.output_channel(i) = new_channel_name(b.kind == model::BlockWidget::Kind::Comparator ? "cmp" : b.kind == model::BlockWidget::Kind::PresetCounter ? "end" : "carry");
						b.frame.h *= 1.5f;
					}
					if (b.gathers())
						b.frame.h *= 1.5f;
					if (b.fanned())
					{
						for (auto& name : b.bit_outputs) name = new_channel_name("bit");
						b.frame.h *= 2.0f;
						b.frame.w *= 1.5f;
					}
				}
			}
			break;		// the shapes and the data ask a second question, in the window
		}
	}

	void App::used_widget(const std::string& key)
	{
		auto& list = _prefs.widget_recent;
		list.erase(std::remove(list.begin(), list.end(), key), list.end());
		list.insert(list.begin(), key);
		if (list.size() > 12)
			list.resize(12);
		save_preferences();
	}

	void App::widgets_window()
	{
		if (!_show_widgets || _presenting || !_editing)
		{
			clear_widgets_picture();
			_widgets_preview = WidgetPreview();
			_widgets_icons.clear();				// made again at the next opening, in its language and its colours
			return;
		}
		if (!_widgets_loaded)
			load_own_widgets();
		const float em = ImGui::GetFontSize();
		if (_widgets_side <= 0.0f)
			_widgets_side = em * 11.0f, _widgets_list = em * 14.0f;
		ImGui::SetNextWindowSize(ImVec2(em * 56.0f, em * 30.0f), ImGuiCond_FirstUseEver);
		zoom_begin(_widgets_zoom);
		if (!ImGui::Begin((std::string(TR("DLG_WIDGETS")) + "###widgets").c_str(), &_show_widgets))
		{
			ImGui::End();
			return;
		}
		zoom_button(_widgets_zoom);
		const bool locked = _slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].locked;
		const std::string filter = lower(_widgets_find);
		const float total = ImGui::GetContentRegionAvail().x;

		// first pane: search, origin and category, and the library of the user
		ImGui::BeginChild("##wdg_side", ImVec2(_widgets_side, 0.0f), ImGuiChildFlags_Borders);
		ImGui::SetNextItemWidth(-FLT_MIN);
		w::input("##wdg_find", _widgets_find, TR("WDG_FIND"));
		if (ImGui::Selectable(TR("WDG_ALL"), _widgets_origin == 0 && _widgets_category < 0))
			_widgets_origin = 0, _widgets_category = -1;
		if (ImGui::Selectable(TR("WDG_FAVORITES"), _widgets_origin == 3))
			_widgets_origin = 3, _widgets_category = -1;
		if (ImGui::Selectable(TR("WDG_RECENT"), _widgets_origin == 4))
			_widgets_origin = 4, _widgets_category = -1;
		ImGui::SeparatorText(TR("WDG_BUILTIN"));
		for (int c = 0; c < category_count; c++)
			if (ImGui::Selectable(TR(category_key((Category)c)), _widgets_origin == 1 && _widgets_category == c))
				_widgets_origin = 1, _widgets_category = c;
		ImGui::SeparatorText(TR("WDG_MINE"));
		if (ImGui::Selectable(TR("WDG_IMPORTED"), _widgets_origin == 2))
			_widgets_origin = 2, _widgets_category = -1;
		ImGui::Spacing();
		if (ImGui::Button(TR("WDG_IMPORT"), ImVec2(-FLT_MIN, 0.0f)))
		{
			const std::string filter_text = std::string(TR("FILTER_PLUGIN")) + '\0' + "*.evw" + '\0' + '\0';
			const std::string file = platform::open_file_dialog(filter_text.c_str());
			if (!file.empty())
				status(i18n::fmt(TR(keep_widget_file(file) ? "WDG_IMPORTED_MSG" : "WDG_IMPORT_FAILED"), platform::file_name(file).c_str()), false);
		}
		ImGui::SetItemTooltip("%s", TR("WDG_IMPORT_TIP"));
		ImGui::BeginDisabled(selection().empty());
		if (ImGui::Button(TR("WDG_SAVE_SELECTION"), ImVec2(-FLT_MIN, 0.0f)))
			open_plugin_export();
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", TR("WDG_SAVE_SELECTION_TIP"));
		ImGui::EndChild();
		ImGui::SameLine();
		splitter("##wdg_split_side", _widgets_side, 1.0f, em * 7.0f, total * 0.3f);
		ImGui::SameLine();

		// second pane: the widgets
		ImGui::BeginChild("##wdg_list", ImVec2(_widgets_list, 0.0f), ImGuiChildFlags_Borders);
		int shown = 0;
		bool icon_made = false;
		auto marked = [](const std::vector<std::string>& list, const std::string& key) { return std::find(list.begin(), list.end(), key) != list.end(); };
		auto builtin_row = [&](const Entry& e)
		{
			if (e.id == 4 && !media::pdf::available())
				return;
			if (_widgets_origin == 1 && _widgets_category >= 0 && (int)e.category != _widgets_category)
				return;
			const std::string name = plain(e.button);
			if (!filter.empty() && lower(name).find(filter) == std::string::npos && lower(i18n::tr(e.tip)).find(filter) == std::string::npos)
				return;
			const std::string key = "b" + std::to_string(e.id);
			const float row = em * 2.4f;
			const ImVec2 at = ImGui::GetCursorScreenPos();
			if (ImGui::Selectable(("##" + key).c_str(), _widgets_pick == key, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0.0f, row)))
			{
				_widgets_pick = key;
				if (ImGui::IsMouseDoubleClicked(0) && !locked && e.id != 3 && e.id != 15)
					used_widget(key), add_builtin_widget(e.id), _show_widgets = false;
			}
			// its picture, made once (one a frame, as a sample may have to be read from the examples)
			auto icon = _widgets_icons.find(e.id);
			if (icon == _widgets_icons.end() && !icon_made && ImGui::IsItemVisible())
				icon = _widgets_icons.emplace(e.id, widgets_picture(e.id)).first, icon_made = true;
			ImDrawList* dl = ImGui::GetWindowDrawList();
			if (icon != _widgets_icons.end() && icon->second)
				draw_model(icon->second.get(), at, ImVec2(at.x + row, at.y + row), true);
			else
				dl->AddRect(at, ImVec2(at.x + row, at.y + row), ImGui::GetColorU32(ImGuiCol_Border));
			dl->AddText(ImVec2(at.x + row + em * 0.5f, at.y + (row - ImGui::GetTextLineHeight()) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), name.c_str());
			shown++;
		};
		auto file_row = [&](const std::string& file, bool example)
		{
			// the name and the description of the manifest, in the language of the interface; the thumbnail before the name
			const PluginMeta& meta = plugin_meta(file);
			const std::string language = i18n::current();
			std::string name = model::PluginInfo::pick(meta.info.name, language);
			if (name.empty())
				name = stem_of(file);
			if (!filter.empty() && lower(name).find(filter) == std::string::npos && lower(model::PluginInfo::pick(meta.info.description, language)).find(filter) == std::string::npos)
				return;
			const std::string key = "f" + file;
			const float row = em * 2.4f;
			const ImVec2 at = ImGui::GetCursorScreenPos();
			if (ImGui::Selectable(("##" + key).c_str(), _widgets_pick == key, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0.0f, row)))
			{
				_widgets_pick = key;
				if (ImGui::IsMouseDoubleClicked(0) && !locked)
					used_widget(key), import_plugin(file), _show_widgets = false;
			}
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const view::Texture& tex = meta.thumbnail.empty() ? view::Texture() : _textures.get(meta.thumbnail);
			if (tex.valid())
			{
				const float k = std::min(row / tex.width, row / tex.height);
				dl->AddImage(tex.ref(), at, ImVec2(at.x + tex.width * k, at.y + tex.height * k));
			}
			else
				dl->AddRect(at, ImVec2(at.x + row, at.y + row), ImGui::GetColorU32(ImGuiCol_Border));
			dl->AddText(ImVec2(at.x + row + em * 0.5f, at.y + (row - ImGui::GetTextLineHeight()) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), name.c_str());
			if (!example && ImGui::BeginPopupContextItem("##wdg_menu"))
			{
				if (ImGui::MenuItem(TR("BTN_DELETE")))
					_widgets_delete = file;
				ImGui::EndPopup();
			}
			shown++;
		};
		if (_widgets_origin == 4)
			for (const std::string& key : std::vector<std::string>(_prefs.widget_recent))
			{
				for (const Entry& e : entries)
					if (key == "b" + std::to_string(e.id))
						builtin_row(e);
				for (const bool example : { true, false })
					for (const std::string& file : example ? _delivered_widgets : _own_widgets)
						if (key == "f" + file)
							file_row(file, example);
			}
		else
		{
			if (_widgets_origin != 2)
				for (const Entry& e : entries)
					if (_widgets_origin != 3 || marked(_prefs.widget_favorites, "b" + std::to_string(e.id)))
						builtin_row(e);
			for (const bool example : { true, false })
			{
				// the delivered files are with the widgets of Evisto, the others in the library of the user
				if (example ? _widgets_origin == 2 || (_widgets_origin == 1 && _widgets_category != (int)Category::Examples) : _widgets_origin == 1)
					continue;
				for (const std::string& file : example ? _delivered_widgets : _own_widgets)
					if (_widgets_origin != 3 || marked(_prefs.widget_favorites, "f" + file))
						file_row(file, example);
			}
		}
		if (shown == 0)
			ImGui::TextDisabled("%s", TR("WDG_NONE"));
		ImGui::EndChild();
		ImGui::SameLine();
		splitter("##wdg_split_list", _widgets_list, 1.0f, em * 8.0f, total * 0.5f);
		ImGui::SameLine();

		// third pane, which takes the rest: the picture of the picked widget, centred, then what it is and its buttons
		ImGui::BeginChild("##wdg_detail", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
		if (_widgets_pick.size() > 1 && _widgets_pick[0] == 'b' && _widgets_model_key != _widgets_pick)
			sample_widgets_picture(std::atoi(_widgets_pick.c_str() + 1));
		if (_widgets_pick.size() > 1 && _widgets_pick[0] == 'f' && _widgets_model_key != _widgets_pick)
			read_widget_preview(_widgets_pick.substr(1));
		bool add = false, remove = false;
		if (_widgets_pick.size() > 1)
		{
			const bool delivered = _widgets_pick[0] == 'b';
			const int id = delivered ? std::atoi(_widgets_pick.c_str() + 1) : -1;
			const Entry* entry = nullptr;
			for (const Entry& e : entries)
				if (e.id == id)
					entry = &e;
			const std::string file = delivered ? std::string() : _widgets_pick.substr(1);

			// the picture: a square as large as the pane allows, in the middle
			const ImVec2 room = ImGui::GetContentRegionAvail();
			const float side = std::clamp(std::min(room.x, room.y - em * 8.0f), em * 8.0f, em * 40.0f);
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (room.x - side) * 0.5f));
			const ImVec2 at = ImGui::GetCursorScreenPos();
			// the thumbnail of a widget file shows its scripts running, which the picture drawn here cannot
			// otherwise the widgets are drawn at the size of the pane, sharp
			const bool live = _widgets_model && !_widgets_preview.script;
			const view::Texture& thumb = live || file.empty() || plugin_meta(file).thumbnail.empty() ? view::Texture() : _textures.get(plugin_meta(file).thumbnail);
			if (thumb.valid())
			{
				const float k = std::min(side / thumb.width, side / thumb.height), tw = thumb.width * k, th = thumb.height * k;
				const ImVec2 o(at.x + (side - tw) * 0.5f, at.y + (side - th) * 0.5f);
				ImGui::GetWindowDrawList()->AddImage(thumb.ref(), o, ImVec2(o.x + tw, o.y + th));
			}
			else
				draw_model(_widgets_model.get(), at, ImVec2(at.x + side, at.y + side), true);
			if (!_widgets_model && !thumb.valid())
			{
				const char* none = TR("WDG_NO_PICTURE");
				const ImVec2 t = ImGui::CalcTextSize(none, nullptr, false, side * 0.8f);
				ImGui::GetWindowDrawList()->AddText(nullptr, 0.0f, ImVec2(at.x + side * 0.1f + (side * 0.8f - std::min(t.x, side * 0.8f)) * 0.5f, at.y + side * 0.5f - t.y * 0.5f),
					ImGui::GetColorU32(ImGuiCol_TextDisabled), none, nullptr, side * 0.8f);
			}
			ImGui::Dummy(ImVec2(side, side));
			ImGui::Spacing();

			// the name and the description, then the buttons side by side
			if (delivered && entry)
			{
				ImGui::TextUnformatted(plain(entry->button).c_str());
				ImGui::SameLine();
				ImGui::TextDisabled("- %s", TR(category_key(entry->category)));
				ImGui::TextWrapped("%s", TR(entry->tip));
			}
			else
			{
				const bool example = std::find(_delivered_widgets.begin(), _delivered_widgets.end(), file) != _delivered_widgets.end();
				const PluginMeta& meta = plugin_meta(file);
				const std::string language = i18n::current();
				const std::string name = model::PluginInfo::pick(meta.info.name, language);
				ImGui::TextUnformatted((name.empty() ? stem_of(file) : name).c_str());
				ImGui::SameLine();
				ImGui::TextDisabled("- %s", TR(example ? "WDG_CAT_EXAMPLES" : "WDG_IMPORTED"));
				if (!meta.info.author.empty() || !meta.info.version.empty())
					ImGui::TextDisabled("%s", i18n::fmt(TR("WDG_BY"), meta.info.author.empty() ? "-" : meta.info.author.c_str(), meta.info.version.empty() ? "-" : meta.info.version.c_str()).c_str());
				const std::string description = model::PluginInfo::pick(meta.info.description, language);
				if (!description.empty())
					ImGui::TextWrapped("%s", description.c_str());
				if (!model::PluginInfo::pick(meta.info.guide, language).empty() && ImGui::SmallButton(TR("WDG_GUIDE")))
					show_plugin_guide(meta.info);
				ImGui::TextUnformatted(i18n::fmt(TR("WDG_CONTAINS"), (int)_widgets_preview.items.size()).c_str());
				for (const std::string& item : _widgets_preview.items)
					ImGui::BulletText("%s", item.c_str());
				if (_widgets_preview.script)
				{
					ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s", TR("WDG_SCRIPT_WARNING"));
					// the review, as for the scripts of a presentation: what the analysis finds, then the numbered code
					if (_widgets_model && ImGui::CollapsingHeader(TR("WDG_CODE")))
						for (const auto& widget : _widgets_model->look.slides[0].widgets)
						{
							if (widget->type() != model::WidgetType::Script)
								continue;
							const std::string& code = static_cast<const model::ScriptWidget&>(*widget).code;
							ImGui::PushID(widget.get());
							findings_list(script_findings(code));
							ImGui::BeginChild("##wdg_code", ImVec2(0.0f, em * 14.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
							ImGui::PushFont(_window.font("mono"), ImGui::GetFontSize());
							std::istringstream lines(code);
							std::string line;
							for (int n = 1; std::getline(lines, line); n++)
								ImGui::Text("%3d  %s", n, line.c_str());
							ImGui::PopFont();
							ImGui::EndChild();
							ImGui::PopID();
						}
				}
			}
			ImGui::Spacing();
			// the star marks a favourite
			auto& favorites = _prefs.widget_favorites;
			const auto favorite = std::find(favorites.begin(), favorites.end(), _widgets_pick);
			const bool starred = favorite != favorites.end();
			if (ImGui::Button(starred ? "\xE2\x98\x85##favorite" : "\xE2\x98\x86##favorite"))
			{
				starred ? (void)favorites.erase(favorite) : favorites.push_back(_widgets_pick);
				save_preferences();
			}
			ImGui::SetItemTooltip("%s", TR("WDG_FAVORITE"));
			ImGui::SameLine();
			ImGui::BeginDisabled(locked || (!delivered && _widgets_preview.items.empty()));
			if (delivered && (id == 3 || id == 15))
			{
				// the shapes and the data ask a second question
				if (ImGui::Button(TR("WDG_ADD")))
				{
					if (id == 15)
						used_widget(_widgets_pick);
					ImGui::OpenPopup(id == 3 ? "##wdg_shapes" : "##wdg_data");
				}
				if (ImGui::BeginPopup("##wdg_shapes"))
				{
					model::ShapeWidget::Kind kind = model::ShapeWidget::Kind::Freehand;
					if (shape_grid(kind))
					{
						used_widget(_widgets_pick);
						add_widget(model::WidgetType::Shape, kind);
						ImGui::CloseCurrentPopup();
						_show_widgets = false;
					}
					ImGui::EndPopup();
				}
				if (ImGui::BeginPopup("##wdg_data"))
				{
					data_menu();
					ImGui::EndPopup();
				}
			}
			else
				add = ImGui::Button(TR("WDG_ADD"));
			ImGui::EndDisabled();
			if (!delivered && std::find(_delivered_widgets.begin(), _delivered_widgets.end(), file) == _delivered_widgets.end())
			{
				ImGui::SameLine();
				remove = ImGui::Button(TR("BTN_DELETE"));
			}
			if (add)
			{
				used_widget(_widgets_pick);
				if (delivered)
					add_builtin_widget(id);
				else
					import_plugin(file);
				_show_widgets = false;
			}
			if (remove)
				_widgets_delete = file;
		}
		else
			ImGui::TextDisabled("%s", TR("WDG_PICK"));
		ImGui::EndChild();

		// the question of a deletion
		if (!_widgets_delete.empty() && !ImGui::IsPopupOpen("###wdg_ask"))
			ImGui::OpenPopup("###wdg_ask");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (ImGui::BeginPopupModal((std::string(TR("DLG_WIDGETS")) + "###wdg_ask").c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::TextUnformatted(i18n::fmt(TR("WDG_DELETE_ASK"), to_utf8(from_utf8(_widgets_delete).stem()).c_str()).c_str());
			ImGui::Spacing();
			const bool ok = ImGui::Button(TR("BTN_DELETE"));
			ImGui::SameLine();
			const bool cancel = ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			if (ok)
			{
				std::error_code ignored;
				fs::remove(from_utf8(_widgets_delete), ignored);
				if (_widgets_pick == "f" + _widgets_delete)
					_widgets_pick.clear();
				load_own_widgets();
			}
			if (ok || cancel)
			{
				_widgets_delete.clear();
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		ImGui::End();
	}
}
