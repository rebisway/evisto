// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What the laboratory blocks look like: their ports, their symbol and the parameters they start with

#pragma once
#include <vector>

namespace model
{
	struct LabInfo
	{
		const char* key;						// language keys BLOCK_<key> and BLOCK_<key>_TIP
		const char* symbol;
		std::vector<const char*> inputs, outputs;
		const char* params;
	};

	// In the order of BlockWidget::Kind, from Circuit
	inline const std::vector<LabInfo>& lab_blocks()
	{
		static const std::vector<LabInfo> blocks = {
			{ "CIRCUIT", "CIRCUIT", { "A", "B", "C", "S" }, { "V1", "V2", "V3", "V4" }, "V1 1 0 A; R1 1 2 1k; C1 2 0 1000u" },
			{ "MOTOR", "M", { "U", "LOAD" }, { "W", "I", "ANG" }, "R=1 L=0.01 k=0.05 J=0.001 f=0.0001" },
			{ "SENSOR", "SENS", { "X" }, { "Y" }, "noise=0 step=0 delay=0 min=-1000 max=1000" },
			{ "GRAFCET", "GRAFCET", { "A", "B", "C", "R" }, { "M", "X0", "X1", "X2", "X3" }, "0>1:A, 1>2+3:B, 2+3>0:C" },
			{ "CAM", "CAM", { "ANG" }, { "H" }, "lift=20 rise=120 dwell=60 fall=120" },
			{ "RACK", "RACK", { "ANG" }, { "X" }, "radius=10 min=-1000 max=1000" },
			{ "BELT", "BELT", { "ANG" }, { "ANG2", "RATIO" }, "d1=40 d2=80" },
			{ "TRISTATE", "3-STATE", { "A", "EN" }, { "Y" }, "" },
			{ "BUS_RESOLVE", "BUS Z", { "A", "B", "C", "D" }, { "Y" }, "" },
			{ "TOTALIZER", "TOTAL", { "X", "R" }, { "SUM", "HOURS", "STARTS" }, "per=3600" },
			{ "MIDI_MONITOR", "MIDI", {}, { "NOTE", "VEL", "GATE" }, "in=keys" },
			{ "MIDI_TRANSPOSE", "TRANSP", { "SEMI" }, { "NOTE", "VEL", "GATE" }, "in=keys out=synth semitones=12" },
			{ "MIDI_FILTER", "FILTER", {}, { "NOTE", "VEL", "GATE" }, "in=keys out=synth low=48 high=72 channel=0" },
			{ "MIDI_SCALE", "SCALE", {}, { "NOTE", "VEL", "GATE" }, "in=keys out=synth scale=major root=0" },
			{ "ARPEGGIATOR", "ARP", { "RUN", "BEAT" }, { "NOTE", "GATE" }, "in=keys out=synth rate=8 division=4 pattern=up octaves=1" },
			{ "DRUM_MACHINE", "DRUMS", { "RUN", "BPM", "BEAT" }, { "STEP" }, "out=drums tempo=120 kick=x...x...x...x... snare=....x.......x... hat=x.x.x.x.x.x.x.x." },
			{ "MIDI_NOTE", "NOTE", { "NOTE", "VEL" }, { "N" }, "out=keys" },
			{ "MIDI_PLAYER", "PLAY", { "RUN", "BEAT" }, { "TIME", "ON" }, "file=assets/song.mid out=synth loop=0 bpm=120" },
			{ "MIDI_RECORDER", "REC", { "REC" }, { "COUNT" }, "in=keys out=synth file=assets/take.mid" },
			{ "MIDI_CLOCK", "CLOCK", { "RUN", "BPM" }, { "BEAT", "BPM" }, "tempo=120 out=clock" },
			{ "MIDI_QUANTIZE", "QUANT", { "BEAT" }, { "NOTE", "VEL", "GATE" }, "in=keys out=synth division=4 tempo=120" },
			{ "MIDI_LEARN", "LEARN", { "R" }, { "VALUE", "CC" }, "in=keys cc=0 min=0 max=100" },
			{ "CRANK", "CRANK", { "ANG" }, { "X", "ROD" }, "radius=20 length=60" },
			{ "SCREW", "SCREW", { "ANG" }, { "X" }, "pitch=5 min=0 max=100" },
			{ "CYLINDER", "CYL", { "CMD" }, { "X", "S0", "S1" }, "stroke=100 speed=50" },
		};
		return blocks;
	}
}
