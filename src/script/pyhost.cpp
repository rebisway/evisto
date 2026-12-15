// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/pyhost.h"
#include "script/python_api.h"
#include "common/logger.h"
#include <cstdlib>
#include <filesystem>

#ifdef _WIN32
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	include <windows.h>
#endif

namespace fs = std::filesystem;

namespace pyhost
{
#ifndef EVISTO_PYTHON
	bool initialize(std::string& error)
	{
		error = "Built without Python";
		return false;
	}

	bool initialized()
	{
		return false;
	}

	std::string version()
	{
		return "";
	}

	void finalize() {}
#else
	static bool g_initialized = false;

#ifdef _WIN32
	// The folder of a Python 3.12 or later: registry of the user then of the machine, else the PATH
	static std::wstring find_python_folder()
	{
		static const wchar_t* versions[] = { L"3.15", L"3.14", L"3.13", L"3.12" };
		static const HKEY roots[] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
		for (const wchar_t* v : versions)
			for (HKEY root : roots)
			{
				const std::wstring key = std::wstring(L"SOFTWARE\\Python\\PythonCore\\") + v + L"\\InstallPath";
				wchar_t buf[MAX_PATH] = {};
				DWORD size = sizeof(buf) - sizeof(wchar_t);
				if (RegGetValueW(root, key.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS && buf[0])
				{
					std::error_code ec;
					if (fs::exists(fs::path(buf) / L"python3.dll", ec))
						return fs::path(buf).wstring();
				}
			}
		wchar_t found[MAX_PATH] = {};
		if (SearchPathW(nullptr, L"python3.dll", nullptr, MAX_PATH, found, nullptr))
			return fs::path(found).parent_path().wstring();
		return L"";
	}
#endif

	bool initialize(std::string& error)
	{
		if (g_initialized)
			return true;
		if (std::getenv("EVISTO_NO_PYTHON"))
			return error = "Python is disabled (EVISTO_NO_PYTHON)", false;
#ifdef _WIN32
		const std::wstring folder = find_python_folder();
		if (folder.empty())
			return error = "Python 3.12 or later was not found", false;
		SetDllDirectoryW(folder.c_str());
		_wputenv_s(L"PYTHONHOME", folder.c_str());
		_wputenv_s(L"PYTHONUTF8", L"1");
		if (!LoadLibraryW((fs::path(folder) / L"python3.dll").c_str()))
			return error = "python3.dll cannot be loaded", false;
#endif
		Py_Initialize();
		if (!Py_IsInitialized())
			return error = "Python failed to initialize", false;
		g_initialized = true;
		Logger::log(std::string("Python ") + Py_GetVersion());
		return true;
	}

	bool initialized()
	{
		return g_initialized;
	}

	std::string version()
	{
		if (!g_initialized)
			return "";
		const std::string full = Py_GetVersion();
		return full.substr(0, full.find(' '));
	}

	void finalize()
	{
		if (g_initialized)
			Py_Finalize();
		g_initialized = false;
	}
#endif
}
