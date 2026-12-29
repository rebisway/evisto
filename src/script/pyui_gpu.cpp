// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/pyui_gpu.h"

#ifdef EVISTO_PYTHON
#include "gpu/compute.h"
#include "imgui.h"
#include "script/pyui_physics.h"
#include "script/python_values.h"
#include <cstring>
#include <string>
#include <vector>

namespace pyscript
{
	namespace
	{
		#define KEYWORDS(f) (PyCFunction)(void (*)(void))f, METH_VARARGS | METH_KEYWORDS

		PyObject* gpu_buffer(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "name", "count", "vectors", "data", nullptr };
			const char* name;
			int count, vectors = 2;
			PyObject* data = nullptr;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "si|iO", (char**)keywords, &name, &count, &vectors, &data))
				return nullptr;
			std::vector<float> floats;
			if (data && !is_none(data) && !read_float_buffer(data, floats, 4, "data is a buffer of 32-bit floats, 4 per vec4"))
				return nullptr;
			bool created = false;
			const std::string error = gpu::open_buffer(name, count, vectors, floats, script_owner(), created);
			return error.empty() ? PyBool_FromLong(created) : value_error(error.c_str());
		}

		PyObject* gpu_compute(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "code", "buffers", "count", "params", nullptr };
			const char* code;
			PyObject *names, *params_obj = nullptr;
			int count;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sOi|O", (char**)keywords, &code, &names, &count, &params_obj))
				return nullptr;
			if (count < 0 || count > gpu::max_compute_count)
				return value_error("count goes from 0 to 1048576");
			// param[0].x and y are the time and the count
			std::array<float, 32> params{};
			if (params_obj && !is_none(params_obj) && !read_floats_into(params_obj, params.data() + 3, 0, 29))
				return nullptr;
			std::vector<gpu::ComputeInput> buffers;
			const Py_ssize_t n = PyUnicode_Check(names) ? -1 : PySequence_Size(names);
			if (n < 0)
				return PyErr_Clear(), value_error("buffers is a list of names");
			for (Py_ssize_t i = 0; i < n; i++)
			{
				PyObject* item = PySequence_GetItem(names, i);
				const char* text = item && PyUnicode_Check(item) ? PyUnicode_AsUTF8AndSize(item, nullptr) : nullptr;
				if (text)
				{
					gpu::ComputeInput& input = buffers.emplace_back();
					input.name = text;
					if (std::strchr(text, '/'))
						input.places = bodies_of(text);
				}
				Py_XDECREF(item);
				if (!text)
					return PyErr_Clear(), value_error("buffers is a list of names");
			}
			if (count == 0)
				return none();
			const std::string error = gpu::compute(code, buffers, params, ImGui::GetTime(), count);
			return error.empty() ? none() : value_error(error.c_str());
		}

		PyObject* gpu_read(PyObject*, PyObject* args)
		{
			const char* name;
			if (!PyArg_ParseTuple(args, "s", &name))
				return nullptr;
			if (!gpu::has_buffer(name))
				return value_error(("unknown buffer: " + std::string(name)).c_str());
			const std::vector<float>& values = gpu::read_buffer(name);
			return values.empty() ? none() : float_array(values.data(), values.size());
		}

		const std::vector<float>* forces_of(const char* name) { return gpu::has_buffer(name) ? &gpu::read_buffer(name) : nullptr; }
	}

	PyMethodDef* gpu_methods()
	{
		static PyMethodDef methods[] = {
			{ "gpu_buffer", KEYWORDS(gpu_buffer), "gpu_buffer(name, count, vectors=2, data=None) -> True when it has just been made: count elements of `vectors` vec4 on the graphics card; data: floats which fill it, else zeros" },
			{ "gpu_compute", KEYWORDS(gpu_compute), "gpu_compute(code, buffers, count, params=()): runs void compute(uint i) for each i below count; buffers: names, read as buffer0 to buffer3; \"world/group\": the places of a group of the physics" },
			{ "gpu_read", gpu_read, METH_VARARGS, "gpu_read(name) -> array of floats, one or two frames late, or None until they arrive" },
			{ nullptr, nullptr, 0, nullptr }
		};
		return methods;
	}

	void share_gpu()
	{
		static const GpuLink link{ gpu_methods(), forces_of, gpu::release_buffers };
		set_gpu(&link);
	}
}
#endif
