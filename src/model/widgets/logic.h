// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Truth table, signal blocks and gears

#pragma once
#include "model/widgets/lab_info.h"
#include "model/widget.h"

namespace model
{
	bool logic_value(int op, bool a, bool b);

	// A combinational truth table: input bits index a row, output bits are published to channels.
	class TruthTableWidget : public Widget
	{
	public:
		static constexpr int max_inputs = 6, max_outputs = 8, custom = 13;
		static constexpr const char* operation_keys[] = { "AND", "OR", "XOR", "NOT", "NAND", "NOR", "XNOR", "BUF",
			"TRUTH_HALF_ADDER", "TRUTH_FULL_ADDER", "TRUTH_MUX", "TRUTH_DEMUX", "TRUTH_DECODER", "TRUTH_CUSTOM" };
		WidgetType type() const override { return WidgetType::TruthTable; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<TruthTableWidget>(*this); }
		int op = 0;
		std::vector<std::string> inputs = { "off", "off" }, outputs = { "" };
		std::vector<int> rows = { 0, 0, 0, 1 }; // output bits, low bit is the first output
		int active_row = -1; // runtime only
		void configure(int operation, int input_count, int output_count);
		int row_count() const { return 1 << (int)inputs.size(); }
		int result(int row) const;
		std::string input_name(int i) const;
		std::string output_name(int i) const;
	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A block of calculation: it reads and writes channels at each frame, without code. Its inputs and its
	// output are connected by wires like those of the controls and the instruments
	class BlockWidget : public Widget
	{
	public:
		// Generator: a wave in time. Compare: 1 above a threshold, 0 below it, with a hysteresis. Logic: AND, OR, XOR,
		// NOT of its inputs. Math: an operation on A and B. Timer: a delay, a pulse or a blinker. Smooth: a first order lag.
		// Integrator: the sum of A over time. Counter: the rising edges of A. Pid: a regulator from a setpoint A and a measure B.
		// Formula: `formula` of a, b, c, t (seconds), dt and out (its last value), see model/formula. Stopwatch: the seconds
		// while A is on (op 0) or between two presses on A (op 1), back to 0 by R. Pendulum: the angle in degrees of a
		// pendulum of length L (m) and damping D, let go from `amplitude` degrees, again when R rises. Spring: the position of
		// a mass M (kg) on a spring of stiffness K (N/m) with damping D, let go from `amplitude`
		enum class Kind { Generator, Compare, Logic, Math, Timer, Smooth, Integrator, Counter, Pid, Formula, Stopwatch, Pendulum, Spring, Relay, FlipFlop, ShiftRegister, BinaryCounter,
			Saturation, DeadZone, Ramp, Derivative, Average, Extremum, Edge, Debounce, Delay,
			Rms, SampleHold, Multiplexer, Interpolation,
			Window, Noise, Collect, Array, Convert, Quality,
			Adder, Comparator, Register, Ram, Rom, Alu,
			Encoder, Decoder, BusMerge, BusSplit,
			Quartz, PresetCounter, StateMachine, Schedule,
			Transfer, Envelope,
			Circuit, Motor, Sensor, Grafcet, Cam, Rack, Belt, TriState, BusResolve, Totalizer,
			MidiMonitor, MidiTranspose, MidiFilter, MidiScale, Arpeggiator, DrumMachine, MidiNote, MidiPlayer, MidiRecorder, MidiClock, MidiQuantize, MidiLearn, Crank, Screw, Cylinder };
		static constexpr int input_slots = 16, max_bits = 16;
		static constexpr const char* flip_names[] = { "RS", "D", "JK", "T" };
		struct Input
		{
			std::string channel;					// empty: `value`
			double value = 0.0;
		};
		WidgetType type() const override { return WidgetType::Block; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<BlockWidget>(*this); }

		Kind kind = Kind::Generator;
		int op = 0;									// the wave, the logic or math operation, the mode of the timer
		Input inputs[input_slots];
		std::string output;							// channel written
		std::string output_not;						// complementary output of a flip-flop
		bool initial_q = false;
		std::string output_third;					// third output of a comparator
		int width = 8;								// bits of the words of the arithmetic blocks
		std::string data;							// first content of a RAM or a ROM
		int base = 16;								// programmable counter: shown in base 8, 10 or 16
		// Circuit and the following ones: described by model::lab_blocks(), their parameters in `data`
		bool lab() const { return kind >= Kind::Circuit; }
		const LabInfo& lab_info() const { return lab_blocks()[(int)kind - (int)Kind::Circuit]; }
		// Takes the parameters and the number of outputs of the kind
		void reset_lab()
		{
			data = lab_info().params, bit_outputs.assign(lab_info().outputs.size() - 1, std::string());
			if (!lab_info().inputs.empty() && std::string(lab_info().inputs[0]) == "RUN")
				inputs[0].value = 1.0;
		}
		// Adder, comparator and register to ALU
		bool arithmetic() const { return kind >= Kind::Adder && kind <= Kind::Schedule; }
		// One output per bit, after the word
		bool fanned() const { return bit_register() || kind == Kind::Decoder || kind == Kind::BusSplit; }
		// One input per bit
		bool gathers() const { return kind == Kind::Encoder || kind == Kind::BusMerge; }
		// The value of output `i`, from the one the simulation gives the block
		double output_value(int i, double value) const;
		std::vector<std::string> bit_outputs = std::vector<std::string>(4); // Q0 is the least significant bit
		double period = 4.0;						// generator (s); timer: duration (s); smooth: time constant (s)
		double amplitude = 50.0, offset = 50.0;		// generator
		double threshold = 50.0, hysteresis = 0.0;	// compare
		double gain = 1.0;							// integrator
		double kp = 1.0, ki = 0.2, kd = 0.0;		// pid
		double min = 0.0, max = 100.0;				// limits of the integrator and of the pid
		std::string formula = "a * b + c";
		std::string points = "0:0, 100:100";		// Interpolation: x:y pairs
		bool shown = false;							// other blocks: drawn during the talk; always in creation mode
		std::string label;
		uint32_t accent = 0xFFC84AFFu;

		// Number of inputs the kind reads, and their names on the block
		int input_count() const;
		const char* input_name(int i) const;
		bool bit_register() const { return kind == Kind::ShiftRegister || kind == Kind::BinaryCounter; }
		bool sequential() const { return kind == Kind::FlipFlop || kind == Kind::Register || kind == Kind::Ram || kind == Kind::PresetCounter || kind == Kind::StateMachine || lab() || bit_register(); }
		int output_count() const { return lab() ? (int)lab_info().outputs.size() : fanned() ? 1 + (int)bit_outputs.size() : kind == Kind::Comparator ? 3 : kind == Kind::FlipFlop || kind == Kind::Adder || kind == Kind::Alu || kind == Kind::Encoder || kind == Kind::PresetCounter ? 2 : 1; }
		std::string& output_channel(int i) { return i == 0 ? output : fanned() || lab() ? bit_outputs[i - 1] : i == 1 ? output_not : output_third; }
		const std::string& output_channel(int i) const { return const_cast<BlockWidget*>(this)->output_channel(i); }
		std::string output_name(int i) const;
		int clock_input() const { return kind == Kind::PresetCounter ? 0 : bit_register() || kind == Kind::Register ? 1 : kind == Kind::Ram ? 2 : arithmetic() || op == 0 ? -1 : op == 2 ? 2 : 1; }

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A spur gear with involute teeth, which fills its frame (the tip circle). It turns by itself at a speed in turns per
	// minute, or meshes with another gear of the slide: it then turns the other way, at the ratio of their teeth, its
	// teeth between those of the other one. It writes its angle in a channel, which another gear can mesh with
	class GearWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Gear; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<GearWidget>(*this); }

		int teeth = 20;
		double pressure = 20.0;						// pressure angle, degrees
		double dedendum = 1.25;						// depth under the pitch circle, in modules
		double shift = 0.0;							// the pitch diameter is m * (teeth + shift)
		double tip = 0.0;							// the tip diameter is the pitch diameter + m * (2 + tip)
		int spokes = 5;								// lightening windows; 0 = a full disc
		double hub = 0.18;							// radius of the bore, as a part of the tip radius
		double speed = 10.0;						// turns per minute when it is not meshed; negative = the other way
		std::string channel;						// speed read in this channel, in place of `speed`
		std::string mesh;							// output of the gear it meshes with; empty = it turns by itself
		std::string output;							// its angle in degrees is written here
		uint32_t color = 0x9AA4B5FFu;
		uint32_t edge = 0x4A5263FFu;
		uint32_t hole = 0x23262EFFu;				// colour of the windows and of the bore

		// Module of the gear for a tip diameter of `diameter` (the frame)
		double module_for(double diameter) const { return diameter / std::max(teeth + shift + 2.0 + tip, 1e-3); }
		// Radius of the pitch circle for a tip diameter of `diameter`
		double pitch_radius(double diameter) const { return module_for(diameter) * (teeth + shift) * 0.5; }
		// Outline of one turn around (0, 0) for a tip radius of 1, the first tooth on the angle 0; false when the
		// dimensions give no gear. `root`: the root radius
		bool outline(std::vector<float>& xy, float& root) const;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
