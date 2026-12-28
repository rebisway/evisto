// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/secret.h"
#include <map>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#endif

namespace secret
{
	namespace
	{
		constexpr unsigned long long iterations = 600000;
		constexpr size_t salt_size = 16, nonce_size = 12, tag_size = 16, key_size = 32;
		using Bytes = std::vector<unsigned char>;

		std::string current, salt;						// the salt of what this session seals
		std::map<std::string, Bytes> keys;				// by salt: the derivation is slow on purpose
		std::map<std::string, std::string> opened;		// sealed -> plain, for undo which reads again

#ifdef _WIN32
		bool random(Bytes& out) { return BCryptGenRandom(nullptr, out.data(), (ULONG)out.size(), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0; }

		const Bytes& key_of(const std::string& with)
		{
			Bytes& key = keys[with];
			if (!key.empty())
				return key;
			BCRYPT_ALG_HANDLE hash = nullptr;
			key.resize(key_size);
			if (BCryptOpenAlgorithmProvider(&hash, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0
				|| BCryptDeriveKeyPBKDF2(hash, (PUCHAR)current.data(), (ULONG)current.size(), (PUCHAR)with.data(), (ULONG)with.size(), iterations, key.data(), (ULONG)key.size(), 0) != 0)
				key.clear();
			if (hash)
				BCryptCloseAlgorithmProvider(hash, 0);
			return key;
		}

		// AES-256-GCM in one go; the tag is written when sealing, checked when opening
		bool crypt(bool sealing, const Bytes& key, Bytes& nonce, Bytes& tag, const Bytes& in, Bytes& out)
		{
			BCRYPT_ALG_HANDLE aes = nullptr;
			BCRYPT_KEY_HANDLE handle = nullptr;
			BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
			BCRYPT_INIT_AUTH_MODE_INFO(info);
			info.pbNonce = nonce.data(), info.cbNonce = (ULONG)nonce.size();
			info.pbTag = tag.data(), info.cbTag = (ULONG)tag.size();
			out.resize(in.size());
			ULONG done = 0;
			bool good = key.size() == key_size && BCryptOpenAlgorithmProvider(&aes, BCRYPT_AES_ALGORITHM, nullptr, 0) == 0
				&& BCryptSetProperty(aes, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM, sizeof(BCRYPT_CHAIN_MODE_GCM), 0) == 0
				&& BCryptGenerateSymmetricKey(aes, &handle, nullptr, 0, (PUCHAR)key.data(), (ULONG)key.size(), 0) == 0;
			if (good)
				good = (sealing ? BCryptEncrypt : BCryptDecrypt)(handle, (PUCHAR)in.data(), (ULONG)in.size(), &info, nullptr, 0, out.data(), (ULONG)out.size(), &done, 0) == 0;
			if (handle)
				BCryptDestroyKey(handle);
			if (aes)
				BCryptCloseAlgorithmProvider(aes, 0);
			return good;
		}
#endif
	}

	void set_passphrase(const std::string& passphrase)
	{
		if (passphrase == current)
			return;
		forget();
		current = passphrase;
	}

	bool has_passphrase() { return !current.empty(); }

	void forget()
	{
		current.clear(), salt.clear(), keys.clear(), opened.clear();
	}

	std::string seal(const std::string& plain)
	{
#ifdef _WIN32
		if (current.empty())
			return {};
		if (salt.empty())
		{
			Bytes fresh(salt_size);
			if (!random(fresh))
				return {};
			salt.assign(fresh.begin(), fresh.end());
		}
		Bytes nonce(nonce_size), tag(tag_size), out;
		if (!random(nonce) || !crypt(true, key_of(salt), nonce, tag, Bytes(plain.begin(), plain.end()), out))
			return {};
		// salt, nonce, tag, then the data
		std::string bytes = salt + std::string(nonce.begin(), nonce.end()) + std::string(tag.begin(), tag.end()) + std::string(out.begin(), out.end());
		static const char digits[] = "0123456789abcdef";
		std::string hex;
		for (unsigned char b : bytes)
			hex += digits[b >> 4], hex += digits[b & 15];
		opened[hex] = plain;
		return hex;
#else
		return {};
#endif
	}

	bool open(const std::string& sealed, std::string& plain)
	{
		if (const auto known = opened.find(sealed); known != opened.end())
			return plain = known->second, true;
#ifdef _WIN32
		if (current.empty() || sealed.size() % 2 || sealed.size() < 2 * (salt_size + nonce_size + tag_size) || sealed.find_first_not_of("0123456789abcdef") != std::string::npos)
			return false;
		std::string bytes;
		for (size_t i = 0; i < sealed.size(); i += 2)
			bytes += (char)std::stoi(sealed.substr(i, 2), nullptr, 16);
		const std::string with = bytes.substr(0, salt_size);
		const auto at = [&](size_t from, size_t size) { return Bytes(bytes.begin() + from, bytes.begin() + from + size); };
		Bytes nonce = at(salt_size, nonce_size), tag = at(salt_size + nonce_size, tag_size), out;
		const size_t head = salt_size + nonce_size + tag_size;
		if (!crypt(false, key_of(with), nonce, tag, at(head, bytes.size() - head), out))
			return false;
		salt = with;									// the same key seals the changes
		plain.assign(out.begin(), out.end());
		opened[sealed] = plain;
		return true;
#else
		return false;
#endif
	}
}
