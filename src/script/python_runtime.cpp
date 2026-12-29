// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/python_runtime.h"
#include "script/python_values.h"
#include "script/pyui_physics.h"
#include "script/pyui_saves.h"
#include "script/register_scan.h"
#include "common/logger.h"
#include <chrono>
#include <condition_variable>
#include <map>
#include <thread>

namespace pyscript
{
	using core::Value;
	using core::Write;

	namespace
	{
		// The interpreter, held by the calling thread
		struct Lock
		{
			PyGILState_STATE state = PyGILState_Ensure();
			~Lock() { PyGILState_Release(state); }
		};

		constexpr const char* capsule_name = "evisto.context";

		// The declarations a script may make at its top level, which only draw(ui) really uses
		constexpr const char* declarations_source =
			"class _Declarations:\n"
			"    def register(self, name, *args, **kwargs): return name\n"
			"    values = {}\n"
			"    def property(self, name, default='', *args, **kwargs): return self.values.get(name, default)\n"
			"ui = _Declarations()\n";

		// The context of the step running; an exception is raised outside of a step
		core::Context* context_of(PyObject* capsule)
		{
			auto slot = static_cast<core::Context**>(PyCapsule_GetPointer(capsule, capsule_name));
			if (slot && !*slot)
				PyErr_SetString(PyDict_GetItemString(PyEval_GetBuiltins(), "RuntimeError"), "io is only usable inside step()");
			return slot ? *slot : nullptr;
		}

		bool same_type(PyObject* object, PyObject* sample)		// takes the reference of `sample`
		{
			PyObject *a = PyObject_Type(object), *b = PyObject_Type(sample);
			const bool same = a == b;
			Py_XDECREF(a);
			Py_XDECREF(b);
			Py_XDECREF(sample);
			return same;
		}

		PyObject* to_python(const Value& value)
		{
			if (const bool* b = std::get_if<bool>(&value))
				return PyBool_FromLong(*b);
			if (const double* d = std::get_if<double>(&value))
				return PyFloat_FromDouble(*d);
			if (const std::string* s = std::get_if<std::string>(&value))
				return PyUnicode_FromStringAndSize(s->data(), (Py_ssize_t)s->size());
			if (const core::Level* level = std::get_if<core::Level>(&value))
				return PyUnicode_FromString(*level == core::Level::HighZ ? "Z" : "X");
			if (const std::vector<double>* numbers = std::get_if<std::vector<double>>(&value))
			{
				PyObject* list = PyList_New((Py_ssize_t)numbers->size());
				for (size_t i = 0; list && i < numbers->size(); i++)
					PyList_SetItem(list, (Py_ssize_t)i, PyFloat_FromDouble((*numbers)[i]));
				return list;
			}
			return none();
		}

		bool from_python(PyObject* object, Value& value)
		{
			if (same_type(object, none()))
				value = std::monostate();
			else if (same_type(object, PyBool_FromLong(1)))
				value = PyObject_IsTrue(object) == 1;
			else if (PyUnicode_Check(object))
			{
				const char* c = PyUnicode_AsUTF8AndSize(object, nullptr);
				if (!c)
					return false;
				value = std::string(c);
			}
			else if (PyList_Check(object))
			{
				std::vector<double> numbers;
				for (Py_ssize_t i = 0; i < PyList_Size(object); i++)
				{
					numbers.push_back(PyFloat_AsDouble(PyList_GetItem(object, i)));
					if (PyErr_Occurred())
						return false;
				}
				value = std::move(numbers);
			}
			else
			{
				const double d = PyFloat_AsDouble(object);
				if (PyErr_Occurred())
					return false;
				value = d;
			}
			return true;
		}

		// io.log(*values), also print() and ui.log(): a line in the log of the application
		PyObject* io_log(PyObject*, PyObject* args)
		{
			std::string line;
			for (Py_ssize_t i = 0; i < PyTuple_Size(args); i++)
			{
				PyObject* shown = PyObject_Str(PyTuple_GetItem(args, i));
				const char* c = shown ? PyUnicode_AsUTF8AndSize(shown, nullptr) : nullptr;
				if (!c)
				{
					Py_XDECREF(shown);
					return nullptr;
				}
				line += (i ? " " : "") + std::string(c);
				Py_DECREF(shown);
			}
			Logger::log("[step] " + line);
			return none();
		}

		// io.take(channel): the value of the next event, True for one without a value, None when there is none
		PyObject* io_take(PyObject* self, PyObject* args)
		{
			const char* name = nullptr;
			core::Context* context = context_of(self);
			if (!context || !PyArg_ParseTuple(args, "s", &name))
				return nullptr;
			Value value;
			if (!context->take(name, value))
				return none();
			return std::holds_alternative<std::monostate>(value) ? PyBool_FromLong(1) : to_python(value);
		}

		PyObject* io_read(PyObject* self, PyObject* args)
		{
			const char* name = nullptr;
			core::Context* context = context_of(self);
			if (!context || !PyArg_ParseTuple(args, "s", &name))
				return nullptr;
			return to_python(context->read(name));
		}

		PyObject* put(PyObject* self, PyObject* args, Write::Operation operation)
		{
			const char* name = nullptr;
			PyObject* object = nullptr;
			core::Context* context = context_of(self);
			Value value;
			if (!context || !PyArg_ParseTuple(args, "s|O", &name, &object) || (object && !from_python(object, value)))
				return nullptr;
			context->write({ name, std::move(value), operation });
			return none();
		}

		PyObject* io_write(PyObject* self, PyObject* args) { return put(self, args, Write::Operation::Set); }
		PyObject* io_add(PyObject* self, PyObject* args) { return put(self, args, Write::Operation::Add); }
		PyObject* io_emit(PyObject* self, PyObject* args) { return put(self, args, Write::Operation::Emit); }

		PyMethodDef io_methods[] = {
			{ "read", io_read, METH_VARARGS, nullptr },
			{ "take", io_take, METH_VARARGS, nullptr },
			{ "write", io_write, METH_VARARGS, nullptr },
			{ "add", io_add, METH_VARARGS, nullptr },
			{ "emit", io_emit, METH_VARARGS, nullptr },
			{ "log", io_log, METH_VARARGS, nullptr },
			{ nullptr, nullptr, 0, nullptr } };

		// A types.SimpleNamespace which holds the functions of io; null with an exception raised
		PyObject* make_io(core::Context** slot)
		{
			PyObject* types = PyImport_ImportModule("types");
			PyObject* io = types ? PyObject_CallMethod(types, "SimpleNamespace", nullptr) : nullptr;
			PyObject* capsule = io ? PyCapsule_New(slot, capsule_name, nullptr) : nullptr;
			for (PyMethodDef* methods : { io_methods, physics_methods(), saves_methods(), gpu_link() ? gpu_link()->methods : nullptr })
				for (PyMethodDef* method = methods; io && method && method->ml_name; method++)
				{
					PyObject* function = capsule ? PyCFunction_NewEx(method, capsule, nullptr) : nullptr;
					if (!function || PyObject_SetAttrString(io, method->ml_name, function) < 0)
						Py_CLEAR(io);
					Py_XDECREF(function);
				}
			Py_XDECREF(capsule);
			Py_XDECREF(types);
			return io;
		}
	}

	// One script widget in one thread
	struct CoreRuntime::State
	{
		core::Context* context = nullptr;		// set while step() runs
		PyObject* globals = nullptr;
		PyObject* io = nullptr;
		~State()
		{
			release_worlds(this);
			Lock lock;
			Py_XDECREF(io);
			Py_XDECREF(globals);
		}
	};

	// Raises TimeoutError in the Python thread of a call which lasts too long
	struct CoreRuntime::Watchdog
	{
		using Clock = std::chrono::steady_clock;
		std::mutex mutex;
		std::condition_variable wake;
		std::map<unsigned long, Clock::time_point> calls;		// deadline of each thread running a script
		std::map<unsigned long, bool> raised;
		bool stopping = false;
		std::thread worker{ [this] { watch(); } };

		// Armed for the time of a call; made and destroyed while the thread holds the interpreter
		struct Call
		{
			Watchdog& watchdog;
			const unsigned long id = PyThread_get_thread_ident();
			Call(Watchdog& w, double budget) : watchdog(w)
			{
				std::lock_guard lock(w.mutex);
				w.calls[id] = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(budget));
				w.wake.notify_one();
			}
			~Call()
			{
				std::lock_guard lock(watchdog.mutex);
				watchdog.calls.erase(id);
				if (watchdog.raised.erase(id))
					PyThreadState_SetAsyncExc(id, nullptr);		// not delivered: the call has ended
			}
		};

		void watch()
		{
			std::unique_lock lock(mutex);
			while (!stopping)
			{
				auto next = Clock::now() + std::chrono::milliseconds(100);
				bool late = false;
				for (const auto& [id, deadline] : calls)
					late |= deadline <= Clock::now(), next = std::min(next, deadline);
				if (!late)
				{
					wake.wait_until(lock, next);
					continue;
				}
				lock.unlock();								// the interpreter is taken before the mutex
				{
					Lock interpreter;
					std::lock_guard again(mutex);
					PyObject* timeout = PyDict_GetItemString(PyEval_GetBuiltins(), "TimeoutError");
					for (auto it = calls.begin(); it != calls.end();)
						if (it->second <= Clock::now() && timeout)
						{
							PyThreadState_SetAsyncExc(it->first, timeout);
							raised[it->first] = true;
							it = calls.erase(it);
						}
						else
							++it;
				}
				lock.lock();
			}
		}

		// The caller must not hold the interpreter
		~Watchdog()
		{
			{
				std::lock_guard lock(mutex);
				stopping = true;
			}
			wake.notify_one();
			worker.join();
		}
	};

	CoreRuntime::CoreRuntime(bool threaded)
		: _main(threaded ? PyEval_SaveThread() : nullptr), _watchdog(std::make_unique<Watchdog>()) {}

	CoreRuntime::~CoreRuntime()
	{
		{
			Lock interpreter;						// held whatever the caller did, then released for the watchdog to end
			PyThreadState* held = PyEval_SaveThread();
			_watchdog.reset();
			PyEval_RestoreThread(held);
		}
		if (_main)
			PyEval_RestoreThread(static_cast<PyThreadState*>(_main));
	}

	std::string CoreRuntime::error() const
	{
		std::lock_guard lock(_mutex);
		return _error;
	}

	// Keeps and logs the exception raised
	void CoreRuntime::report()
	{
		PyObject* exception = PyErr_GetRaisedException();
		PyObject* shown = exception ? PyObject_Repr(exception) : nullptr;
		const char* c = shown ? PyUnicode_AsUTF8AndSize(shown, nullptr) : nullptr;
		const std::string text = c ? c : "error";
		Py_XDECREF(shown);
		Py_XDECREF(exception);
		PyErr_Clear();
		Logger::error("Script step(): " + text);
		std::lock_guard lock(_mutex);
		_error = text;
	}

	void CoreRuntime::channels(const std::string& code, std::vector<std::string>& inputs, std::vector<std::string>& outputs)
	{
		Lock lock;
		PyObject* globals = PyDict_New();
		PyDict_SetItemString(globals, "__builtins__", PyEval_GetBuiltins());
		PyObject* exec = PyDict_GetItemString(PyEval_GetBuiltins(), "exec");		// borrowed
		PyObject* defined = exec ? PyObject_CallFunction(exec, "sO", register_scan_source, globals) : nullptr;
		PyObject* scan = defined ? PyDict_GetItemString(globals, "registered_channels") : nullptr;
		PyObject* found = scan ? PyObject_CallFunction(scan, "s", code.c_str()) : nullptr;
		for (Py_ssize_t i = 0; found && i < PyList_Size(found); i++)
		{
			const char *name = nullptr, *direction = nullptr;
			if (!PyArg_ParseTuple(PyList_GetItem(found, i), "ss", &name, &direction))
				break;
			if (std::string(direction) != "out")
				inputs.push_back(name);
			if (std::string(direction) != "in")
				outputs.push_back(name);
		}
		if (PyErr_Occurred())
			report();
		Py_XDECREF(found);
		Py_XDECREF(defined);
		Py_DECREF(globals);
	}

	// Runs the code of a script; null when it fails
	std::shared_ptr<CoreRuntime::State> CoreRuntime::load(const std::string& code, const std::string& properties)
	{
		auto state = std::make_shared<State>();
		state->globals = PyDict_New();
		PyDict_SetItemString(state->globals, "__builtins__", PyEval_GetBuiltins());
		state->io = make_io(&state->context);
		PyObject* stub = Py_CompileString(declarations_source, "<declarations>", Py_file_input);
		Py_XDECREF(stub ? PyEval_EvalCode(stub, state->globals, state->globals) : nullptr);
		Py_XDECREF(stub);
		// the values set in the panel, which ui.property gives at the top level
		if (PyObject* ui = properties.empty() ? nullptr : PyDict_GetItemString(state->globals, "ui"))		// borrowed
		{
			PyObject* module = PyImport_ImportModule("json");
			PyObject* values = module ? PyObject_CallMethod(module, "loads", "s", properties.c_str()) : nullptr;
			if (values)
				PyObject_SetAttrString(ui, "values", values);
			Py_XDECREF(values);
			Py_XDECREF(module);
			PyErr_Clear();
		}
		if (PyObject* log = state->io ? PyObject_GetAttrString(state->io, "log") : nullptr)
		{
			PyDict_SetItemString(state->globals, "print", log);
			if (PyObject* ui = PyDict_GetItemString(state->globals, "ui"))	// borrowed
				PyObject_SetAttrString(ui, "log", log);
			Py_DECREF(log);
		}
		PyObject* compiled = state->io ? Py_CompileString(code.c_str(), "<script>", Py_file_input) : nullptr;
		PyObject* result = nullptr;
		if (compiled)
		{
			const Watchdog::Call call(*_watchdog, budget);
			result = PyEval_EvalCode(compiled, state->globals, state->globals);
		}
		Py_XDECREF(compiled);
		if (!result)
		{
			report();
			return nullptr;
		}
		Py_DECREF(result);
		return state;
	}

	double CoreRuntime::time(const std::string& code) const
	{
		const std::lock_guard lock(_mutex);
		const auto it = _times.find(code);
		return it == _times.end() ? -1.0 : it->second;
	}

	void CoreRuntime::record(const std::string& code, Tracer tracer)
	{
		const std::lock_guard lock(_mutex);
		_traced = code;
		_tracer = std::move(tracer);
	}

	void CoreRuntime::pause(std::any& state)
	{
		if (state.has_value())
			freeze_worlds(std::any_cast<std::shared_ptr<State>&>(state).get(), true);
	}

	bool CoreRuntime::step(const std::string& code, const std::string& properties, std::any& state, core::Context& context, double dt)
	{
		Lock lock;
		if (!state.has_value())
		{
			std::shared_ptr<State> loaded = load(code, properties);
			if (!loaded)
				return false;
			state = std::move(loaded);
		}
		State& script = *std::any_cast<std::shared_ptr<State>&>(state);
		PyObject* function = PyDict_GetItemString(script.globals, "step");		// borrowed
		if (!function)
			return true;						// a script which only draws
		PyObject* elapsed = PyFloat_FromDouble(dt);
		PyObject_SetAttrString(script.io, "dt", elapsed);
		Py_XDECREF(elapsed);
		script.context = &context;
		const PhysicsOwner owner(&script);
		freeze_worlds(&script, false);
		Tracer tracer;
		{
			const std::lock_guard lock(_mutex);
			if (_tracer && code == _traced)
				tracer.swap(_tracer);
		}
		if (tracer)
		{
			// not watched nor timed: the tracer slows the call
			const bool ran = tracer(function, script.io);
			script.context = nullptr;
			return ran;
		}
		PyObject* result = nullptr;
		const auto start = std::chrono::steady_clock::now();
		{
			const Watchdog::Call call(*_watchdog, budget);
			result = PyObject_CallFunctionObjArgs(function, script.io, nullptr);
		}
		script.context = nullptr;
		{
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
			const std::lock_guard lock(_mutex);
			const auto [it, first] = _times.emplace(code, ms);
			if (!first)
				it->second = it->second * 0.95 + ms * 0.05;
		}
		if (!result)
		{
			report();
			return false;
		}
		Py_DECREF(result);
		return true;
	}
}
