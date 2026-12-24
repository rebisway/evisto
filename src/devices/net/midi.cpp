// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/midi.h"
#include <algorithm>

#if defined(_WIN32)
#	define WIN32_LEAN_AND_MEAN
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <windows.h>
#	include <mmsystem.h>
#	pragma comment(lib, "winmm.lib")
#elif defined(__APPLE__)
#	include <CoreMIDI/CoreMIDI.h>
#else
#	include <atomic>
#	include <dirent.h>
#	include <fcntl.h>
#	include <fstream>
#	include <poll.h>
#	include <thread>
#	include <unistd.h>
#endif

namespace net::midi
{
	namespace
	{
		constexpr size_t max_queue = 4096;			// messages kept while the program does not take them

		// Number of data bytes after a status byte of a channel message
		int data_bytes(unsigned char status)
		{
			const unsigned char kind = status & 0xF0;
			return kind == 0xC0 || kind == 0xD0 ? 1 : 2;
		}
	}

	void Parser::feed(unsigned char byte, std::vector<Message>& out)
	{
		if (byte >= 0xF8)
			return;								// real time: clock, start, stop
		if (byte == 0xF0)
		{
			_sysex = true;
			return;
		}
		if (byte >= 0xF0)
		{
			_sysex = false, _status = 0;		// end of a system exclusive, or another system message
			return;
		}
		if (byte & 0x80)
		{
			_sysex = false, _status = byte, _count = 0;
			return;
		}
		if (_sysex || !_status)
			return;
		_data[_count++] = byte;
		if (_count == data_bytes(_status))
		{
			out.push_back({ _status, _data[0], (unsigned char)(_count == 2 ? _data[1] : 0) });
			_count = 0;							// the running status stays
		}
	}

	// The part shared by every system: a queue filled by the thread of the system, emptied by take()
	struct Queue
	{
		std::mutex lock;
		std::vector<Message> messages;
		void push(const Message& m)
		{
			std::lock_guard<std::mutex> guard(lock);
			if (messages.size() < max_queue)
				messages.push_back(m);
		}
	};

#if defined(_WIN32)

	static std::string narrow(const wchar_t* w)
	{
		const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
		std::string s(n > 0 ? n - 1 : 0, '\0');
		if (n > 1)
			WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
		return s;
	}

	std::vector<std::string> inputs()
	{
		std::vector<std::string> names;
		for (UINT i = 0; i < midiInGetNumDevs(); i++)
		{
			MIDIINCAPSW caps{};
			if (midiInGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
				names.push_back(narrow(caps.szPname));
		}
		return names;
	}

	std::vector<std::string> outputs()
	{
		std::vector<std::string> names;
		for (UINT i = 0; i < midiOutGetNumDevs(); i++)
		{
			MIDIOUTCAPSW caps{};
			if (midiOutGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
				names.push_back(narrow(caps.szPname));
		}
		return names;
	}

	struct Input::Impl
	{
		HMIDIIN handle = nullptr;
		Queue queue;
		static void CALLBACK received(HMIDIIN, UINT msg, DWORD_PTR self, DWORD_PTR param, DWORD_PTR)
		{
			if (msg != MIM_DATA)
				return;
			const unsigned char status = param & 0xFF;
			if (status < 0x80 || status >= 0xF0)
				return;
			reinterpret_cast<Impl*>(self)->queue.push({ status, (unsigned char)((param >> 8) & 0x7F), (unsigned char)((param >> 16) & 0x7F) });
		}
	};

	bool Input::open(const std::string& name)
	{
		close();
		const auto names = inputs();
		const auto it = std::find(names.begin(), names.end(), name);
		if (it == names.end())
			return false;
		if (midiInOpen(&_impl->handle, (UINT)(it - names.begin()), (DWORD_PTR)&Impl::received, (DWORD_PTR)_impl.get(), CALLBACK_FUNCTION) != MMSYSERR_NOERROR)
			return _impl->handle = nullptr, false;
		midiInStart(_impl->handle);
		return true;
	}

	void Input::close()
	{
		if (!_impl->handle)
			return;
		midiInStop(_impl->handle);
		midiInReset(_impl->handle);
		midiInClose(_impl->handle);
		_impl->handle = nullptr;
	}

	bool Input::is_open() const { return _impl->handle != nullptr; }

	struct Output::Impl
	{
		HMIDIOUT handle = nullptr;
	};

	bool Output::open(const std::string& name)
	{
		close();
		const auto names = outputs();
		const auto it = std::find(names.begin(), names.end(), name);
		if (it == names.end())
			return false;
		if (midiOutOpen(&_impl->handle, (UINT)(it - names.begin()), 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
			return _impl->handle = nullptr, false;
		return true;
	}

	void Output::close()
	{
		if (_impl->handle)
			midiOutClose(_impl->handle), _impl->handle = nullptr;
	}

	bool Output::is_open() const { return _impl->handle != nullptr; }

	void Output::send(const Message& m)
	{
		if (_impl->handle)
			midiOutShortMsg(_impl->handle, m[0] | (m[1] << 8) | (m[2] << 16));
	}

#elif defined(__APPLE__)

	static std::string endpoint_name(MIDIEndpointRef e)
	{
		CFStringRef name = nullptr;
		if (MIDIObjectGetStringProperty(e, kMIDIPropertyDisplayName, &name) != noErr || !name)
			return "";
		char text[256] = {};
		CFStringGetCString(name, text, sizeof(text), kCFStringEncodingUTF8);
		CFRelease(name);
		return text;
	}

	static MIDIClientRef client()
	{
		static MIDIClientRef c = 0;
		if (!c)
			MIDIClientCreate(CFSTR("Evisto"), nullptr, nullptr, &c);
		return c;
	}

	std::vector<std::string> inputs()
	{
		std::vector<std::string> names;
		for (ItemCount i = 0; i < MIDIGetNumberOfSources(); i++)
			names.push_back(endpoint_name(MIDIGetSource(i)));
		return names;
	}

	std::vector<std::string> outputs()
	{
		std::vector<std::string> names;
		for (ItemCount i = 0; i < MIDIGetNumberOfDestinations(); i++)
			names.push_back(endpoint_name(MIDIGetDestination(i)));
		return names;
	}

	struct Input::Impl
	{
		MIDIPortRef port = 0;
		MIDIEndpointRef source = 0;
		Parser parser;
		Queue queue;
		static void received(const MIDIPacketList* list, void* self, void*)
		{
			Impl* impl = static_cast<Impl*>(self);
			const MIDIPacket* p = &list->packet[0];
			std::vector<Message> out;
			for (UInt32 i = 0; i < list->numPackets; i++, p = MIDIPacketNext(p))
				for (UInt16 k = 0; k < p->length; k++)
					impl->parser.feed(p->data[k], out);
			for (const Message& m : out)
				impl->queue.push(m);
		}
	};

	bool Input::open(const std::string& name)
	{
		close();
		for (ItemCount i = 0; i < MIDIGetNumberOfSources(); i++)
			if (endpoint_name(MIDIGetSource(i)) == name)
			{
				if (MIDIInputPortCreate(client(), CFSTR("Evisto in"), &Impl::received, _impl.get(), &_impl->port) != noErr)
					return false;
				_impl->source = MIDIGetSource(i);
				MIDIPortConnectSource(_impl->port, _impl->source, nullptr);
				return true;
			}
		return false;
	}

	void Input::close()
	{
		if (!_impl->port)
			return;
		MIDIPortDisconnectSource(_impl->port, _impl->source);
		MIDIPortDispose(_impl->port);
		_impl->port = 0, _impl->source = 0;
	}

	bool Input::is_open() const { return _impl->port != 0; }

	struct Output::Impl
	{
		MIDIPortRef port = 0;
		MIDIEndpointRef destination = 0;
	};

	bool Output::open(const std::string& name)
	{
		close();
		for (ItemCount i = 0; i < MIDIGetNumberOfDestinations(); i++)
			if (endpoint_name(MIDIGetDestination(i)) == name)
			{
				if (MIDIOutputPortCreate(client(), CFSTR("Evisto out"), &_impl->port) != noErr)
					return false;
				_impl->destination = MIDIGetDestination(i);
				return true;
			}
		return false;
	}

	void Output::close()
	{
		if (_impl->port)
			MIDIPortDispose(_impl->port), _impl->port = 0, _impl->destination = 0;
	}

	bool Output::is_open() const { return _impl->port != 0; }

	void Output::send(const Message& m)
	{
		if (!_impl->port)
			return;
		Byte buffer[64];
		MIDIPacketList* list = reinterpret_cast<MIDIPacketList*>(buffer);
		MIDIPacket* p = MIDIPacketListInit(list);
		const Byte bytes[3] = { m[0], m[1], m[2] };
		p = MIDIPacketListAdd(list, sizeof(buffer), p, 0, data_bytes(m[0]) + 1, bytes);
		if (p)
			MIDISend(_impl->port, _impl->destination, list);
	}

#else

	// The raw MIDI devices of ALSA: /dev/snd/midiC<card>D<device>, named after their card in /proc/asound
	static std::vector<std::pair<std::string, std::string>> raw_devices()
	{
		std::vector<std::pair<std::string, std::string>> found;
		if (DIR* dir = opendir("/dev/snd"))
		{
			while (dirent* e = readdir(dir))
			{
				const std::string file = e->d_name;
				int card = 0, device = 0;
				if (file.rfind("midiC", 0) != 0 || std::sscanf(file.c_str(), "midiC%dD%d", &card, &device) != 2)
					continue;
				std::string name;
				std::ifstream id("/proc/asound/card" + std::to_string(card) + "/id");
				std::getline(id, name);
				found.push_back({ (name.empty() ? file : name) + " " + std::to_string(device), "/dev/snd/" + file });
			}
			closedir(dir);
		}
		std::sort(found.begin(), found.end());
		return found;
	}

	std::vector<std::string> inputs()
	{
		std::vector<std::string> names;
		for (const auto& d : raw_devices())
			names.push_back(d.first);
		return names;
	}

	std::vector<std::string> outputs() { return inputs(); }

	struct Input::Impl
	{
		int fd = -1;
		std::atomic<bool> running{ false };
		std::thread thread;
		Queue queue;
	};

	bool Input::open(const std::string& name)
	{
		close();
		for (const auto& d : raw_devices())
			if (d.first == name)
			{
				_impl->fd = ::open(d.second.c_str(), O_RDONLY | O_NONBLOCK);
				if (_impl->fd < 0)
					return false;
				_impl->running = true;
				Impl* impl = _impl.get();
				_impl->thread = std::thread([impl] {
					Parser parser;
					std::vector<Message> out;
					unsigned char buffer[256];
					while (impl->running)
					{
						pollfd p{ impl->fd, POLLIN, 0 };
						if (poll(&p, 1, 100) <= 0)
							continue;
						const ssize_t n = ::read(impl->fd, buffer, sizeof(buffer));
						for (ssize_t i = 0; i < n; i++)
							parser.feed(buffer[i], out);
						for (const Message& m : out)
							impl->queue.push(m);
						out.clear();
					}
				});
				return true;
			}
		return false;
	}

	void Input::close()
	{
		_impl->running = false;
		if (_impl->thread.joinable())
			_impl->thread.join();
		if (_impl->fd >= 0)
			::close(_impl->fd), _impl->fd = -1;
	}

	bool Input::is_open() const { return _impl->fd >= 0; }

	struct Output::Impl
	{
		int fd = -1;
	};

	bool Output::open(const std::string& name)
	{
		close();
		for (const auto& d : raw_devices())
			if (d.first == name)
				return (_impl->fd = ::open(d.second.c_str(), O_WRONLY | O_NONBLOCK)) >= 0;
		return false;
	}

	void Output::close()
	{
		if (_impl->fd >= 0)
			::close(_impl->fd), _impl->fd = -1;
	}

	bool Output::is_open() const { return _impl->fd >= 0; }

	void Output::send(const Message& m)
	{
		if (_impl->fd >= 0)
			(void)!::write(_impl->fd, m.data(), data_bytes(m[0]) + 1);
	}

#endif

	Input::Input() : _impl(std::make_unique<Impl>()) {}
	Input::~Input() { close(); }
	Output::Output() : _impl(std::make_unique<Impl>()) {}
	Output::~Output() { close(); }

	std::vector<Message> Input::take()
	{
		std::lock_guard<std::mutex> guard(_impl->queue.lock);
		std::vector<Message> out;
		out.swap(_impl->queue.messages);
		return out;
	}
}
