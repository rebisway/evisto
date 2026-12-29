// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Recorder of the inspector: the chosen channels sampled at every frame, drawn against time with two cursors, saved as CSV

#pragma once
#include <map>
#include <string>
#include <vector>

namespace core { class Channels; }

namespace ui
{
	class ChannelRecorder
	{
	public:
		void plot(const std::string& name, bool on);
		bool plots(const std::string& name) const;
		void rename(const std::string& from, const std::string& to);
		void sample(const core::Channels& store);		// once a frame
		void draw();

	private:
		void clear();
		void export_csv();

		std::vector<std::string> _names;
		std::vector<double> _times;
		std::vector<std::vector<double>> _values;	// by channel, one per time
		bool _paused = false, _cursors = false;
		float _window = 20.0f;						// seconds shown while running
		struct Scale { float gain = 1.0f, offset = 0.0f; };	// a value is drawn at value * gain + offset
		std::map<std::string, Scale> _scales;		// by channel
		// Trigger, as on an oscilloscope: the view stays on the last time the channel crossed the level
		int _trigger_edge = 0;						// 0 off, 1 rising, 2 falling
		std::string _trigger_channel;
		double _trigger_level = 0.0;				// in the unit of the channel
		bool _trigger_single = false;				// pause on the first capture
		double _trigger_armed = 0.0;				// time the single capture was asked at
		double _cursor[2] = { 0.0, 0.0 };
	};
}
