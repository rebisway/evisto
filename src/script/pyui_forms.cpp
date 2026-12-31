// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// evisto_ui: columns and the fields of the forms (number, date, long text, choice, table)

#include "script/pyui.h"
#include "script/popups.h"
#include <imgui.h>

namespace pyscript
{
	static int g_message_frame = -2;			// last frame a message box was shown

	bool message_box_open() { return ImGui::GetFrameCount() - g_message_frame <= 1; }

	static std::string g_toast;
	static double g_toast_end = 0.0;

	static float g_interface_size = 0.0f;		// text of the interface, before the scale of the screen

	void draw_toast()
	{
		g_interface_size = ImGui::GetStyle().FontSizeBase;		// asked outside the scripts, whose text follows the zoom
		const double left = g_toast_end - ImGui::GetTime();
		if (g_toast.empty() || left <= 0.0)
			return;
		const ImGuiViewport* view = ImGui::GetMainViewport();
		ImDrawList* dl = ImGui::GetForegroundDrawList();
		ImFont* font = ImGui::GetFont();
		// sized on the view, to be read whatever the zoom of the script
		const float size = view->Size.y / 36.0f, wrap = view->Size.x * 0.6f;
		const float alpha = left < 0.3 ? (float)(left / 0.3) : 1.0f;		// fades out
		const ImVec2 text = font->CalcTextSizeA(size, FLT_MAX, wrap, g_toast.c_str());
		const ImVec2 at(view->Pos.x + (view->Size.x - text.x) * 0.5f, view->Pos.y + view->Size.y - text.y - size * 2.5f);
		dl->AddRectFilled(ImVec2(at.x - size * 0.8f, at.y - size * 0.5f), ImVec2(at.x + text.x + size * 0.8f, at.y + text.y + size * 0.5f),
			IM_COL32(20, 24, 32, (int)(230 * alpha)), size * 0.4f);
		dl->AddText(font, size, at, IM_COL32(255, 255, 255, (int)(255 * alpha)), g_toast.c_str(), nullptr, wrap);
	}
}

#ifdef EVISTO_PYTHON
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace pyscript
{
	#define KEYWORDS(f) (PyCFunction)(void (*)(void))f, METH_VARARGS | METH_KEYWORDS

	// PyBool_Check and PyFloat_Check read data of the delay-loaded library
	static bool is_bool(PyObject* o)
	{
		static PyObject* type = PyObject_Type(PyBool_FromLong(1));
		return PyObject_IsInstance(o, type) == 1;
	}

	static bool is_float(PyObject* o)
	{
		static PyObject* type = PyObject_Type(PyFloat_FromDouble(0.5));
		return PyObject_IsInstance(o, type) == 1;
	}

	// ---- Columns ----

	static int g_columns = 0;					// columns open, 0 = none

	static void push_cell_padding()
	{
		const float size = ImGui::GetFontSize();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(size * 0.3f, size * 0.12f));
	}

	void close_columns()
	{
		if (!g_columns)
			return;
		ImGui::EndTable();
		ImGui::PopStyleVar();
		g_columns = 0;
	}

	// begin_columns(widths): a number of equal columns, or the relative width of each one
	static PyObject* ui_begin_columns(PyObject*, PyObject* args)
	{
		PyObject* widths = nullptr;
		if (!PyArg_ParseTuple(args, "O", &widths))
			return nullptr;
		std::vector<double> w;
		if (PyLong_Check(widths))
			w.assign((size_t)std::clamp(PyLong_AsLong(widths), 1L, 32L), 1.0);
		else if (!read_numbers(widths, w))
			return nullptr;
		if (w.empty() || w.size() > 32)
			return value_error("begin_columns takes 1 to 32 columns");
		if (g_columns)
			return value_error("columns are already open: end_columns() first");
		push_cell_padding();
		// not named after the place: the same call keeps its id at each frame
		if (!ImGui::BeginTable("##columns", (int)w.size(), ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings))
		{
			ImGui::PopStyleVar();
			return value_error("no room for columns");
		}
		for (double v : w)
			ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, (float)std::max(v, 0.01));
		g_columns = (int)w.size();
		ImGui::TableNextColumn();
		return none();
	}

	static PyObject* ui_next_column(PyObject*, PyObject*)
	{
		if (!g_columns)
			return value_error("next_column without begin_columns");
		ImGui::TableNextColumn();
		return none();
	}

	static PyObject* ui_end_columns(PyObject*, PyObject*)
	{
		close_columns();
		return none();
	}

	// A child window anchored to the last item, with no change to the parent flow.
	static bool g_overlay = false;
	static ImVec2 g_after_overlay;
	static ImVec2 g_covered_min, g_covered_max;	// the item under the overlay

	void close_overlay()
	{
		if (!g_overlay)
			return;
		ImGui::EndChild();
		ImGui::PopStyleColor();
		ImGui::PopStyleVar();
		g_overlay = false;
		// the covered item is submitted again: it stays the last one, and the cursor goes back under it by an item,
		// which Dear ImGui requires to extend the window
		const float height = std::max(g_covered_max.y - g_covered_min.y,
			g_after_overlay.y - g_covered_min.y - ImGui::GetStyle().ItemSpacing.y);
		ImGui::SetCursorScreenPos(g_covered_min);
		ImGui::Dummy(ImVec2(g_covered_max.x - g_covered_min.x, height));
	}

	static PyObject* ui_begin_overlay(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "name", "width", "edge", "opened", "pinned", nullptr };
		const char* name;
		double width = 0.27, edge = 2.5;
		int opened = 0, pinned = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|ddpp", (char**)keywords,
			&name, &width, &edge, &opened, &pinned))
			return nullptr;
		if (g_overlay || g_columns || canvas_open() || chart_open())
			return value_error("begin_overlay requires no open overlay, columns, canvas or chart");
		if (!(width > 0.0 && width <= 1.0 && edge > 0.0 && std::isfinite(edge)))
			return value_error("overlay width is a fraction and edge is a positive font multiple");
		const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
		const float w = b.x - a.x, h = b.y - a.y, font = ImGui::GetFontSize();
		if (!(w > 0.0f && h > 0.0f))
			return value_error("begin_overlay follows a visible item");
		const float strip = (float)std::min((double)w, edge * font);
		const float wide = std::max(strip, w * (float)width);
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		const auto inside = [&](float size)
		{
			return mouse.x >= b.x - size && mouse.x < b.x && mouse.y >= a.y && mouse.y < b.y;
		};
		const bool over_parent = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
			ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
		const bool popup = opened && ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
		const bool expanded = pinned || (input_active() && ((over_parent && inside(opened ? wide : strip)) || popup));
		const float size = expanded ? wide : strip;
		g_after_overlay = ImGui::GetCursorScreenPos();
		g_covered_min = a;
		g_covered_max = b;
		ImGui::SetCursorScreenPos(ImVec2(b.x - size, a.y));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, expanded ? ImVec2(font * .55f, font * .45f) : ImVec2(0, 0));
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
		const bool visible = ImGui::BeginChild(name, ImVec2(size, h), ImGuiChildFlags_AlwaysUseWindowPadding,
			expanded ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		g_overlay = true;
		return Py_BuildValue("(NNN)", PyBool_FromLong(visible), PyBool_FromLong(expanded),
			PyBool_FromLong(input_active() && inside(size)));
	}

	static PyObject* ui_end_overlay(PyObject*, PyObject*)
	{
		if (!g_overlay)
			return value_error("end_overlay without begin_overlay");
		close_canvas();
		close_chart();
		close_columns();
		close_overlay();
		return none();
	}

	// ---- Dialogs and messages ----

	static std::string g_answer;				// the field of the input box open

	// A modal box shown while it is called; the index of the button chosen, -1 until then. With `value`, a text field
	static int dialog_content(const char* title, const char* text, const std::vector<std::string>& buttons, bool value, const char* initial)
	{
		const std::string id = std::string(title) + "##message_box";
		if (!ImGui::IsPopupOpen(id.c_str()))
		{
			// not over another dialog, nor where the script takes no input (creation mode, export)
			if (!input_active() || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup))
				return -1;
			ImGui::OpenPopup(id.c_str());
			if (value)
				g_answer = initial;
		}
		// centred at each frame: the size of its text changes with the zoom
		const float size = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(size * 0.8f, size * 0.6f));
		const bool shown = ImGui::BeginPopupModal(id.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
		ImGui::PopStyleVar();
		if (!shown)
			return -1;
		g_message_frame = ImGui::GetFrameCount();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
		ImGui::TextUnformatted(text);
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		bool validated = false;
		if (value)
		{
			if (ImGui::IsWindowAppearing())
				ImGui::SetKeyboardFocusHere();
			ImGui::SetNextItemWidth(size * 22.0f);
			validated = input_string("##answer", g_answer, ImGuiInputTextFlags_EnterReturnsTrue);
			ImGui::Spacing();
		}
		// Enter takes the first button, Escape the last one
		const bool ready = !ImGui::IsWindowAppearing();
		int chosen = -1;
		if (validated)
			chosen = 0;
		if (ready && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
			chosen = 0;
		if (ready && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			chosen = (int)buttons.size() - 1;
		// the row of the buttons is centred under the text
		std::vector<float> widths;
		float row = ImGui::GetStyle().ItemSpacing.x * (float)(buttons.size() - 1);
		for (const std::string& label : buttons)
		{
			widths.push_back(std::max(ImGui::CalcTextSize(label.c_str()).x + size * 1.5f, size * 6.0f));
			row += widths.back();
		}
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (ImGui::GetContentRegionAvail().x - row) * 0.5f));
		for (int i = 0; i < (int)buttons.size(); i++)
		{
			if (i)
				ImGui::SameLine();
			ImGui::PushID(i);
			if (ImGui::Button(buttons[i].c_str(), ImVec2(widths[i], 0.0f)))
				chosen = i;
			ImGui::PopID();
		}
		if (chosen >= 0)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		return chosen;
	}

	// The size of the text of a box: `scale` times the one of the script, or with `fixed` the one of the interface, whatever the zoom
	struct BoxText
	{
		double scale = 1.0;
		int fixed = 0;
	};

	static bool valid(const BoxText& box)
	{
		return (box.scale >= 0.25 && box.scale <= 4.0) || value_error("size goes from 0.25 to 4");
	}

	static int dialog(const char* title, const char* text, const std::vector<std::string>& buttons, const BoxText& box, bool value = false, const char* initial = nullptr)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		const float before = style.FontSizeBase, after = (box.fixed && pyscript::g_interface_size > 0.0f ? pyscript::g_interface_size : before) * (float)box.scale;
		const float f = after / before;
		// what surrounds the text goes with it
		ImGui::PushFont(nullptr, after);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x * f, style.FramePadding.y * f));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x * f, style.ItemSpacing.y * f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, style.FrameRounding * f);
		const int chosen = dialog_content(title, text, buttons, value, initial);
		ImGui::PopStyleVar(3);
		ImGui::PopFont();
		return chosen;
	}

	// message_box(title, text, buttons=("OK",), size=1, fixed=False) -> the button chosen, else None
	static PyObject* ui_message_box(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "title", "text", "buttons", "size", "fixed", nullptr };
		const char* title;
		const char* text;
		PyObject* items = nullptr;
		BoxText box;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|Odp", (char**)keywords, &title, &text, &items, &box.scale, &box.fixed) || !valid(box))
			return nullptr;
		std::vector<std::string> buttons;
		if (items && !read_texts(items, buttons))
			return nullptr;
		if (buttons.empty())
			buttons.push_back("OK");
		const int chosen = dialog(title, text, buttons, box);
		return chosen < 0 ? none() : PyUnicode_FromString(buttons[chosen].c_str());
	}

	// input_box(title, question, value="", buttons=("OK", "Cancel"), size=1, fixed=False) -> (accepted, text), else None
	static PyObject* ui_input_box(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "title", "question", "value", "buttons", "size", "fixed", nullptr };
		const char* title;
		const char* question;
		const char* value = "";
		PyObject* items = nullptr;
		BoxText box;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|sOdp", (char**)keywords, &title, &question, &value, &items, &box.scale, &box.fixed) || !valid(box))
			return nullptr;
		std::vector<std::string> buttons;
		if (items && !read_texts(items, buttons))
			return nullptr;
		if (buttons.empty())
			buttons = { "OK", "Cancel" };
		const int chosen = dialog(title, question, buttons, box, true, value);
		if (chosen < 0)
			return none();
		// the first button accepts, the others give up
		return Py_BuildValue("(Ns)", PyBool_FromLong(chosen == 0), chosen == 0 ? g_answer.c_str() : "");
	}

	// toast(text, seconds=3): a short message which goes away by itself
	static PyObject* ui_toast(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "text", "seconds", nullptr };
		const char* text;
		double seconds = 3.0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|d", (char**)keywords, &text, &seconds))
			return nullptr;
		// the frame of the answer of a box gives no input to the script, but its message counts
		if ((input_active() || message_box_open()) && std::isfinite(seconds))
		{
			g_toast = text;
			g_toast_end = ImGui::GetTime() + seconds;
		}
		return none();
	}

	// tooltip(text): shown while the mouse rests on the preceding item
	static PyObject* ui_tooltip(PyObject*, PyObject* args)
	{
		const char* text;
		if (!PyArg_ParseTuple(args, "s", &text))
			return nullptr;
		if (!input_active() || !ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
			return none();
		const float size = ImGui::GetFontSize();
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(size * 0.5f, size * 0.35f));
		if (ImGui::BeginTooltip())
		{
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 20.0f);
			ImGui::TextUnformatted(text);
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}
		ImGui::PopStyleVar();
		return none();
	}

	// tabs(label, index, names) -> the index of the tab chosen
	static PyObject* ui_tabs(PyObject*, PyObject* args)
	{
		const char* label;
		int index;
		PyObject* items;
		std::vector<std::string> names;
		if (!PyArg_ParseTuple(args, "siO", &label, &index, &items) || !read_texts(items, names))
			return nullptr;
		if (names.empty())
			return value_error("tabs takes at least one name");
		index = std::clamp(index, 0, (int)names.size() - 1);
		if (!ImGui::BeginTabBar(label))
			return PyLong_FromLong(index);
		// the script holds the choice: it is given to the bar when it changes it
		ImGuiStorage* storage = ImGui::GetStateStorage();
		const ImGuiID key = ImGui::GetID("##chosen");
		const bool forced = storage->GetInt(key, -1) != index;
		int chosen = index;
		for (int i = 0; i < (int)names.size(); i++)
		{
			ImGui::PushID(i);
			if (ImGui::BeginTabItem(names[i].c_str(), nullptr, forced && i == index ? ImGuiTabItemFlags_SetSelected : 0))
			{
				if (!forced)
					chosen = i;
				ImGui::EndTabItem();
			}
			ImGui::PopID();
		}
		ImGui::EndTabBar();
		storage->SetInt(key, chosen);
		return PyLong_FromLong(chosen);
	}

	// ---- Fields ----

	// Lets ImGui grow the std::string it edits
	static int resize_string(ImGuiInputTextCallbackData* data)
	{
		if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
		{
			std::string& s = *(std::string*)data->UserData;
			s.resize((size_t)data->BufTextLen);
			data->Buf = s.data();
		}
		return 0;
	}

	bool input_string(const char* label, std::string& text, ImGuiInputTextFlags flags, int lines)
	{
		flags |= ImGuiInputTextFlags_CallbackResize;
		if (lines <= 1)
			return ImGui::InputText(label, text.data(), text.capacity() + 1, flags, resize_string, &text);
		const ImVec2 size(0.0f, ImGui::GetTextLineHeight() * lines + ImGui::GetStyle().FramePadding.y * 2.0f);
		return ImGui::InputTextMultiline(label, text.data(), text.capacity() + 1, size, flags, resize_string, &text);
	}

	// text_area(label, text, lines=4)
	static PyObject* ui_text_area(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "text", "lines", nullptr };
		const char* label = nullptr;
		const char* text = nullptr;
		int lines = 4;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|i", (char**)keywords, &label, &text, &lines))
			return nullptr;
		std::string s = text;
		control_width(label);
		input_string(label, s, 0, std::clamp(lines, 2, 100));
		return PyUnicode_FromString(s.c_str());
	}

	// Field on an int or a float, which keeps its type; null with a Python exception. `step` 0 = no buttons
	static PyObject* number_field(const char* label, PyObject* value, double lo, double hi, double step, const char* format, bool& changed)
	{
		if (PyLong_Check(value))
		{
			static constexpr double limit = 9.0e15;			// whole numbers a double holds
			long long v = PyLong_AsLongLong(value);
			if (PyErr_Occurred())
				return nullptr;
			const long long former = v, by = (long long)std::max(std::round(step), step > 0.0 ? 1.0 : 0.0);
			ImGui::InputScalar(label, ImGuiDataType_S64, &v, by ? &by : nullptr);
			v = std::clamp(v, (long long)std::max(lo, -limit), (long long)std::min(hi, limit));
			changed = v != former;
			return PyLong_FromLongLong(v);
		}
		double v = PyFloat_AsDouble(value);
		if (PyErr_Occurred())
			return nullptr;
		const double former = v;
		ImGui::InputScalar(label, ImGuiDataType_Double, &v, step > 0.0 ? &step : nullptr, nullptr, format);
		v = std::isfinite(v) ? std::clamp(v, lo, hi) : former;
		changed = v != former;
		return PyFloat_FromDouble(v);
	}

	static bool optional_number(PyObject* o, double& out)
	{
		if (o && !is_none(o))
			out = PyFloat_AsDouble(o);
		return !PyErr_Occurred();
	}

	// number(label, value, low=None, high=None, step=None, format="%.2f")
	static PyObject* ui_number(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "value", "low", "high", "step", "format", nullptr };
		const char* label = nullptr;
		const char* format = "%.2f";
		PyObject* value = nullptr;
		PyObject* low = nullptr;
		PyObject* high = nullptr;
		PyObject* step_obj = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|OOOs", (char**)keywords, &label, &value, &low, &high, &step_obj, &format))
			return nullptr;
		if (!is_number_format(format))
			return value_error("format takes one number, for example \"%.1f\"");
		double lo = -DBL_MAX, hi = DBL_MAX, step = PyLong_Check(value) ? 1.0 : 0.0;
		if (!optional_number(low, lo) || !optional_number(high, hi) || !optional_number(step_obj, step))
			return nullptr;
		if (lo > hi)
			return value_error("low is above high");
		control_width(label);
		bool changed;
		return number_field(label, value, lo, hi, step, format, changed);
	}

	// radio(label, index, items, inline=False): every choice shown
	static PyObject* ui_radio(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "index", "items", "inline", nullptr };
		const char* label = nullptr;
		int index = 0, on_one_line = 0;
		PyObject* items = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "siO|p", (char**)keywords, &label, &index, &items, &on_one_line))
			return nullptr;
		std::vector<std::string> names;
		if (!read_texts(items, names))
			return nullptr;
		const char* end = std::strstr(label, "##");
		if (end != label && *label)
		{
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextUnformatted(label, end);
			ImGui::PopTextWrapPos();
		}
		ImGui::PushID(label);
		for (int i = 0; i < (int)names.size(); i++)
		{
			if (i && on_one_line)
				ImGui::SameLine();
			ImGui::PushID(i);
			if (ImGui::RadioButton(names[i].c_str(), i == index))
				index = i;
			ImGui::PopID();
		}
		ImGui::PopID();
		return PyLong_FromLong(index);
	}

	// date(label, value, days=None): "YYYY-MM-DD", empty = no date; a calendar opens under the field
	static PyObject* ui_date(PyObject*, PyObject* args, PyObject* kwargs)
	{
		using namespace std::chrono;
		static const char* keywords[] = { "label", "value", "days", nullptr };
		const char* label = nullptr;
		const char* value = nullptr;
		PyObject* days_obj = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|O", (char**)keywords, &label, &value, &days_obj))
			return nullptr;
		std::vector<std::string> names = { "Mo", "Tu", "We", "Th", "Fr", "Sa", "Su" };
		if (days_obj && !is_none(days_obj))
		{
			names.clear();
			if (!read_texts(days_obj, names))
				return nullptr;
			if (names.size() != 7)
				return value_error("days takes seven names, from Monday");
		}
		int y = 0, m = 0, d = 0;
		std::string result = value;
		const year_month_day today{ floor<days>(system_clock::now()) };
		const bool valid = std::sscanf(value, "%d-%d-%d", &y, &m, &d) == 3 && m > 0 && d > 0 && y > 0 && y < 10000
			&& (year(y) / month((unsigned)m) / day((unsigned)d)).ok();
		control_width(label);
		const ImGuiID id = ImGui::GetID(label);
		if (!ImGui::BeginCombo(label, value, ImGuiComboFlags_HeightLargest))
			return PyUnicode_FromString(value);
		// the month shown, counted from the year 0
		int* shown = ImGui::GetStateStorage()->GetIntRef(id, 0);
		if (ImGui::IsWindowAppearing() || *shown <= 12)
			*shown = valid ? y * 12 + m - 1 : (int)today.year() * 12 + (int)(unsigned)today.month() - 1;
		const float cell = ImGui::GetFontSize() * 1.9f;
		auto turn = [&](const char* text, int by) {
			if (ImGui::Button(text, ImVec2(cell, 0.0f)))
				*shown = std::clamp(*shown + by, 12, 9999 * 12 + 11);
		};
		turn("<<", -12), ImGui::SameLine(), turn("<", -1), ImGui::SameLine();
		char title[32];
		std::snprintf(title, sizeof(title), "%04d-%02d", *shown / 12, *shown % 12 + 1);
		const float width = cell * 3.0f + ImGui::GetStyle().ItemSpacing.x * 2.0f;
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (width - ImGui::CalcTextSize(title).x) * 0.5f));
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(title);
		ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + (cell + ImGui::GetStyle().ItemSpacing.x) * 5.0f);
		turn(">", 1), ImGui::SameLine(), turn(">>", 12);

		const year_month ym = year(*shown / 12) / month((unsigned)(*shown % 12 + 1));
		const int first = (int)weekday(sys_days(ym / 1)).iso_encoding() - 1, count = (int)(unsigned)(ym / last).day();
		ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.5f, 0.5f));
		for (int i = 0; i < 7 + first + count; i++)
		{
			if (i % 7)
				ImGui::SameLine();
			ImGui::PushID(i);
			const int n = i - 7 - first + 1;
			if (i < 7)
			{
				ImGui::BeginDisabled();
				ImGui::Selectable(names[i].c_str(), false, 0, ImVec2(cell, cell * 0.8f));
				ImGui::EndDisabled();
			}
			else if (n < 1)
				ImGui::Dummy(ImVec2(cell, cell * 0.8f));
			else
			{
				const bool chosen = valid && y * 12 + m - 1 == *shown && d == n;
				if (ImGui::Selectable(std::to_string(n).c_str(), chosen, 0, ImVec2(cell, cell * 0.8f)))
				{
					std::snprintf(title, sizeof(title), "%04d-%02d-%02d", *shown / 12, *shown % 12 + 1, n);
					result = title;
				}
				if (ym / day((unsigned)n) == today)
					ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_Text, 0.5f));
			}
			ImGui::PopID();
		}
		ImGui::PopStyleVar();
		ImGui::EndCombo();
		return PyUnicode_FromString(result.c_str());
	}

	// ---- Table ----

	// str(o); empty on failure
	static std::string text_of(PyObject* o)
	{
		PyObject* s = PyObject_Str(o);
		const char* c = s ? PyUnicode_AsUTF8AndSize(s, nullptr) : nullptr;
		std::string out = c ? c : "";
		Py_XDECREF(s);
		PyErr_Clear();
		return out;
	}

	static void right_text(const std::string& s)
	{
		const float room = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(s.c_str()).x;
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(room, 0.0f));
		ImGui::TextUnformatted(s.c_str());
	}

	// One cell; the new value (a new reference) when it was edited. False with a Python exception
	static bool table_cell(PyObject* value, bool edit, const char* format, PyObject*& edited)
	{
		edited = nullptr;
		ImGui::AlignTextToFramePadding();
		if (is_bool(value))
		{
			bool b = PyObject_IsTrue(value) == 1;
			ImGui::BeginDisabled(!edit);
			if (ImGui::Checkbox("##v", &b))
				edited = PyBool_FromLong(b);
			ImGui::EndDisabled();
			return true;
		}
		const bool number = PyLong_Check(value) || is_float(value);
		if (!edit)
		{
			char buf[64];
			if (is_float(value))
				std::snprintf(buf, sizeof(buf), format, PyFloat_AsDouble(value)), right_text(buf);
			else if (number)
				right_text(text_of(value));
			else
				ImGui::TextWrapped("%s", text_of(value).c_str());
			return true;
		}
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (number)
		{
			bool changed = false;
			PyObject* v = number_field("##v", value, -DBL_MAX, DBL_MAX, 0.0, format, changed);
			if (!v)
				return false;
			if (changed)
				edited = v;
			else
				Py_DECREF(v);
			return true;
		}
		std::string s = text_of(value);
		if (input_string("##v", s))
			edited = PyUnicode_FromString(s.c_str());
		return !PyErr_Occurred();
	}

	// table(label, columns, rows, edit=False, new_row=None, widths=None, format="%.2f") -> True when the rows changed
	static PyObject* ui_table(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "columns", "rows", "edit", "new_row", "widths", "format", nullptr };
		const char* label = nullptr;
		const char* format = "%.2f";
		PyObject* columns_obj = nullptr;
		PyObject* rows = nullptr;
		PyObject* edit_obj = nullptr;
		PyObject* new_row = nullptr;
		PyObject* widths_obj = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sOO|OOOs", (char**)keywords, &label, &columns_obj, &rows, &edit_obj, &new_row, &widths_obj, &format))
			return nullptr;
		if (!is_number_format(format))
			return value_error("format takes one number, for example \"%.1f\"");
		std::vector<std::string> columns;
		std::vector<double> widths;
		if (!read_texts(columns_obj, columns) || (widths_obj && !is_none(widths_obj) && !read_numbers(widths_obj, widths)))
			return nullptr;
		const int n = (int)columns.size();
		if (n < 1 || n > 63)
			return value_error("a table takes 1 to 63 columns");
		// edit: every column, or the indexes of the editable ones
		std::vector<char> edit(n, 0);
		if (edit_obj && is_bool(edit_obj))
			edit.assign(n, PyObject_IsTrue(edit_obj) == 1);
		else if (edit_obj && !is_none(edit_obj))
		{
			std::vector<double> which;
			if (!read_numbers(edit_obj, which))
				return nullptr;
			for (double i : which)
				if (i >= 0.0 && i < n)
					edit[(size_t)i] = 1;
		}
		const bool resize = new_row && !is_none(new_row);
		const bool editable = resize || std::find(edit.begin(), edit.end(), 1) != edit.end();
		if (editable && !PyList_Check(rows))
			return value_error("the rows of an editable table are a list of lists");

		push_cell_padding();
		const ImGuiTableFlags flags = ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg;
		bool changed = false, ok = true;
		int removed = -1;
		if (ImGui::BeginTable(label, n + (resize ? 1 : 0), flags))
		{
			for (int c = 0; c < n; c++)
				ImGui::TableSetupColumn(columns[c].c_str(), ImGuiTableColumnFlags_WidthStretch, c < (int)widths.size() ? (float)std::max(widths[c], 0.01) : 1.0f);
			if (resize)
				ImGui::TableSetupColumn("##remove", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
			ImGui::TableHeadersRow();
			const Py_ssize_t count = PySequence_Size(rows);
			ok = count >= 0;
			for (Py_ssize_t r = 0; ok && r < count; r++)
			{
				PyObject* row = PySequence_GetItem(rows, r);
				if (!row)
				{
					ok = false;
					break;
				}
				ImGui::TableNextRow();
				ImGui::PushID((int)r);
				for (int c = 0; ok && c < n; c++)
				{
					ImGui::TableSetColumnIndex(c);
					PyObject* value = PySequence_GetItem(row, c);
					if (!value)
					{
						ok = false;
						break;
					}
					ImGui::PushID(c);
					PyObject* edited = nullptr;
					ok = table_cell(value, edit[c] != 0, format, edited);
					if (edited)
					{
						ok = PySequence_SetItem(row, c, edited) == 0 && ok;
						changed = true;
						Py_DECREF(edited);
					}
					ImGui::PopID();
					Py_DECREF(value);
				}
				if (ok && resize)
				{
					ImGui::TableSetColumnIndex(n);
					if (ImGui::Button("x", ImVec2(-FLT_MIN, 0.0f)))
						removed = (int)r;
				}
				ImGui::PopID();
				Py_DECREF(row);
			}
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
		if (ok && removed >= 0)
			ok = PySequence_DelItem(rows, removed) == 0, changed = true;
		if (ok && resize)
		{
			ImGui::PushID(label);
			if (ImGui::Button("+", ImVec2(ImGui::GetFontSize() * 2.5f, 0.0f)))
			{
				// a copy: each row is edited on its own
				PyObject* copy = PySequence_List(new_row);
				// through its method, so that a list of ui.data notes it
				PyObject* added = copy ? PyObject_CallMethod(rows, "append", "O", copy) : nullptr;
				ok = added != nullptr;
				Py_XDECREF(added);
				Py_XDECREF(copy);
				changed = true;
			}
			ImGui::PopID();
		}
		return ok ? PyBool_FromLong(changed) : nullptr;
	}

	PyMethodDef* form_methods()
	{
		static PyMethodDef methods[] = {
			{ "begin_columns", ui_begin_columns, METH_VARARGS, "begin_columns(widths): a number of columns, or their relative widths" },
			{ "next_column", ui_next_column, METH_NOARGS, "the next items go in the next column" },
			{ "end_columns", ui_end_columns, METH_NOARGS, "closes the columns" },
			{ "begin_overlay", KEYWORDS(ui_begin_overlay), "begin_overlay(name, width=0.27, edge=2.5, opened=False, pinned=False) -> (visible, expanded, hovered): a right panel over the preceding item" },
			{ "end_overlay", ui_end_overlay, METH_NOARGS, "closes the panel and restores the layout cursor" },
			{ "message_box", KEYWORDS(ui_message_box), "message_box(title, text, buttons=(\"OK\",), size=1, fixed=False) -> the button chosen, else None; size: times the text of the script; fixed: times the one of the interface, whatever the zoom" },
			{ "input_box", KEYWORDS(ui_input_box), "input_box(title, question, value=\"\", buttons=(\"OK\", \"Cancel\"), size=1, fixed=False) -> (accepted, text), else None" },
			{ "toast", KEYWORDS(ui_toast), "toast(text, seconds=3): a short message which goes away by itself" },
			{ "tooltip", ui_tooltip, METH_VARARGS, "tooltip(text): shown while the mouse rests on the preceding item" },
			{ "tabs", ui_tabs, METH_VARARGS, "tabs(label, index, names) -> the index of the tab chosen" },
			{ "number", KEYWORDS(ui_number), "number(label, value, low=None, high=None, step=None, format=\"%.2f\") -> the value" },
			{ "date", KEYWORDS(ui_date), "date(label, value, days=None) -> \"YYYY-MM-DD\"" },
			{ "text_area", KEYWORDS(ui_text_area), "text_area(label, text, lines=4) -> the text" },
			{ "radio", KEYWORDS(ui_radio), "radio(label, index, items, inline=False) -> the index chosen" },
			{ "table", KEYWORDS(ui_table), "table(label, columns, rows, edit=False, new_row=None, widths=None, format=\"%.2f\") -> True when changed" },
			{ nullptr, nullptr, 0, nullptr }
		};
		return methods;
	}
}
#endif
