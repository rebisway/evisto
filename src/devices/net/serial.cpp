// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/serial.h"
#include <algorithm>

#if defined(_WIN32)
#	define WIN32_LEAN_AND_MEAN
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <windows.h>
#else
#	include <dirent.h>
#	include <fcntl.h>
#	include <poll.h>
#	include <termios.h>
#	include <unistd.h>
#endif

namespace net
{
	namespace
	{
		constexpr size_t max_lines = 1000;			// kept while the program does not take them
		constexpr size_t max_line = 4096;			// a line without end is cut there
	}

	SerialPort::~SerialPort() { close(); }

	std::string SerialPort::error() const
	{
		std::lock_guard<std::mutex> guard(_lock);
		return _error;
	}

	std::vector<std::string> SerialPort::take_lines()
	{
		std::lock_guard<std::mutex> guard(_lock);
		std::vector<std::string> out;
		out.swap(_lines);
		return out;
	}

	std::string SerialPort::take_bytes()
	{
		std::lock_guard<std::mutex> guard(_lock);
		std::string out;
		out.swap(_partial);
		return out;
	}

#if defined(_WIN32)

	std::vector<std::string> SerialPort::ports()
	{
		// the ports the system knows, from the registry
		std::vector<std::string> names;
		HKEY key;
		if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &key) != ERROR_SUCCESS)
			return names;
		for (DWORD i = 0;; i++)
		{
			char value_name[256], data[64];
			DWORD name_size = sizeof(value_name), data_size = sizeof(data) - 1, type = 0;
			if (RegEnumValueA(key, i, value_name, &name_size, nullptr, &type, (BYTE*)data, &data_size) != ERROR_SUCCESS)
				break;
			if (type == REG_SZ)
				data[data_size] = 0, names.push_back(data);
		}
		RegCloseKey(key);
		std::sort(names.begin(), names.end());
		return names;
	}

	bool SerialPort::open(const std::string& name, int baud, bool raw, bool even)
	{
		close();
		_raw = raw;
		const std::string path = "\\\\.\\" + name;			// COM10 and above need it
		HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
		if (h == INVALID_HANDLE_VALUE)
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = "cannot open " + name;
			return false;
		}
		DCB dcb{};
		dcb.DCBlength = sizeof(dcb);
		GetCommState(h, &dcb);
		dcb.BaudRate = (DWORD)baud, dcb.ByteSize = 8, dcb.Parity = even ? EVENPARITY : NOPARITY, dcb.fParity = even, dcb.StopBits = ONESTOPBIT;
		dcb.fBinary = TRUE, dcb.fDtrControl = DTR_CONTROL_ENABLE, dcb.fRtsControl = RTS_CONTROL_ENABLE;
		dcb.fOutxCtsFlow = dcb.fOutxDsrFlow = FALSE, dcb.fOutX = dcb.fInX = FALSE;
		SetCommState(h, &dcb);
		// a read returns after 100 ms without data, so that the thread can stop
		COMMTIMEOUTS t{};
		t.ReadIntervalTimeout = MAXDWORD, t.ReadTotalTimeoutMultiplier = MAXDWORD, t.ReadTotalTimeoutConstant = 100;		// or at the first bytes
		t.WriteTotalTimeoutConstant = 200;
		SetCommTimeouts(h, &t);
		_handle = h;
		_error.clear(), _partial.clear();
		_open = _running = true;
		_thread = std::thread(&SerialPort::run, this);
		return true;
	}

	void SerialPort::close()
	{
		_running = false;
		if (_thread.joinable())
			_thread.join();
		if (_handle)
			CloseHandle((HANDLE)_handle), _handle = nullptr;
		_open = false;
	}

	void SerialPort::write(const std::string& text)
	{
		DWORD written = 0;
		if (_handle && !WriteFile((HANDLE)_handle, text.data(), (DWORD)text.size(), &written, nullptr))
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = "write failed";
		}
	}

	static int read_some(void* handle, char* buffer, int size)
	{
		DWORD got = 0;
		return ReadFile((HANDLE)handle, buffer, (DWORD)size, &got, nullptr) ? (int)got : -1;
	}

#else

	std::vector<std::string> SerialPort::ports()
	{
		std::vector<std::string> names;
		if (DIR* dir = opendir("/dev"))
		{
			while (dirent* e = readdir(dir))
			{
				const std::string n = e->d_name;
#	if defined(__APPLE__)
				if (n.rfind("cu.", 0) == 0)
#	else
				if (n.rfind("ttyUSB", 0) == 0 || n.rfind("ttyACM", 0) == 0 || n.rfind("ttyAMA", 0) == 0)
#	endif
					names.push_back("/dev/" + n);
			}
			closedir(dir);
		}
		std::sort(names.begin(), names.end());
		return names;
	}

	static speed_t speed_of(int baud)
	{
		switch (baud)
		{
		case 1200: return B1200; case 2400: return B2400; case 4800: return B4800; case 9600: return B9600;
		case 19200: return B19200; case 38400: return B38400; case 57600: return B57600;
		case 230400: return B230400;
		default: return B115200;
		}
	}

	bool SerialPort::open(const std::string& name, int baud, bool raw, bool even)
	{
		close();
		_raw = raw;
		const int fd = ::open(name.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
		if (fd < 0)
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = "cannot open " + name;
			return false;
		}
		termios tio{};
		tcgetattr(fd, &tio);
		cfmakeraw(&tio);
		cfsetispeed(&tio, speed_of(baud)), cfsetospeed(&tio, speed_of(baud));
		tio.c_cflag |= CLOCAL | CREAD;
		tio.c_cflag &= ~(CSTOPB | PARENB | PARODD | CRTSCTS);
		if (even)
			tio.c_cflag |= PARENB;
		tcsetattr(fd, TCSANOW, &tio);
		_fd = fd;
		_error.clear(), _partial.clear();
		_open = _running = true;
		_thread = std::thread(&SerialPort::run, this);
		return true;
	}

	void SerialPort::close()
	{
		_running = false;
		if (_thread.joinable())
			_thread.join();
		if (_fd >= 0)
			::close(_fd), _fd = -1;
		_open = false;
	}

	void SerialPort::write(const std::string& text)
	{
		if (_fd >= 0 && ::write(_fd, text.data(), text.size()) < 0)
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = "write failed";
		}
	}

	static int read_some(int fd, char* buffer, int size)
	{
		pollfd p{ fd, POLLIN, 0 };
		if (poll(&p, 1, 100) <= 0)
			return 0;
		if (p.revents & (POLLERR | POLLHUP))
			return -1;
		const ssize_t n = ::read(fd, buffer, size);
		return n < 0 ? 0 : (int)n;
	}

#endif

	// Bytes into lines; a port that fails (unplugged) ends the thread and is shown closed
	void SerialPort::run()
	{
		char buffer[512];
		while (_running)
		{
#if defined(_WIN32)
			const int n = read_some(_handle, buffer, sizeof(buffer));
#else
			const int n = read_some(_fd, buffer, sizeof(buffer));
#endif
			if (n < 0)
			{
				std::lock_guard<std::mutex> guard(_lock);
				_error = "port lost";
				_open = false;
				return;
			}
			std::lock_guard<std::mutex> guard(_lock);
			if (_raw)
			{
				if (_partial.size() < max_line)
					_partial.append(buffer, n);
				continue;
			}
			for (int i = 0; i < n; i++)
			{
				const char c = buffer[i];
				if (c == '\n' || c == '\r')
				{
					if (!_partial.empty() && _lines.size() < max_lines)
						_lines.push_back(_partial);
					_partial.clear();
				}
				else if (_partial.size() < max_line)
					_partial += c;
			}
		}
	}
}
