// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// evisto_ui: a canvas with coordinates of its own (y up), its figures and the points dragged with the mouse

#include "script/pyui.h"
#include "script/pyscript.h"
#include "script/pyui_physics.h"
#include "model/widgets/content.h"

#ifdef EVISTO_PYTHON
#include "common/transform.h"
#include "view/shapes.h"
#include "gpu/camera.h"
#include "gpu/meshes.h"
#include "gpu/passes.h"
#include "gpu/scene.h"
#include "gpu/solid.h"
#include "script/saves.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <map>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iterator>

namespace pyscript
{
	#define KEYWORDS(f) (PyCFunction)(void (*)(void))f, METH_VARARGS | METH_KEYWORDS

	static constexpr double pi = 3.14159265358979;

	struct Vec { double x = 0.0, y = 0.0; };

	static struct
	{
		bool open = false;
		ImVec2 a, z;							// screen
		double x0 = 0.0, y1 = 0.0;				// coordinates of the top left corner
		double kx = 1.0, ky = 1.0;				// pixels per unit
		bool hovered = false, held = false;		// the whole canvas, when it takes the mouse
		ImVec2 cursor;							// where the layout goes on

		ImVec2 at(const Vec& p) const
		{
			// far points stay within the precision of a float
			const double x = a.x + (p.x - x0) * kx, y = a.y + (y1 - p.y) * ky;
			return ImVec2((float)std::clamp(x, -1e6, 1e6), (float)std::clamp(y, -1e6, 1e6));
		}
		Vec from(const ImVec2& s) const { return { x0 + (s.x - a.x) / kx, y1 - (s.y - a.y) / ky }; }
	} g;
	static ImVec2 g_drag;						// from the point grabbed to the mouse
	static GLFWwindow* g_mouse_window = nullptr;
	static const void* g_mouse_owner = nullptr;
	static bool g_mouse_requested = false;
	static bool g_restore_imgui_mouse = false;
	static double g_mouse_x = 0, g_mouse_y = 0;
	static double g_mouse_dx = 0, g_mouse_dy = 0;
	static const void* g_scene_owner = nullptr;		// script of the last scene3d(hover=True) of the frame
	static float g_scene_width = 0.0f;
	static bool g_scene_held = false;

	static void release_mouse()
	{
		if (g_mouse_owner)
		{
			glfwSetInputMode(g_mouse_window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
			if (g_restore_imgui_mouse)
				ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
		}
		g_mouse_owner = nullptr;
	}

	bool mouse_captured() { return g_mouse_owner != nullptr; }

	void begin_mouse_frame(GLFWwindow* window)
	{
		g_mouse_window = window;
		g_mouse_requested = false;
		g_scene_owner = nullptr;
		g_mouse_dx = g_mouse_dy = 0;
		if (!glfwGetWindowAttrib(window, GLFW_FOCUSED) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
		{
			release_mouse();
			g_mouse_window = nullptr;
		}
		else if (g_mouse_owner)
		{
			double x, y;
			glfwGetCursorPos(window, &x, &y);
			g_mouse_dx = x - g_mouse_x;
			g_mouse_dy = y - g_mouse_y;
			g_mouse_x = x;
			g_mouse_y = y;
		}
		// TEMPORARY: EVISTO_MOUSE_LOG=1 traces what the mouse sends
		static const bool trace = std::getenv("EVISTO_MOUSE_LOG") != nullptr;
		const float wheel = ImGui::GetIO().MouseWheel;
		if (trace && (wheel != 0.0f || g_mouse_dx != 0.0 || g_mouse_dy != 0.0))
			std::fprintf(stderr, "mouse: wheel %.3f delta %.1f %.1f at %.1f %.1f frame %.1f ms\n", wheel, g_mouse_dx, g_mouse_dy,
				g_mouse_x, g_mouse_y, ImGui::GetIO().DeltaTime * 1000.0f);
	}

	void end_mouse_frame()
	{
		if (!g_mouse_requested)
			release_mouse();
	}

	static bool finite(const Vec& p) { return std::isfinite(p.x) && std::isfinite(p.y); }

	// The widths are given as on a chart: they follow the font of the script
	static float pixels(double width) { return (float)width * ImGui::GetFontSize() / 16.0f; }

	static ImU32 color_of(const char* text, ImGuiCol fallback = ImGuiCol_Text)
	{
		ImVec4 c;
		return parse_color(text, c) ? ImGui::GetColorU32(c) : ImGui::GetColorU32(fallback);
	}

	static bool ready()
	{
		if (!g.open)
			value_error("no canvas is open: begin_canvas() first");
		return g.open;
	}

	// Reads a pair (x, y); on failure a Python error is set
	static bool read_point(PyObject* o, Vec& p)
	{
		std::vector<double> v;
		if (!read_numbers(o, v))
			return false;
		if (v.size() != 2)
			return value_error("a point is a pair (x, y)"), false;
		p = { v[0], v[1] };
		return true;
	}

	// Reads a sequence of pairs into points of the screen; the points at infinity are left out
	static bool read_points(PyObject* o, std::vector<ImVec2>& out)
	{
		PyObject* it = PyObject_GetIter(o);
		if (!it)
			return false;
		bool ok = true;
		while (PyObject* item = ok ? PyIter_Next(it) : nullptr)
		{
			Vec p;
			ok = read_point(item, p);
			Py_DECREF(item);
			if (ok && finite(p))
				out.push_back(g.at(p));
		}
		Py_DECREF(it);
		return ok && !PyErr_Occurred();
	}

	static void stroke(const std::vector<ImVec2>& points, bool closed, ImU32 color, double width, bool dashed)
	{
		if (points.size() > 1 && width > 0.0)
			view::stroke_path(ImGui::GetWindowDrawList(), points, closed, color, std::max(pixels(width), 1.0f),
				dashed ? model::ShapeWidget::Dash::Dashed : model::ShapeWidget::Dash::Solid);
	}

	// ---- Images ----

	static ImageSource g_images;
	void set_images(ImageSource source) { g_images = std::move(source); }

	struct Image
	{
		uint64_t id = 0;
		int width = 0, height = 0;
		ImVec2 uv0{ 0.0f, 0.0f }, uv1{ 1.0f, 1.0f };
		ImVec2 uv(float u, float v) const { return ImVec2(uv0.x + (uv1.x - uv0.x) * u, uv0.y + (uv1.y - uv0.y) * v); }
		ImTextureRef ref() const { return ImTextureRef((ImTextureID)id); }
	};

	// A file of the presentation, "@name" for the last picture of a pass, or "saved:name"; false with ValueError
	static bool read_image(const char* file, Image& image)
	{
		if (file[0] == '@')
		{
			gpu::PassTexture pass;
			if (!gpu::find_pass(file + 1, pass))
				return value_error((std::string("no pass is shown under the name ") + (file + 1)).c_str()), false;
			image = { (uint64_t)pass.texture, pass.width, pass.height, pass.uv0, pass.uv1 };
			return true;
		}
		if (g_images && g_images(file, image.id, image.width, image.height) && image.width > 0 && image.height > 0)
			return true;
		value_error((std::string("no image file ") + file).c_str());
		return false;
	}

	static ImU32 white(double opacity)
	{
		return ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, std::isfinite(opacity) ? (float)std::clamp(opacity, 0.0, 1.0) : 1.0f));
	}

	// image(file, width=1, opacity=1, button=False) -> True when clicked
	static PyObject* ui_image(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "file", "width", "opacity", "button", nullptr };
		const char* file;
		double width = 1.0, opacity = 1.0;
		int button = 0;
		Image image;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|ddp", (char**)keywords, &file, &width, &opacity, &button) || !read_image(file, image))
			return nullptr;
		if (!(width > 0.0 && width <= 1.0))
			return value_error("width is a part of the room left, above 0 and up to 1");
		const float w = std::max(ImGui::GetContentRegionAvail().x * (float)width, 1.0f);
		const ImVec2 size(w, std::max(w * image.height / image.width, 1.0f)), a = ImGui::GetCursorScreenPos(), b(a.x + size.x, a.y + size.y);
		bool clicked = false;
		if (button)
		{
			// the same file may be there several times: the place tells them apart
			const ImVec2 at = ImGui::GetCursorPos();
			ImGui::PushID(file);
			ImGui::PushID((int)at.x);
			ImGui::PushID((int)at.y);
			clicked = ImGui::InvisibleButton("##image", size);
			ImGui::PopID();
			ImGui::PopID();
			ImGui::PopID();
		}
		else
			ImGui::Dummy(size);
		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->AddImage(image.ref(), a, b, image.uv0, image.uv1, white(opacity));
		if (button && ImGui::IsItemHovered())
		{
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			dl->AddRect(a, b, ImGui::GetColorU32(ImGuiCol_ButtonHovered), 0.0f, 0, std::max(pixels(2.0), 1.0f));
		}
		return PyBool_FromLong(clicked);
	}

	// The images of a shader: files, or "@name" for the picture of a pass. False with an error set
	static bool read_inputs(PyObject* sequence, std::array<gpu::ShaderInput, 4>& inputs)
	{
		const Py_ssize_t n = PySequence_Size(sequence);
		if (n < 0 || n > 4)
		{
			value_error("images is a sequence of 4 image files at most");
			return false;
		}
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* item = PySequence_GetItem(sequence, i);
			const char* file = item ? PyUnicode_AsUTF8AndSize(item, nullptr) : nullptr;
			Image image;
			bool ok = file != nullptr;
			if (ok && file[0] == '@')
				inputs[i].pass = file + 1;
			else if (ok && (ok = read_image(file, image)))
				inputs[i].texture = (ImTextureID)image.id;
			Py_XDECREF(item);
			if (!ok)
				return false;
		}
		return true;
	}

	// shader(code, width=1, height=None, params=(), images=(), name=""): a picture computed on the graphics card, in the room of the layout
	static PyObject* ui_shader(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "code", "width", "height", "params", "images", "name", "repeat", nullptr };
		const char* code;
		double width = 1.0, height = 0.0;
		PyObject* h_obj = nullptr;
		PyObject* p_obj = nullptr;
		PyObject* i_obj = nullptr;
		const char* name = "";
		int repeat = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|dOOOsp", (char**)keywords, &code, &width, &h_obj, &p_obj, &i_obj, &name, &repeat))
			return nullptr;
		if (h_obj && !is_none(h_obj))
		{
			height = PyFloat_AsDouble(h_obj);
			if (PyErr_Occurred())
				return nullptr;
		}
		if (!(width > 0.0 && width <= 1.0))
			return value_error("width is a part of the room left, above 0 and up to 1");
		// param[0].w, then param[1] to param[7]
		std::array<float, 32> params{};
		if (p_obj)
		{
			const Py_ssize_t n = PySequence_Size(p_obj);
			if (n < 0 || n > 29)
				return value_error("params is a sequence of 29 numbers at most");
			for (Py_ssize_t i = 0; i < n; i++)
			{
				PyObject* item = PySequence_GetItem(p_obj, i);
				const double v = item ? PyFloat_AsDouble(item) : -1.0;
				Py_XDECREF(item);
				if (PyErr_Occurred())
					return nullptr;
				params[3 + i] = (float)v;
			}
		}
		std::array<gpu::ShaderInput, 4> inputs{};
		if (i_obj && !read_inputs(i_obj, inputs))
			return nullptr;
		const float w = std::max(ImGui::GetContentRegionAvail().x * (float)width, 1.0f);
		const ImVec2 size(w, height > 0.0 ? std::max(pixels(height), 1.0f) : w), a = ImGui::GetCursorScreenPos(), b(a.x + size.x, a.y + size.y);
		// one picture per place in the window
		const ImVec2 at = ImGui::GetCursorPos();
		const void* key = reinterpret_cast<const void*>((uintptr_t)ImGui::GetID((int)(at.x * 8192.0f + at.y)));
		ImGui::Dummy(size);
		const std::string error = gpu::draw_shader(ImGui::GetWindowDrawList(), a, b, code, params, ImGui::GetTime(), key, inputs, name, repeat != 0);
		if (!error.empty())
			return value_error(error.c_str());
		return none();
	}

	static bool known_samples(int n) { return n == 1 || n == 2 || n == 4 || n == 8; }

	// mesh(shape="cube", width=1, height=None, turn=0, tilt=0.5, color=, accent=, background=, detail=5, seed=1,
	// image=None, shader=None, params=(), distance=4, eye=None, target=(0, 0, 0), fov=45, instances=None): a solid in space
	static gpu::SolidPick* view_pick = nullptr;		// the pick asked by the call going on

	static PyObject* ui_mesh(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "shape", "width", "height", "turn", "tilt", "color", "accent", "background", "detail", "seed", "image", "shader", "params", "distance", "eye", "target", "fov", "instances", "camera", "path", "at", "smooth", "images", "name", "hover", "samples", nullptr };
		PyObject* shape = nullptr;
		PyObject* h_obj = nullptr;
		double width = 1.0, height = 0.0, turn = 0.0, tilt = 0.5;
		const char* colors[3] = {};
		gpu::SolidView view;
		const char* file = nullptr;
		const char* code = nullptr;
		PyObject* p_obj = nullptr;
		PyObject* e_obj = nullptr;
		PyObject* t_obj = nullptr;
		PyObject* n_obj = nullptr;
		double distance = 4.0, fov = 45.0;
		std::array<float, 3> eye{};
		std::vector<float> instances;
		const char* kind = "orbit";
		PyObject* path_obj = nullptr;
		double progress = 0.0, smooth = 0.0;
		PyObject* i_obj = nullptr;
		const char* pass_name = "";
		int hover = 0;
		Image image;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|OdOddzzziizzOdOOdOsOddOspi", (char**)keywords, &shape, &width, &h_obj, &turn, &tilt,
				&colors[0], &colors[1], &colors[2], &view.detail, &view.seed, &file, &code, &p_obj, &distance, &e_obj, &t_obj, &fov, &n_obj, &kind, &path_obj, &progress, &smooth, &i_obj, &pass_name, &hover, &view.samples))
			return nullptr;
		if (!known_samples(view.samples))
			return value_error("samples is 1, 2, 4 or 8");
		if (h_obj && !is_none(h_obj))
		{
			height = PyFloat_AsDouble(h_obj);
			if (PyErr_Occurred())
				return nullptr;
		}
		if (!(width > 0.0 && width <= 1.0))
			return value_error("width is a part of the room left, above 0 and up to 1");
		uint32_t* const into[] = { &view.color, &view.accent, &view.background };
		for (int i = 0; i < 3; i++)
		{
			ImVec4 c;
			if (!colors[i])
				continue;
			if (!parse_color(colors[i], c))
				return value_error("a colour is \"#RRGGBB\" or \"#RRGGBBAA\"");
			const ImU32 u = ImGui::ColorConvertFloat4ToU32(c);
			*into[i] = (u & 0xFF) << 24 | (u & 0xFF00) << 8 | (u & 0xFF0000) >> 8 | u >> 24;
		}
		view.turn = std::isfinite(turn) ? (float)std::fmod(turn, 1.0) : 0.0f;
		view.tilt = std::isfinite(tilt) ? (float)std::clamp(tilt, 0.0, 1.0) : 0.5f;
		// image= is the first of images=
		if (i_obj && !is_none(i_obj) && !read_inputs(i_obj, view.images))
			return nullptr;
		if (file && file[0] == '@')
			view.images[0].pass = file + 1;
		else if (file)
		{
			if (!read_image(file, image))
				return nullptr;
			view.images[0].texture = (ImTextureID)image.id;
		}
		view.name = pass_name;
		if (code)
			view.code = code, view.time = ImGui::GetTime();
		if (p_obj && !is_none(p_obj))
		{
			const Py_ssize_t n = PySequence_Size(p_obj);
			if (n < 0 || n > 4)
				return value_error("params is a sequence of 4 numbers at most");
			for (Py_ssize_t i = 0; i < n; i++)
			{
				PyObject* item = PySequence_GetItem(p_obj, i);
				view.params[i] = item ? (float)PyFloat_AsDouble(item) : 0.0f;
				Py_XDECREF(item);
				if (PyErr_Occurred())
					return nullptr;
			}
		}
		int camera = -1;
		const char* const cameras[] = { "orbit", "iso", "fps" };
		for (int i = 0; i < 3; i++)
			if (std::strcmp(kind, cameras[i]) == 0)
				camera = i;
		if (camera < 0)
			return value_error("camera is \"orbit\", \"iso\" or \"fps\"");
		view.distance = std::isfinite(distance) ? (float)std::clamp(distance, 0.1, 80.0) : 4.0f;
		view.fov = std::isfinite(fov) ? (float)fov : 45.0f;
		// a sequence of `least` to `most` numbers into `out`
		auto numbers = [](PyObject* sequence, float* out, Py_ssize_t least, Py_ssize_t most) {
			const Py_ssize_t n = PySequence_Size(sequence);
			if (n < least || n > most)
				return false;
			for (Py_ssize_t i = 0; i < n; i++)
			{
				PyObject* item = PySequence_GetItem(sequence, i);
				out[i] = item ? (float)PyFloat_AsDouble(item) : 0.0f;
				Py_XDECREF(item);
			}
			return !PyErr_Occurred();
		};
		if (t_obj && !is_none(t_obj) && !numbers(t_obj, view.target.data(), 3, 3))
			return value_error("target is (x, y, z)");
		if (e_obj && !is_none(e_obj))
		{
			if (!numbers(e_obj, eye.data(), 3, 3))
				return value_error("eye is (x, y, z)");
			view.eye = &eye;
		}
		if (n_obj && !is_none(n_obj))
		{
			const Py_ssize_t n = PySequence_Size(n_obj);
			if (n < 0 || n > 20000)
				return value_error("instances is a list of 20000 places at most");
			for (Py_ssize_t i = 0; i < n; i++)
			{
				float place[5] = { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };
				PyObject* item = PySequence_GetItem(n_obj, i);
				const bool ok = item && numbers(item, place, 3, 5);
				Py_XDECREF(item);
				if (!ok)
					return value_error("an instance is (x, y, z), then its scale and its turn if wanted");
				instances.insert(instances.end(), place, place + 5);
			}
			view.instances = &instances;
		}
		// a camera path: the eye at each step, or (eye, target); `at` goes along it from 0 to 1
		if (path_obj && !is_none(path_obj))
		{
			const Py_ssize_t n = PySequence_Size(path_obj);
			if (n < 2 || n > 200)
				return value_error("path is a list of 2 to 200 camera places");
			std::vector<gpu::CameraStep> steps((size_t)n);
			for (Py_ssize_t i = 0; i < n; i++)
			{
				gpu::CameraStep& step = steps[i];
				std::copy(view.target.begin(), view.target.end(), step.begin() + 3);
				PyObject* item = PySequence_GetItem(path_obj, i);
				bool ok = item != nullptr;
				if (ok && PySequence_Size(item) == 2)
				{
					PyObject* from = PySequence_GetItem(item, 0);
					PyObject* to = PySequence_GetItem(item, 1);
					ok = from && to && numbers(from, step.data(), 3, 3) && numbers(to, step.data() + 3, 3, 3);
					Py_XDECREF(from);
					Py_XDECREF(to);
				}
				else if (ok)
					ok = numbers(item, step.data(), 3, 3);
				Py_XDECREF(item);
				if (!ok)
					return value_error("a step of the path is (x, y, z), or ((x, y, z), (x, y, z)) for the eye and the target");
			}
			gpu::camera_on_path(steps, (float)progress, view, eye);
		}
		// a name, or the corners of triangles
		std::vector<float> points;
		if (const char* name = shape ? PyUnicode_AsUTF8AndSize(shape, nullptr) : "cube")
		{
			const char* const names[] = { "cube", "sphere", "torus", "relief" };
			view.shape = -1;
			for (int i = 0; i < 4; i++)
				if (std::strcmp(name, names[i]) == 0)
					view.shape = i;
			if (view.shape < 0)
				return value_error("shape is \"cube\", \"sphere\", \"torus\", \"relief\" or a list of points (x, y, z)");
		}
		else
		{
			PyErr_Clear();
			const Py_ssize_t n = PySequence_Size(shape);
			if (n < 3 || n % 3 != 0 || n > 60000)
				return value_error("points come in threes, one triangle each, 60000 at most");
			points.reserve((size_t)n * 5);
			for (Py_ssize_t i = 0; i < n; i++)
			{
				PyObject* point = PySequence_GetItem(shape, i);
				// (x, y, z), or (x, y, z, u, v)
				const Py_ssize_t values = point ? PySequence_Size(point) : 0;
				if (point && values != 3 && values != 5)
				{
					Py_XDECREF(point);
					return value_error("a point is (x, y, z) or (x, y, z, u, v)");
				}
				for (int k = 0; point && k < 5; k++)
				{
					if (k >= values)
					{
						points.push_back(-1.0f);
						continue;
					}
					PyObject* item = PySequence_GetItem(point, k);
					points.push_back(item ? (float)PyFloat_AsDouble(item) : 0.0f);
					Py_XDECREF(item);
				}
				Py_XDECREF(point);
				if (PyErr_Occurred())
					return nullptr;
			}
			view.points = &points;
		}
		const float w = std::max(ImGui::GetContentRegionAvail().x * (float)width, 1.0f);
		const ImVec2 size(w, height > 0.0 ? std::max(pixels(height), 1.0f) : w), a = ImGui::GetCursorScreenPos(), b(a.x + size.x, a.y + size.y);
		const ImVec2 at = ImGui::GetCursorPos();
		const void* key = reinterpret_cast<const void*>((uintptr_t)ImGui::GetID((int)(at.x * 8192.0f + at.y)));
		gpu::follow_camera(key, (float)smooth, view, eye);
		// the mouse and the keys drive the camera once the solid is clicked, unless the script places it itself
		// a click which did not drag picks what is under it; with `hover`, the pointer does, and the left button is the script's
		gpu::SolidPick pick;
		bool pressed = false;
		auto clicked_here = [&pick, &pressed, hover] {
			const ImGuiIO& io = ImGui::GetIO();
			if (hover)
			{
				pressed = ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
				if (ImGui::IsItemHovered() || pressed)
					pick.at = io.MousePos, view_pick = &pick;
			}
			else if (ImGui::IsItemDeactivated() && ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Left)
				&& io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < io.MouseDragThreshold * io.MouseDragThreshold)
				pick.at = io.MousePos, view_pick = &pick;
		};
		view_pick = nullptr;
		if (view.eye)
		{
			ImGui::PushID(key);
			ImGui::InvisibleButton("##solid", size);
			clicked_here();
			ImGui::PopID();
		}
		else
		{
			static std::map<const void*, CameraState> states;
			static const void* clicked = nullptr;
			ImGui::PushID(key);
			ImGui::InvisibleButton("##solid", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
			const bool held = ImGui::IsItemActive(), over = ImGui::IsItemHovered();
			clicked_here();
			if (ImGui::IsItemActivated())
				clicked = key;
			else if (clicked == key && !over && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)))
				clicked = nullptr;
			CameraState& state = states[key];
			if (clicked == key)
			{
				gpu::SolidView seen = view;
				CameraState copy = state;
				gpu::place_camera((gpu::SolidCamera)camera, copy, seen);
				gpu::drive_camera((gpu::SolidCamera)camera, state, seen, size.y, held && !(hover && ImGui::IsMouseDown(ImGuiMouseButton_Left)), over);
				ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
				ImGui::SetNextFrameWantCaptureKeyboard(true);
			}
			ImGui::PopID();
			gpu::place_camera((gpu::SolidCamera)camera, state, view);
		}
		view.pick = view_pick;
		const std::string error = gpu::draw_solid(ImGui::GetWindowDrawList(), a, b, view, key);
		if (!error.empty())
			return value_error(error.c_str());
		if (pick.instance >= 0 && hover)
			return Py_BuildValue("(idddN)", pick.instance, pick.point[0], pick.point[1], pick.point[2], PyBool_FromLong(pressed));
		if (pick.instance >= 0)
			return Py_BuildValue("(iddd)", pick.instance, pick.point[0], pick.point[1], pick.point[2]);
		return none();
	}

	// read(name, places) -> [(r, g, b, a), ...]: the values of a pass at places (u, v), or None before its first picture
	static PyObject* ui_read(PyObject*, PyObject* args)
	{
		const char* name;
		PyObject* sequence;
		if (!PyArg_ParseTuple(args, "sO", &name, &sequence))
			return nullptr;
		const Py_ssize_t n = PySequence_Size(sequence);
		if (n < 0 || n > 10000)
			return value_error("places is a list of 10000 (u, v) at most");
		std::vector<std::array<float, 2>> places((size_t)n);
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* item = PySequence_GetItem(sequence, i);
			for (int k = 0; item && k < 2; k++)
			{
				PyObject* number = PySequence_GetItem(item, k);
				places[i][k] = number ? (float)PyFloat_AsDouble(number) : 0.0f;
				Py_XDECREF(number);
			}
			Py_XDECREF(item);
			if (PyErr_Occurred())
				return nullptr;
		}
		std::vector<std::array<float, 4>> values;
		if (!gpu::read_pass(name, places, values))
			return none();
		PyObject* list = PyList_New(n);
		for (Py_ssize_t i = 0; list && i < n; i++)
			PyList_SetItem(list, i, Py_BuildValue("(dddd)", values[i][0], values[i][1], values[i][2], values[i][3]));
		return list;
	}

	// save_picture(name, scene): the last picture of a pass, kept with what the scripts save
	static PyObject* ui_save_picture(PyObject*, PyObject* args)
	{
		const char *name, *scene;
		if (!PyArg_ParseTuple(args, "ss", &name, &scene))
			return nullptr;
		const std::string folder = saves::folder();
		const std::string why = folder.empty() ? "save the presentation first: what its scripts save goes with it" : saves::refusal(name);
		if (!why.empty())
			return value_error(why.c_str());
		std::vector<unsigned char> rgba, png;
		int width = 0, height = 0;
		if (!gpu::copy_pass(scene, rgba, width, height))
			return PyBool_FromLong(false);				// not drawn yet
		stbi_write_png_to_func([](void* to, void* data, int size) {
			auto& out = *static_cast<std::vector<unsigned char>*>(to);
			out.insert(out.end(), static_cast<unsigned char*>(data), static_cast<unsigned char*>(data) + size);
		}, &png, width, height, 4, rgba.data(), width * 4);
		if (png.empty() || !saves::save_picture(folder, name, png))
			return value_error("the picture cannot be written: is the disk full or protected?");
		return PyBool_FromLong(true);
	}

	// gpu_time(scene=None) -> milliseconds
	static PyObject* ui_gpu_time(PyObject*, PyObject* args)
	{
		const char* scene = nullptr;
		if (!PyArg_ParseTuple(args, "|z", &scene))
			return nullptr;
		return PyFloat_FromDouble(gpu::card_time(scene ? scene : ""));
	}

	// sprite(file, center, width=1, height=None, angle=0, flip=False, part=None, opacity=1): on the canvas, in its units
	static PyObject* ui_sprite(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "file", "center", "width", "height", "angle", "flip", "part", "opacity", nullptr };
		const char* file;
		PyObject* c_obj = nullptr;
		PyObject* h_obj = nullptr;
		PyObject* part_obj = nullptr;
		double width = 1.0, angle = 0.0, opacity = 1.0;
		int flip = 0;
		Vec c;
		Image image;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|dOdpOd", (char**)keywords, &file, &c_obj, &width, &h_obj, &angle, &flip, &part_obj, &opacity)
			|| !ready() || !read_point(c_obj, c) || !read_image(file, image))
			return nullptr;
		// one picture of a sheet: its column and its row go round, so a counter is enough to animate it
		double cell_w = image.width, cell_h = image.height, left = 0.0, top = 0.0;
		if (part_obj && !is_none(part_obj))
		{
			std::vector<double> v;
			if (!read_numbers(part_obj, v))
				return nullptr;
			if (v.size() != 4 || !std::all_of(v.begin(), v.end(), [](double n) { return std::isfinite(n); }) || v[2] < 1.0 || v[3] < 1.0)
				return value_error("part is (column, row, columns, rows)");
			const double columns = std::floor(v[2]), rows = std::floor(v[3]);
			auto wrap = [](double n, double count) { n = std::fmod(std::floor(n), count); return n < 0.0 ? n + count : n; };
			cell_w /= columns, cell_h /= rows;
			left = wrap(v[0], columns) * cell_w, top = wrap(v[1], rows) * cell_h;
		}
		double height = width * cell_h / cell_w;
		if (h_obj && !is_none(h_obj))
		{
			height = PyFloat_AsDouble(h_obj);
			if (PyErr_Occurred())
				return nullptr;
		}
		if (!finite(c) || !std::isfinite(width) || !std::isfinite(height) || !std::isfinite(angle))
			return none();
		// half a pixel inside the part, for its neighbours not to show through
		const double inset = part_obj && !is_none(part_obj) ? 0.5 : 0.0;
		float u0 = (float)((left + inset) / image.width), u1 = (float)((left + cell_w - inset) / image.width);
		const float v0 = (float)((top + inset) / image.height), v1 = (float)((top + cell_h - inset) / image.height);
		if (flip)
			std::swap(u0, u1);
		const double cs = std::cos(angle), sn = std::sin(angle), hw = width * 0.5, hh = height * 0.5;
		auto corner = [&](double x, double y) { return g.at({ c.x + x * cs - y * sn, c.y + x * sn + y * cs }); };
		ImGui::GetWindowDrawList()->AddImageQuad(image.ref(), corner(-hw, hh), corner(hw, hh), corner(hw, -hh), corner(-hw, -hh),
			image.uv(u0, v0), image.uv(u1, v0), image.uv(u1, v1), image.uv(u0, v1), white(opacity));
		return none();
	}

	// ---- Canvas ----

	// Closes the canvas, also when the script has failed to do it
	void close_canvas()
	{
		if (!g.open)
			return;
		ImGui::PopClipRect();
		g.open = false;
		// the canvas is submitted again: it stays the last item, the one an overlay covers
		ImGui::SetCursorScreenPos(g.a);
		ImGui::Dummy(ImVec2(g.z.x - g.a.x, g.z.y - g.a.y));
	}

	bool canvas_open() { return g.open; }

	// 1, 2 or 5 times a power of ten, at least `least`
	static double round_step(double least)
	{
		const double p = std::pow(10.0, std::floor(std::log10(least))), m = least / p;
		return p * (m <= 1.0 ? 1.0 : m <= 2.0 ? 2.0 : m <= 5.0 ? 5.0 : 10.0);
	}

	// Lines and axes of the canvas, with rounded graduations
	static void draw_grid(bool grid, bool axes)
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const float size = ImGui::GetFontSize() * 0.7f;
		const ImU32 thin = ImGui::GetColorU32(ImGuiCol_Text, 0.1f), strong = ImGui::GetColorU32(ImGuiCol_Text, 0.45f), text = ImGui::GetColorU32(ImGuiCol_Text, 0.6f);
		const ImVec2 origin = g.at({ 0.0, 0.0 });
		const float line = std::max(pixels(1.0), 1.0f);
		for (int axis = 0; axis < 2; axis++)
		{
			const double k = axis ? g.ky : g.kx, lo = axis ? g.y1 - (g.z.y - g.a.y) / k : g.x0, hi = axis ? g.y1 : g.x0 + (g.z.x - g.a.x) / k;
			const double step = round_step(size * 3.5 / k);
			for (double i = std::ceil(lo / step); i * step <= hi; i += 1.0)
			{
				const ImVec2 p = g.at(axis ? Vec{ 0.0, i * step } : Vec{ i * step, 0.0 });
				if (grid)
					dl->AddLine(axis ? ImVec2(g.a.x, p.y) : ImVec2(p.x, g.a.y), axis ? ImVec2(g.z.x, p.y) : ImVec2(p.x, g.z.y), thin, line);
				if (!axes || i == 0.0)
					continue;
				char label[32];
				std::snprintf(label, sizeof(label), "%.6g", i * step);
				const ImVec2 t = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, label);
				// beside its axis, which stays on the border when it is out of the view
				const float x = std::clamp(origin.x, g.a.x + t.x + size * 0.6f, g.z.x), y = std::clamp(origin.y, g.a.y, g.z.y - t.y * 1.2f);
				dl->AddText(nullptr, size, axis ? ImVec2(x - t.x - size * 0.3f, p.y - t.y * 0.5f) : ImVec2(p.x - t.x * 0.5f, y + size * 0.15f), text, label);
			}
		}
		if (axes)
		{
			dl->AddLine(ImVec2(g.a.x, origin.y), ImVec2(g.z.x, origin.y), strong, line);
			dl->AddLine(ImVec2(origin.x, g.a.y), ImVec2(origin.x, g.z.y), strong, line);
		}
	}

	// begin_canvas(x_range=(-10, 10), y_range=None, height=None, grid=False, axes=False, background=None, equal=True, mouse=False)
	static PyObject* ui_begin_canvas(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "x_range", "y_range", "height", "grid", "axes", "background", "equal", "mouse", "over", nullptr };
		PyObject* x_range = nullptr;
		PyObject* y_range = nullptr;
		PyObject* height_obj = nullptr;
		const char* background = nullptr;
		int grid = 0, axes = 0, equal = 1, mouse = 0, over = 0;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|OOOppzppp", (char**)keywords, &x_range, &y_range, &height_obj, &grid, &axes, &background, &equal, &mouse, &over))
			return nullptr;
		if (over && mouse)
			return value_error("the item under a canvas drawn over it keeps the mouse");
		close_canvas();									// a canvas left open by the script
		double x0 = -10.0, x1 = 10.0, y0 = 0.0, y1 = 0.0;
		read_range(x_range, x0, x1);
		const bool has_y = read_range(y_range, y0, y1);
		if (!(x1 > x0) || (has_y && !(y1 > y0)) || !std::isfinite(x1 - x0) || !std::isfinite(y1 - y0))
			return value_error("a range is (low, high), with low < high");
		const ImVec2 room = ImGui::GetContentRegionAvail();
		const float line = ImGui::GetFontSize();
		float w = std::max(room.x, 1.0f), h = room.y;								// down to the bottom of the widget
		if (height_obj && !is_none(height_obj))
		{
			h = w * (float)PyFloat_AsDouble(height_obj);
			if (PyErr_Occurred())
				return nullptr;
		}
		h = std::max(h, line * 2.0f);
		if (over)										// in the place of the preceding item, which stays seen
		{
			const ImVec2 covered = ImGui::GetItemRectSize();
			ImGui::SetCursorScreenPos(ImGui::GetItemRectMin());
			w = std::max(covered.x, 1.0f), h = std::max(covered.y, 1.0f);
		}
		g.a = ImGui::GetCursorScreenPos(), g.z = ImVec2(g.a.x + w, g.a.y + h);
		g.kx = w / (x1 - x0);
		g.ky = !equal && has_y ? h / (y1 - y0) : g.kx;
		if (equal && has_y)
			g.kx = g.ky = std::min(g.kx, h / (y1 - y0));	// both ranges are in view, centred
		g.x0 = (x0 + x1) * 0.5 - w * 0.5 / g.kx;
		g.y1 = (y0 + y1) * 0.5 + h * 0.5 / g.ky;
		g.hovered = g.held = false;
		if (mouse)
		{
			ImGui::SetNextItemAllowOverlap();				// the points come first
			ImGui::InvisibleButton("##canvas", ImVec2(w, h));
			g.hovered = ImGui::IsItemHovered(), g.held = ImGui::IsItemActive();
		}
		else
			ImGui::Dummy(ImVec2(w, h));
		g.cursor = ImGui::GetCursorScreenPos();
		g.open = true;
		ImGui::PushClipRect(g.a, g.z, true);
		ImVec4 c;
		if (parse_color(background, c))
			ImGui::GetWindowDrawList()->AddRectFilled(g.a, g.z, ImGui::GetColorU32(c), ImGui::GetStyle().FrameRounding);
		if (grid || axes)
			draw_grid(grid != 0, axes != 0);
		return none();
	}

	static PyObject* ui_end_canvas(PyObject*, PyObject*)
	{
		close_canvas();
		return none();
	}

	// view() -> (x0, x1, y0, y1), what the canvas shows
	static PyObject* ui_view(PyObject*, PyObject*)
	{
		if (!ready())
			return nullptr;
		const Vec p = g.from(g.a), q = g.from(g.z);
		return Py_BuildValue("(dddd)", p.x, q.x, q.y, p.y);
	}

	// ---- Figures ----

	// segment(a, b, color=None, width=2, dashed=False)
	static PyObject* ui_segment(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "a", "b", "color", "width", "dashed", nullptr };
		PyObject *a_obj = nullptr, *b_obj = nullptr;
		const char* color = nullptr;
		double width = 2.0;
		int dashed = 0;
		Vec a, b;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "OO|zdp", (char**)keywords, &a_obj, &b_obj, &color, &width, &dashed)
			|| !ready() || !read_point(a_obj, a) || !read_point(b_obj, b))
			return nullptr;
		if (finite(a) && finite(b))
			stroke({ g.at(a), g.at(b) }, false, color_of(color), width, dashed != 0);
		return none();
	}

	// straight(a, b, color=None, width=2, dashed=False): the whole line through two points
	static PyObject* ui_straight(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "a", "b", "color", "width", "dashed", nullptr };
		PyObject *a_obj = nullptr, *b_obj = nullptr;
		const char* color = nullptr;
		double width = 2.0;
		int dashed = 0;
		Vec a, b;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "OO|zdp", (char**)keywords, &a_obj, &b_obj, &color, &width, &dashed)
			|| !ready() || !read_point(a_obj, a) || !read_point(b_obj, b))
			return nullptr;
		const double ux = (b.x - a.x) * g.kx, uy = (a.y - b.y) * g.ky, d = std::hypot(ux, uy);
		if (!std::isfinite(d) || d < 1e-9 || !finite(a))
			return none();
		// around the point of the line nearest to the centre of the canvas
		const double px = g.a.x + (a.x - g.x0) * g.kx, py = g.a.y + (g.y1 - a.y) * g.ky, cx = (g.a.x + g.z.x) * 0.5, cy = (g.a.y + g.z.y) * 0.5;
		const double t = ((cx - px) * ux + (cy - py) * uy) / (d * d), reach = (g.z.x - g.a.x + g.z.y - g.a.y) / d;
		auto on = [&](double s) { return ImVec2((float)std::clamp(px + ux * s, -1e6, 1e6), (float)std::clamp(py + uy * s, -1e6, 1e6)); };
		stroke({ on(t - reach), on(t + reach) }, false, color_of(color), width, dashed != 0);
		return none();
	}

	// polyline(points, color=None, width=2, closed=False, dashed=False)
	static PyObject* ui_polyline(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "points", "color", "width", "closed", "dashed", nullptr };
		PyObject* points_obj = nullptr;
		const char* color = nullptr;
		double width = 2.0;
		int closed = 0, dashed = 0;
		std::vector<ImVec2> points;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|zdpp", (char**)keywords, &points_obj, &color, &width, &closed, &dashed)
			|| !ready() || !read_points(points_obj, points))
			return nullptr;
		stroke(points, closed != 0, color_of(color), width, dashed != 0);
		return none();
	}

	// polygon(points, fill=None, color=None, width=2)
	static PyObject* ui_polygon(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "points", "fill", "color", "width", nullptr };
		PyObject* points_obj = nullptr;
		const char* fill = nullptr;
		const char* color = nullptr;
		double width = 2.0;
		std::vector<ImVec2> points;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|zzd", (char**)keywords, &points_obj, &fill, &color, &width)
			|| !ready() || !read_points(points_obj, points))
			return nullptr;
		if (fill && points.size() > 2)
			view::fill_path(ImGui::GetWindowDrawList(), points, color_of(fill), true);
		if (color || !fill)
			stroke(points, true, color_of(color), width, false);
		return none();
	}

	// Arc from an angle to another, with more segments as it gets larger; the radii are in pixels
	static std::vector<ImVec2> arc_points(const Vec& c, double rx, double ry, double from, double to)
	{
		const double size = std::max(rx, ry), turn = std::fabs(to - from);
		const int n = (int)std::clamp(turn * std::sqrt(std::max(size, 1.0)) * 1.2, 8.0, 720.0);
		const ImVec2 o = g.at(c);
		std::vector<ImVec2> out;
		for (int i = 0; i <= n; i++)
		{
			const double t = from + (to - from) * i / n;
			out.push_back(ImVec2(o.x + (float)(rx * std::cos(t)), o.y - (float)(ry * std::sin(t))));
		}
		return out;
	}

	// circle(center, radius, color=None, width=2, fill=None, dashed=False)
	static PyObject* ui_circle(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "center", "radius", "color", "width", "fill", "dashed", nullptr };
		PyObject* c_obj = nullptr;
		double r = 1.0, width = 2.0;
		const char* color = nullptr;
		const char* fill = nullptr;
		int dashed = 0;
		Vec c;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "Od|zdzp", (char**)keywords, &c_obj, &r, &color, &width, &fill, &dashed)
			|| !ready() || !read_point(c_obj, c))
			return nullptr;
		r = std::fabs(r);
		if (!finite(c) || !std::isfinite(r) || r * g.kx > 1e6)
			return none();
		std::vector<ImVec2> points = arc_points(c, r * g.kx, r * g.ky, 0.0, 2.0 * pi);
		points.pop_back();
		if (fill)
			view::fill_path(ImGui::GetWindowDrawList(), points, color_of(fill), true);
		if (color || !fill)
			stroke(points, true, color_of(color), width, dashed != 0);
		return none();
	}

	// arc(center, radius, start, end, color=None, width=2): counterclockwise, in radians
	static PyObject* ui_arc(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "center", "radius", "start", "end", "color", "width", nullptr };
		PyObject* c_obj = nullptr;
		double r = 1.0, from = 0.0, to = 0.0, width = 2.0;
		const char* color = nullptr;
		Vec c;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "Oddd|zd", (char**)keywords, &c_obj, &r, &from, &to, &color, &width)
			|| !ready() || !read_point(c_obj, c))
			return nullptr;
		r = std::fabs(r);
		if (finite(c) && std::isfinite(r) && std::isfinite(to - from) && r * g.kx < 1e6)
			stroke(arc_points(c, r * g.kx, r * g.ky, from, to), false, color_of(color), width, false);
		return none();
	}

	static void label_at(const ImVec2& p, const char* text, ImU32 color, float size, const ImVec2& anchor)
	{
		const ImVec2 t = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
		ImGui::GetWindowDrawList()->AddText(nullptr, size, ImVec2(p.x - t.x * anchor.x, p.y - t.y * anchor.y), color, text);
	}

	// angle(a, vertex, b, color=None, size=1, text=None): the mark of the angle, a square when it is right
	static PyObject* ui_angle(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "a", "vertex", "b", "color", "size", "text", nullptr };
		PyObject *a_obj = nullptr, *v_obj = nullptr, *b_obj = nullptr;
		const char* color = nullptr;
		const char* text = nullptr;
		double size = 1.0;
		Vec a, v, b;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "OOO|zdz", (char**)keywords, &a_obj, &v_obj, &b_obj, &color, &size, &text)
			|| !ready() || !read_point(a_obj, a) || !read_point(v_obj, v) || !read_point(b_obj, b))
			return nullptr;
		const double a0 = std::atan2((a.y - v.y) * g.ky, (a.x - v.x) * g.kx), a1 = std::atan2((b.y - v.y) * g.ky, (b.x - v.x) * g.kx);
		const double turn = std::remainder(a1 - a0, 2.0 * pi);
		if (!std::isfinite(turn) || !finite(v))
			return none();
		const double r = ImGui::GetFontSize() * 0.9 * size;
		const ImVec2 o = g.at(v);
		auto at = [&](double t, double d) { return ImVec2(o.x + (float)(d * std::cos(t)), o.y - (float)(d * std::sin(t))); };
		if (std::fabs(std::fabs(turn) - pi * 0.5) < 1e-3)
			stroke({ at(a0, r * 0.75), at(a0 + turn * 0.5, r * 0.75 * std::sqrt(2.0)), at(a1, r * 0.75) }, false, color_of(color), 2.0, false);
		else
			stroke(arc_points(v, r, r, a0, a0 + turn), false, color_of(color), 2.0, false);
		if (text)
			label_at(at(a0 + turn * 0.5, r + ImGui::GetFontSize() * 0.9), text, color_of(color), ImGui::GetFontSize() * 0.8f, ImVec2(0.5f, 0.5f));
		return none();
	}

	// arrow(a, b, color=None, width=2)
	static PyObject* ui_arrow(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "a", "b", "color", "width", nullptr };
		PyObject *a_obj = nullptr, *b_obj = nullptr;
		const char* color = nullptr;
		double width = 2.0;
		Vec a, b;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "OO|zd", (char**)keywords, &a_obj, &b_obj, &color, &width)
			|| !ready() || !read_point(a_obj, a) || !read_point(b_obj, b))
			return nullptr;
		if (!finite(a) || !finite(b))
			return none();
		model::ShapeWidget s;
		s.set_kind(model::ShapeWidget::Kind::Arrow);
		view::stroke_with_heads(ImGui::GetWindowDrawList(), { g.at(a), g.at(b) }, s, color_of(color), std::max(pixels(width), 1.0f));
		return none();
	}

	// label(text, p, color=None, size=1, align="center"): center, left, right, above or below the point
	static PyObject* ui_label(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "text", "p", "color", "size", "align", nullptr };
		const char* text = nullptr;
		PyObject* p_obj = nullptr;
		const char* color = nullptr;
		const char* align = "center";
		double size = 1.0;
		Vec p;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|zds", (char**)keywords, &text, &p_obj, &color, &size, &align)
			|| !ready() || !read_point(p_obj, p))
			return nullptr;
		const float px = ImGui::GetFontSize() * (float)std::clamp(size, 0.1, 20.0), gap = px * 0.4f;
		ImVec2 at = g.at(p), anchor(0.5f, 0.5f);
		if (!std::strcmp(align, "left"))
			anchor.x = 1.0f, at.x -= gap;
		else if (!std::strcmp(align, "right"))
			anchor.x = 0.0f, at.x += gap;
		else if (!std::strcmp(align, "above"))
			anchor.y = 1.0f, at.y -= gap;
		else if (!std::strcmp(align, "below"))
			anchor.y = 0.0f, at.y += gap;
		else if (std::strcmp(align, "center"))
			return value_error("align is center, left, right, above or below");
		if (finite(p))
			label_at(at, text, color_of(color), px, anchor);
		return none();
	}

	// dot(p, color=None, size=4, label=None)
	static PyObject* ui_dot(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "p", "color", "size", "label", nullptr };
		PyObject* p_obj = nullptr;
		const char* color = nullptr;
		const char* label = nullptr;
		double size = 4.0;
		Vec p;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|zdz", (char**)keywords, &p_obj, &color, &size, &label)
			|| !ready() || !read_point(p_obj, p))
			return nullptr;
		if (!finite(p))
			return none();
		const ImVec2 c = g.at(p);
		const float r = pixels(size);
		ImGui::GetWindowDrawList()->AddCircleFilled(c, r, color_of(color));
		if (label)
			label_at(ImVec2(c.x + r * 1.3f, c.y - r * 0.8f), label, color_of(color), ImGui::GetFontSize(), ImVec2(0.0f, 1.0f));
		return none();
	}

	// cells(values, columns, palette, low=None, high=None): a grid of coloured cells, the first row on top, between two
	// corners or on the whole canvas. A value is an index in the palette; out of it, the cell is not drawn.
	static PyObject* ui_cells(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "values", "columns", "palette", "low", "high", nullptr };
		PyObject *values_obj = nullptr, *palette_obj = nullptr, *lo_obj = nullptr, *hi_obj = nullptr;
		int columns = 0;
		std::vector<std::string> palette;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "OiO|OO", (char**)keywords, &values_obj, &columns, &palette_obj, &lo_obj, &hi_obj)
			|| !ready() || !read_texts(palette_obj, palette))
			return nullptr;
		if (columns < 1)
			return value_error("columns is at least 1");
		Vec lo = g.from(ImVec2(g.a.x, g.z.y)), hi = g.from(ImVec2(g.z.x, g.a.y));
		if ((lo_obj && !is_none(lo_obj) && !read_point(lo_obj, lo)) || (hi_obj && !is_none(hi_obj) && !read_point(hi_obj, hi)))
			return nullptr;
		std::vector<int> values;
		char* bytes = nullptr;
		Py_ssize_t size = 0;
		if (PyBytes_Check(values_obj))
		{
			if (PyBytes_AsStringAndSize(values_obj, &bytes, &size) < 0)
				return nullptr;
			values.reserve((size_t)size);
			for (Py_ssize_t i = 0; i < size; i++)
				values.push_back((unsigned char)bytes[i]);
		}
		else
		{
			std::vector<double> v;
			if (!read_numbers(values_obj, v))
				return nullptr;
			for (double d : v)
				values.push_back(d >= 0.0 && d < 1e6 ? (int)d : -1);
		}
		std::vector<ImU32> colors;
		for (const std::string& c : palette)
			colors.push_back(color_of(c.c_str()));
		const int rows = ((int)values.size() + columns - 1) / columns;
		if (!rows || !finite(lo) || !finite(hi))
			return none();
		const ImVec2 a = g.at({ lo.x, hi.y }), z = g.at({ hi.x, lo.y });
		ImDrawList* dl = ImGui::GetWindowDrawList();
		// on whole pixels, so that the cells leave no line between them
		auto px = [&](int c) { return std::round(a.x + (z.x - a.x) * c / columns); };
		auto py = [&](int r) { return std::round(a.y + (z.y - a.y) * r / rows); };
		for (int r = 0; r < rows; r++)
			for (int c = 0; c < columns;)
			{
				const size_t i = (size_t)r * columns + c;
				if (i >= values.size())
					break;
				int n = 1;									// cells of the same colour side by side make one rectangle
				while (c + n < columns && i + n < values.size() && values[i + n] == values[i])
					n++;
				if (values[i] >= 0 && values[i] < (int)colors.size())
					dl->AddRectFilled(ImVec2(px(c), py(r)), ImVec2(px(c + n), py(r + 1)), colors[values[i]]);
				c += n;
			}
		return none();
	}

	// ---- Mouse ----

	// point(label, p, color=None, size=7) -> (x, y): a point dragged with the mouse
	static PyObject* ui_point(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "label", "p", "color", "size", nullptr };
		const char* label = nullptr;
		PyObject* p_obj = nullptr;
		const char* color = nullptr;
		double size = 7.0;
		Vec p;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|zd", (char**)keywords, &label, &p_obj, &color, &size)
			|| !ready() || !read_point(p_obj, p))
			return nullptr;
		if (!finite(p))
			return Py_BuildValue("(dd)", p.x, p.y);
		ImVec2 c = g.at(p);
		const float r = pixels(size), reach = std::max(r * 1.5f, ImGui::GetFontSize() * 0.6f);
		const ImVec2 former = ImGui::GetCursorScreenPos();
		ImGui::SetCursorScreenPos(ImVec2(c.x - reach, c.y - reach));
		ImGui::InvisibleButton(label, ImVec2(reach * 2.0f, reach * 2.0f));
		const bool active = ImGui::IsItemActive(), lit = active || ImGui::IsItemHovered();
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		if (ImGui::IsItemActivated())
			g_drag = ImVec2(mouse.x - c.x, mouse.y - c.y);
		else if (active && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))
		{
			c = ImVec2(std::clamp(mouse.x - g_drag.x, g.a.x, g.z.x), std::clamp(mouse.y - g_drag.y, g.a.y, g.z.y));
			p = g.from(c);
		}
		if (lit)
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::SetCursorScreenPos(former);
		ImDrawList* dl = ImGui::GetWindowDrawList();
		ImVec4 rgb;
		const ImU32 ink = parse_color(color, rgb) ? ImGui::GetColorU32(rgb) : ImGui::GetColorU32(ImVec4(0.35f, 0.63f, 1.0f, 1.0f));
		if (lit)
			dl->AddCircleFilled(c, r * 1.9f, (ink & ~IM_COL32_A_MASK) | (ImU32)70 << IM_COL32_A_SHIFT);
		dl->AddCircleFilled(c, r, ink);
		dl->AddCircle(c, r, ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f)), 0, std::max(pixels(1.5), 1.0f));
		const char* end = std::strstr(label, "##");
		const std::string shown = end ? std::string(label, end) : std::string(label);
		if (!shown.empty())
			label_at(ImVec2(c.x + r * 1.3f, c.y - r * 0.9f), shown.c_str(), color_of(nullptr), ImGui::GetFontSize(), ImVec2(0.0f, 1.0f));
		return Py_BuildValue("(dd)", p.x, p.y);
	}

	// mouse() -> (x, y, pressed) over a canvas opened with mouse=True, else None
	static PyObject* ui_mouse(PyObject*, PyObject*)
	{
		if (!ready())
			return nullptr;
		if (!g.hovered && !g.held)
			return none();
		const Vec p = g.from(ImGui::GetIO().MousePos);
		PyObject* held = PyBool_FromLong(g.held);
		return Py_BuildValue("(ddN)", p.x, p.y, held);
	}

	// Starts with a click on the open canvas, or on the scene3d(hover=True) just drawn, and stays active while its script requests it.
	static PyObject* ui_capture_mouse(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "enabled", "button", nullptr };
		int enabled = 1;
		const char* button = "left";
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|ps", (char**)keywords, &enabled, &button))
			return nullptr;
		const bool by_right = !std::strcmp(button, "right");
		if (!by_right && std::strcmp(button, "left"))
			return value_error("button is \"left\" or \"right\"");
		const void* owner = current_script();
		if (!enabled)
		{
			if (owner && g_mouse_owner == owner)
				release_mouse();
			return none();
		}
		if (!owner || !g_mouse_window || !input_active())
			return none();
		const bool scene = !g.open && g_scene_owner == owner;
		if (!scene && !ready())
			return nullptr;
		if (!g_mouse_owner)
		{
			if (!(scene ? g_scene_held : g.held) || !ImGui::IsMouseClicked(by_right ? ImGuiMouseButton_Right : ImGuiMouseButton_Left))
				return none();
			glfwSetInputMode(g_mouse_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			glfwGetCursorPos(g_mouse_window, &g_mouse_x, &g_mouse_y);
			g_mouse_dx = g_mouse_dy = 0;
			ImGuiIO& io = ImGui::GetIO();
			g_restore_imgui_mouse = !(io.ConfigFlags & ImGuiConfigFlags_NoMouse);
			io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
			g_mouse_owner = owner;
		}
		if (g_mouse_owner != owner)
			return none();
		g_mouse_requested = true;
		// over a scene, the moves are parts of its width
		const double kx = scene ? g_scene_width : g.kx, ky = scene ? g_scene_width : g.ky;
		// the clicks of the bridge are only known to ImGui
		auto held = [](int button) { return PyBool_FromLong(glfwGetMouseButton(g_mouse_window, button) == GLFW_PRESS || ImGui::GetIO().MouseDown[button]); };
		return Py_BuildValue("(ddNN)", g_mouse_dx / kx, -g_mouse_dy / ky, held(GLFW_MOUSE_BUTTON_LEFT), held(GLFW_MOUSE_BUTTON_RIGHT));
	}

	// The corners of a mesh out of buffers: floats, eight per vertex (position, normal, uv), and indices of 2 or 4 bytes
	static bool read_corners(PyObject* vertices, PyObject* indices, std::vector<float>& all, std::vector<uint32_t>& order)
	{
		constexpr size_t most = 3000000;			// corners
		auto refuse = [](const char* why) { value_error(why); return false; };
		Py_buffer data{};
		if (PyObject_GetBuffer(vertices, &data, PyBUF_CONTIG_RO | PyBUF_FORMAT) < 0)
			return false;
		const char format = data.format ? data.format[std::strlen(data.format) - 1] : 'B';
		const size_t floats = (size_t)data.len / sizeof(float);
		if ((format != 'f' && data.itemsize != 1) || data.len % (8 * sizeof(float)) != 0 || floats == 0 || floats / 8 > most)
		{
			PyBuffer_Release(&data);
			return refuse("vertices is a buffer of 32-bit floats, 8 per vertex: position, normal, uv");
		}
		all.resize(floats);
		std::memcpy(all.data(), data.buf, floats * sizeof(float));
		PyBuffer_Release(&data);
		size_t corners = floats / 8;
		if (indices && !is_none(indices))
		{
			if (PyObject_GetBuffer(indices, &data, PyBUF_CONTIG_RO | PyBUF_FORMAT) < 0)
				return false;
			const Py_ssize_t size = data.itemsize;
			const size_t count = size > 0 ? (size_t)(data.len / size) : 0;
			bool ok = (size == 2 || size == 4) && count > 0 && count <= most;
			order.reserve(ok ? count : 0);
			for (size_t i = 0; ok && i < count; i++)
			{
				const size_t k = size == 2 ? ((const uint16_t*)data.buf)[i] : ((const uint32_t*)data.buf)[i];
				ok = k < floats / 8;
				order.push_back((uint32_t)k);
			}
			PyBuffer_Release(&data);
			if (!ok)
				return refuse("indices is a buffer of 16 or 32-bit unsigned integers, each below the number of vertices");
			corners = count;
		}
		return corners % 3 == 0 ? true : refuse("points come in threes, one triangle each");
	}

	static PyObject* ui_mesh_upload(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "vertices", "indices", nullptr };
		PyObject* vertices = nullptr;
		PyObject* indices = nullptr;
		std::vector<float> corners;
		std::vector<uint32_t> order;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|O", (char**)keywords, &vertices, &indices) || !read_corners(vertices, indices, corners, order))
			return nullptr;
		if (gpu::owned_meshes(current_script()) >= 8192)
			return value_error("8192 meshes at most: release those which are far");
		const int mesh = gpu::upload_mesh(current_script(), corners, order);
		return mesh ? PyLong_FromLong(mesh) : value_error("3D is not available");
	}

	static PyObject* ui_mesh_shape(PyObject*, PyObject* args)
	{
		const char* name = nullptr;
		float size[3]{};
		if (!PyArg_ParseTuple(args, "s|fff", &name, &size[0], &size[1], &size[2]))
			return nullptr;
		const struct { const char* name; gpu::Shape shape; int sizes; } shapes[] = { { "box", gpu::Shape::Box, 3 }, { "sphere", gpu::Shape::Sphere, 1 },
			{ "capsule", gpu::Shape::Capsule, 2 }, { "cylinder", gpu::Shape::Cylinder, 2 } };
		const auto found = std::find_if(std::begin(shapes), std::end(shapes), [name](const auto& s) { return std::strcmp(s.name, name) == 0; });
		if (found == std::end(shapes))
			return value_error("shape is \"box\", \"sphere\", \"capsule\" or \"cylinder\"");
		if (PyTuple_Size(args) != 1 + found->sizes || !std::all_of(size, size + found->sizes, [](float v) { return v > 0.0f && std::isfinite(v); }))
			return value_error("box: width, height, depth; sphere: radius; capsule and cylinder: radius, height; all above 0");
		if (gpu::owned_meshes(current_script()) >= 8192)
			return value_error("8192 meshes at most: release those which are far");
		const int mesh = gpu::upload_shape(current_script(), found->shape, size[0], size[1], size[2]);
		return mesh ? PyLong_FromLong(mesh) : value_error("3D is not available");
	}

	static PyObject* ui_mesh_update(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "handle", "vertices", "indices", nullptr };
		int mesh = 0;
		PyObject* vertices = nullptr;
		PyObject* indices = nullptr;
		std::vector<float> corners;
		std::vector<uint32_t> order;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "iO|O", (char**)keywords, &mesh, &vertices, &indices) || !read_corners(vertices, indices, corners, order))
			return nullptr;
		return gpu::update_mesh(current_script(), mesh, corners, order) ? none() : value_error("unknown mesh");
	}

	static PyObject* ui_mesh_release(PyObject*, PyObject* args)
	{
		int mesh = 0;
		if (!PyArg_ParseTuple(args, "i", &mesh))
			return nullptr;
		return gpu::release_mesh(current_script(), mesh) ? none() : value_error("unknown mesh");
	}

	static bool read_color(const char* text, uint32_t& out)
	{
		ImVec4 c;
		if (!parse_color(text, c))
		{
			value_error("a colour is \"#RRGGBB\" or \"#RRGGBBAA\"");
			return false;
		}
		const ImU32 u = ImGui::ColorConvertFloat4ToU32(c);
		out = (u & 0xFF) << 24 | (u & 0xFF00) << 8 | (u & 0xFF0000) >> 8 | u >> 24;
		return true;
	}

	// The copies of a mesh out of a buffer: floats, eight per copy (position, scale, quaternion)
	static bool read_transforms(PyObject* buffer, std::vector<Transform>& out)
	{
		constexpr size_t most = 1000000;			// copies
		std::vector<float> floats;
		if (!read_float_buffer(buffer, floats, 8, "transforms is a buffer of 32-bit floats, 8 per copy: x, y, z, scale, then a quaternion x, y, z, w"))
			return false;
		if (floats.size() / 8 > most)
			return value_error("1000000 copies at most") != nullptr;
		out.resize(floats.size() / 8);
		if (!out.empty())
			std::memcpy(out.data(), floats.data(), floats.size() * sizeof(float));
		return true;
	}

	static PyObject* ui_copies_upload(PyObject*, PyObject* transforms)
	{
		std::vector<Transform> copies;
		return read_transforms(transforms, copies) ? PyLong_FromLong(gpu::upload_copies(current_script(), std::move(copies))) : nullptr;
	}

	static PyObject* ui_copies_update(PyObject*, PyObject* args)
	{
		int handle = 0;
		PyObject* transforms = nullptr;
		std::vector<Transform> copies;
		if (!PyArg_ParseTuple(args, "iO", &handle, &transforms) || !read_transforms(transforms, copies))
			return nullptr;
		return gpu::update_copies(current_script(), handle, std::move(copies)) ? none() : value_error("unknown copies");
	}

	static PyObject* ui_copies_release(PyObject*, PyObject* args)
	{
		int handle = 0;
		if (!PyArg_ParseTuple(args, "i", &handle))
			return nullptr;
		return gpu::release_copies(current_script(), handle) ? none() : value_error("unknown copies");
	}

	// A draw: the number of a mesh, or {"mesh", "at", "turn", "scale", "color", "params", "transforms", "bodies", "buffer", "blend", "shadow", "pick"}, or {"soft", "color", "params", "pick"}; `copies`
	// keeps the transforms until the scene is drawn
	static bool read_draw(PyObject* item, gpu::SceneDraw& draw, std::deque<std::vector<Transform>>& copies)
	{
		if (PyLong_Check(item))
		{
			draw.mesh = (int)PyLong_AsLong(item);
			return !PyErr_Occurred();
		}
		if (!PyDict_Check(item))
		{
			value_error("a draw is a mesh handle, or a dict with \"mesh\" or \"soft\"");
			return false;
		}
		PyObject* mesh = PyDict_GetItemString(item, "mesh");
		draw.mesh = mesh ? (int)PyLong_AsLong(mesh) : 0;
		if (PyObject* at = PyDict_GetItemString(item, "at"); at && !read_floats_into(at, draw.at.data(), 3, 3))
			return false;
		if (PyObject* turn = PyDict_GetItemString(item, "turn"))
		{
			if (PySequence_Check(turn))
			{
				if (!read_floats_into(turn, draw.turn.data(), 1, 3))
					return false;
			}
			else
				draw.turn[0] = (float)PyFloat_AsDouble(turn);
		}
		if (PyObject* scale = PyDict_GetItemString(item, "scale"))
			draw.scale = (float)PyFloat_AsDouble(scale);
		if (PyObject* color = PyDict_GetItemString(item, "color"))
		{
			const char* text = PyUnicode_Check(color) ? PyUnicode_AsUTF8AndSize(color, nullptr) : nullptr;
			if (!read_color(text ? text : "", draw.color))
				return false;
		}
		if (PyObject* params = PyDict_GetItemString(item, "params"); params && !read_floats_into(params, draw.params.data(), 0, 4))
			return false;
		if (PyObject* transforms = PyDict_GetItemString(item, "transforms"); transforms && !is_none(transforms))
		{
			if (PyLong_Check(transforms))
			{
				draw.kept = (int)PyLong_AsLong(transforms);
				if (draw.kept <= 0)
					return value_error("transforms is a buffer, or a handle of copies_upload()") != nullptr;
			}
			else if (!read_transforms(transforms, copies.emplace_back()))
				return false;
			else
				draw.instances = copies.back();
		}
		if (PyObject* bodies = PyDict_GetItemString(item, "bodies"); bodies && !is_none(bodies))
		{
			const char* name = PyUnicode_Check(bodies) ? PyUnicode_AsUTF8AndSize(bodies, nullptr) : nullptr;
			if (!name || !std::strchr(name, '/') || draw.instances || draw.kept)
				return value_error("bodies is \"world/group\", in place of transforms") != nullptr;
			draw.instances = bodies_of(name);		// nothing is drawn while there is no such group
		}
		if (PyObject* soft = PyDict_GetItemString(item, "soft"); soft && !is_none(soft))
		{
			const char* name = PyUnicode_Check(soft) ? PyUnicode_AsUTF8AndSize(soft, nullptr) : nullptr;
			if (!name || !std::strchr(name, '/') || mesh || draw.instances || draw.kept)
				return value_error("soft is \"world/name\", in place of mesh") != nullptr;
			draw.skin = skin_of(name);				// nothing is drawn while there is no such body
		}
		if (PyObject* buffer = PyDict_GetItemString(item, "buffer"); buffer && !is_none(buffer))
		{
			const char* name = PyUnicode_Check(buffer) ? PyUnicode_AsUTF8AndSize(buffer, nullptr) : nullptr;
			if (!name || !*name || draw.instances || draw.kept)
				return value_error("buffer is the name of a gpu_buffer(), in place of transforms and bodies") != nullptr;
			draw.buffer = name;
		}
		if (PyObject* pick = PyDict_GetItemString(item, "pick"))
			draw.pick = PyObject_IsTrue(pick) == 1;
		if (PyObject* blend = PyDict_GetItemString(item, "blend"))
			draw.blend = PyObject_IsTrue(blend) == 1;
		if (PyObject* shadow = PyDict_GetItemString(item, "shadow"))
			draw.shadow = PyObject_IsTrue(shadow) == 1;
		if (PyObject* seen = PyDict_GetItemString(item, "shown"))
			draw.seen = PyObject_IsTrue(seen) == 1;
		return !PyErr_Occurred();
	}

	static PyObject* ui_scene3d(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "draws", "eye", "target", "fov", "near", "far", "width", "height", "background", "shader", "images", "name", "hover", "samples", "shown", "vertex", "light", "shadow", "resolution", "repeat", nullptr };
		PyObject* list = nullptr;
		PyObject* e_obj = nullptr;
		PyObject* t_obj = nullptr;
		PyObject* h_obj = nullptr;
		PyObject* i_obj = nullptr;
		double fov = 45.0, near_at = 0.1, far_at = 500.0, width = 1.0, height = 0.0, resolution = 1.0;
		const char* background = nullptr;
		const char* code = nullptr;
		const char* name = "";
		int hover = 0, shown = 1, repeat = 0;
		const char* vertex = nullptr;
		PyObject* light = nullptr;
		PyObject* shadow = nullptr;
		gpu::SceneView view;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|OOdddd" "OzzOspip" "zOOdp", (char**)keywords, &list, &e_obj, &t_obj, &fov, &near_at, &far_at, &width, &h_obj, &background, &code, &i_obj, &name, &hover, &view.samples, &shown,
			&vertex, &light, &shadow, &resolution, &repeat))
			return nullptr;
		if (!shown && (!*name || hover))
			return value_error("a scene which is not shown needs a name, and no hover");
		if (!known_samples(view.samples))
			return value_error("samples is 1, 2, 4 or 8");
		if (h_obj && !is_none(h_obj))
		{
			height = PyFloat_AsDouble(h_obj);
			if (PyErr_Occurred())
				return nullptr;
		}
		if (!(width > 0.0 && width <= 1.0))
			return value_error("width is a part of the room left, above 0 and up to 1");
		if (!(near_at > 0.0 && far_at > near_at))
			return value_error("near is above 0 and far above near");
		if (!(resolution >= 0.1 && resolution <= 1.0))
			return value_error("resolution goes from 0.1 to 1");
		view.resolution = (float)resolution, view.repeat = repeat != 0;
		view.fov = (float)fov, view.near_at = (float)near_at, view.far_at = (float)far_at, view.name = name, view.shown = shown != 0;
		if (e_obj && !is_none(e_obj) && !read_floats_into(e_obj, view.eye.data(), 3, 3))
			return nullptr;
		if (t_obj && !is_none(t_obj) && !read_floats_into(t_obj, view.target.data(), 3, 3))
			return nullptr;
		if (background && !read_color(background, view.background))
			return nullptr;
		if (code)
			view.code = code, view.time = ImGui::GetTime();
		if (vertex)
			view.move = vertex, view.time = ImGui::GetTime();
		if (light && !is_none(light))
		{
			if (!read_floats_into(light, view.light.data(), 3, 3))
				return nullptr;
			const float length = std::hypot(view.light[0], view.light[1], view.light[2]);
			if (!(length > 0.0f && std::isfinite(length)))
				return value_error("light is a direction, towards the sun");
			for (float& v : view.light)
				v /= length;
		}
		if (shadow && !is_none(shadow))
		{
			float values[5] = { 0.0f, 0.0f, 0.0f, 0.0f, 2048.0f };
			if (!read_floats_into(shadow, values, 4, 5))
				return nullptr;
			if (!(values[3] > 0.0f && std::isfinite(values[3]) && values[4] >= 64.0f && values[4] <= 8192.0f))
				return value_error("shadow is (x, y, z, radius) or (x, y, z, radius, size), size being from 64 to 8192 pixels");
			view.shadow = gpu::SceneView::Shadow{ { values[0], values[1], values[2] }, values[3], (int)values[4] };
		}
		if (i_obj && !is_none(i_obj) && !read_inputs(i_obj, view.images))
			return nullptr;
		const Py_ssize_t n = PySequence_Size(list);
		if (n < 0 || n > 8192)
			return value_error("draws is a list of 8192 entries at most");
		view.draws.resize((size_t)n);
		std::deque<std::vector<Transform>> copies;
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* item = PySequence_GetItem(list, i);
			const bool ok = item && read_draw(item, view.draws[i], copies);
			Py_XDECREF(item);
			if (!ok)
				return nullptr;
		}
		const float w = std::max(ImGui::GetContentRegionAvail().x * (float)width, 1.0f);
		const ImVec2 size(w, height > 0.0 ? std::max(pixels(height), 1.0f) : w), a = ImGui::GetCursorScreenPos(), b(a.x + size.x, a.y + size.y);
		const ImVec2 at = ImGui::GetCursorPos();
		// a hidden scene has no place of its own: its name tells it from the others
		const void* key = reinterpret_cast<const void*>((uintptr_t)(shown ? ImGui::GetID((int)(at.x * 8192.0f + at.y)) : ImGui::GetID(name)));
		// with `hover`, both buttons are the script's; one held inside keeps the pointer followed outside
		gpu::ScenePick pick;
		bool left = false, right = false;
		if (hover)
		{
			ImGui::PushID(key);
			ImGui::InvisibleButton("##scene", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
			const bool held = ImGui::IsItemActive();
			g_scene_owner = current_script(), g_scene_width = size.x, g_scene_held = held;
			left = held && ImGui::IsMouseDown(ImGuiMouseButton_Left), right = held && ImGui::IsMouseDown(ImGuiMouseButton_Right);
			if (held || ImGui::IsItemHovered())
				pick.at = ImGui::GetIO().MousePos, view.pick = &pick;
			ImGui::PopID();
		}
		else if (shown)
			ImGui::Dummy(size);
		const std::string error = gpu::draw_scene(ImGui::GetWindowDrawList(), a, b, view, current_script(), key);
		if (!error.empty())
			return value_error(error.c_str());
		if (pick.draw >= 0)
			return Py_BuildValue("(iidddNN)", pick.draw, pick.copy, pick.point[0], pick.point[1], pick.point[2], PyBool_FromLong(left), PyBool_FromLong(right));
		return none();
	}

	PyMethodDef* canvas_methods()
	{
		static PyMethodDef methods[] = {
			{ "begin_canvas", KEYWORDS(ui_begin_canvas),
				"begin_canvas(x_range=(-10, 10), y_range=None, height=None, grid=False, axes=False, background=None, equal=True, mouse=False, over=False); over: on the preceding item, a scene for example, which keeps the mouse" },
			{ "image", KEYWORDS(ui_image), "image(file, width=1, opacity=1, button=False) -> True when clicked: an image file of the presentation" },
			{ "read", (PyCFunction)ui_read, METH_VARARGS, "read(name, places) -> [(r, g, b, a), ...]: the values of a pass at places (u, v), or None" },
			{ "save_picture", ui_save_picture, METH_VARARGS, "save_picture(name, scene) -> True once done: the last picture of a named scene or shader, shown again by image() and sprite() as \"saved:name\"" },
			{ "gpu_time", ui_gpu_time, METH_VARARGS, "gpu_time(scene=None) -> milliseconds the graphics card spent on the last picture of a named scene or shader, or on all of those shown; 0 when it does not tell" },
			{ "mesh", KEYWORDS(ui_mesh), "mesh(shape=\"cube\", width=1, height=None, turn=0, tilt=0.5, color=None, accent=None, background=None, detail=5, seed=1, image=None, shader=None, params=(), distance=4, eye=None, target=(0, 0, 0), fov=45, instances=None, camera=\"orbit\", path=None, at=0, smooth=0, images=(), name=\"\", hover=False, samples=1): a solid in space" },
			{ "mesh_upload", KEYWORDS(ui_mesh_upload), "mesh_upload(vertices, indices=None) -> handle: triangles kept on the graphics card, 8 floats per vertex (position, normal, uv)" },
			{ "mesh_shape", ui_mesh_shape, METH_VARARGS, "mesh_shape(shape, *size) -> handle: a kept \"box\" (width, height, depth), \"sphere\" (radius), \"capsule\" or \"cylinder\" (radius, height), around its centre" },
			{ "mesh_update", KEYWORDS(ui_mesh_update), "mesh_update(handle, vertices, indices=None): new geometry under the same handle" },
			{ "mesh_release", ui_mesh_release, METH_VARARGS, "mesh_release(handle)" },
			{ "copies_upload", ui_copies_upload, METH_O, "copies_upload(transforms) -> handle: copies kept on the graphics card, given as \"transforms\" to the draws of scene3d" },
			{ "copies_update", ui_copies_update, METH_VARARGS, "copies_update(handle, transforms): other copies under the same handle" },
			{ "copies_release", ui_copies_release, METH_VARARGS, "copies_release(handle)" },
			{ "scene3d", KEYWORDS(ui_scene3d), "scene3d(draws, eye=(0, 2, -5), target=(0, 0, 0), fov=45, near=0.1, far=500, width=1, height=None, background=None, shader=None, images=(), name=\"\", hover=False, samples=1, shown=True, vertex=None, light=None, shadow=None, resolution=1, repeat=False): kept meshes in one view, hiding each other; a draw is a handle or {\"mesh\", \"at\", \"turn\", \"scale\", \"color\", \"params\", \"transforms\", \"bodies\", \"buffer\", \"blend\", \"shadow\", \"shown\", \"pick\"}, or {\"soft\", \"color\"}; with hover, (draw, copy, x, y, z, left, right) under the pointer, or None; samples: 2, 4 or 8 per pixel smooth the edges; shown=False, with a name: only a pass, which takes no room; transforms: copies drawn at once, 8 floats each (x, y, z, scale, quaternion x, y, z, w); bodies: \"world/group\" of the physics; soft: \"world/name\" of a cloth or a balloon; buffer: copies laid out the same by gpu_compute(), Vulkan; blend: see-through by its alpha; vertex: GLSL with vec3 move(vec3 position, vec3 normal, vec2 uv, vec3 at); light: towards the sun; shadow: (x, y, z, radius[, size]) where it casts shadows, Vulkan, read by float sunlight(); resolution: 0.7 works out a smaller picture, stretched to its place: faster, less sharp; repeat: the image files go round past their edges; \"shown\": False in a draw: only its shadow" },
			{ "shader", KEYWORDS(ui_shader), "shader(code, width=1, height=None, params=(), images=(), name=\"\", repeat=False): a fragment shader drawn by the graphics card" },
			{ "sprite", KEYWORDS(ui_sprite), "sprite(file, center, width=1, height=None, angle=0, flip=False, part=None, opacity=1): an image on the canvas" },
			{ "end_canvas", ui_end_canvas, METH_NOARGS, "closes the canvas" },
			{ "view", ui_view, METH_NOARGS, "view() -> (x0, x1, y0, y1), what the canvas shows" },
			{ "segment", KEYWORDS(ui_segment), "segment(a, b, color=None, width=2, dashed=False)" },
			{ "straight", KEYWORDS(ui_straight), "straight(a, b, color=None, width=2, dashed=False): the line through two points" },
			{ "polyline", KEYWORDS(ui_polyline), "polyline(points, color=None, width=2, closed=False, dashed=False)" },
			{ "polygon", KEYWORDS(ui_polygon), "polygon(points, fill=None, color=None, width=2)" },
			{ "circle", KEYWORDS(ui_circle), "circle(center, radius, color=None, width=2, fill=None, dashed=False)" },
			{ "arc", KEYWORDS(ui_arc), "arc(center, radius, start, end, color=None, width=2), in radians" },
			{ "angle", KEYWORDS(ui_angle), "angle(a, vertex, b, color=None, size=1, text=None)" },
			{ "arrow", KEYWORDS(ui_arrow), "arrow(a, b, color=None, width=2)" },
			{ "label", KEYWORDS(ui_label), "label(text, p, color=None, size=1, align=\"center\")" },
			{ "dot", KEYWORDS(ui_dot), "dot(p, color=None, size=4, label=None)" },
			{ "cells", KEYWORDS(ui_cells), "cells(values, columns, palette, low=None, high=None)" },
			{ "point", KEYWORDS(ui_point), "point(label, p, color=None, size=7) -> (x, y), dragged with the mouse" },
			{ "mouse", ui_mouse, METH_NOARGS, "mouse() -> (x, y, pressed), or None" },
			{ "capture_mouse", KEYWORDS(ui_capture_mouse), "capture_mouse(enabled=True, button=\"left\") -> (dx, dy, left, right), or None; button: the one which begins it" },
			{ nullptr, nullptr, 0, nullptr }
		};
		return methods;
	}
}
#endif
