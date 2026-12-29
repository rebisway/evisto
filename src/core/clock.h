// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The time of the simulation: it advances by fixed steps, can be paused, run step by step or faster, and counts beats

#pragma once
#include <algorithm>

namespace core
{
	class Clock
	{
	public:
		static constexpr double step = 1.0 / 60.0;
		static constexpr double max_speed = 10.0;

		bool paused() const { return _paused; }
		void pause(bool paused) { _paused = paused; _due = 0.0; }
		void single_step() { _single = _paused; }		// one step at the next advance(), while paused
		double speed() const { return _speed; }
		bool late() const { return _late; }				// the last advance() dropped steps
		void set_speed(double speed) { _speed = std::clamp(speed, 0.0, max_speed); }
		double tempo() const { return _tempo; }			// beats per minute
		void set_tempo(double bpm) { _tempo = std::clamp(bpm, 1.0, 1000.0); }

		double time() const { return _time; }			// seconds of simulation
		double beat() const { return _beat; }

		// The steps to run after `elapsed` real seconds; a long frame does not make a jump. `cost`: real seconds a step takes. Steps
		// slower than the time they cover would make each frame longer than the one before: the simulation then slows down instead.
		int advance(double elapsed, double cost = 0.0)
		{
			_late = false;
			int steps = 0;
			if (_paused)
			{
				steps = _single ? 1 : 0;
				_single = false;
			}
			else
			{
				_due += std::clamp(elapsed, 0.0, 0.1) * _speed;
				// rounded to the nearest step: a display at the same rate gets one step per frame despite its jitter
				while (_due >= step * 0.5)
					_due -= step, ++steps;
				if (const int most = cost > 0.0 ? (int)std::clamp(step / cost, 1.0, 1000.0) : steps; steps > most)
					steps = most, _due = 0.0, _late = true;
			}
			_time += steps * step;
			_beat += steps * step * _tempo / 60.0;		// summed, so that a new tempo does not move the beat
			return steps;
		}

	private:
		bool _paused = false, _single = false, _late = false;
		double _speed = 1.0, _tempo = 120.0, _due = 0.0, _time = 0.0, _beat = 0.0;
	};
}
