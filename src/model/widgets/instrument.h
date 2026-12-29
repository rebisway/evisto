// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Measuring instruments

#pragma once
#include "model/widget.h"

namespace model
{
	// A measuring instrument drawn by Evisto: it shows the value of a channel, a name written by the scripts (ui.shared,
	// ui.data) or by the forms, with no code. The value shown is the one of the channel times `scale` plus `offset`.
	class InstrumentWidget : public Widget
	{
	public:
		// Panel: an analog panel meter (voltmeter, ammeter); Tank: a vessel and its level; Trend: the last 30 seconds as a curve;
		// Compass: a direction over a full turn; Vu: a row of lit segments, green, orange then red
		// Segments: the figures of a seven-segment display; Xy: an oscilloscope in XY mode, channel across and channel_y up
		// Light: a traffic light, red in the alarm zone, orange in the warning one, else green (without zones: 0 green, 1
		// orange, 2 red); Pipe: liquid running along it, as fast as the value, backwards below 0; Pump: an impeller turning
		// as fast as the value; Valve: open by the value between min and max; Alarms: a log of the entries into the zones,
		// with their time, acknowledged when `channel_y` rises above 0.5
		// Plot: the curve of `formula` in x from x_min to x_max, y from min to max, with a from `channel` and b from
		// `channel_y`. Pendulum: a pendulum at the angle of the value in degrees. Spring: a mass hanging from a spring, lower
		// as the value rises between min and max. Formatted: the text of `format`, where {} is the value with its decimals,
		// {x} in hexadecimal, {b} in binary, {t} seconds as a time. Positions: the names of `options`, the one whose index
		// is the value is lit. Analyzer: peak, RMS, clipping and spectrum of the sound bus `bus`. Vector: the numbers of an array channel as bars. Scope: the waveform of the bus. Spectrogram: its spectrum over time. File: a file of the folder of the presentation, see `file_mode`. Table: a row per channel named in `options`, with its value of the moment. Chronogram: the channels of `options` over time. Kpi: a figure, its gap to a target (`channel_y`, else `threshold`) and its recent course. AlarmMap: a tile per channel of `options`, coloured by `warn` and `alarm`. Horizon: artificial horizon, pitch in `channel` and roll in `channel_y`, degrees. Equation: `format` written as in LaTeX. Calendar: the month, the days of `options` ("2026-12-31 text") marked. Crank, Cam: a slider-crank and a cam
		// with its follower at the angle of the value in degrees. Rack: a rack moved by the value between min and max,
		// its pinion turning with it. Belt: two pulleys, the driving one at the angle of the value. Screw, Cylinder: a nut
		// on its screw and the rod of a cylinder, at the value between min and max. Their dimensions are in `format`, as in the parameters of the matching blocks
		enum class Kind { Dial, Digital, Thermometer, Bar, Ring, Led, Meter, Panel, Tank, Trend, Compass, Vu, Segments, Xy, Light, Pipe, Pump, Valve, Alarms, Plot, Pendulum, Spring, Formatted, Positions, Table, Analyzer, Vector, Scope, Spectrogram, File, Chronogram, Kpi, AlarmMap, Horizon, Equation, Calendar, Crank, Cam, Rack, Belt, Screw, Cylinder };
		// File. Text: its content in `channel`. Log: a dated line with the value of `channel` at each rise of `channel_y`.
		// JsonRead, JsonWrite: the lines "key=channel" of `options`
		enum class FileMode { Text, Log, JsonRead, JsonWrite };
		FileMode file_mode = FileMode::Text;
		std::string file;							// File: relative to the folder of the presentation
		// The kinds that listen to the sound bus `bus` rather than to a channel; a VU meter does when a bus is named
		bool listens() const { return kind == Kind::Analyzer || kind == Kind::Scope || kind == Kind::Spectrogram || (kind == Kind::Vu && !bus.empty()); }
		WidgetType type() const override { return WidgetType::Instrument; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<InstrumentWidget>(*this); }

		Kind kind = Kind::Dial;
		std::string channel;						// name of the value shown; empty = `value`
		std::string channel_y;						// Xy: the value drawn upwards, on the same scale
		std::string bus;							// Analyzer: the sound listened to
		double value = 0.0;							// shown while the channel has no value
		double min = 0.0, max = 100.0;
		double scale = 1.0, offset = 0.0;			// applied to the value of the channel
		std::string unit, label;
		int decimals = 0;
		bool use_warn = false, use_alarm = false;	// the zones: orange from `warn`, red from `alarm` (or below, when alarm < warn)
		double warn = 70.0, alarm = 90.0;
		double threshold = 0.5;						// LED: lit above it
		std::string formula = "a * sin(b * x)";		// Plot
		std::string format = "{}";					// Formatted, Equation; mechanisms: "key=value ..."
		std::vector<std::string> options;			// Positions: their names; Table: the channels listed
		double x_min = -10.0, x_max = 10.0;
		uint32_t color = 0xEBEBF0FFu;				// texts, scale
		uint32_t accent = 0x5AA0FFFFu;				// needle, bar, lit LED
		uint32_t background = 0x1C2230FFu;			// alpha 0 = none

		// The value to show, from the one of the channel (`present` false: none, `value` then)
		double shown(double channel_value, bool present) const { return present ? channel_value * scale + offset : value; }
		// Colour of a value: the accent, orange in the warning zone, red in the alarm zone
		uint32_t zone_color(double v) const;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
