// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "remote/channel.h"
#include <chrono>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <sddl.h>
#pragma comment(lib, "advapi32.lib")
#else
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace remote
{
	static constexpr size_t max_message = 64u << 20;	// bytes; a request holds a whole presentation at most
	static constexpr int read_timeout = 5000;			// ms, for a program that connects and says nothing
	static constexpr int answer_timeout = 60000;		// ms, for the window to do what is asked

	std::string Server::exchange(const std::string& request)
	{
		std::unique_lock<std::mutex> lock(_mutex);
		_request = request;
		_state = State::Asked;
		const bool answered = _done.wait_for(lock, std::chrono::milliseconds(answer_timeout - 5000), [&] { return _state == State::Answered || _stopping; });
		_state = State::Idle;
		return answered && !_stopping ? std::move(_answer) : "{\"error\":true,\"text\":\"Evisto did not answer in time\"}";
	}

	bool Server::take(std::string& request)
	{
		std::lock_guard<std::mutex> lock(_mutex);
		if (_state != State::Asked)
			return false;
		request = std::move(_request);
		_state = State::Taken;
		return true;
	}

	void Server::answer(const std::string& text)
	{
		std::lock_guard<std::mutex> lock(_mutex);
		if (_state != State::Taken)
			return;										// too late, nobody waits any more
		_answer = text;
		_state = State::Answered;
		_done.notify_all();
	}

#ifdef _WIN32
	// SID of the user, as text
	static std::wstring user_sid()
	{
		std::wstring sid;
		HANDLE token = nullptr;
		if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
			return sid;
		alignas(TOKEN_USER) char buffer[256];
		DWORD size = 0;
		LPWSTR text = nullptr;
		if (GetTokenInformation(token, TokenUser, buffer, sizeof(buffer), &size) && ConvertSidToStringSidW(((TOKEN_USER*)buffer)->User.Sid, &text))
		{
			sid = text;
			LocalFree(text);
		}
		CloseHandle(token);
		return sid;
	}

	static std::wstring pipe_name()
	{
		return L"\\\\.\\pipe\\evisto-" + user_sid();
	}

	// Waits for an operation on the pipe; false when it fails, lasts too long or `stop` is set
	static bool finish(HANDLE pipe, OVERLAPPED& o, BOOL started, DWORD timeout, HANDLE stop, DWORD& moved)
	{
		if (!started)
		{
			if (GetLastError() != ERROR_IO_PENDING)
				return false;
			const HANDLE events[2] = { o.hEvent, stop };
			if (WaitForMultipleObjects(stop ? 2 : 1, events, FALSE, timeout) != WAIT_OBJECT_0)
			{
				CancelIoEx(pipe, &o);
				GetOverlappedResult(pipe, &o, &moved, TRUE);
				return false;
			}
		}
		return GetOverlappedResult(pipe, &o, &moved, TRUE) != 0;
	}

	static bool read_line(HANDLE pipe, std::string& line, DWORD timeout, HANDLE stop)
	{
		line.clear();
		OVERLAPPED o{};
		o.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		char buffer[65536];
		bool ok = false;
		while (line.size() < max_message)
		{
			ResetEvent(o.hEvent);
			DWORD got = 0;
			if (!finish(pipe, o, ReadFile(pipe, buffer, sizeof(buffer), nullptr, &o), timeout, stop, got) || got == 0)
				break;
			line.append(buffer, got);
			if (line.back() == '\n')
			{
				line.pop_back();
				ok = true;
				break;
			}
		}
		CloseHandle(o.hEvent);
		return ok;
	}

	static bool write_line(HANDLE pipe, const std::string& text, DWORD timeout, HANDLE stop)
	{
		const std::string line = text + "\n";
		OVERLAPPED o{};
		o.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		size_t done = 0;
		while (done < line.size())
		{
			ResetEvent(o.hEvent);
			DWORD sent = 0;
			if (!finish(pipe, o, WriteFile(pipe, line.data() + done, (DWORD)(line.size() - done), nullptr, &o), timeout, stop, sent) || sent == 0)
				break;
			done += sent;
		}
		CloseHandle(o.hEvent);
		return done == line.size();
	}

	bool Server::start()
	{
		if (_running)
			return true;
		// full access for the user alone; the first instance only: the name cannot be taken twice
		const std::wstring rights = L"D:P(A;;GA;;;" + user_sid() + L")";
		SECURITY_ATTRIBUTES security{ sizeof(security), nullptr, FALSE };
		if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(rights.c_str(), SDDL_REVISION_1, &security.lpSecurityDescriptor, nullptr))
			return false;
		const HANDLE pipe = CreateNamedPipeW(pipe_name().c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
			PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 65536, 65536, 0, &security);
		LocalFree(security.lpSecurityDescriptor);
		if (pipe == INVALID_HANDLE_VALUE)
			return false;
		_pipe = pipe;
		_stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		_stopping = false;
		_running = true;
		_thread = std::thread([this] { serve(); });
		return true;
	}

	void Server::stop()
	{
		if (!_running)
			return;
		{
			std::lock_guard<std::mutex> lock(_mutex);
			_stopping = true;
			_done.notify_all();
		}
		SetEvent((HANDLE)_stop_event);
		_thread.join();
		CloseHandle((HANDLE)_pipe);
		CloseHandle((HANDLE)_stop_event);
		_pipe = _stop_event = nullptr;
		_state = State::Idle;
		_running = false;
	}

	void Server::serve()
	{
		const HANDLE pipe = (HANDLE)_pipe, stop = (HANDLE)_stop_event;
		while (WaitForSingleObject(stop, 0) != WAIT_OBJECT_0)
		{
			OVERLAPPED o{};
			o.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
			DWORD none = 0;
			const BOOL at_once = ConnectNamedPipe(pipe, &o);
			const bool connected = !at_once && GetLastError() == ERROR_PIPE_CONNECTED ? true : finish(pipe, o, at_once, INFINITE, stop, none);
			CloseHandle(o.hEvent);
			std::string request;
			if (connected && read_line(pipe, request, read_timeout, stop) && write_line(pipe, exchange(request), read_timeout, stop))
			{
				// the other side closes once it has read all: disconnecting first would lose the end of the answer
				std::string rest;
				read_line(pipe, rest, read_timeout, stop);
			}
			DisconnectNamedPipe(pipe);
			if (!connected)
				WaitForSingleObject(stop, 50);			// a failure that lasts does not take the processor
		}
	}

	CallResult call(const std::string& request, std::string& answer)
	{
		const std::wstring name = pipe_name();
		const ULONGLONG limit = GetTickCount64() + answer_timeout;
		HANDLE pipe = INVALID_HANDLE_VALUE;
		for (;;)
		{
			// the server may know who calls, not act in their name
			pipe = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
				FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
			if (pipe != INVALID_HANDLE_VALUE)
				break;
			if (GetLastError() != ERROR_PIPE_BUSY)
				return CallResult::NobodyListens;
			if (GetTickCount64() > limit)
				return CallResult::Failed;
			WaitNamedPipeW(name.c_str(), 1000);			// another program is being served
		}
		const bool ok = write_line(pipe, request, read_timeout, nullptr) && read_line(pipe, answer, answer_timeout, nullptr);
		CloseHandle(pipe);
		return ok ? CallResult::Done : CallResult::Failed;
	}
#else
	// A folder only the user can enter: $XDG_RUNTIME_DIR, else one made in /tmp. Empty when it belongs to someone else.
	static std::string socket_path()
	{
		const char* runtime = std::getenv("XDG_RUNTIME_DIR");
		if (runtime && *runtime)
			return std::string(runtime) + "/evisto.socket";
		const std::string folder = "/tmp/evisto-remote-" + std::to_string(getuid());
		mkdir(folder.c_str(), 0700);
		struct stat s{};
		if (lstat(folder.c_str(), &s) != 0 || !S_ISDIR(s.st_mode) || s.st_uid != getuid() || (s.st_mode & 077) != 0)
			return "";
		return folder + "/evisto.socket";
	}

	static bool address_of(const std::string& path, sockaddr_un& address)
	{
		address = {};
		address.sun_family = AF_UNIX;
		if (path.empty() || path.size() >= sizeof(address.sun_path))
			return false;
		std::memcpy(address.sun_path, path.c_str(), path.size());
		return true;
	}

	// Waits until `fd` is ready; false on timeout or when `stop` is
	static bool ready(int fd, short events, int timeout, int stop)
	{
		pollfd fds[2] = { { fd, events, 0 }, { stop, POLLIN, 0 } };
		int n;
		do
			n = poll(fds, stop >= 0 ? 2 : 1, timeout);
		while (n < 0 && errno == EINTR);
		return n > 0 && !(stop >= 0 && fds[1].revents) && fds[0].revents;
	}

	static bool read_line(int fd, std::string& line, int timeout, int stop)
	{
		line.clear();
		char buffer[65536];
		while (line.size() < max_message)
		{
			if (!ready(fd, POLLIN, timeout, stop))
				return false;
			const ssize_t got = recv(fd, buffer, sizeof(buffer), 0);
			if (got <= 0)
				return false;
			line.append(buffer, (size_t)got);
			if (line.back() == '\n')
			{
				line.pop_back();
				return true;
			}
		}
		return false;
	}

	static bool write_line(int fd, const std::string& text, int timeout, int stop)
	{
#ifdef MSG_NOSIGNAL
		const int flags = MSG_NOSIGNAL;
#else
		const int flags = 0;
#endif
		const std::string line = text + "\n";
		size_t done = 0;
		while (done < line.size())
		{
			if (!ready(fd, POLLOUT, timeout, stop))
				return false;
			const ssize_t sent = send(fd, line.data() + done, line.size() - done, flags);
			if (sent <= 0)
				return false;
			done += (size_t)sent;
		}
		return true;
	}

	static int connect_to(const std::string& path)
	{
		sockaddr_un address;
		if (!address_of(path, address))
			return -1;
		const int fd = socket(AF_UNIX, SOCK_STREAM, 0);
		if (fd < 0)
			return -1;
		fcntl(fd, F_SETFD, FD_CLOEXEC);
		if (connect(fd, (const sockaddr*)&address, sizeof(address)) == 0)
			return fd;
		close(fd);
		return -1;
	}

	bool Server::start()
	{
		if (_running)
			return true;
		const std::string path = socket_path();
		sockaddr_un address;
		if (!address_of(path, address))
			return false;
		const int other = connect_to(path);
		if (other >= 0)
		{
			close(other);
			return false;								// another window listens
		}
		unlink(path.c_str());							// left by a crash
		_socket = socket(AF_UNIX, SOCK_STREAM, 0);
		if (_socket < 0)
			return false;
		fcntl(_socket, F_SETFD, FD_CLOEXEC);
		const mode_t mask = umask(0077);
		const bool bound = bind(_socket, (const sockaddr*)&address, sizeof(address)) == 0;
		umask(mask);
		if (!bound || listen(_socket, 8) != 0 || pipe(_stop_pipe) != 0)
		{
			close(_socket);
			_socket = -1;
			return false;
		}
		_stopping = false;
		_running = true;
		_thread = std::thread([this] { serve(); });
		return true;
	}

	void Server::stop()
	{
		if (!_running)
			return;
		{
			std::lock_guard<std::mutex> lock(_mutex);
			_stopping = true;
			_done.notify_all();
		}
		const char byte = 0;
		(void)!write(_stop_pipe[1], &byte, 1);
		_thread.join();
		close(_socket);
		close(_stop_pipe[0]);
		close(_stop_pipe[1]);
		_socket = _stop_pipe[0] = _stop_pipe[1] = -1;
		unlink(socket_path().c_str());
		_state = State::Idle;
		_running = false;
	}

	void Server::serve()
	{
		const int stop = _stop_pipe[0];
		while (!ready(stop, POLLIN, 0, -1))
		{
			if (!ready(_socket, POLLIN, -1, stop))
				continue;
			const int fd = accept(_socket, nullptr, nullptr);
			if (fd < 0)
				continue;
			fcntl(fd, F_SETFD, FD_CLOEXEC);
			std::string request;
			if (read_line(fd, request, read_timeout, stop))
				write_line(fd, exchange(request), read_timeout, stop);
			close(fd);
		}
	}

	CallResult call(const std::string& request, std::string& answer)
	{
		const int fd = connect_to(socket_path());
		if (fd < 0)
			return CallResult::NobodyListens;
		const bool ok = write_line(fd, request, read_timeout, -1) && read_line(fd, answer, answer_timeout, -1);
		close(fd);
		return ok ? CallResult::Done : CallResult::Failed;
	}
#endif
}
