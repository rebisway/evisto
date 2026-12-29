// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Runs step(io) of the scripts for the core. io.read(channel), io.write, io.add and io.emit(channel, value) reach the
// channels; io.dt is the time since the previous step, in seconds; io.physics_... are in pyui_physics.h. The globals of a script are its state.

#pragma once
#include "core/widgets/script.h"
#include <functional>
#include <map>
#include <memory>
#include <mutex>

namespace pyscript
{
	// Made and destroyed by the main thread, after pyhost::initialize(), and it must outlive the threads of the scripts.
	// While a threaded one lives, the main thread does not hold the interpreter: any other use of Python there takes it.
	class CoreRuntime : public core::ScriptRuntime
	{
	public:
		// `threaded`: the scripts run on other threads, so the main thread lets the interpreter go
		explicit CoreRuntime(bool threaded = true);
		~CoreRuntime() override;
		void channels(const std::string& code, std::vector<std::string>& inputs, std::vector<std::string>& outputs) override;
		bool step(const std::string& code, const std::string& properties, std::any& state, core::Context& context, double dt) override;
		void pause(std::any& state) override;	// the physics of the script stands still
		std::string error() const;				// of the last script which failed
		// Time of the last step() of this code, smoothed, in milliseconds; negative when it never ran
		double time(const std::string& code) const;
		// Runs the next step() of this code through `tracer`, given the function and io as PyObject*; false when it raised
		using Tracer = std::function<bool(void* function, void* io)>;
		void record(const std::string& code, Tracer tracer);
		// A step() or a load longer than this, in seconds, is interrupted by a TimeoutError. A call which stays inside a C
		// function is only interrupted when it returns to Python.
		double budget = 0.5;

	private:
		struct State;
		struct Watchdog;
		std::shared_ptr<State> load(const std::string& code, const std::string& properties);
		void report();

		void* _main = nullptr;					// thread state of the main thread, given back at the end
		mutable std::mutex _mutex;
		std::string _error;
		std::map<std::string, double> _times;	// see time()
		std::string _traced;					// code waiting for its recording, see record()
		Tracer _tracer;
		std::unique_ptr<Watchdog> _watchdog;
	};
}
