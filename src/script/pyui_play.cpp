// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Keys, sounds and state of the slide for the scripts

#ifdef EVISTO_PYTHON
#include "script/pyui.h"
#include "common/portable.h"
#include "script/pyscript.h"
#include "devices/connection_manager.h"
#include "devices/media/sound.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>

namespace pyscript
{
	static bool g_active = false;
	static std::function<std::string(const std::string&)> g_files;
	static std::map<int, int> g_claimed;			// key of ImGui -> frame at which a script asked for it last

	void set_active(bool active) { g_active = active; }
	bool input_active() { return g_active; }
	void set_files(std::function<std::string(const std::string&)> path_of) { g_files = std::move(path_of); }

	// Times each action was triggered, and the count each script has already seen
	static std::map<std::string, int> g_actions;
	static std::map<std::pair<const void*, std::string>, int> g_actions_seen;

	void trigger_action(const std::string& name)
	{
		g_actions[name]++;
	}

	// action(name) -> True once after a click on a widget whose link is that action
	static PyObject* ui_action(PyObject*, PyObject* args)
	{
		const char* name;
		if (!PyArg_ParseTuple(args, "s", &name))
			return nullptr;
		const int count = g_actions[name];
		// a script that asks for the first time starts from now: an older click is not for it
		const auto [it, first] = g_actions_seen.try_emplace({ current_script(), name }, count);
		const bool fired = !first && count > it->second;
		it->second = count;
		return PyBool_FromLong(fired);
	}

	bool key_claimed(int key)
	{
		const auto it = g_claimed.find(key);
		return it != g_claimed.end() && ImGui::GetFrameCount() - it->second <= 1;
	}

	// Null with ValueError. Escape, Home, Page Up and Page Down are kept for the talk: a script never traps the speaker.
	static const std::vector<ImGuiKey>* read_key(const char* name)
	{
		static const std::map<std::string, std::vector<ImGuiKey>> named = {
			{ "left", { ImGuiKey_LeftArrow } }, { "right", { ImGuiKey_RightArrow } }, { "up", { ImGuiKey_UpArrow } }, { "down", { ImGuiKey_DownArrow } },
			{ "space", { ImGuiKey_Space } }, { "enter", { ImGuiKey_Enter, ImGuiKey_KeypadEnter } }, { "tab", { ImGuiKey_Tab } },
			{ "backspace", { ImGuiKey_Backspace } }, { "delete", { ImGuiKey_Delete } },
			{ "shift", { ImGuiKey_LeftShift, ImGuiKey_RightShift } }, { "ctrl", { ImGuiKey_LeftCtrl, ImGuiKey_RightCtrl } }, { "alt", { ImGuiKey_LeftAlt, ImGuiKey_RightAlt } },
			{ "+", { ImGuiKey_Equal, ImGuiKey_KeypadAdd } }, { "-", { ImGuiKey_Minus, ImGuiKey_KeypadSubtract } }
		};
		static std::map<std::string, std::vector<ImGuiKey>> keys;
		if (keys.empty())
		{
			keys = named;
			for (int i = 0; i < 26; i++)
				keys[std::string(1, (char)('a' + i))] = { (ImGuiKey)(ImGuiKey_A + i) };
			for (int i = 0; i < 10; i++)
				keys[std::string(1, (char)('0' + i))] = { (ImGuiKey)(ImGuiKey_0 + i), (ImGuiKey)(ImGuiKey_Keypad0 + i) };
		}
		std::string lower = name;
		std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		const auto it = keys.find(lower);
		if (it == keys.end())
			return value_error("unknown key: a letter, a digit, +, -, left, right, up, down, space, enter, tab, backspace, delete, shift, ctrl or alt"), nullptr;
		return &it->second;
	}

	// True when `state` holds for one of the keys with this name. The key is then reserved: it no longer moves the slides
	template <typename F> static PyObject* any_key(const char* name, F&& state)
	{
		const std::vector<ImGuiKey>* keys = read_key(name);
		if (!keys)
			return nullptr;
		bool on = false;
		if (g_active)
			for (ImGuiKey k : *keys)
			{
				g_claimed[k] = ImGui::GetFrameCount();
				on |= state(k);
			}
		return PyBool_FromLong(on);
	}

	// key(name, repeat=False) -> bool
	static PyObject* ui_key(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "name", "repeat", nullptr };
		const char* name;
		int repeat = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|p", (char**)keywords, &name, &repeat))
			return nullptr;
		return any_key(name, [&](ImGuiKey k) { return ImGui::IsKeyPressed(k, repeat != 0); });
	}

	static PyObject* ui_key_down(PyObject*, PyObject* args)
	{
		const char* name;
		if (!PyArg_ParseTuple(args, "s", &name))
			return nullptr;
		return any_key(name, [](ImGuiKey k) { return ImGui::IsKeyDown(k); });
	}

	static PyObject* ui_gamepad(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "name", "device", nullptr };
		const char* name;
		int device = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|i", (char**)keywords, &name, &device))
			return nullptr;
		double value = 0;
		if (!g_active || !ui::ConnectionManager::gamepad_input(device, name, value))
			return none();
		return PyFloat_FromDouble(value);
	}

	static PyObject* ui_active(PyObject*, PyObject*)
	{
		return PyBool_FromLong(g_active);
	}

	static float read_volume(double v)
	{
		return std::isfinite(v) ? (float)std::clamp(v, 0.0, 1.0) : 0.0f;
	}

	// sound(file, volume=1, loop=False)
	static PyObject* ui_sound(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "file", "volume", "loop", nullptr };
		const char* file;
		double volume = 1.0;
		int loop = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|dp", (char**)keywords, &file, &volume, &loop))
			return nullptr;
		const std::string path = g_files ? g_files(file) : file;
		std::error_code ec;
		if (!std::filesystem::is_regular_file(portable::utf8_path(path), ec))
			return value_error((std::string("no sound file ") + file).c_str());
		if (!muted())
			media::sound::play_file(current_script(), path, read_volume(volume), loop != 0);
		return none();
	}

	static bool read_wave(const char* name, media::sound::Wave& wave)
	{
		static const char* names[] = { "sine", "square", "triangle", "noise" };
		for (int i = 0; i < 4; i++)
			if (!std::strcmp(name, names[i]))
				return wave = (media::sound::Wave)i, true;
		return value_error("wave must be sine, square, triangle or noise"), false;
	}

	// beep(frequency=440, duration=0.15, volume=0.3, wave="sine")
	static PyObject* ui_beep(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "frequency", "duration", "volume", "wave", nullptr };
		double frequency = 440.0, duration = 0.15, volume = 0.3;
		const char* name = "sine";
		media::sound::Wave wave;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|ddds", (char**)keywords, &frequency, &duration, &volume, &name) || !read_wave(name, wave))
			return nullptr;
		if (!(frequency >= 20.0 && frequency <= 20000.0) || !(duration > 0.0 && duration <= 10.0))
			return value_error("frequency must be in 20..20000 hertz and duration in 0..10 seconds");
		if (!muted())
			media::sound::play_notes(current_script(), { { frequency, duration } }, wave, read_volume(volume), false);
		return none();
	}

	// "A4", "C#5:0.5", "Bb3:2", "-:1" separated by spaces: a note and its length in beats
	static bool read_notes(const std::string& text, double beat, std::vector<media::sound::Note>& out)
	{
		static const int steps[7] = { 9, 11, 0, 2, 4, 5, 7 };	// semitones of A..G above C
		size_t p = 0;
		while (true)
		{
			p = text.find_first_not_of(" \t\r\n|", p);
			if (p == std::string::npos)
				return !out.empty() || (value_error("no note"), false);
			const size_t end = std::min(text.find_first_of(" \t\r\n|", p), text.size());
			const std::string word = text.substr(p, end - p);
			p = end;
			const size_t colon = word.find(':');
			const std::string name = word.substr(0, colon);
			double beats = 1.0, frequency = 0.0;
			bool ok = colon == std::string::npos || (std::sscanf(word.c_str() + colon + 1, "%lf", &beats) == 1 && beats > 0.0 && beats <= 64.0);
			if (name != "-")
			{
				const int letter = name.empty() ? -1 : std::toupper((unsigned char)name[0]) - 'A';
				size_t i = 1;
				int shift = 0;
				if (name.size() > 1 && (name[1] == '#' || name[1] == 'b'))
					shift = name[1] == '#' ? 1 : -1, i = 2;
				ok = ok && letter >= 0 && letter < 7 && name.size() == i + 1 && name[i] >= '0' && name[i] <= '8';
				if (ok)
					frequency = 440.0 * std::pow(2.0, (steps[letter] + shift + 12 * (name[i] - '0') - 57) / 12.0);
			}
			if (!ok)
				return value_error(("note not understood: " + word).c_str()), false;
			out.push_back({ frequency, beats * beat });
		}
	}

	// tune(notes, tempo=120, volume=0.3, wave="square", loop=False)
	static PyObject* ui_tune(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "notes", "tempo", "volume", "wave", "loop", nullptr };
		const char* notes;
		double tempo = 120.0, volume = 0.3;
		const char* name = "square";
		int loop = 0;
		media::sound::Wave wave;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|ddsp", (char**)keywords, &notes, &tempo, &volume, &name, &loop) || !read_wave(name, wave))
			return nullptr;
		if (!(tempo >= 10.0 && tempo <= 1000.0))
			return value_error("tempo must be in 10..1000 beats per minute");
		std::vector<media::sound::Note> read;
		if (!read_notes(notes, 60.0 / tempo, read))
			return nullptr;
		if (!muted())
			media::sound::play_notes(current_script(), read, wave, read_volume(volume), loop != 0);
		return none();
	}

	static PyObject* ui_stop_sound(PyObject*, PyObject*)
	{
		media::sound::stop(current_script());
		return none();
	}

	static PyObject* ui_sounding(PyObject*, PyObject*)
	{
		return PyBool_FromLong(media::sound::playing(current_script()));
	}

#define KEYWORDS(f) (PyCFunction)(void (*)(void))f, METH_VARARGS | METH_KEYWORDS
	PyMethodDef* play_methods()
	{
		static PyMethodDef methods[] = {
			{ "action", ui_action, METH_VARARGS, "action(name) -> True once after a click on a widget whose link is this action" },
			{ "active", ui_active, METH_NOARGS, "active() -> True while the slide of the script is the one shown" },
			{ "key", KEYWORDS(ui_key), "key(name, repeat=False) -> True when the key is pressed; the key no longer moves the talk" },
			{ "key_down", ui_key_down, METH_VARARGS, "key_down(name) -> True while the key is held" },
			{ "gamepad", KEYWORDS(ui_gamepad), "gamepad(name, device=0) -> input value or None" },
			{ "sound", KEYWORDS(ui_sound), "sound(file, volume=1, loop=False): a sound file of the presentation" },
			{ "beep", KEYWORDS(ui_beep), "beep(frequency=440, duration=0.15, volume=0.3, wave=\"sine\")" },
			{ "tune", KEYWORDS(ui_tune), "tune(notes, tempo=120, volume=0.3, wave=\"square\", loop=False): \"C4 E4:0.5 -:1 G4:2\"" },
			{ "stop_sound", ui_stop_sound, METH_NOARGS, "stops the sounds of the script" },
			{ "sounding", ui_sounding, METH_NOARGS, "sounding() -> True while a sound of the script plays" },
			{ nullptr, nullptr, 0, nullptr }
		};
		return methods;
	}
}
#endif
