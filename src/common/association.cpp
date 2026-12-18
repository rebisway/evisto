// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/association.h"
#include "common/portable.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <string>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")

namespace association
{
	// same names as installer/evisto.iss
	static const wchar_t* const extension = L"Software\\Classes\\.evo";
	static const wchar_t* const type = L"Evisto.Presentation";
	static const wchar_t* const type_key = L"Software\\Classes\\Evisto.Presentation";

	static std::wstring executable()
	{
		std::wstring path(32768, L'\0');
		path.resize(GetModuleFileNameW(nullptr, path.data(), (DWORD)path.size()));
		return path;
	}

	static bool write(const std::wstring& key, const std::wstring& value)
	{
		return RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), nullptr, REG_SZ, value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
	}

	// A portable copy writes nothing in the registry
	bool available()
	{
		return !portable::active();
	}

	bool active()
	{
		wchar_t path[MAX_PATH * 4];
		DWORD size = (DWORD)(sizeof(path) / sizeof(path[0]));
		return SUCCEEDED(AssocQueryStringW(ASSOCF_NOTRUNCATE, ASSOCSTR_EXECUTABLE, L".evo", L"open", path, &size))
			&& _wcsicmp(path, executable().c_str()) == 0;
	}

	bool set(bool on)
	{
		bool done = true;
		if (on)
		{
			const std::wstring exe = executable(), key = type_key;
			done = write(key, L"Evisto") && write(key + L"\\DefaultIcon", exe + L",0")
				&& write(key + L"\\shell\\open\\command", L"\"" + exe + L"\" \"%1\"") && write(extension, type);
			// listed in "Open with" too, when another program also knows the extension
			const std::wstring others = std::wstring(extension) + L"\\OpenWithProgids";
			RegSetKeyValueW(HKEY_CURRENT_USER, others.c_str(), type, REG_NONE, nullptr, 0);
		}
		else
		{
			// another program may have taken the extension since
			wchar_t value[64] = L"";
			DWORD size = sizeof(value);
			if (RegGetValueW(HKEY_CURRENT_USER, extension, nullptr, RRF_RT_REG_SZ, nullptr, value, &size) == ERROR_SUCCESS && std::wstring(value) == type)
				done = RegDeleteKeyValueW(HKEY_CURRENT_USER, extension, nullptr) == ERROR_SUCCESS;
			RegDeleteKeyValueW(HKEY_CURRENT_USER, (std::wstring(extension) + L"\\OpenWithProgids").c_str(), type);
			RegDeleteTreeW(HKEY_CURRENT_USER, type_key);
		}
		SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
		return done;
	}
}

#else

namespace association
{
	bool available() { return false; }
	bool active() { return false; }
	bool set(bool) { return false; }
}

#endif
