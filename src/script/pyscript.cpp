// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/i18n.h"
#include "script/pyscript.h"
#include "script/pyhost.h"
#include "script/pyui.h"
#include "script/register_scan.h"
#include "imgui.h"
#include "implot.h"
#include "implot_internal.h"
#include "common/logger.h"
#include "model/widgets/script.h"
#include "gpu/meshes.h"
#include "script/pyui_gpu.h"
#include "script/pyui_physics.h"
#include "script/pyui_saves.h"
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <map>
#include <vector>

namespace pyscript
{
#ifndef EVISTO_PYTHON
	bool draw(const void*, const std::string&, const std::string&, std::string& error)
	{
		error = "Built without Python";
		return false;
	}

	int error_line(const void*, std::string&) { return 0; }
	const RegisteredChannels& registered_channels(const void*, const std::string&) { static const RegisteredChannels empty; return empty; }
	void forget(const void*) {}
	void set_properties(const void*, const std::string&) {}
	void forget_all() {}
	void trigger_action(const std::string&) {}
	void clear() {}
	void set_data(const std::string&) {}
	void set_shared(const std::string&) {}
	bool set_values(const std::string&, bool) { return false; }
	bool data_changed(std::string&, bool) { return false; }
	bool take_move(Move&) { return false; }
	bool values(std::string&, std::string&) { return false; }
	bool changes(std::string&, std::string&, bool&) { return false; }
	void resync() {}
	void set_active(bool) {}
	void begin_mouse_frame(GLFWwindow*) {}
	void lock_captured_keys() {}
	void end_mouse_frame() {}
	bool mouse_captured() { return false; }
	void set_muted(bool) {}
	void set_repeatable(bool) {}
	void set_files(std::function<std::string(const std::string&)>) {}
	bool key_claimed(int) { return false; }

	bool analyze(const std::string&, std::vector<Finding>& findings, std::string& error)
	{
		findings.clear();
		error = "Built without Python";
		return false;
	}

	std::vector<std::pair<std::string, std::string>> api() { return {}; }
	double draw_time(const void*) { return -1.0; }
	void set_packages(const std::string&) {}
	void clear_steps(const void*) {}
	bool record_call(const void*, void*, void*) { return false; }
	void set_paused(const void*, bool) {}
	bool paused(const void*) { return false; }
	void hold_time(double) {}
	void record(const void*, int) {}
	bool recording(const void*) { return false; }
	const std::vector<Step>* steps(const void*) { return nullptr; }
#else
	// ---- The module evisto_ui: ImGui seen from Python ----

	static double g_start = -1.0;				// time() counts from the first script drawn
	static double g_held = 0.0;					// seconds the scripts are behind the frames, see hold_time()
	static double script_clock() { return ImGui::GetTime() - g_held; }

	void control_width(const char* label)
	{
		const bool hidden = label[0] == '#' && label[1] == '#';
		const float avail = ImGui::GetContentRegionAvail().x;
		const char* end = std::strstr(label, "##");
		const float text = hidden ? 0.0f : ImGui::CalcTextSize(label, end).x + ImGui::GetStyle().ItemInnerSpacing.x;
		ImGui::SetNextItemWidth(std::max(avail - text, avail * 0.4f));
	}

	// text(text, color=None)
	static PyObject* ui_text(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "text", "color", nullptr };
		const char* s = nullptr;
		const char* color = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|z", (char**)keywords, &s, &color))
			return nullptr;
		unsigned r = 0, g = 0, b = 0;
		const bool colored = color && std::sscanf(color, "#%02x%02x%02x", &r, &g, &b) == 3;
		if (colored)
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(r, g, b, 255));
		ImGui::TextWrapped("%s", s);
		if (colored)
			ImGui::PopStyleColor();
		return none();
	}

	static PyObject* ui_button(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		if (!PyArg_ParseTuple(args, "s", &label))
			return nullptr;
		return PyBool_FromLong(ImGui::Button(label));
	}

	// slider(label, value, low, high): an int value gives an integer slider
	static PyObject* ui_slider(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		PyObject* value = nullptr;
		double lo = 0.0, hi = 1.0;
		if (!PyArg_ParseTuple(args, "sOdd", &label, &value, &lo, &hi))
			return nullptr;
		control_width(label);
		if (PyLong_Check(value))
		{
			int v = (int)PyLong_AsLong(value);
			ImGui::SliderInt(label, &v, (int)lo, (int)hi);
			return PyLong_FromLong(v);
		}
		const double v0 = PyFloat_AsDouble(value);
		if (PyErr_Occurred())
			return nullptr;
		double v = v0;
		ImGui::SliderScalar(label, ImGuiDataType_Double, &v, &lo, &hi, "%.3g");
		return PyFloat_FromDouble(v);
	}

	// checkbox(label, value) -> the value
	static PyObject* ui_checkbox(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		int v = 0;
		if (!PyArg_ParseTuple(args, "sp", &label, &v))
			return nullptr;
		bool b = v != 0;
		ImGui::Checkbox(label, &b);
		return PyBool_FromLong(b);
	}

	// combo(label, index, items)
	static PyObject* ui_combo(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		int index = 0;
		PyObject* items = nullptr;
		if (!PyArg_ParseTuple(args, "siO", &label, &index, &items))
			return nullptr;
		std::vector<std::string> names;
		if (!read_texts(items, names))
			return nullptr;
		control_width(label);
		const char* preview = index >= 0 && index < (int)names.size() ? names[index].c_str() : "";
		if (ImGui::BeginCombo(label, preview))
		{
			for (int i = 0; i < (int)names.size(); i++)
				if (ImGui::Selectable(names[i].c_str(), i == index))
					index = i;
			ImGui::EndCombo();
		}
		return PyLong_FromLong(index);
	}

	// input(label, text)
	static PyObject* ui_input(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		const char* text = nullptr;
		if (!PyArg_ParseTuple(args, "ss", &label, &text))
			return nullptr;
		std::string s = text;
		control_width(label);
		input_string(label, s);
		return PyUnicode_FromString(s.c_str());
	}

	// progress(fraction, text=None)
	static PyObject* ui_progress(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "fraction", "text", nullptr };
		double f = 0.0;
		const char* text = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "d|z", (char**)keywords, &f, &text))
			return nullptr;
		ImGui::ProgressBar((float)f, ImVec2(-FLT_MIN, 0.0f), text);
		return none();
	}

	bool read_texts(PyObject* seq, std::vector<std::string>& out)
	{
		PyObject* it = PyObject_GetIter(seq);
		if (!it)
			return false;
		while (PyObject* item = PyIter_Next(it))
		{
			PyObject* s = PyObject_Str(item);
			const char* c = s ? PyUnicode_AsUTF8AndSize(s, nullptr) : nullptr;
			out.push_back(c ? c : "");
			Py_XDECREF(s);
			Py_DECREF(item);
		}
		Py_DECREF(it);
		return !PyErr_Occurred();
	}

	// plot(ys, xs=None, color="#RRGGBB", height=fraction of the width): a curve with its axes, on the width of the widget
	static PyObject* ui_plot(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "ys", "xs", "color", "height", nullptr };
		PyObject* ys_obj = nullptr;
		PyObject* xs_obj = nullptr;
		const char* color = nullptr;
		double height = 0.5;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|Ozd", (char**)keywords, &ys_obj, &xs_obj, &color, &height))
			return nullptr;
		std::vector<double> ys, xs;
		if (!read_numbers(ys_obj, ys) || (xs_obj && !is_none(xs_obj) && !read_numbers(xs_obj, xs)))
			return nullptr;
		if (xs.size() != ys.size())
		{
			xs.resize(ys.size());
			for (size_t i = 0; i < xs.size(); i++)
				xs[i] = (double)i;
		}
		unsigned r = 0x5A, g = 0xA0, b = 0xFF;
		if (color)
			std::sscanf(color, "#%02x%02x%02x", &r, &g, &b);

		const float w = ImGui::GetContentRegionAvail().x, h = std::max(w * (float)height, ImGui::GetFontSize() * 2.0f);
		const ImVec2 a = ImGui::GetCursorScreenPos(), z(a.x + w, a.y + h);
		ImGui::Dummy(ImVec2(w, h));
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImU32 text = ImGui::GetColorU32(ImGuiCol_Text), grid = ImGui::GetColorU32(ImGuiCol_Text, 0.25f);
		dl->AddRectFilled(a, z, ImGui::GetColorU32(ImGuiCol_FrameBg), ImGui::GetStyle().FrameRounding);
		if (ys.size() < 2)
			return none();
		double x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
		for (size_t i = 0; i < ys.size(); i++)
			x0 = std::min(x0, xs[i]), x1 = std::max(x1, xs[i]), y0 = std::min(y0, ys[i]), y1 = std::max(y1, ys[i]);
		if (x1 - x0 < 1e-12) x1 = x0 + 1.0;
		if (y1 - y0 < 1e-12) y0 -= 0.5, y1 += 0.5;
		const float pad = ImGui::GetFontSize() * 0.6f;
		const ImVec2 lo(a.x + pad, a.y + pad), hi(z.x - pad, z.y - pad);
		auto at = [&](double x, double y) {
			return ImVec2(lo.x + (float)((x - x0) / (x1 - x0)) * (hi.x - lo.x), hi.y - (float)((y - y0) / (y1 - y0)) * (hi.y - lo.y));
		};
		// the axis y = 0 when it is in the range, and the bounds of the values
		if (y0 < 0.0 && y1 > 0.0)
			dl->AddLine(at(x0, 0.0), at(x1, 0.0), grid, 1.0f);
		char label[32];
		const float small = ImGui::GetFontSize() * 0.7f;
		std::snprintf(label, sizeof(label), "%.3g", y1);
		dl->AddText(nullptr, small, ImVec2(lo.x, a.y + 2.0f), grid, label);
		std::snprintf(label, sizeof(label), "%.3g", y0);
		dl->AddText(nullptr, small, ImVec2(lo.x, z.y - small - 2.0f), grid, label);
		std::vector<ImVec2> pts(ys.size());
		for (size_t i = 0; i < ys.size(); i++)
			pts[i] = at(xs[i], ys[i]);
		dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(r, g, b, 255), ImDrawFlags_None, std::max(ImGui::GetFontSize() * 0.12f, 1.5f));
		(void)text;
		return none();
	}

	// ---- Charts (ImPlot): begin_chart(), series, end_chart() ----

	static bool g_chart = false;				// a chart is open: series go into it
	static ImPlotStyle g_chart_style;			// the style before the chart, scaled to the font of the script meanwhile

	bool parse_color(const char* text, ImVec4& out)
	{
		unsigned r = 0, g = 0, b = 0, a = 255;
		if (!text || std::sscanf(text, "#%02x%02x%02x", &r, &g, &b) != 3)
			return false;
		if (std::strlen(text) >= 9)
			std::sscanf(text + 7, "%02x", &a);
		out = ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
		return true;
	}

	// The sizes of ImPlot are in pixels: they follow the font of the script, which follows the zoom
	static float chart_scale()
	{
		return ImGui::GetFontSize() / 16.0f;
	}

	// Gives ImPlot the scale of the slide: its sizes are in pixels. The former style is put back after the chart
	static void begin_chart_style()
	{
		if (!ImPlot::GetCurrentContext())
			ImPlot::CreateContext();
		g_chart_style = ImPlot::GetStyle();
		ImPlotStyle& s = ImPlot::GetStyle();
		const float k = chart_scale();
		for (ImVec2* v : { &s.PlotPadding, &s.LabelPadding, &s.LegendPadding, &s.LegendInnerPadding, &s.LegendSpacing,
				&s.MajorTickLen, &s.MinorTickLen, &s.MajorTickSize, &s.MinorTickSize, &s.MajorGridSize, &s.MinorGridSize, &s.PlotMinSize })
			v->x *= k, v->y *= k;
		s.PlotBorderSize *= k;
	}

	bool chart_open() { return g_chart; }

	void close_chart()
	{
		if (!g_chart)
			return;
		ImPlot::EndPlot();
		ImPlot::GetStyle() = g_chart_style;
		g_chart = false;
	}

	// (low, high) of a range argument; false for None
	bool read_range(PyObject* o, double& lo, double& hi)
	{
		if (!o || is_none(o))
			return false;
		if (!PyArg_ParseTuple(o, "dd", &lo, &hi))
		{
			PyErr_Clear();
			return false;
		}
		return true;
	}

	// The flags and the size of a chart on the width of the widget; NoInputs: the wheel and the drag stay to the camera
	static bool open_plot(const char* title, double height, ImPlotFlags flags)
	{
		const float w = ImGui::GetContentRegionAvail().x, h = std::max(w * (float)height, ImGui::GetFontSize() * 4.0f);
		flags |= ImPlotFlags_NoInputs | ImPlotFlags_NoMenus | ImPlotFlags_NoBoxSelect | ImPlotFlags_NoMouseText;
		if (!title || !*title)
			flags |= ImPlotFlags_NoTitle;
		begin_chart_style();
		const std::string id = title && *title ? std::string(title) : "##chart";
		if (!ImPlot::BeginPlot(id.c_str(), ImVec2(w, h), flags))
		{
			ImPlot::GetStyle() = g_chart_style;
			return false;
		}
		g_chart = true;
		return true;
	}

	// begin_chart(title=None, height=0.5, x_label=None, y_label=None, legend=True, equal=False, x_range=None, y_range=None)
	static PyObject* ui_begin_chart(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "title", "height", "x_label", "y_label", "legend", "equal", "x_range", "y_range", nullptr };
		const char* title = nullptr;
		const char* x_label = nullptr;
		const char* y_label = nullptr;
		double height = 0.5;
		int legend = 1, equal = 0;
		PyObject* x_range = nullptr;
		PyObject* y_range = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|zdzzppOO", (char**)keywords, &title, &height, &x_label, &y_label,
				&legend, &equal, &x_range, &y_range))
			return nullptr;
		close_chart();									// a chart left open by the script
		ImPlotFlags flags = (legend ? 0 : ImPlotFlags_NoLegend) | (equal ? ImPlotFlags_Equal : 0);
		if (!open_plot(title, height, flags))
			return PyBool_FromLong(0);
		double x0, x1, y0, y1;
		const bool fixed_x = read_range(x_range, x0, x1), fixed_y = read_range(y_range, y0, y1);
		ImPlot::SetupAxes(x_label, y_label, fixed_x ? 0 : ImPlotAxisFlags_AutoFit, fixed_y ? 0 : ImPlotAxisFlags_AutoFit);
		if (fixed_x)
			ImPlot::SetupAxisLimits(ImAxis_X1, x0, x1, ImPlotCond_Always);
		if (fixed_y)
			ImPlot::SetupAxisLimits(ImAxis_Y1, y0, y1, ImPlotCond_Always);
		ImPlot::SetupLegend(ImPlotLocation_NorthEast);
		return PyBool_FromLong(1);
	}

	static PyObject* ui_end_chart(PyObject*, PyObject*)
	{
		close_chart();
		return none();
	}

	// The values of a series and their positions; positions 0, 1, 2... when there are none or not as many
	static bool read_series(PyObject* ys_obj, PyObject* xs_obj, std::vector<double>& ys, std::vector<double>& xs)
	{
		if (!read_numbers(ys_obj, ys) || (xs_obj && !is_none(xs_obj) && !read_numbers(xs_obj, xs)))
			return false;
		if (xs.size() != ys.size())
		{
			xs.resize(ys.size());
			for (size_t i = 0; i < xs.size(); i++)
				xs[i] = (double)i;
		}
		return true;
	}

	// line(label, ys, xs=None, color=None, width=2, markers=False)
	static PyObject* ui_line(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "ys", "xs", "color", "width", "markers", nullptr };
		const char* label = nullptr;
		PyObject* ys_obj = nullptr;
		PyObject* xs_obj = nullptr;
		const char* color = nullptr;
		double width = 2.0;
		int markers = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|Ozdp", (char**)keywords, &label, &ys_obj, &xs_obj, &color, &width, &markers))
			return nullptr;
		std::vector<double> ys, xs;
		if (!read_series(ys_obj, xs_obj, ys, xs))
			return nullptr;
		if (!g_chart)
			return none();
		ImPlotSpec spec;
		parse_color(color, spec.LineColor);
		spec.LineWeight = (float)width * chart_scale();
		if (markers)
			spec.Marker = ImPlotMarker_Circle, spec.MarkerSize = 3.0f * chart_scale();
		ImPlot::PlotLine(label, xs.data(), ys.data(), (int)ys.size(), spec);
		return none();
	}

	// scatter(label, ys, xs=None, color=None, size=4)
	static PyObject* ui_scatter(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "ys", "xs", "color", "size", nullptr };
		const char* label = nullptr;
		PyObject* ys_obj = nullptr;
		PyObject* xs_obj = nullptr;
		const char* color = nullptr;
		double size = 4.0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|Ozd", (char**)keywords, &label, &ys_obj, &xs_obj, &color, &size))
			return nullptr;
		std::vector<double> ys, xs;
		if (!read_series(ys_obj, xs_obj, ys, xs))
			return nullptr;
		if (!g_chart)
			return none();
		ImPlotSpec spec;
		spec.Marker = ImPlotMarker_Circle;
		spec.MarkerSize = (float)size * chart_scale();
		if (parse_color(color, spec.LineColor))
			spec.MarkerFillColor = spec.LineColor;
		ImPlot::PlotScatter(label, xs.data(), ys.data(), (int)ys.size(), spec);
		return none();
	}

	// bars(label, values, positions=None, color=None, width=0.67, horizontal=False)
	static PyObject* ui_bars(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "values", "positions", "color", "width", "horizontal", nullptr };
		const char* label = nullptr;
		PyObject* ys_obj = nullptr;
		PyObject* xs_obj = nullptr;
		const char* color = nullptr;
		double width = 0.67;
		int horizontal = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|Ozdp", (char**)keywords, &label, &ys_obj, &xs_obj, &color, &width, &horizontal))
			return nullptr;
		std::vector<double> ys, xs;
		if (!read_series(ys_obj, xs_obj, ys, xs))
			return nullptr;
		if (!g_chart)
			return none();
		ImPlotSpec spec;
		if (parse_color(color, spec.FillColor))
			spec.LineColor = spec.FillColor;
		if (horizontal)
			spec.Flags = ImPlotBarsFlags_Horizontal;
		ImPlot::PlotBars(label, xs.data(), ys.data(), (int)ys.size(), width, spec);
		return none();
	}

	// shade(label, ys, xs=None, color=None, base=0, alpha=0.35): the area between the curve and the line y = base
	static PyObject* ui_shade(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "ys", "xs", "color", "base", "alpha", nullptr };
		const char* label = nullptr;
		PyObject* ys_obj = nullptr;
		PyObject* xs_obj = nullptr;
		const char* color = nullptr;
		double base = 0.0, alpha = 0.35;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|Ozdd", (char**)keywords, &label, &ys_obj, &xs_obj, &color, &base, &alpha))
			return nullptr;
		std::vector<double> ys, xs;
		if (!read_series(ys_obj, xs_obj, ys, xs))
			return nullptr;
		if (!g_chart)
			return none();
		ImPlotSpec spec;
		parse_color(color, spec.FillColor);
		spec.FillAlpha = (float)alpha;
		ImPlot::PlotShaded(label, xs.data(), ys.data(), (int)ys.size(), base, spec);
		return none();
	}

	// A printf format given by a script reads one double and nothing else: at most one %f, %e or %g, of a small width
	bool is_number_format(const char* f)
	{
		int numbers = 0;
		for (; *f; f++)
		{
			if (*f != '%')
				continue;
			if (*++f == '%')
				continue;
			while (*f && std::strchr("-+ #0", *f))
				f++;
			int digits = 0;
			for (; *f >= '0' && *f <= '9'; f++)
				digits++;
			if (digits > 2)
				return false;
			if (*f == '.')
				for (f++, digits = 0; *f >= '0' && *f <= '9'; f++)
					digits++;
			if (digits > 2 || !*f || !std::strchr("fFeEgG", *f) || ++numbers > 1)
				return false;
		}
		return true;
	}

	// pie(labels, values, title=None, height=0.5, format="%.0f"): a chart of its own
	static PyObject* ui_pie(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "labels", "values", "title", "height", "format", nullptr };
		PyObject* labels_obj = nullptr;
		PyObject* values_obj = nullptr;
		const char* title = nullptr;
		const char* format = "%.0f";
		double height = 0.5;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "OO|zds", (char**)keywords, &labels_obj, &values_obj, &title, &height, &format))
			return nullptr;
		if (!is_number_format(format))
			return value_error("format takes one number, for example \"%.1f\" or \"%.0f %%\"");
		std::vector<double> values;
		if (!read_numbers(values_obj, values))
			return nullptr;
		std::vector<std::string> names;
		if (!read_texts(labels_obj, names))
			return nullptr;
		names.resize(values.size());
		std::vector<const char*> ids;
		for (const std::string& n : names)
			ids.push_back(n.c_str());
		close_chart();
		// a round pie: the axes span the shape of the plot area of the previous frame (ImPlot keeps it)
		const ImPlotPlot* previous = ImPlot::GetCurrentContext() ? ImPlot::GetPlot(title && *title ? title : "##chart") : nullptr;
		double aspect = 1.5;
		if (previous && previous->PlotRect.GetHeight() > 1.0f)
			aspect = previous->PlotRect.GetWidth() / previous->PlotRect.GetHeight();
		if (!open_plot(title, height, 0))
			return none();
		ImPlot::SetupAxes(nullptr, nullptr, ImPlotAxisFlags_NoDecorations, ImPlotAxisFlags_NoDecorations);
		const double half_x = 0.5 * std::max(aspect, 1.0), half_y = 0.5 * std::max(1.0 / aspect, 1.0);
		ImPlot::SetupAxesLimits(0.5 - half_x, 0.5 + half_x, 0.5 - half_y, 0.5 + half_y, ImPlotCond_Always);
		ImPlot::SetupLegend(ImPlotLocation_East, ImPlotLegendFlags_Outside);
		double total = 0.0;
		for (double v : values)
			total += std::max(v, 0.0);
		if (total > 0.0)									// an empty pie draws nothing
			ImPlot::PlotPieChart(ids.data(), values.data(), (int)values.size(), 0.5, 0.5, 0.42, format);
		close_chart();
		return none();
	}

	static PyObject* ui_same_line(PyObject*, PyObject*)
	{
		ImGui::SameLine();
		return none();
	}

	static PyObject* ui_copy(PyObject*, PyObject* args)
	{
		const char* s = nullptr;
		if (!PyArg_ParseTuple(args, "s", &s))
			return nullptr;
		ImGui::SetClipboardText(s);
		return none();
	}

	static PyObject* ui_separator(PyObject*, PyObject*)
	{
		ImGui::Separator();
		return none();
	}

	static PyObject* ui_spacing(PyObject*, PyObject*)
	{
		ImGui::Spacing();
		return none();
	}

	static double script_time();
	static double script_step();

	static PyObject* ui_time(PyObject*, PyObject*)
	{
		return PyFloat_FromDouble(script_time());
	}

	static PyObject* ui_dt(PyObject*, PyObject*)
	{
		return PyFloat_FromDouble(script_step());
	}

	// ---- Moves of the view ----

	static Move g_move;

	static PrintRequest g_print;
	static bool g_muted = false;		// see set_muted: a muted script asks for nothing

	static PyObject* ui_print_slide(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "slide", nullptr };
		PyObject* slide = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|O", (char**)keywords, &slide))
			return nullptr;
		const int number = slide && !is_none(slide) ? (int)PyLong_AsLong(slide) : -1;
		if (PyErr_Occurred())
			return nullptr;
		if (!g_muted)
			g_print = { g_print.setup, true, number, 0 };
		return none();
	}

	static PyObject* ui_print_widget(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "element", "slide", nullptr };
		int element = 0;
		PyObject* slide = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "i|O", (char**)keywords, &element, &slide))
			return nullptr;
		const int number = slide && !is_none(slide) ? (int)PyLong_AsLong(slide) : -1;
		if (PyErr_Occurred())
			return nullptr;
		if (element < 1 || number == 0)
			return value_error("print_widget: an element and a slide are numbered from 1");
		if (!g_muted)
			g_print = { g_print.setup, true, number, element };
		return none();
	}

	static PyObject* ui_print_setup(PyObject*, PyObject*)
	{
		if (!g_muted)
			g_print.setup = true;
		return none();
	}

	bool take_print(PrintRequest& request)
	{
		request = g_print;
		g_print = {};
		return request.print || request.setup;
	}

	// goto(slide, element=None): a number from 1, or the title of the slide
	static PyObject* ui_goto(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "slide", "element", nullptr };
		PyObject* slide = nullptr;
		PyObject* element = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|O", (char**)keywords, &slide, &element))
			return nullptr;
		Move move;
		move.kind = Move::Slide;
		if (PyUnicode_Check(slide))
		{
			const char* title = PyUnicode_AsUTF8AndSize(slide, nullptr);
			if (!title)
				return nullptr;
			move.title = title;
		}
		else
			move.slide = (int)PyLong_AsLong(slide);
		if (element && !is_none(element))
			move.element = (int)PyLong_AsLong(element);
		if (PyErr_Occurred())
			return nullptr;
		g_move = move;
		return none();
	}

	static PyObject* ui_next(PyObject*, PyObject*)
	{
		g_move = { Move::Next };
		return none();
	}

	static PyObject* ui_previous(PyObject*, PyObject*)
	{
		g_move = { Move::Previous };
		return none();
	}

	static PyObject* ui_overview(PyObject*, PyObject*)
	{
		g_move = { Move::Overview };
		return none();
	}

	// quit(always=False)
	static PyObject* ui_quit(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "always", nullptr };
		int always = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|p", (char**)keywords, &always))
			return nullptr;
		g_move = { Move::Quit };
		g_move.always = always != 0;
		return none();
	}

	static std::string g_name;					// of the script being run, for print()

	// print(*values) of the scripts: to the log
	static PyObject* ui_log(PyObject*, PyObject* args)
	{
		std::string line;
		const Py_ssize_t n = PyTuple_Size(args);
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* s = PyObject_Str(PyTuple_GetItem(args, i));
			const char* c = s ? PyUnicode_AsUTF8AndSize(s, nullptr) : nullptr;
			if (!c)
			{
				Py_XDECREF(s);
				return nullptr;
			}
			line += (i ? " " : "") + std::string(c);
			Py_DECREF(s);
		}
		Logger::log("[" + g_name + "] " + line);
		return none();
	}

	static PyObject* ui_register(PyObject*, PyObject* args, PyObject* kwargs);
	static PyObject* ui_property(PyObject*, PyObject* args, PyObject* kwargs);

	static PyMethodDef g_methods[] = {
		{ "register", (PyCFunction)(void (*)(void))ui_register, METH_VARARGS | METH_KEYWORDS, "register(name, direction='inout', kind=None, label=None, low=None, high=None): declares a channel port" },
		{ "property", (PyCFunction)(void (*)(void))ui_property, METH_VARARGS | METH_KEYWORDS, "property(name, default='', kind=None, options=None) -> the value set in the panel" },
		{ "text", (PyCFunction)(void (*)(void))ui_text, METH_VARARGS | METH_KEYWORDS, "text(s, color=None): a paragraph; color as \"#RRGGBB\"" },
		{ "button", ui_button, METH_VARARGS, "button(label) -> True when clicked" },
		{ "slider", ui_slider, METH_VARARGS, "slider(label, value, low, high) -> the value" },
		{ "checkbox", ui_checkbox, METH_VARARGS, "checkbox(label, value) -> the value" },
		{ "combo", ui_combo, METH_VARARGS, "combo(label, index, items) -> the index chosen" },
		{ "input", ui_input, METH_VARARGS, "input(label, text) -> the text" },
		{ "progress", (PyCFunction)(void (*)(void))ui_progress, METH_VARARGS | METH_KEYWORDS, "progress(fraction, text=None)" },
		{ "plot", (PyCFunction)(void (*)(void))ui_plot, METH_VARARGS | METH_KEYWORDS, "plot(ys, xs=None, color=None, height=0.5)" },
		{ "begin_chart", (PyCFunction)(void (*)(void))ui_begin_chart, METH_VARARGS | METH_KEYWORDS,
			"begin_chart(title=None, height=0.5, x_label=None, y_label=None, legend=True, equal=False, x_range=None, y_range=None)" },
		{ "end_chart", ui_end_chart, METH_NOARGS, "closes the chart opened by begin_chart" },
		{ "line", (PyCFunction)(void (*)(void))ui_line, METH_VARARGS | METH_KEYWORDS, "line(label, ys, xs=None, color=None, width=2, markers=False)" },
		{ "scatter", (PyCFunction)(void (*)(void))ui_scatter, METH_VARARGS | METH_KEYWORDS, "scatter(label, ys, xs=None, color=None, size=4)" },
		{ "bars", (PyCFunction)(void (*)(void))ui_bars, METH_VARARGS | METH_KEYWORDS, "bars(label, values, positions=None, color=None, width=0.67, horizontal=False)" },
		{ "shade", (PyCFunction)(void (*)(void))ui_shade, METH_VARARGS | METH_KEYWORDS, "shade(label, ys, xs=None, color=None, base=0, alpha=0.35)" },
		{ "pie", (PyCFunction)(void (*)(void))ui_pie, METH_VARARGS | METH_KEYWORDS, "pie(labels, values, title=None, height=0.5, format=\"%.0f\")" },
		{ "same_line", ui_same_line, METH_NOARGS, "the next item on the same line" },
		{ "copy", ui_copy, METH_VARARGS, "puts a text in the clipboard" },
		{ "separator", ui_separator, METH_NOARGS, "a horizontal line" },
		{ "spacing", ui_spacing, METH_NOARGS, "some vertical space" },
		{ "time", ui_time, METH_NOARGS, "seconds of animation of the script (frozen while it is paused)" },
		{ "dt", ui_dt, METH_NOARGS, "seconds since the previous frame of the script, 0.1 at most; 0 while it is paused" },
		{ "goto", (PyCFunction)(void (*)(void))ui_goto, METH_VARARGS | METH_KEYWORDS, "goto(slide, element=None): a number from 1, or a title" },
		{ "next", ui_next, METH_NOARGS, "the next step of the talk" },
		{ "previous", ui_previous, METH_NOARGS, "the previous step of the talk" },
		{ "overview", ui_overview, METH_NOARGS, "the whole view" },
		{ "quit", (PyCFunction)(void (*)(void))ui_quit, METH_VARARGS | METH_KEYWORDS, "quit(always=False): closes Evisto when the talk began on opening, else ends the talk; always: closes Evisto in both cases" },
		{ "log", ui_log, METH_VARARGS, "log(*values): a line in the log of the application" },
		{ "print_slide", (PyCFunction)(void (*)(void))ui_print_slide, METH_VARARGS | METH_KEYWORDS, "print_slide(slide=None): prints a slide, the current one by default; 0 prints them all" },
		{ "print_widget", (PyCFunction)(void (*)(void))ui_print_widget, METH_VARARGS | METH_KEYWORDS, "print_widget(element, slide=None): prints a widget alone" },
		{ "print_setup", ui_print_setup, METH_NOARGS, "the printer dialog: printer, paper, orientation" },
		{ nullptr, nullptr, 0, nullptr }
	};

	static PyModuleDef g_module = { PyModuleDef_HEAD_INIT, "evisto_ui", "Controls of an Evisto slide", -1, g_methods };
	static PyObject* g_ui = nullptr;

	// ui.data, saved with the presentation, and ui.shared, for the session: dictionaries common to its scripts
	static std::string g_data;					// ui.data as it was read last
	static std::string g_shared;				// ui.shared at the start
	static bool g_data_new = true;				// the dictionaries are made again before the next script
	static bool g_whole = true;					// the next changes() gives the whole dictionaries
	static bool g_saved_changed = true;			// ui.data has changed since it was last kept in the presentation
	static double g_data_time = 0.0;

	// ---- Scripts ----

	struct Script
	{
		std::string code;
		PyObject* globals = nullptr;
		PyObject* draw = nullptr;			// borrowed from globals
		PyObject* random = nullptr;			// state of the module random, see set_repeatable
		std::string error;					// of the code; empty when it runs
		bool reported = false;				// the error went to the log
		double shift = 0.0;					// time spent paused
		double paused_since = -1.0;
		double last_time = -1.0, step = 0.0;	// script_time() of the last draw, and since the one before
		int frame = 0;						// of the last draw
		int record_limit = 0;				// > 0: the next draw is recorded
		double draw_ms = -1.0;				// see draw_time
		std::vector<Step> steps;
	};
	static std::map<const void*, Script> g_scripts;
	static Script* g_current = nullptr;
	static const void* g_current_key = nullptr;

	struct Declarations
	{
		std::string code;
		RegisteredChannels channels;
	};
	static std::map<const void*, Declarations> g_declarations;
	static std::map<const void*, std::string> g_properties;		// values of the panel, JSON by script

	static void add_channel(RegisteredChannels& channels, const std::string& name, const std::string& direction)
	{
		auto add = [&](std::vector<std::string>& names) {
			if (std::find(names.begin(), names.end(), name) == names.end())
				names.push_back(name);
		};
		if (direction == "in" || direction == "inout") add(channels.inputs);
		if (direction == "out" || direction == "inout") add(channels.outputs);
	}

	static PyObject* ui_register(PyObject*, PyObject* args, PyObject* kwargs)
	{
		const char* name = nullptr, *direction = "inout";
		const char* kind = nullptr, *label = nullptr;
		PyObject* low = nullptr, *high = nullptr;
		static const char* keywords[] = { "name", "direction", "kind", "label", "low", "high", nullptr };
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|szzOO", (char**)keywords, &name, &direction, &kind, &label, &low, &high))
			return nullptr;
		if (!*name || (std::strcmp(direction, "in") && std::strcmp(direction, "out") && std::strcmp(direction, "inout")))
			return value_error("register: expected a non-empty name and in, out or inout");
		if (g_current)
		{
			RegisteredChannels& declared = g_declarations[g_current_key].channels;
			add_channel(declared, name, direction);
			double from = 0.0, to = 0.0;
			if (low && high)
				from = PyFloat_AsDouble(low), to = PyFloat_AsDouble(high);
			if (PyErr_Occurred())
				PyErr_Clear(), from = to = 0.0;		// not numbers: no range
			if (kind || label || from != to)
				declared.descriptions[name] = { kind ? kind : from != to ? "number" : "", label ? label : "", from, to };
		}
		return PyUnicode_FromString(name);
	}


	const void* current_script() { return g_current_key; }
	bool muted() { return g_muted; }
	void set_muted(bool muted) { g_muted = muted; }

	static bool g_repeatable = false;
	void set_repeatable(bool on) { g_repeatable = on; }

	// The module random takes up the sequence of the script where it left it, or starts it
	static void random_enter(const Script& s, const std::string& name)
	{
		PyObject* module = PyImport_ImportModule("random");
		PyObject* r = !module ? nullptr : s.random ? PyObject_CallMethod(module, "setstate", "(O)", s.random)
			: PyObject_CallMethod(module, "seed", "s", name.c_str());
		if (!r)
			PyErr_Clear();
		Py_XDECREF(r);
		Py_XDECREF(module);
	}

	static void random_leave(Script& s)
	{
		PyObject* module = PyImport_ImportModule("random");
		PyObject* state = module ? PyObject_CallMethod(module, "getstate", nullptr) : nullptr;
		if (!state)
			PyErr_Clear();
		Py_XDECREF(s.random);
		s.random = state;
		Py_XDECREF(module);
	}

	static double script_time()
	{
		const double now = script_clock();
		if (!g_current)
			return now - g_start;
		return (g_current->paused_since >= 0.0 ? g_current->paused_since : now) - g_start - g_current->shift;
	}

	static double script_step()
	{
		return g_current ? g_current->step : 0.0;
	}

	// The exception raised, as Python prints it
	static std::string exception_text()
	{
		PyObject* exc = PyErr_GetRaisedException();
		if (!exc)
			return "error";
		std::string text;
		PyObject* tb = PyImport_ImportModule("traceback");
		PyObject* lines = tb ? PyObject_CallMethod(tb, "format_exception", "O", exc) : nullptr;
		PyObject* empty = PyUnicode_FromString("");
		PyObject* joined = lines && empty ? PyUnicode_Join(empty, lines) : nullptr;
		const char* c = joined ? PyUnicode_AsUTF8AndSize(joined, nullptr) : nullptr;
		if (c)
			text = c;
		else
		{
			PyObject* s = PyObject_Str(exc);
			const char* m = s ? PyUnicode_AsUTF8AndSize(s, nullptr) : nullptr;
			text = m ? m : "error";
			Py_XDECREF(s);
		}
		Py_XDECREF(joined);
		Py_XDECREF(empty);
		Py_XDECREF(lines);
		Py_XDECREF(tb);
		Py_DECREF(exc);
		PyErr_Clear();
		return text;
	}

	// Helpers written in Python: the risk analysis on the syntax tree, and the recording of a call line by line
	static const char* g_tools_source = R"PY(
import ast, json, math, sys

def dump(d):
    return json.dumps(d, default=str, skipkeys=True)

# Direct channel lookups in either dictionary resolve the newest write; JSON keeps the stores separate.
CONSTANT_CHANNELS = {'on': 1, 'off': 0, 'true': 1, 'false': 0, 'pi': math.pi, 'tau': math.tau, 'e': math.e, 'g': 9.80665}

# A list or an object kept in ui.data or ui.shared is stored as a copy which notes its own writes: its key then counts as
# written. Nothing is compared.
def writes(base, name):
    method = getattr(base, name)
    def write(self, *args, **kwargs):
        result = method(self, *args, **kwargs)
        self.owner[0].dirty.add(self.owner[1])
        return result
    return write

class TrackedList(list):
    def __init__(self, items, owner):
        super().__init__(tracked(v, *owner) for v in items)
        self.owner = owner

    def __setitem__(self, at, value):
        d, key = self.owner
        list.__setitem__(self, at, [tracked(v, d, key) for v in value] if isinstance(at, slice) else tracked(value, d, key))
        d.dirty.add(key)

    def append(self, value):
        list.append(self, tracked(value, *self.owner))
        self.owner[0].dirty.add(self.owner[1])

    def insert(self, at, value):
        list.insert(self, at, tracked(value, *self.owner))
        self.owner[0].dirty.add(self.owner[1])

    def extend(self, values):
        list.extend(self, [tracked(v, *self.owner) for v in values])
        self.owner[0].dirty.add(self.owner[1])

    def __iadd__(self, values):
        self.extend(values)
        return self

    # a copy is an ordinary list
    def __reduce__(self):
        return list, (list(self),)

class TrackedDict(dict):
    def __init__(self, items, owner):
        super().__init__((k, tracked(v, *owner)) for k, v in items.items())
        self.owner = owner

    def __setitem__(self, key, value):
        dict.__setitem__(self, key, tracked(value, *self.owner))
        self.owner[0].dirty.add(self.owner[1])

    def update(self, *args, **kwargs):
        for key, value in dict(*args, **kwargs).items():
            self[key] = value

    def setdefault(self, key, default=None):
        if key not in self:
            self[key] = default
        return self[key]

    def __ior__(self, other):
        self.update(other)
        return self

    def __reduce__(self):
        return dict, (dict(self),)

for name in ('__delitem__', '__imul__', 'pop', 'remove', 'clear', 'sort', 'reverse'):
    setattr(TrackedList, name, writes(list, name))
for name in ('__delitem__', 'pop', 'popitem', 'clear'):
    setattr(TrackedDict, name, writes(dict, name))

# `value` as kept under the key `key` of the dictionary `d`
def tracked(value, d, key):
    if isinstance(value, (TrackedList, TrackedDict)) and value.owner[0] is d and value.owner[1] == key:
        return value
    if isinstance(value, list):
        return TrackedList(value, (d, key))
    if isinstance(value, dict):
        return TrackedDict(value, (d, key))
    return value

# A value the application writes: it knows it, so it is not noted
def stored(d, key, value):
    dict.__setitem__(d, key, tracked(value, d, key))

# The dictionaries note the keys written or removed
class ChannelDictionary(dict):
    def __init__(self, *args):
        super().__init__(*args)
        for key, value in list(dict.items(self)):
            dict.__setitem__(self, key, tracked(value, self, key))
        self.dirty = set(dict.keys(self))

    def __delitem__(self, key):
        super().__delitem__(key)
        self.dirty.add(key)

    def pop(self, key, *default):
        if dict.__contains__(self, key):
            self.dirty.add(key)
        return super().pop(key, *default)

    def popitem(self):
        key, value = super().popitem()
        self.dirty.add(key)
        return key, value

    def clear(self):
        self.dirty.update(dict.keys(self))
        super().clear()

    def __getitem__(self, key):
        if key in CONSTANT_CHANNELS:
            return CONSTANT_CHANNELS[key]
        return super().__getitem__(key)

    def get(self, key, default=None):
        try:
            return self[key]
        except KeyError:
            return default

    def __contains__(self, key):
        return key in CONSTANT_CHANNELS or dict.__contains__(self, key)

    def __setitem__(self, key, value):
        if key not in CONSTANT_CHANNELS:
            super().__setitem__(key, tracked(value, self, key))
            self.dirty.add(key)

    def update(self, *args, **kwargs):
        for key, value in dict(*args, **kwargs).items():
            self[key] = value

    def setdefault(self, key, default=None):
        if key not in self:
            self[key] = default
        return self[key]

    def __ior__(self, other):
        self.update(other)
        return self

# Saved writes invalidate a temporary value of the same channel, even when the value is unchanged.
class SavedChannels(ChannelDictionary):
    def __init__(self, data, shared):
        super().__init__(data)
        self.shared = shared

    def __getitem__(self, key):
        if key not in CONSTANT_CHANNELS and dict.__contains__(self.shared, key):
            return dict.__getitem__(self.shared, key)
        return super().__getitem__(key)

    def __contains__(self, key):
        return super().__contains__(key) or dict.__contains__(self.shared, key)

    def __setitem__(self, key, value):
        if key not in CONSTANT_CHANNELS:
            super().__setitem__(key, tracked(value, self, key))
            self.drop_shared(key)

    def drop_shared(self, key):
        if dict.__contains__(self.shared, key):
            dict.pop(self.shared, key)
            self.shared.dirty.add(key)

    def __delitem__(self, key):
        super().__delitem__(key)
        self.drop_shared(key)

    def pop(self, key, *default):
        if dict.__contains__(self, key):
            self.drop_shared(key)
        return super().pop(key, *default)

    def popitem(self):
        key, value = super().popitem()
        self.drop_shared(key)
        return key, value

    def clear(self):
        for key in list(dict.keys(self)):
            self.drop_shared(key)
        super().clear()

class SharedChannels(ChannelDictionary):
    def __missing__(self, key):
        return dict.__getitem__(self.saved, key)

    def __contains__(self, key):
        return super().__contains__(key) or dict.__contains__(self.saved, key)

# The members written since the last call, as JSON; '' when there is none
def changes(d):
    out = {}
    for key in d.dirty:
        out[key] = dict.__getitem__(d, key) if dict.__contains__(d, key) else None
    d.dirty.clear()
    return dump(out) if out else ''

def channel_dicts(data, shared):
    shared = SharedChannels(shared)
    data = SavedChannels(data, shared)
    shared.saved = data
    return data, shared

SAFE = {'math', 'cmath', 'random', 'statistics', 'time', 'datetime', 'calendar', 'itertools', 'functools',
        'collections', 'fractions', 'decimal', 'colorsys', 'string', 're', 'json', 'bisect', 'heapq', 'operator',
        'dataclasses', 'enum', 'typing', 'textwrap', 'numbers', 'copy', 'evisto_ui', 'rondo_ui'}
SYSTEM = {'os', 'sys', 'subprocess', 'shutil', 'socket', 'ctypes', 'pathlib', 'urllib', 'http', 'ftplib', 'smtplib',
          'requests', 'importlib', 'pickle', 'marshal', 'shelve', 'multiprocessing', 'threading', 'signal', 'winreg',
          '_winapi', 'msvcrt', 'nt', 'posix', 'tempfile', 'glob', 'io', 'builtins', 'code', 'codeop', 'runpy',
          'webbrowser', 'sqlite3', 'zipfile', 'tarfile', 'gzip', 'asyncio', 'select', 'ssl', 'pty', 'mmap', 'gc',
          'inspect', 'platform', 'fileinput', 'dbm', 'xmlrpc', 'telnetlib', 'urllib3', 'aiohttp', 'paramiko'}
FILES = {'open'}
CODE = {'exec', 'eval', 'compile', '__import__', 'breakpoint', 'input'}
DYNAMIC = {'getattr', 'setattr', 'delattr', 'globals', 'vars', 'locals', 'memoryview', 'type', 'object'}

def analyze(code):
    try:
        tree = ast.parse(code, '<script>')
    except SyntaxError as e:
        return [(e.lineno or 0, 2, 'syntax', e.msg)]
    found = []
    def module(line, name):
        root = name.split('.')[0]
        if root in SYSTEM:
            found.append((line, 2, 'module_system', name))
        elif root not in SAFE:
            found.append((line, 1, 'module_other', name))
    for node in ast.walk(tree):
        line = getattr(node, 'lineno', 0)
        if isinstance(node, ast.Import):
            for a in node.names:
                module(line, a.name)
        elif isinstance(node, ast.ImportFrom):
            module(line, node.module or '.')
        elif isinstance(node, ast.Name):
            if node.id in FILES:
                found.append((line, 2, 'call_files', node.id))
            elif node.id in CODE:
                found.append((line, 2, 'call_code', node.id))
            elif node.id in DYNAMIC:
                found.append((line, 1, 'call_dynamic', node.id))
            elif node.id.startswith('__') and node.id != '__name__':
                found.append((line, 2, 'dunder', node.id))
        elif isinstance(node, ast.Attribute) and node.attr.startswith('__'):
            found.append((line, 2, 'dunder', node.attr))
    found.sort()
    return found

def short(v):
    try:
        r = repr(v)
    except Exception:
        r = '?'
    return r if len(r) <= 120 else r[:117] + '...'

def shown(k, v):
    return not k.startswith('__') and not callable(v) and type(v).__name__ != 'module'

def record(fn, arg, limit):
    steps = []
    filename = fn.__code__.co_filename
    def tracer(frame, event, _):
        if frame.f_code.co_filename != filename:
            return None
        if event == 'line' and len(steps) < limit:
            g = frame.f_globals
            steps.append((frame.f_lineno, frame.f_code.co_name,
                          [(k, short(v)) for k, v in frame.f_locals.items() if shown(k, v)] if frame.f_locals is not g else [],
                          [(k, short(v)) for k, v in g.items() if shown(k, v)]))
        return tracer
    sys.settrace(tracer)
    try:
        fn(arg)
        error = None
    except BaseException:
        import traceback
        error = traceback.format_exc()
    finally:
        sys.settrace(None)
    return steps, error
)PY";
	static PyObject* g_tools = nullptr;			// globals of the helpers

	// Loads the Python functions used by the module (analysis, recording) on first use
	static bool tools(std::string& error)
	{
		if (g_tools)
			return true;
		if (!pyhost::initialize(error))
			return false;
		g_tools = PyDict_New();
		PyDict_SetItemString(g_tools, "__builtins__", PyEval_GetBuiltins());
		PyObject* exec = PyDict_GetItemString(PyEval_GetBuiltins(), "exec");		// borrowed
		PyObject* r = exec ? PyObject_CallFunction(exec, "sO", g_tools_source, g_tools) : nullptr;
		if (!r)
		{
			error = exception_text();
			Py_CLEAR(g_tools);
			return false;
		}
		Py_DECREF(r);
		r = PyObject_CallFunction(exec, "sO", register_scan_source, g_tools);
		if (!r)
		{
			error = exception_text();
			Py_CLEAR(g_tools);
			return false;
		}
		Py_DECREF(r);
		return true;
	}

	static std::string to_string(PyObject* o)
	{
		const char* c = o ? PyUnicode_AsUTF8AndSize(o, nullptr) : nullptr;
		return c ? c : "";
	}

	static void add_property(RegisteredChannels& channels, const char* name, PyObject* initial, const char* kind, PyObject* options);

	const RegisteredChannels& registered_channels(const void* key, const std::string& code)
	{
		auto [it, inserted] = g_declarations.try_emplace(key);
		Declarations& entry = it->second;
		if (!inserted && entry.code == code)
			return entry.channels;
		entry = { code, {} };
		std::string error;
		if (!tools(error))
			return entry.channels;
		PyObject* fn = PyDict_GetItemString(g_tools, "registered_channels");
		PyObject* r = fn ? PyObject_CallFunction(fn, "s", code.c_str()) : nullptr;
		if (r)
		{
			for (Py_ssize_t i = 0; i < PyList_Size(r); i++)
			{
				PyObject* t = PyList_GetItem(r, i);
				add_channel(entry.channels, to_string(PyTuple_GetItem(t, 0)), to_string(PyTuple_GetItem(t, 1)));
			}
			Py_DECREF(r);
		}
		PyErr_Clear();
		fn = PyDict_GetItemString(g_tools, "channel_descriptions");
		r = fn ? PyObject_CallFunction(fn, "s", code.c_str()) : nullptr;
		for (Py_ssize_t i = 0; r && i < PyList_Size(r); i++)
		{
			PyObject* t = PyList_GetItem(r, i);
			entry.channels.descriptions[to_string(PyTuple_GetItem(t, 0))] = { to_string(PyTuple_GetItem(t, 1)), to_string(PyTuple_GetItem(t, 2)),
				PyFloat_AsDouble(PyTuple_GetItem(t, 3)), PyFloat_AsDouble(PyTuple_GetItem(t, 4)) };
		}
		Py_XDECREF(r);
		PyErr_Clear();
		fn = PyDict_GetItemString(g_tools, "registered_properties");
		r = fn ? PyObject_CallFunction(fn, "s", code.c_str()) : nullptr;
		for (Py_ssize_t i = 0; r && i < PyList_Size(r); i++)
		{
			PyObject* d = PyList_GetItem(r, i);
			PyObject* kind = PyDict_GetItemString(d, "kind");
			add_property(entry.channels, PyUnicode_AsUTF8AndSize(PyDict_GetItemString(d, "name"), nullptr), PyDict_GetItemString(d, "default"),
				kind && PyUnicode_Check(kind) ? PyUnicode_AsUTF8AndSize(kind, nullptr) : nullptr, PyDict_GetItemString(d, "options"));
		}
		Py_XDECREF(r);
		PyErr_Clear();
		return entry.channels;
	}

	// [(name, value)] as pairs
	static std::vector<std::pair<std::string, std::string>> pairs(PyObject* list)
	{
		std::vector<std::pair<std::string, std::string>> out;
		const Py_ssize_t n = list ? PyList_Size(list) : 0;
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* t = PyList_GetItem(list, i);
			out.emplace_back(to_string(PyTuple_GetItem(t, 0)), to_string(PyTuple_GetItem(t, 1)));
		}
		return out;
	}

	static std::string json_text(PyObject* value)
	{
		PyObject* text = value ? json_call("dumps", value) : nullptr;
		const char* c = text ? PyUnicode_AsUTF8AndSize(text, nullptr) : nullptr;
		const std::string out = c ? c : "";
		Py_XDECREF(text);
		PyErr_Clear();
		return out;
	}

	// The kind asked, or the one which suits the default value and the options
	static std::string property_kind(const char* asked, PyObject* initial, bool options)
	{
		if (asked && *asked)
			return asked;
		const std::string json = json_text(initial);
		return options ? "choice" : json == "true" || json == "false" ? "check" : json.empty() || json[0] == '"' || json == "null" ? "text"
			: json[0] == '[' ? "list" : "number";
	}

	static void add_property(RegisteredChannels& channels, const char* name, PyObject* initial, const char* kind, PyObject* options)
	{
		model::ScriptProperty p;
		p.name = name;
		const bool listed = options && PySequence_Check(options);
		p.kind = property_kind(kind, initial, listed);
		for (Py_ssize_t i = 0; listed && i < PySequence_Size(options); i++)
		{
			PyObject* item = PySequence_GetItem(options, i);
			PyObject* text = item ? PyObject_Str(item) : nullptr;
			const char* option = text ? PyUnicode_AsUTF8AndSize(text, nullptr) : nullptr;
			p.options.push_back(option ? option : "");
			Py_XDECREF(text);
			Py_XDECREF(item);
		}
		p.initial = initial ? json_text(initial) : p.kind == "check" ? "false" : p.kind == "number" ? "0" : p.kind == "list" ? "[]"
			: p.kind == "choice" && !p.options.empty() ? json::dump(json::Value::of(p.options[0]), false) : "\"\"";
		for (model::ScriptProperty& known : channels.properties)
			if (known.name == p.name)
			{
				known = std::move(p);
				return;
			}
		channels.properties.push_back(std::move(p));
	}

	static PyObject* ui_property(PyObject*, PyObject* args, PyObject* kwargs)
	{
		const char* name = nullptr, *kind = nullptr;
		PyObject* initial = nullptr, *options = nullptr;
		static const char* keywords[] = { "name", "default", "kind", "options", nullptr };
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|OzO", (char**)keywords, &name, &initial, &kind, &options))
			return nullptr;
		if (!*name)
			return value_error("property: expected a non-empty name");
		if (!g_current)
			return value_error("property: only inside a script of a slide");
		RegisteredChannels& declared = g_declarations[g_current_key].channels;
		add_property(declared, name, initial, kind, options);
		std::string json;
		json::Value kept;
		if (json::parse(g_properties[g_current_key], kept))
			for (const auto& [known, value] : kept.members)
				if (known == name)
					json = json::dump(value, false);
		if (json.empty())
			for (const model::ScriptProperty& p : declared.properties)
				if (p.name == name)
					json = p.initial;
		PyObject* text = PyUnicode_FromString(json.c_str());
		PyObject* value = text ? json_call("loads", text) : nullptr;
		Py_XDECREF(text);
		return value;
	}

	void set_properties(const void* key, const std::string& json) { g_properties[key] = json; }

	// Dictionary of a JSON object; empty when the text is not one
	static PyObject* dictionary(const std::string& json)
	{
		PyObject* text = json.empty() ? nullptr : PyUnicode_FromString(json.c_str());
		PyObject* d = text ? json_call("loads", text) : nullptr;
		Py_XDECREF(text);
		PyErr_Clear();
		if (d && PyDict_Check(d))
			return d;
		Py_XDECREF(d);
		return PyDict_New();
	}

	// Creates ui.data from the JSON kept in the presentation, and ui.shared from what was given before
	static bool make_data(std::string& error)
	{
		if (!tools(error))
			return false;
		PyObject* data = dictionary(g_data);
		PyObject* shared = dictionary(g_shared);
		PyObject* factory = PyDict_GetItemString(g_tools, "channel_dicts");
		PyObject* pair = PyObject_CallFunctionObjArgs(factory, data, shared, nullptr);
		Py_XDECREF(data);
		Py_XDECREF(shared);
		if (!pair)
			return error = exception_text(), false;
		PyObject_SetAttrString(g_ui, "data", PyTuple_GetItem(pair, 0));
		PyObject_SetAttrString(g_ui, "shared", PyTuple_GetItem(pair, 1));
		Py_DECREF(pair);
		g_data_new = false;
		g_whole = true;
		return true;
	}

	void set_data(const std::string& json)
	{
		g_data = json;
		g_data_new = true;
	}

	void set_shared(const std::string& json)
	{
		g_shared = json;
	}

	bool set_values(const std::string& json, bool saved)
	{
		if (!g_ui || g_data_new)
			return false;
		PyObject* given = dictionary(json);
		PyObject* d = PyObject_GetAttrString(g_ui, saved ? "data" : "shared");
		PyObject* shared = PyObject_GetAttrString(g_ui, "shared");
		PyObject* const nothing = none();				// Py_None itself cannot be imported from a library loaded on first use
		PyObject *key, *value;
		Py_ssize_t at = 0;
		// written straight into the dictionary: the application knows these values and they are not reported back
		g_saved_changed |= saved;
		std::string error;
		PyObject* store = tools(error) ? PyDict_GetItemString(g_tools, "stored") : nullptr;	// borrowed
		while (d && PyDict_Check(d) && PyDict_Next(given, &at, &key, &value))
		{
			if (value != nothing)
			{
				PyObject* done = store ? PyObject_CallFunctionObjArgs(store, d, key, value, nullptr) : nullptr;
				if (!done)
					PyErr_Clear(), PyDict_SetItem(d, key, value);
				Py_XDECREF(done);
			}
			else if (PyDict_GetItem(d, key))
				PyDict_DelItem(d, key);
			// the texts look in ui.shared first: an older value there would hide this one
			if (saved && shared && PyDict_Check(shared) && PyDict_GetItem(shared, key))
				PyDict_DelItem(shared, key);
		}
		Py_XDECREF(nothing);
		Py_XDECREF(shared);
		Py_XDECREF(d);
		Py_DECREF(given);
		PyErr_Clear();
		return true;
	}

	bool data_changed(std::string& json, bool now)
	{
		static std::string failure;
		if (!g_ui || g_data_new || (!now && (!g_saved_changed || ImGui::GetTime() - g_data_time < 0.5)))
			return false;
		g_data_time = ImGui::GetTime();
		g_saved_changed = false;
		PyObject* data = PyObject_GetAttrString(g_ui, "data");
		PyObject* text = data && PyDict_Check(data) ? json_call("dumps", data) : nullptr;
		Py_XDECREF(data);
		if (!text)
		{
			const std::string error = PyErr_Occurred() ? exception_text() : "ui.data is no longer a dictionary";
			if (error != failure)
				Logger::error("ui.data cannot be saved: " + error);
			failure = error;
			return false;
		}
		failure.clear();
		json = to_string(text);
		Py_DECREF(text);
		if (json == g_data || (g_data.empty() && json == "{}"))
			return false;
		g_data = json;
		return true;
	}

	bool values(std::string& data, std::string& shared)
	{
		std::string error;
		if (!g_ui || g_data_new || !tools(error))
			return false;
		const char* names[] = { "data", "shared" };
		std::string* out[] = { &data, &shared };
		PyObject* dump = PyDict_GetItemString(g_tools, "dump");					// borrowed
		for (int i = 0; i < 2; i++)
		{
			PyObject* d = PyObject_GetAttrString(g_ui, names[i]);
			PyObject* text = d && dump ? PyObject_CallFunctionObjArgs(dump, d, nullptr) : nullptr;
			*out[i] = to_string(text);
			Py_XDECREF(text);
			Py_XDECREF(d);
			PyErr_Clear();
		}
		return true;
	}

	void resync()
	{
		g_whole = true;
	}

	bool changes(std::string& data, std::string& shared, bool& whole)
	{
		std::string error;
		if (!g_ui || g_data_new || !tools(error))
			return false;
		PyObject* d[] = { PyObject_GetAttrString(g_ui, "data"), PyObject_GetAttrString(g_ui, "shared") };
		// a script may have put a plain dictionary in the place of one: it is then read whole each time
		const bool followed = d[0] && d[1] && PyObject_HasAttrString(d[0], "dirty") && PyObject_HasAttrString(d[1], "dirty");
		whole = g_whole || !followed;
		PyObject* report = PyDict_GetItemString(g_tools, "changes");				// borrowed
		std::string* out[] = { &data, &shared };
		for (int i = 0; i < 2; i++)
		{
			PyObject* text = followed && report ? PyObject_CallFunctionObjArgs(report, d[i], nullptr) : nullptr;
			*out[i] = to_string(text);
			Py_XDECREF(text);
			PyErr_Clear();
		}
		for (PyObject* o : d)
			Py_XDECREF(o);
		PyErr_Clear();
		g_saved_changed |= whole || !data.empty();
		g_whole = false;
		return !whole || values(data, shared);
	}

	bool take_move(Move& move)
	{
		move = g_move;
		g_move = Move();
		return move.kind != Move::None;
	}

	static bool load(Script& s, const std::string& name, const std::string& code)
	{
		Py_CLEAR(s.globals);
		s.draw = nullptr;
		s.code = code;
		s.error.clear();
		s.reported = false;
		if (!g_ui)
		{
			g_ui = PyModule_Create(&g_module);
			if (!g_ui)
				return s.error = exception_text(), false;
			PyModule_AddFunctions(g_ui, form_methods());
			PyModule_AddFunctions(g_ui, canvas_methods());
			PyModule_AddFunctions(g_ui, play_methods());
			PyModule_AddFunctions(g_ui, physics_methods());
			PyModule_AddFunctions(g_ui, gpu_methods());
			PyModule_AddFunctions(g_ui, saves_methods());
			PyDict_SetItemString(PyImport_GetModuleDict(), "evisto_ui", g_ui);
			PyDict_SetItemString(PyImport_GetModuleDict(), "rondo_ui", g_ui);		// name used by the scripts written for version 1.0
		}
		if (g_data_new && !make_data(s.error))
			return false;
		// a module of its own: exec(compile(code, "<script>", "exec"), globals), with print() to the log
		s.globals = PyDict_New();
		PyDict_SetItemString(s.globals, "__builtins__", PyEval_GetBuiltins());
		PyObject* module_name = PyUnicode_FromString("__slide__");
		PyDict_SetItemString(s.globals, "__name__", module_name);
		Py_XDECREF(module_name);
		PyDict_SetItemString(s.globals, "ui", g_ui);
		PyObject* log = PyObject_GetAttrString(g_ui, "log");
		if (log)
			PyDict_SetItemString(s.globals, "print", log);
		Py_XDECREF(log);
		PyObject* builtins = PyEval_GetBuiltins();									// borrowed
		PyObject* compile = PyDict_GetItemString(builtins, "compile");
		PyObject* exec = PyDict_GetItemString(builtins, "exec");
		PyObject* compiled = compile ? PyObject_CallFunction(compile, "sss", code.c_str(), "<script>", "exec") : nullptr;
		PyObject* r = compiled && exec ? PyObject_CallFunction(exec, "OO", compiled, s.globals) : nullptr;
		Py_XDECREF(compiled);
		if (!r)
			return s.error = exception_text(), false;
		Py_DECREF(r);
		s.draw = PyDict_GetItemString(s.globals, "draw");
		if (!s.draw || !PyCallable_Check(s.draw))
			return s.draw = nullptr, s.error = "The script defines no draw(ui) function.", false;
		Logger::log("Script " + name + ": loaded");
		return true;
	}

	// draw(ui) recorded line by line by the helpers; the steps are kept even when it fails
	static bool trace(Script& s, PyObject* function, PyObject* argument, int limit, std::string& error);

	static bool run_recorded(Script& s)
	{
		std::string error;
		if (!tools(error))
			return s.error = error, false;
		const int limit = s.record_limit;
		s.record_limit = 0;
		return trace(s, s.draw, g_ui, limit, s.error);
	}

	// Calls function(argument) under the tracer and keeps its steps; false with the traceback when it raised
	static bool trace(Script& s, PyObject* function, PyObject* argument, int limit, std::string& error)
	{
		PyObject* fn = PyDict_GetItemString(g_tools, "record");						// borrowed
		PyObject* r = fn ? PyObject_CallFunction(fn, "OOi", function, argument, limit) : nullptr;
		if (!r)
			return error = exception_text(), false;
		s.steps.clear();
		PyObject* list = PyTuple_GetItem(r, 0);
		const Py_ssize_t n = PyList_Size(list);
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* t = PyList_GetItem(list, i);
			Step step;
			step.line = (int)PyLong_AsLong(PyTuple_GetItem(t, 0));
			step.function = to_string(PyTuple_GetItem(t, 1));
			step.locals = pairs(PyTuple_GetItem(t, 2));
			step.globals = pairs(PyTuple_GetItem(t, 3));
			s.steps.push_back(std::move(step));
		}
		PyObject* failure = PyTuple_GetItem(r, 1);
		const bool ok = !PyUnicode_Check(failure);
		if (!ok)
			error = to_string(failure);
		Py_DECREF(r);
		PyErr_Clear();
		return ok;
	}

	bool draw(const void* key, const std::string& name, const std::string& code, std::string& error)
	{
		if (!pyhost::initialize(error))
			return false;
		if (g_start < 0.0)
			g_start = script_clock();
		Script& s = g_scripts[key];
		g_current_key = key;
		const bool repeatable = g_repeatable;
		if (repeatable)
			random_enter(s, name);
		registered_channels(key, code);
		g_current = &s;
		const PhysicsOwner owner(key);
		if (!s.globals || s.code != code)
		{
			gpu::release_meshes(key);		// those of the code which goes
			release_worlds(key);
			load(s, name, code);
		}
		g_name = name;
		const double time = script_time();
		s.step = s.last_time < 0.0 ? 0.0 : std::clamp(time - s.last_time, 0.0, 0.1);
		s.last_time = time;
		s.frame = ImGui::GetFrameCount();
		bool ok = s.error.empty();
		const auto start = std::chrono::steady_clock::now();
		const bool timed = ok && s.record_limit <= 0;		// a recorded frame is slowed by its tracer
		if (ok && s.record_limit > 0)
			ok = run_recorded(s);
		else if (ok)
		{
			// ui.lang: the language of the texts of the presentation, which the script may change
			const std::string language = i18n::text_language();
			if (PyObject* code = PyUnicode_FromString(language.c_str()))
			{
				PyObject_SetAttrString(g_ui, "lang", code);
				Py_DECREF(code);
			}
			PyObject* r = PyObject_CallFunctionObjArgs(s.draw, g_ui, nullptr);
			if (r)
				Py_DECREF(r);
			else
				s.error = exception_text(), ok = false;			// the code stays: the error shows until it changes
			if (PyObject* code = PyObject_GetAttrString(g_ui, "lang"))
			{
				if (const char* text = PyUnicode_Check(code) ? PyUnicode_AsUTF8AndSize(code, nullptr) : nullptr; text && text != language)
					i18n::set_text_language(text);
				Py_DECREF(code);
			}
		}
		if (timed)
		{
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
			s.draw_ms = s.draw_ms < 0.0 ? ms : s.draw_ms * 0.95 + ms * 0.05;
		}
		close_canvas();
		close_chart();											// forgotten, or left open by an error
		close_columns();
		close_overlay();
		if (repeatable)
			random_leave(s);
		g_current = nullptr;
		if (ok)
			return true;
		if (!s.reported)
		{
			Logger::error("Script " + name + ":\n" + s.error);
			s.reported = true;
		}
		error = s.error;
		return false;
	}

	int error_line(const void* key, std::string& message)
	{
		const auto it = g_scripts.find(key);
		if (it == g_scripts.end() || it->second.error.empty())
			return 0;
		// the innermost frame of the traceback that belongs to the script
		const std::string& e = it->second.error;
		static const std::string place = "File \"<script>\", line ";
		const size_t at = e.rfind(place);
		const size_t last = e.find_last_not_of("\r\n");
		const size_t start = last == std::string::npos ? last : e.rfind('\n', last);
		message = last == std::string::npos ? e : e.substr(start == std::string::npos ? 0 : start + 1, last - (start == std::string::npos ? 0 : start + 1) + 1);
		return at == std::string::npos ? 0 : std::atoi(e.c_str() + at + place.size());
	}

	void forget(const void* key)
	{
		gpu::release_meshes(key);
		release_worlds(key);
		g_declarations.erase(key);
		auto it = g_scripts.find(key);
		if (it == g_scripts.end())
			return;
		Py_CLEAR(it->second.globals);
		Py_CLEAR(it->second.random);
		g_scripts.erase(it);
	}

	void freeze_hidden()
	{
		for (const auto& [key, script] : g_scripts)
			freeze_worlds(key, ImGui::GetFrameCount() > script.frame + 1);
	}

	void forget_all()
	{
		gpu::release_meshes(nullptr);
		for (const auto& script : g_scripts)
			release_worlds(script.first);
		g_declarations.clear();
		g_start = -1.0;								// time() starts again: a replay shows what was recorded
		if (!pyhost::initialized())
			return g_scripts.clear();
		for (auto& e : g_scripts)
		{
			Py_CLEAR(e.second.globals);
			Py_CLEAR(e.second.random);
		}
		g_scripts.clear();
	}

	void clear()
	{
		forget_all();
		if (ImPlot::GetCurrentContext())
			ImPlot::DestroyContext();
		if (pyhost::initialized())
		{
			Py_CLEAR(g_ui);
			Py_CLEAR(g_tools);
		}
	}

	bool analyze(const std::string& code, std::vector<Finding>& findings, std::string& error)
	{
		findings.clear();
		if (!tools(error))
			return false;
		PyObject* fn = PyDict_GetItemString(g_tools, "analyze");					// borrowed
		PyObject* r = fn ? PyObject_CallFunction(fn, "s", code.c_str()) : nullptr;
		if (!r)
			return error = exception_text(), false;
		const Py_ssize_t n = PyList_Size(r);
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* t = PyList_GetItem(r, i);
			Finding f;
			f.line = (int)PyLong_AsLong(PyTuple_GetItem(t, 0));
			f.level = (int)PyLong_AsLong(PyTuple_GetItem(t, 1));
			f.kind = to_string(PyTuple_GetItem(t, 2));
			f.detail = to_string(PyTuple_GetItem(t, 3));
			findings.push_back(std::move(f));
		}
		Py_DECREF(r);
		PyErr_Clear();
		return true;
	}

	std::vector<std::pair<std::string, std::string>> api()
	{
		std::vector<std::pair<std::string, std::string>> list;
		for (const PyMethodDef* m = g_methods; m->ml_name; m++)
			list.emplace_back(m->ml_name, m->ml_doc ? m->ml_doc : "");
		return list;
	}

	double draw_time(const void* key)
	{
		const auto it = g_scripts.find(key);
		return it == g_scripts.end() ? -1.0 : it->second.draw_ms;
	}

	void set_packages(const std::string& folder)
	{
		static std::string added;
		std::string error;
		if (folder == added || !pyhost::initialize(error))
			return;
		PyObject* path = PySys_GetObject("path");		// borrowed
		if (!path)
			return;
		if (PyObject* old = added.empty() ? nullptr : PyUnicode_FromString(added.c_str()))
		{
			const Py_ssize_t at = PySequence_Index(path, old);
			if (at >= 0)
				PySequence_DelItem(path, at);
			Py_DECREF(old);
			// its modules are forgotten: another presentation may hold other versions under the same names
			PyObject* modules = PySys_GetObject("modules");		// borrowed
			PyObject* names = modules ? PyDict_Keys(modules) : nullptr;
			const auto slashes = [](std::string text) { std::replace(text.begin(), text.end(), '\\', '/'); return text; };
			const std::string prefix = slashes(added) + "/";
			for (Py_ssize_t i = 0; names && i < PyList_Size(names); i++)
			{
				PyObject* name = PyList_GetItem(names, i);		// borrowed
				PyObject* module = PyDict_GetItem(modules, name);
				PyObject* file = module ? PyObject_GetAttrString(module, "__file__") : nullptr;
				const char* text = file && PyUnicode_Check(file) ? PyUnicode_AsUTF8AndSize(file, nullptr) : nullptr;
				if (text && slashes(text).rfind(prefix, 0) == 0)
					PyDict_DelItem(modules, name);
				Py_XDECREF(file);
				PyErr_Clear();
			}
			Py_XDECREF(names);
		}
		added = folder;
		if (PyObject* now = folder.empty() ? nullptr : PyUnicode_FromString(folder.c_str()))
		{
			PyList_Insert(path, 0, now);
			Py_DECREF(now);
		}
		PyErr_Clear();
	}

	void clear_steps(const void* key)
	{
		const auto it = g_scripts.find(key);
		if (it != g_scripts.end())
			it->second.steps.clear();
	}

	bool record_call(const void* key, void* function, void* argument)
	{
		std::string error;
		if (!tools(error))
			return false;
		const bool ok = trace(g_scripts[key], (PyObject*)function, (PyObject*)argument, 2000, error);
		if (!ok)
			Logger::error("Script step():\n" + error);
		return ok;
	}

	void set_paused(const void* key, bool paused)
	{
		Script& s = g_scripts[key];
		const double now = script_clock();
		if (paused && s.paused_since < 0.0)
			s.paused_since = now;
		else if (!paused && s.paused_since >= 0.0)
			s.shift += now - s.paused_since, s.paused_since = -1.0;
	}

	void hold_time(double seconds) { g_held += seconds; }

	bool paused(const void* key)
	{
		auto it = g_scripts.find(key);
		return it != g_scripts.end() && it->second.paused_since >= 0.0;
	}

	void record(const void* key, int limit)
	{
		g_scripts[key].record_limit = limit;
	}

	bool recording(const void* key)
	{
		auto it = g_scripts.find(key);
		return it != g_scripts.end() && it->second.record_limit > 0;
	}

	const std::vector<Step>* steps(const void* key)
	{
		auto it = g_scripts.find(key);
		return it != g_scripts.end() && !it->second.steps.empty() ? &it->second.steps : nullptr;
	}
#endif

	int risk(const std::vector<Finding>& findings)
	{
		int level = -1;
		for (const Finding& f : findings)
			level = std::max(level, f.level);
		return level;
	}
}
