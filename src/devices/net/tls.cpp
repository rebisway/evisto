// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/tls.h"
#include "devices/net/socket.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <vector>

#ifdef _WIN32
#	define WIN32_LEAN_AND_MEAN
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	define SECURITY_WIN32
#	include <windows.h>
#	include <security.h>
#	include <schannel.h>
#	pragma comment(lib, "secur32.lib")
#endif

namespace net
{
#ifdef _WIN32

	struct Stream::Tls
	{
		CredHandle credentials{};
		CtxtHandle context{};
		bool has_credentials = false, has_context = false, ended = false;
		SecPkgContext_StreamSizes sizes{};
		std::string cipher, plain;					// received and not yet decrypted; decrypted and not yet read

		~Tls()
		{
			if (has_context)
				DeleteSecurityContext(&context);
			if (has_credentials)
				FreeCredentialsHandle(&credentials);
		}

		// Decrypts the whole records held; false on an error of the protocol
		bool decrypt()
		{
			while (!cipher.empty() && !ended)
			{
				std::vector<char> record(cipher.begin(), cipher.end());
				SecBuffer parts[4] = { { (ULONG)record.size(), SECBUFFER_DATA, record.data() }, { 0, SECBUFFER_EMPTY, nullptr }, { 0, SECBUFFER_EMPTY, nullptr }, { 0, SECBUFFER_EMPTY, nullptr } };
				SecBufferDesc desc{ SECBUFFER_VERSION, 4, parts };
				const SECURITY_STATUS status = DecryptMessage(&context, &desc, 0, nullptr);
				if (status == SEC_E_INCOMPLETE_MESSAGE)
					return true;
				if (status == SEC_I_CONTEXT_EXPIRED)
					ended = true;
				else if (status != SEC_E_OK)
					return false;
				std::string extra;
				for (const SecBuffer& b : parts)
					if (b.BufferType == SECBUFFER_DATA && status == SEC_E_OK)
						plain.append((const char*)b.pvBuffer, b.cbBuffer);
					else if (b.BufferType == SECBUFFER_EXTRA)
						extra.assign((const char*)b.pvBuffer, b.cbBuffer);
				cipher.swap(extra);
			}
			return true;
		}
	};

	bool Stream::secure(const std::string& host, int ms, std::string& error)
	{
		auto tls = std::make_unique<Tls>();
		SCHANNEL_CRED settings{};
		settings.dwVersion = SCHANNEL_CRED_VERSION;
		settings.dwFlags = SCH_CRED_AUTO_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS | SCH_USE_STRONG_CRYPTO;
		if (AcquireCredentialsHandleA(nullptr, const_cast<char*>(UNISP_NAME_A), SECPKG_CRED_OUTBOUND, nullptr, &settings, nullptr, nullptr, &tls->credentials, nullptr) != SEC_E_OK)
		{
			error = "TLS is not available";
			return false;
		}
		tls->has_credentials = true;
		const ULONG wanted = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM;
		std::string received;
		bool more = false;							// bytes of the server are needed before the next step
		for (;;)
		{
			if (more)
			{
				char buffer[4096];
				const int got = tcp::receive(_socket, buffer, sizeof(buffer), ms);
				if (got <= 0)
				{
					error = "no answer to the TLS negotiation";
					return false;
				}
				received.append(buffer, got);
			}
			SecBuffer in[2] = { { (ULONG)received.size(), SECBUFFER_TOKEN, received.data() }, { 0, SECBUFFER_EMPTY, nullptr } };
			SecBuffer out[1] = { { 0, SECBUFFER_TOKEN, nullptr } };
			SecBufferDesc in_desc{ SECBUFFER_VERSION, 2, in }, out_desc{ SECBUFFER_VERSION, 1, out };
			ULONG attributes = 0;
			const SECURITY_STATUS status = InitializeSecurityContextA(&tls->credentials, tls->has_context ? &tls->context : nullptr,
				const_cast<char*>(host.c_str()), wanted, 0, 0, tls->has_context ? &in_desc : nullptr, 0, &tls->context, &out_desc, &attributes, nullptr);
			if (status == SEC_E_OK || status == SEC_I_CONTINUE_NEEDED)
				tls->has_context = true;
			bool sent = true;
			if (out[0].pvBuffer)
			{
				if (out[0].cbBuffer && (status == SEC_E_OK || status == SEC_I_CONTINUE_NEEDED))
					sent = tcp::send_all(_socket, std::string((const char*)out[0].pvBuffer, out[0].cbBuffer));
				FreeContextBuffer(out[0].pvBuffer);
			}
			if (status == SEC_E_INCOMPLETE_MESSAGE)
			{
				more = true;
				continue;
			}
			if (!sent || (status != SEC_E_OK && status != SEC_I_CONTINUE_NEEDED))
			{
				error = status == SEC_E_UNTRUSTED_ROOT ? "certificate of an unknown authority"
					: status == SEC_E_WRONG_PRINCIPAL ? "certificate of another name"
					: status == SEC_E_CERT_EXPIRED ? "expired certificate" : "TLS negotiation refused";
				return false;
			}
			if (in[1].BufferType == SECBUFFER_EXTRA)
				received.erase(0, received.size() - in[1].cbBuffer);
			else
				received.clear();
			if (status == SEC_E_OK)
				break;
			more = received.empty();
		}
		if (QueryContextAttributesA(&tls->context, SECPKG_ATTR_STREAM_SIZES, &tls->sizes) != SEC_E_OK)
		{
			error = "TLS negotiation refused";
			return false;
		}
		tls->cipher = std::move(received);
		_tls = std::move(tls);
		return true;
	}

	bool Stream::send_all(const std::string& data)
	{
		if (!_tls)
			return tcp::send_all(_socket, data);
		const auto& sizes = _tls->sizes;
		for (size_t at = 0; at < data.size();)
		{
			const ULONG n = (ULONG)std::min<size_t>(data.size() - at, sizes.cbMaximumMessage);
			std::vector<char> record((size_t)sizes.cbHeader + n + sizes.cbTrailer);
			std::memcpy(record.data() + sizes.cbHeader, data.data() + at, n);
			SecBuffer parts[4] = { { sizes.cbHeader, SECBUFFER_STREAM_HEADER, record.data() }, { n, SECBUFFER_DATA, record.data() + sizes.cbHeader },
				{ sizes.cbTrailer, SECBUFFER_STREAM_TRAILER, record.data() + sizes.cbHeader + n }, { 0, SECBUFFER_EMPTY, nullptr } };
			SecBufferDesc desc{ SECBUFFER_VERSION, 4, parts };
			if (EncryptMessage(&_tls->context, 0, &desc, 0) != SEC_E_OK
				|| !tcp::send_all(_socket, std::string(record.data(), (size_t)parts[0].cbBuffer + parts[1].cbBuffer + parts[2].cbBuffer)))
				return false;
			at += n;
		}
		return true;
	}

	int Stream::wait(int ms)
	{
		if (!_tls)
			return tcp::wait_readable(_socket, ms);
		if (!_tls->decrypt())
			return -1;
		return !_tls->plain.empty() || _tls->ended ? 1 : tcp::wait_readable(_socket, ms);
	}

	int Stream::receive(char* to, int n, int ms)
	{
		if (!_tls)
			return tcp::receive(_socket, to, n, ms);
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
		while (_tls->plain.empty())
		{
			if (!_tls->decrypt())
				return -1;
			if (!_tls->plain.empty() || _tls->ended)
				break;
			const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now()).count();
			char buffer[4096];
			const int got = tcp::receive(_socket, buffer, sizeof(buffer), (int)std::max<long long>(left, 0));
			if (got <= 0)
				return got;
			_tls->cipher.append(buffer, got);
		}
		const int count = (int)std::min<size_t>((size_t)n, _tls->plain.size());
		std::memcpy(to, _tls->plain.data(), count);
		_tls->plain.erase(0, count);
		return count;
	}

#else

	struct Stream::Tls {};

	bool Stream::secure(const std::string&, int, std::string& error)
	{
		error = "TLS is not available on this system";
		return false;
	}
	bool Stream::send_all(const std::string& data) { return tcp::send_all(_socket, data); }
	int Stream::wait(int ms) { return tcp::wait_readable(_socket, ms); }
	int Stream::receive(char* to, int n, int ms) { return tcp::receive(_socket, to, n, ms); }

#endif

	Stream::Stream(intptr_t socket) : _socket(socket) {}
	Stream::~Stream() = default;

	bool Stream::receive_exact(char* to, int n, int ms)
	{
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
		while (n > 0)
		{
			const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now()).count();
			const int got = receive(to, n, (int)std::max<long long>(left, 0));
			if (got <= 0)
				return false;
			to += got, n -= got;
		}
		return true;
	}
}
