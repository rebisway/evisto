// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/module_install.h"
#include "devices/module_key.h"
#include "common/json.h"
#include "common/portable.h"
#include "common/sha256.h"
#include "common/zip.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "winhttp.lib")
#endif

namespace modules
{
	namespace platform = imgui_app::platform;

	namespace
	{
		constexpr const char* list_address = "https://raw.githubusercontent.com/rebisway/evisto-modules/main/modules.txt";
		constexpr const char* repository = "https://github.com/rebisway/evisto-modules/";
		constexpr size_t max_package = 64u << 20;

		std::atomic<int> count{ 0 };
		std::atomic<bool> busy{ false };
		std::mutex lock;
		std::string failure;
		std::vector<Entry> entries;

		std::string read_file(const std::string& path)
		{
			std::ifstream in(portable::utf8_path(path), std::ios::binary);
			return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
		}

		bool plain_name(const std::string& name)
		{
			return !name.empty() && name.size() <= 32 && std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::islower(c) || std::isdigit(c) || c == '-'; });
		}

#ifdef _WIN32
		bool signed_by_us(const std::string& package, const std::string& signature)
		{
			auto bytes = [](const std::string& hex) {
				std::vector<unsigned char> out;
				for (size_t i = 0; i + 1 < hex.size(); i += 2)
					out.push_back((unsigned char)std::stoi(hex.substr(i, 2), nullptr, 16));
				return out;
			};
			std::vector<unsigned char> key = bytes(module_public_key), digest = bytes(sha256::hex(package));
			if (key.size() != sizeof(BCRYPT_ECCKEY_BLOB) + 64 || signature.size() != 64)
				return false;
			BCRYPT_ALG_HANDLE algorithm = nullptr;
			BCRYPT_KEY_HANDLE handle = nullptr;
			const bool good = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) == 0
				&& BCryptImportKeyPair(algorithm, nullptr, BCRYPT_ECCPUBLIC_BLOB, &handle, key.data(), (ULONG)key.size(), 0) == 0
				&& BCryptVerifySignature(handle, nullptr, digest.data(), (ULONG)digest.size(), (PUCHAR)signature.data(), (ULONG)signature.size(), 0) == 0;
			if (handle)
				BCryptDestroyKey(handle);
			if (algorithm)
				BCryptCloseAlgorithmProvider(algorithm, 0);
			return good;
		}

		// An https file, redirections followed
		bool fetch(const std::string& address, std::string& out, std::string& error)
		{
			const std::wstring url(address.begin(), address.end());
			wchar_t host[256] = {}, path[1024] = {};
			URL_COMPONENTS parts{};
			parts.dwStructSize = sizeof(parts);
			parts.lpszHostName = host, parts.dwHostNameLength = 255;
			parts.lpszUrlPath = path, parts.dwUrlPathLength = 1023;
			if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts))
				return error = "wrong address", false;
			HINTERNET session = WinHttpOpen(L"Evisto", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
			HINTERNET connection = session ? WinHttpConnect(session, host, parts.nPort, 0) : nullptr;
			HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
			bool done = false;
			DWORD status = 0, size = sizeof(status);
			if (request && WinHttpSetTimeouts(request, 15000, 15000, 30000, 30000)
				&& WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr)
				&& WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr) && status == 200)
			{
				char chunk[16384];
				DWORD read = 0;
				while (out.size() <= max_package && WinHttpReadData(request, chunk, sizeof(chunk), &read))
				{
					if (!read)
					{
						done = true;
						break;
					}
					out.append(chunk, read);
				}
			}
			if (!done)
				error = status && status != 200 ? "the server answers " + std::to_string(status) : "no answer";
			if (request) WinHttpCloseHandle(request);
			if (connection) WinHttpCloseHandle(connection);
			if (session) WinHttpCloseHandle(session);
			return done;
		}

		bool read_list(std::string& error)
		{
			std::string text;
			if (!fetch(list_address, text, error))
				return false;
			std::vector<Entry> found;
			std::istringstream lines(text);
			for (std::string line; std::getline(lines, line);)
			{
				Entry e;
				std::string protocol, system;
				std::istringstream words(line);
				if (words >> e.name >> e.version >> protocol >> system >> e.path && plain_name(e.name) && protocol == "1" && system == "win64"
					&& e.path.find("..") == std::string::npos && e.path.find(':') == std::string::npos)
					found.push_back(e);
			}
			const std::lock_guard guard(lock);
			entries = found;
			return true;
		}

		bool get_module(const std::string& name, std::string& error)
		{
			if (!read_list(error))
				return false;
			std::string path;
			for (const Entry& e : catalog())
				if (e.name == name)
					path = e.path;
			if (path.empty())
				return error = "the module \"" + name + "\" is not in the list", false;
			std::string package, signature;
			if (!fetch(repository + path, package, error) || !fetch(repository + path + ".sig", signature, error))
				return false;
			std::error_code failed;
			std::filesystem::create_directories(portable::utf8_path(folder()), failed);
			const std::string file = platform::combine(folder(), "download.zip");
			std::ofstream(portable::utf8_path(file), std::ios::binary).write(package.data(), (std::streamsize)package.size());
			std::ofstream(portable::utf8_path(file + ".sig"), std::ios::binary).write(signature.data(), (std::streamsize)signature.size());
			const bool done = install(file, error);
			std::filesystem::remove(portable::utf8_path(file), failed);
			std::filesystem::remove(portable::utf8_path(file + ".sig"), failed);
			return done;
		}
#endif

		// Runs a download on a thread of its own, one at a time
		template <class Work> void in_background(Work work)
		{
			if (busy.exchange(true))
				return;
			{
				const std::lock_guard guard(lock);
				failure.clear();
			}
			std::thread([work] {
				std::string error;
#ifdef _WIN32
				work(error);
#else
				error = "modules cannot be installed on this system yet";
#endif
				{
					const std::lock_guard guard(lock);
					failure = error;
				}
				busy = false;
			}).detach();
		}
	}

	std::string folder() { return platform::combine(portable::data_folder(), "modules"); }

	std::vector<std::string> examples()
	{
		std::vector<std::string> found;
		std::error_code failed;
		for (const auto& entry : std::filesystem::directory_iterator(portable::utf8_path(folder()), failed))
		{
			json::Value manifest;
			const std::u8string path = entry.path().u8string();
			const std::string root(path.begin(), path.end());
			if (json::parse(read_file(platform::combine(root, "module.json")), manifest) && plain_name(manifest.str("example")))
				found.push_back(platform::combine(root, manifest.str("example")));
		}
		std::sort(found.begin(), found.end());
		return found;
	}

	std::vector<Entry> local()
	{
		std::vector<Entry> found;
		std::error_code failed;
		for (const auto& entry : std::filesystem::directory_iterator(portable::utf8_path(folder()), failed))
		{
			json::Value manifest;
			const std::u8string path = entry.path().u8string();
			if (json::parse(read_file(platform::combine(std::string(path.begin(), path.end()), "module.json")), manifest) && plain_name(manifest.str("name")))
				found.push_back({ manifest.str("name"), manifest.str("version"), "" });
		}
		std::sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
		return found;
	}

	bool remove(const std::string& name, std::string& error)
	{
		if (!plain_name(name))
			return error = "wrong module name", false;
		const std::filesystem::path target = portable::utf8_path(folder()) / name;
		std::error_code failed;
		// the program first: while it runs it cannot be deleted, and the module stays whole
		std::filesystem::remove(target / ("evisto-db-" + name + ".exe"), failed);
		if (!failed)
			std::filesystem::remove_all(target, failed);
		if (failed)
			return error = "the module is in use: close its presentation", false;
		count++;
		return true;
	}

	bool is_signed(const std::string& package)
	{
#ifdef _WIN32
		return signed_by_us(read_file(package), read_file(package + ".sig"));
#else
		return false;
#endif
	}

	bool install(const std::string& package, std::string& error, bool any_origin)
	{
#ifdef _WIN32
		// the bytes which are checked are the ones unpacked: a copy of our own
		const std::string bytes = read_file(package), signature = read_file(package + ".sig");
		if (bytes.empty() || (!any_origin && !signed_by_us(bytes, signature)))
			return error = "the signature of the package is not the one of Evisto", false;
		const std::filesystem::path root = portable::utf8_path(folder()), staging = root / "new", copy = root / "package.zip";
		std::error_code failed;
		std::filesystem::create_directories(root, failed);
		std::filesystem::remove_all(staging, failed);
		std::ofstream(copy, std::ios::binary).write(bytes.data(), (std::streamsize)bytes.size());
		const std::string staged = platform::combine(folder(), "new");
		json::Value manifest;
		bool good = zip::unpack(platform::combine(folder(), "package.zip"), staged, "module.json", error)
			&& json::parse(read_file(platform::combine(staged, "module.json")), manifest);
		std::filesystem::remove(copy, failed);
		const std::string name = manifest.str("name");
		if (good && (!plain_name(name) || name == "new" || name == "old" || (int)manifest.num("protocol") != 1))
			good = false, error = "this module is made for another version of Evisto";
		if (good)
		{
			const std::filesystem::path target = root / name;
			const std::filesystem::path former = root / "old";
			std::filesystem::remove_all(former, failed);
			const bool replaced = std::filesystem::exists(target, failed);
			if (replaced)
				std::filesystem::rename(target, former, failed);
			if (!failed)
				std::filesystem::rename(staging, target, failed);
			if (failed)
			{
				good = false, error = "the module in use cannot be replaced: close its presentation";
				if (replaced && !std::filesystem::exists(target, failed))
					std::filesystem::rename(former, target, failed);
			}
			std::filesystem::remove_all(former, failed);
		}
		std::filesystem::remove_all(staging, failed);
		if (good)
			count++;
		else if (error.empty())
			error = "wrong package";
		return good;
#else
		error = "modules cannot be installed on this system yet";
		return false;
#endif
	}

	std::vector<Entry> catalog()
	{
		const std::lock_guard guard(lock);
		return entries;
	}

	// The lambdas are empty outside Windows: nothing to fetch with yet
	void list()
	{
#ifdef _WIN32
		in_background([](std::string& error) { read_list(error); });
#else
		in_background([](std::string&) {});
#endif
	}

	void download(const std::string& name)
	{
#ifdef _WIN32
		in_background([name](std::string& error) { get_module(name, error); });
#else
		in_background([](std::string&) {});
#endif
	}

	bool downloading() { return busy; }
	std::string download_error()
	{
		const std::lock_guard guard(lock);
		return failure;
	}
	int installed() { return count; }
}
