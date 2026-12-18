// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/pyhost.h"
#include "script/python_api.h"
#include "common/logger.h"
#include "common/portable.h"
#include <algorithm>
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
	// The folder of a Python 3.12 or later: the `python` folder beside the program (the embeddable package of python.org, in a
	// portable copy), then the registry of the user and of the machine, else the PATH
	static std::wstring find_python_folder()
	{
		{
			wchar_t exe[MAX_PATH * 2] = {};
			GetModuleFileNameW(nullptr, exe, (DWORD)(sizeof(exe) / sizeof(exe[0])));
			const fs::path local = fs::path(exe).parent_path() / L"python";
			std::error_code ec;
			if (fs::exists(local / L"python3.dll", ec))
				return local.wstring();
		}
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
		// the PATH alone: the default search also looks in the current folder, the one of the presentation opened from the Explorer
		std::wstring path(32768, L'\0');
		path.resize(GetEnvironmentVariableW(L"PATH", path.data(), (DWORD)path.size()));
		for (size_t at = 0; at < path.size();)
		{
			const size_t end = std::min(path.find(L';', at), path.size());
			const fs::path dir(path.substr(at, end - at));
			std::error_code ec;
			if (dir.is_absolute() && fs::exists(dir / L"python3.dll", ec))
				return dir.wstring();
			at = end + 1;
		}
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
		{
			const std::u8string shown = fs::path(folder).u8string();
			Logger::log("Python folder: " + std::string(shown.begin(), shown.end()));
		}
		SetDllDirectoryW(folder.c_str());
		_wputenv_s(L"PYTHONHOME", folder.c_str());
		_wputenv_s(L"PYTHONUTF8", L"1");
		if (portable::active())								// nothing is written or read outside the folder of the program
			_wputenv_s(L"PYTHONDONTWRITEBYTECODE", L"1"), _wputenv_s(L"PYTHONNOUSERSITE", L"1");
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
