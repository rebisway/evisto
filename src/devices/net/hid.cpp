// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/hid.h"
#include <algorithm>
#include <cstdio>

#if defined(_WIN32)
#	define WIN32_LEAN_AND_MEAN
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <windows.h>
#	include <setupapi.h>
#	include <hidsdi.h>
#	pragma comment(lib, "hid.lib")
#	pragma comment(lib, "setupapi.lib")
#elif defined(__linux__)
#	include <dirent.h>
#	include <fcntl.h>
#	include <linux/hidraw.h>
#	include <sys/ioctl.h>
#	include <unistd.h>
#	include <cerrno>
#endif

namespace net
{
	namespace
	{
		constexpr int max_reports = 64;				// taken at a time, so that a fast device does not hold the frame

		std::string id_of(unsigned vendor, unsigned product)
		{
			char id[16];
			std::snprintf(id, sizeof(id), "%04x:%04x", vendor & 0xFFFF, product & 0xFFFF);
			return id;
		}
	}

#if defined(_WIN32)

	struct Hid::State
	{
		HANDLE device = INVALID_HANDLE_VALUE;
		OVERLAPPED reading{};
		std::string input;							// filled by the reading under way
		size_t output = 0;							// the length of a report written
		bool pending = false;
	};

	namespace
	{
		// Calls `each` with the path of every HID interface until it returns true
		template<class Each> void interfaces(Each each)
		{
			GUID guid;
			HidD_GetHidGuid(&guid);
			const HDEVINFO set = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
			if (set == INVALID_HANDLE_VALUE)
				return;
			SP_DEVICE_INTERFACE_DATA data{ sizeof(data) };
			for (DWORD i = 0; SetupDiEnumDeviceInterfaces(set, nullptr, &guid, i, &data); i++)
			{
				DWORD size = 0;
				SetupDiGetDeviceInterfaceDetailW(set, &data, nullptr, 0, &size, nullptr);
				std::vector<char> buffer(size);
				auto* detail = (SP_DEVICE_INTERFACE_DETAIL_DATA_W*)buffer.data();
				if (!size)
					continue;
				detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
				if (SetupDiGetDeviceInterfaceDetailW(set, &data, detail, size, nullptr, nullptr) && each(detail->DevicePath))
					break;
			}
			SetupDiDestroyDeviceInfoList(set);
		}

		// Keyboards and mice belong to the system: they cannot be opened
		HANDLE open_path(const wchar_t* path, DWORD access)
		{
			return CreateFileW(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
		}
	}

	std::vector<Hid::Device> Hid::devices()
	{
		std::vector<Device> out;
		interfaces([&](const wchar_t* path) {
			const HANDLE h = open_path(path, GENERIC_READ);
			if (h == INVALID_HANDLE_VALUE)
				return false;
			HIDD_ATTRIBUTES a{ sizeof(a) };
			if (HidD_GetAttributes(h, &a))
			{
				Device d{ id_of(a.VendorID, a.ProductID), "" };
				wchar_t product[128] = {};
				char name[384] = {};
				if (HidD_GetProductString(h, product, sizeof(product) - sizeof(wchar_t))
					&& WideCharToMultiByte(CP_UTF8, 0, product, -1, name, sizeof(name), nullptr, nullptr))
					d.name = name;
				if (std::none_of(out.begin(), out.end(), [&](const Device& o) { return o.id == d.id; }))
					out.push_back(d);
			}
			CloseHandle(h);
			return false;
		});
		return out;
	}

	Hid::Hid() : _state(std::make_unique<State>()) {}

	Hid::~Hid()
	{
		State& s = *_state;
		if (s.device == INVALID_HANDLE_VALUE)
			return;
		if (s.pending)
		{
			// the buffer must outlive the reading
			DWORD got = 0;
			CancelIoEx(s.device, &s.reading);
			GetOverlappedResult(s.device, &s.reading, &got, TRUE);
		}
		if (s.reading.hEvent)
			CloseHandle(s.reading.hEvent);
		CloseHandle(s.device);
	}

	bool Hid::open(const std::string& id)
	{
		State& s = *_state;
		interfaces([&](const wchar_t* path) {
			HANDLE h = open_path(path, GENERIC_READ | GENERIC_WRITE);
			if (h == INVALID_HANDLE_VALUE)
				h = open_path(path, GENERIC_READ);
			if (h == INVALID_HANDLE_VALUE)
				return false;
			HIDD_ATTRIBUTES a{ sizeof(a) };
			PHIDP_PREPARSED_DATA parsed = nullptr;
			HIDP_CAPS caps{};
			if (HidD_GetAttributes(h, &a) && id_of(a.VendorID, a.ProductID) == id && HidD_GetPreparsedData(h, &parsed))
			{
				const bool ok = HidP_GetCaps(parsed, &caps) == HIDP_STATUS_SUCCESS;
				HidD_FreePreparsedData(parsed);
				if (ok && caps.InputReportByteLength + caps.OutputReportByteLength > 0)
				{
					s.device = h;
					s.input.resize(caps.InputReportByteLength);
					s.output = caps.OutputReportByteLength;
					s.reading.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
					return true;
				}
			}
			CloseHandle(h);
			return false;
		});
		if (s.device == INVALID_HANDLE_VALUE)
			_error = "no device " + id;
		return is_open();
	}

	bool Hid::is_open() const { return _state->device != INVALID_HANDLE_VALUE && _error.empty(); }

	std::vector<std::string> Hid::take()
	{
		std::vector<std::string> out;
		State& s = *_state;
		while (is_open() && !s.input.empty() && (int)out.size() < max_reports)
		{
			DWORD got = 0;
			if (!s.pending)
			{
				ResetEvent(s.reading.hEvent);
				if (!ReadFile(s.device, s.input.data(), (DWORD)s.input.size(), nullptr, &s.reading) && GetLastError() != ERROR_IO_PENDING)
				{
					_error = "device lost";
					break;
				}
				s.pending = true;
			}
			if (!GetOverlappedResult(s.device, &s.reading, &got, FALSE))
			{
				if (GetLastError() != ERROR_IO_INCOMPLETE)
					s.pending = false, _error = "device lost";
				break;
			}
			s.pending = false;
			out.push_back(s.input.substr(0, got));
		}
		return out;
	}

	bool Hid::write(const std::string& report)
	{
		State& s = *_state;
		if (!is_open() || !s.output || report.size() > s.output)
			return false;
		std::string whole = report;
		whole.resize(s.output, '\0');				// Windows wants the whole length
		OVERLAPPED w{};
		w.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		DWORD done = 0;
		bool ok = WriteFile(s.device, whole.data(), (DWORD)whole.size(), nullptr, &w) || GetLastError() == ERROR_IO_PENDING;
		if (ok && WaitForSingleObject(w.hEvent, 100) != WAIT_OBJECT_0)
			CancelIoEx(s.device, &w), ok = false;
		ok = GetOverlappedResult(s.device, &w, &done, TRUE) && ok;
		CloseHandle(w.hEvent);
		return ok;
	}

#elif defined(__linux__)

	struct Hid::State
	{
		int fd = -1;
		bool numbered = false;						// the reports of the device carry an identifier
	};

	namespace
	{
		// Calls `each` with every /dev/hidraw* and its identification until it returns true
		template<class Each> void nodes(Each each)
		{
			DIR* dir = opendir("/dev");
			if (!dir)
				return;
			while (dirent* e = readdir(dir))
			{
				const std::string n = e->d_name;
				if (n.rfind("hidraw", 0) != 0)
					continue;
				const std::string path = "/dev/" + n;
				int fd = ::open(path.c_str(), O_RDWR | O_NONBLOCK);
				if (fd < 0)
					fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK);
				if (fd < 0)
					continue;
				hidraw_devinfo info{};
				if (ioctl(fd, HIDIOCGRAWINFO, &info) >= 0 && each(fd, id_of((unsigned short)info.vendor, (unsigned short)info.product)))
					break;							// kept open by the caller
				::close(fd);
			}
			closedir(dir);
		}

		// Whether the report descriptor holds a Report ID item
		bool has_report_ids(int fd)
		{
			int size = 0;
			hidraw_report_descriptor d{};
			if (ioctl(fd, HIDIOCGRDESCSIZE, &size) < 0)
				return false;
			d.size = size;
			if (ioctl(fd, HIDIOCGRDESC, &d) < 0)
				return false;
			for (unsigned i = 0; i < d.size;)
			{
				const unsigned char item = d.value[i];
				if ((item & 0xFC) == 0x84)
					return true;
				// a long item gives its length in the next byte
				i += item == 0xFE && i + 1 < d.size ? 3 + d.value[i + 1] : 1 + ((item & 3) == 3 ? 4 : item & 3);
			}
			return false;
		}
	}

	std::vector<Hid::Device> Hid::devices()
	{
		std::vector<Device> out;
		nodes([&](int fd, const std::string& id) {
			char name[256] = {};
			if (ioctl(fd, HIDIOCGRAWNAME(sizeof(name) - 1), name) < 0)
				name[0] = 0;
			if (std::none_of(out.begin(), out.end(), [&](const Device& o) { return o.id == id; }))
				out.push_back({ id, name });
			return false;
		});
		return out;
	}

	Hid::Hid() : _state(std::make_unique<State>()) {}

	Hid::~Hid()
	{
		if (_state->fd >= 0)
			::close(_state->fd);
	}

	bool Hid::open(const std::string& id)
	{
		nodes([&](int fd, const std::string& found) {
			if (found != id)
				return false;
			_state->fd = fd, _state->numbered = has_report_ids(fd);
			return true;
		});
		if (_state->fd < 0)
			_error = "no device " + id;
		return is_open();
	}

	bool Hid::is_open() const { return _state->fd >= 0 && _error.empty(); }

	std::vector<std::string> Hid::take()
	{
		std::vector<std::string> out;
		char buffer[4096];
		while (is_open() && (int)out.size() < max_reports)
		{
			const ssize_t n = ::read(_state->fd, buffer, sizeof(buffer));
			if (n <= 0)
			{
				if (n < 0 && errno != EAGAIN)
					_error = "device lost";
				break;
			}
			// the same layout as on Windows: the identifier first, 0 when the device has none
			out.push_back((_state->numbered ? std::string() : std::string(1, '\0')) + std::string(buffer, n));
		}
		return out;
	}

	bool Hid::write(const std::string& report)
	{
		return is_open() && ::write(_state->fd, report.data(), report.size()) == (ssize_t)report.size();
	}

#else

	struct Hid::State {};
	std::vector<Hid::Device> Hid::devices() { return {}; }
	Hid::Hid() : _state(std::make_unique<State>()) {}
	Hid::~Hid() {}
	bool Hid::open(const std::string&) { _error = "HID is not available on this system"; return false; }
	bool Hid::is_open() const { return false; }
	std::vector<std::string> Hid::take() { return {}; }
	bool Hid::write(const std::string&) { return false; }

#endif
}
