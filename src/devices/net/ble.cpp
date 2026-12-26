// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/ble.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>

#if defined(_WIN32)
#	define WIN32_LEAN_AND_MEAN
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <windows.h>
#	include <initguid.h>
#	include <setupapi.h>
#	include <bthledef.h>
#	include <bluetoothleapis.h>
#	pragma comment(lib, "setupapi.lib")
#	pragma comment(lib, "BluetoothApis.lib")
#endif

namespace net
{
	namespace
	{
		constexpr size_t max_queue = 256;
	}

	struct Ble::Shared
	{
		std::string id, error;
		std::vector<std::string> wanted;
		double period = 1.0;
		std::atomic<State> state{ State::Connecting };
		std::atomic<bool> running{ true };
		std::thread thread;
		std::mutex lock;							// guards the queues and the error
		std::vector<std::pair<std::string, std::string>> received, outgoing;

#if defined(_WIN32)
		void receive(const std::string& name, const BTH_LE_GATT_CHARACTERISTIC_VALUE* value, size_t room);
#endif
		void fail(const std::string& why)
		{
			{
				std::lock_guard<std::mutex> guard(lock);
				error = why;
			}
			state = State::Failed;
		}
		void run();
	};

#if defined(_WIN32)

	namespace
	{
		std::string lower(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			return text;
		}

		// A short UUID inside the base UUID of Bluetooth
		GUID guid_of(const BTH_LE_UUID& uuid)
		{
			if (!uuid.IsShortUuid)
				return uuid.Value.LongUuid;
			return { uuid.Value.ShortUuid, 0x0000, 0x1000, { 0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB } };
		}

		// Whether the name of a row designates this characteristic
		bool named(const std::string& name, const BTH_LE_UUID& uuid)
		{
			const GUID g = guid_of(uuid);
			char whole[40], brief[8] = "";
			std::snprintf(whole, sizeof(whole), "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", g.Data1, g.Data2, g.Data3,
				g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
			if (uuid.IsShortUuid)
				std::snprintf(brief, sizeof(brief), "%04x", uuid.Value.ShortUuid);
			const std::string wanted = lower(name);
			return wanted == whole || (brief[0] && wanted == brief);
		}

		// The address in the path of an interface: ...dev_a1b2c3d4e5f6...
		std::string address_of(const std::string& path)
		{
			for (size_t at = path.find("dev_"); at != std::string::npos; at = path.find("dev_", at + 1))
			{
				const std::string digits = path.substr(at + 4, 12);
				if (digits.size() == 12 && digits.find_first_not_of("0123456789abcdef") == std::string::npos)
					return digits;
			}
			return "";
		}

		// Calls `each` with the path (lower case) and the name of every interface of a class
		template<class Each> void interfaces(const GUID& kind, Each each)
		{
			const HDEVINFO set = SetupDiGetClassDevsA(&kind, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
			if (set == INVALID_HANDLE_VALUE)
				return;
			SP_DEVICE_INTERFACE_DATA data{ sizeof(data) };
			for (DWORD i = 0; SetupDiEnumDeviceInterfaces(set, nullptr, &kind, i, &data); i++)
			{
				DWORD size = 0;
				SetupDiGetDeviceInterfaceDetailA(set, &data, nullptr, 0, &size, nullptr);
				if (!size)
					continue;
				std::vector<char> buffer(size);
				auto* detail = (SP_DEVICE_INTERFACE_DETAIL_DATA_A*)buffer.data();
				detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
				SP_DEVINFO_DATA info{ sizeof(info) };
				if (!SetupDiGetDeviceInterfaceDetailA(set, &data, detail, size, nullptr, &info))
					continue;
				wchar_t wide[128] = {};
				char name[384] = {};
				if (SetupDiGetDeviceRegistryPropertyW(set, &info, SPDRP_FRIENDLYNAME, nullptr, (PBYTE)wide, sizeof(wide) - sizeof(wchar_t), nullptr))
					WideCharToMultiByte(CP_UTF8, 0, wide, -1, name, sizeof(name), nullptr, nullptr);
				each(lower(detail->DevicePath), std::string(name));
			}
			SetupDiDestroyDeviceInfoList(set);
		}

		HANDLE open_path(const std::string& path)
		{
			HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
			if (h == INVALID_HANDLE_VALUE)
				h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
			return h;
		}

		struct Followed
		{
			Ble::Shared* shared = nullptr;
			std::string name;						// as the rows name it
			HANDLE service = INVALID_HANDLE_VALUE;
			BTH_LE_GATT_CHARACTERISTIC characteristic{};
			BLUETOOTH_GATT_EVENT_HANDLE event = nullptr;
		};

		void CALLBACK notified(BTH_LE_GATT_EVENT_TYPE, PVOID parameter, PVOID context)
		{
			const auto* e = (const BLUETOOTH_GATT_VALUE_CHANGED_EVENT*)parameter;
			auto* followed = (Followed*)context;
			followed->shared->receive(followed->name, e->CharacteristicValue, e->CharacteristicValueDataSize);
		}

		// Asks the device to send the changes of a characteristic; false when it cannot
		bool subscribe(Followed& f)
		{
			USHORT count = 0;
			BluetoothGATTGetDescriptors(f.service, &f.characteristic, 0, nullptr, &count, BLUETOOTH_GATT_FLAG_NONE);
			std::vector<BTH_LE_GATT_DESCRIPTOR> descriptors(count);
			if (!count || FAILED(BluetoothGATTGetDescriptors(f.service, &f.characteristic, count, descriptors.data(), &count, BLUETOOTH_GATT_FLAG_NONE)))
				return false;
			for (auto& d : descriptors)
			{
				if (d.DescriptorType != ClientCharacteristicConfiguration)
					continue;
				BTH_LE_GATT_DESCRIPTOR_VALUE value{};
				value.DescriptorType = ClientCharacteristicConfiguration;
				value.ClientCharacteristicConfiguration.IsSubscribeToNotification = f.characteristic.IsNotifiable;
				value.ClientCharacteristicConfiguration.IsSubscribeToIndication = !f.characteristic.IsNotifiable;
				if (FAILED(BluetoothGATTSetDescriptorValue(f.service, &d, &value, BLUETOOTH_GATT_FLAG_NONE)))
					return false;
				BLUETOOTH_GATT_VALUE_CHANGED_EVENT_REGISTRATION registration{ 1, { f.characteristic } };
				return SUCCEEDED(BluetoothGATTRegisterEvent(f.service, CharacteristicValueChangedEvent, &registration, notified, &f, &f.event, BLUETOOTH_GATT_FLAG_NONE));
			}
			return false;
		}
	}

	void Ble::Shared::receive(const std::string& name, const BTH_LE_GATT_CHARACTERISTIC_VALUE* value, size_t room)
	{
		if (!value || room < sizeof(ULONG) || value->DataSize > room - sizeof(ULONG))
			return;
		std::lock_guard<std::mutex> guard(lock);
		if (received.size() < max_queue)
			received.push_back({ name, std::string((const char*)value->Data, value->DataSize) });
	}

	void Ble::Shared::run()
	{
		std::vector<HANDLE> handles;
		std::vector<std::unique_ptr<Followed>> followed;	// their address is given to the notifications
		std::string device;
		interfaces(GUID_BLUETOOTHLE_DEVICE_INTERFACE, [&](const std::string& path, const std::string&) {
			if (address_of(path) == id)
				device = path;
		});
		const HANDLE root = device.empty() ? INVALID_HANDLE_VALUE : open_path(device);
		USHORT count = 0;
		std::vector<BTH_LE_GATT_SERVICE> services;
		if (root != INVALID_HANDLE_VALUE)
		{
			handles.push_back(root);
			BluetoothGATTGetServices(root, 0, nullptr, &count, BLUETOOTH_GATT_FLAG_NONE);
			services.resize(count);
			if (!count || FAILED(BluetoothGATTGetServices(root, count, services.data(), &count, BLUETOOTH_GATT_FLAG_NONE)))
				services.clear();
		}
		for (auto& service : services)
		{
			// writing and notifications need the handle of the service itself
			std::string path;
			interfaces(guid_of(service.ServiceUuid), [&](const std::string& p, const std::string&) {
				if (p.find(id) != std::string::npos)
					path = p;
			});
			const HANDLE h = path.empty() ? INVALID_HANDLE_VALUE : open_path(path);
			if (h == INVALID_HANDLE_VALUE)
				continue;
			handles.push_back(h);
			USHORT n = 0;
			BluetoothGATTGetCharacteristics(h, &service, 0, nullptr, &n, BLUETOOTH_GATT_FLAG_NONE);
			std::vector<BTH_LE_GATT_CHARACTERISTIC> characteristics(n);
			if (!n || FAILED(BluetoothGATTGetCharacteristics(h, &service, n, characteristics.data(), &n, BLUETOOTH_GATT_FLAG_NONE)))
				continue;
			for (const auto& c : characteristics)
				for (const std::string& name : wanted)
					if (named(name, c.CharacteristicUuid))
						followed.push_back(std::make_unique<Followed>(Followed{ this, name, h, c }));
		}

		if (services.empty())
			fail("device not found or not reachable");
		else if (followed.size() < wanted.size())
			fail("characteristic not found");
		else
			state = State::Connected;
		for (auto& f : followed)
			if ((f->characteristic.IsNotifiable || f->characteristic.IsIndicatable) && !subscribe(*f) && !f->characteristic.IsReadable)
				fail("notifications refused: " + f->name);

		auto next = std::chrono::steady_clock::now();
		while (true)
		{
			const bool last = !running;
			std::vector<std::pair<std::string, std::string>> out;
			{
				std::lock_guard<std::mutex> guard(lock);
				out.swap(outgoing);
			}
			for (const auto& [name, bytes] : out)
				for (auto& f : followed)
				{
					if (f->name != name || !(f->characteristic.IsWritable || f->characteristic.IsWritableWithoutResponse))
						continue;
					std::vector<unsigned char> buffer(sizeof(BTH_LE_GATT_CHARACTERISTIC_VALUE) + bytes.size());
					auto* value = (BTH_LE_GATT_CHARACTERISTIC_VALUE*)buffer.data();
					value->DataSize = (ULONG)bytes.size();
					std::copy(bytes.begin(), bytes.end(), value->Data);
					BluetoothGATTSetCharacteristicValue(f->service, &f->characteristic, value, 0,
						f->characteristic.IsWritable ? BLUETOOTH_GATT_FLAG_NONE : BLUETOOTH_GATT_FLAG_WRITE_WITHOUT_RESPONSE);
					break;
				}
			if (last)
				break;
			if (std::chrono::steady_clock::now() >= next)
			{
				for (auto& f : followed)
				{
					if (f->event || !f->characteristic.IsReadable)
						continue;
					USHORT size = 0;
					BluetoothGATTGetCharacteristicValue(f->service, &f->characteristic, 0, nullptr, &size, BLUETOOTH_GATT_FLAG_NONE);
					std::vector<unsigned char> buffer(size);
					if (size && SUCCEEDED(BluetoothGATTGetCharacteristicValue(f->service, &f->characteristic, size, (PBTH_LE_GATT_CHARACTERISTIC_VALUE)buffer.data(), nullptr, BLUETOOTH_GATT_FLAG_FORCE_READ_FROM_DEVICE)))
						receive(f->name, (const BTH_LE_GATT_CHARACTERISTIC_VALUE*)buffer.data(), size);
				}
				next = std::chrono::steady_clock::now() + std::chrono::milliseconds((int)(period * 1000.0));
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
		}

		for (auto& f : followed)
			if (f->event)
				BluetoothGATTUnregisterEvent(f->event, BLUETOOTH_GATT_FLAG_NONE);
		for (const HANDLE h : handles)
			CloseHandle(h);
	}

	std::vector<Ble::Device> Ble::devices()
	{
		std::vector<Device> out;
		interfaces(GUID_BLUETOOTHLE_DEVICE_INTERFACE, [&](const std::string& path, const std::string& name) {
			if (const std::string id = address_of(path); !id.empty())
				out.push_back({ id, name });
		});
		return out;
	}

#else

	void Ble::Shared::run() { fail("Bluetooth LE is not available on this system"); }
	std::vector<Ble::Device> Ble::devices() { return {}; }

#endif

	Ble::Ble(const std::string& id, const std::vector<std::string>& wanted, double period) : _shared(std::make_unique<Shared>())
	{
		_shared->id = id, _shared->period = period;
		for (const std::string& name : wanted)
			if (std::find(_shared->wanted.begin(), _shared->wanted.end(), name) == _shared->wanted.end())
				_shared->wanted.push_back(name);
		_shared->thread = std::thread([s = _shared.get()] { s->run(); });
	}

	Ble::~Ble()
	{
		_shared->running = false;
		_shared->thread.join();
	}

	Ble::State Ble::state() const { return _shared->state; }

	std::string Ble::error() const
	{
		std::lock_guard<std::mutex> guard(_shared->lock);
		return _shared->error;
	}

	std::vector<std::pair<std::string, std::string>> Ble::take()
	{
		std::lock_guard<std::mutex> guard(_shared->lock);
		std::vector<std::pair<std::string, std::string>> out;
		out.swap(_shared->received);
		return out;
	}

	void Ble::write(const std::string& characteristic, const std::string& bytes)
	{
		std::lock_guard<std::mutex> guard(_shared->lock);
		if (_shared->outgoing.size() < max_queue)
			_shared->outgoing.push_back({ characteristic, bytes });
	}
}
