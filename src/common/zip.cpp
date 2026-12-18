// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/zip.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <vector>

// deflate and inflate come from the image libraries
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"
#include "stb/stb_image.h"

namespace fs = std::filesystem;

namespace zip
{
	static constexpr uint32_t local_signature = 0x04034b50, central_signature = 0x02014b50, end_signature = 0x06054b50;
	static constexpr size_t local_size = 30, central_size = 46, end_size = 22;
	static constexpr uint64_t max_size = 0xFFFFFFFEu;
	static constexpr uint64_t max_deflated = 32u << 20;		// larger files are stored: they are media, already compressed
	static constexpr uint64_t max_expanded = 1ull << 30, max_ratio = 100;	// beyond both, an archive is a decompression bomb
	static constexpr uint64_t max_single = 64u << 20;		// a file read alone: a thumbnail or a manifest
	static constexpr uint16_t utf8_flag = 1 << 11, encrypted_flag = 1;

	struct Entry
	{
		std::string name;							// UTF-8, with forward slashes
		uint16_t flags = 0, method = 0;				// 0 = stored, 8 = deflate
		uint32_t crc = 0, packed = 0, size = 0, offset = 0;
	};

	static fs::path path_of(const std::string& utf8)
	{
		return fs::path(std::u8string(utf8.begin(), utf8.end()));
	}

	// CRC-32 of the ZIP format, continued from `crc` (0 at the start)
	static uint32_t crc32(uint32_t crc, const char* data, size_t size)
	{
		static const std::array<uint32_t, 256> table = [] {
			std::array<uint32_t, 256> t{};
			for (uint32_t i = 0; i < 256; i++)
			{
				uint32_t c = i;
				for (int k = 0; k < 8; k++)
					c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
				t[i] = c;
			}
			return t;
		}();
		crc = ~crc;
		for (size_t i = 0; i < size; i++)
			crc = table[(crc ^ (uint8_t)data[i]) & 0xFF] ^ (crc >> 8);
		return ~crc;
	}

	// ---- Little endian numbers ----

	static void put16(std::string& s, uint32_t v) { s += (char)(v & 0xFF), s += (char)(v >> 8 & 0xFF); }
	static void put32(std::string& s, uint32_t v) { put16(s, v & 0xFFFF), put16(s, v >> 16); }
	static uint16_t get16(const char* p) { return (uint16_t)((uint8_t)p[0] | (uint8_t)p[1] << 8); }
	static uint32_t get32(const char* p) { return get16(p) | (uint32_t)get16(p + 2) << 16; }

	// ---- Writing ----

	// Files whose content is already compressed: they are stored as they are
	static bool is_compressed(const std::string& name)
	{
		std::string ext = name.substr(std::min(name.rfind('.'), name.size()));
		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		for (const char* e : { ".png", ".jpg", ".jpeg", ".gif", ".webp", ".mp4", ".m4v", ".mov", ".mkv", ".webm", ".avi", ".wmv", ".mp3", ".m4a", ".aac", ".ogg", ".flac", ".wma", ".zip", ".evo" })
			if (ext == e)
				return true;
		return false;
	}

	// The fields shared by the local and the central headers, from the version needed to the length of the extra field
	static void put_common(std::string& s, const Entry& e, uint32_t dos_time)
	{
		put16(s, 20), put16(s, e.flags), put16(s, e.method), put32(s, dos_time);
		put32(s, e.crc), put32(s, e.packed), put32(s, e.size), put16(s, (uint32_t)e.name.size()), put16(s, 0);
	}

	static std::string local_header(const Entry& e, uint32_t dos_time)
	{
		std::string s;
		put32(s, local_signature);
		put_common(s, e, dos_time);
		return s + e.name;
	}

	// Writes every file of the folder into `target`; the caller renames it once complete
	static bool write_archive(const fs::path& folder, const fs::path& target, std::string& error)
	{
		std::ofstream out(target, std::ios::binary | std::ios::trunc);
		if (!out)
			return error = "cannot write the archive", false;

		const std::time_t now = std::time(nullptr);
		const std::tm* t = std::localtime(&now);
		const uint32_t dos_time = t ? (uint32_t)(t->tm_year - 80) << 25 | (uint32_t)(t->tm_mon + 1) << 21 | (uint32_t)t->tm_mday << 16
			| (uint32_t)t->tm_hour << 11 | (uint32_t)t->tm_min << 5 | (uint32_t)t->tm_sec / 2 : 0;

		std::vector<Entry> entries;
		uint64_t offset = 0;
		for (const fs::directory_entry& file : fs::recursive_directory_iterator(folder))
		{
			if (!file.is_regular_file())
				continue;
			const std::u8string name = file.path().lexically_relative(folder).generic_u8string();
			Entry e;
			e.name.assign(name.begin(), name.end());
			e.flags = utf8_flag;
			e.offset = (uint32_t)offset;
			std::ifstream in(file.path(), std::ios::binary);
			const uint64_t size = file.file_size();
			if (!in)
				return error = "cannot read " + e.name, false;
			if (size > max_size || offset + size > max_size || entries.size() >= 0xFFFE)
				return error = "more than 4 GB: save in a folder", false;

			if (size > 0 && size <= max_deflated && !is_compressed(e.name))
			{
				std::string data((size_t)size, '\0');
				if (!in.read(data.data(), (std::streamsize)size))
					return error = "cannot read " + e.name, false;
				int length = 0;
				unsigned char* z = stbi_zlib_compress((unsigned char*)data.data(), (int)size, &length, 8);
				// without the header (2 bytes) and the checksum (4 bytes) of zlib
				const bool smaller = z && length > 6 && (uint64_t)length - 6 < size;
				e.crc = crc32(0, data.data(), data.size());
				e.size = (uint32_t)size;
				e.method = smaller ? 8 : 0;
				e.packed = smaller ? (uint32_t)length - 6 : e.size;
				const std::string header = local_header(e, dos_time);
				out.write(header.data(), (std::streamsize)header.size());
				out.write(smaller ? (const char*)z + 2 : data.data(), e.packed);
				std::free(z);
			}
			else
			{
				// copied by blocks; the checksum goes in the header afterwards
				const std::string header = local_header(e, dos_time);
				out.write(header.data(), (std::streamsize)header.size());
				std::vector<char> block(1 << 20);
				uint64_t copied = 0;
				while (in.read(block.data(), (std::streamsize)block.size()), in.gcount() > 0)
				{
					e.crc = crc32(e.crc, block.data(), (size_t)in.gcount());
					out.write(block.data(), in.gcount());
					copied += (uint64_t)in.gcount();
				}
				if (copied != size)
					return error = "cannot read " + e.name, false;
				e.packed = e.size = (uint32_t)size;
				const std::string full = local_header(e, dos_time);
				out.seekp((std::streamoff)offset);
				out.write(full.data(), (std::streamsize)full.size());
				out.seekp(0, std::ios::end);
			}
			offset += local_size + e.name.size() + e.packed;
			entries.push_back(std::move(e));
		}

		std::string directory;
		for (const Entry& e : entries)
		{
			put32(directory, central_signature);
			put16(directory, 20);
			put_common(directory, e, dos_time);
			put16(directory, 0), put16(directory, 0), put16(directory, 0), put32(directory, 0), put32(directory, e.offset);
			directory += e.name;
		}
		if (offset + directory.size() > max_size)
			return error = "more than 4 GB: save in a folder", false;
		std::string end;
		put32(end, end_signature), put16(end, 0), put16(end, 0), put16(end, (uint32_t)entries.size()), put16(end, (uint32_t)entries.size());
		put32(end, (uint32_t)directory.size()), put32(end, (uint32_t)offset), put16(end, 0);
		out.write(directory.data(), (std::streamsize)directory.size());
		out.write(end.data(), (std::streamsize)end.size());
		out.close();
		return out ? true : (error = "cannot write the archive (disk full?)", false);
	}

	bool pack(const std::string& folder, const std::string& archive, std::string& error)
	{
		try
		{
			const fs::path target = path_of(archive), partial = path_of(archive + ".tmp");
			std::error_code ec;
			if (!write_archive(path_of(folder), partial, error))
			{
				fs::remove(partial, ec);
				return false;
			}
			fs::rename(partial, target, ec);
			if (!ec)
				return true;
			error = "cannot replace " + archive + ": " + ec.message();
			fs::remove(partial, ec);
		}
		catch (const std::exception& e)
		{
			error = e.what();
		}
		return false;
	}

	// ---- Reading ----

	// Reads the central directory, found from the end of the file. False when the archive is damaged
	static bool read_directory(std::ifstream& in, uint64_t length, std::vector<Entry>& entries)
	{
		// the end record is followed by a comment of 64 KB at most
		const size_t tail = (size_t)std::min<uint64_t>(length, end_size + 0xFFFF);
		std::string s(tail, '\0');
		in.seekg((std::streamoff)(length - tail));
		if (tail < end_size || !in.read(s.data(), (std::streamsize)tail))
			return false;
		size_t at = tail - end_size;
		while (get32(&s[at]) != end_signature)
			if (at-- == 0)
				return false;
		const int count = get16(&s[at + 10]);
		const uint32_t size = get32(&s[at + 12]), offset = get32(&s[at + 16]);
		if ((uint64_t)offset + size > length)
			return false;
		std::string d(size, '\0');
		in.seekg((std::streamoff)offset);
		if (size && !in.read(d.data(), size))
			return false;
		size_t p = 0;
		for (int i = 0; i < count; i++)
		{
			if (p + central_size > d.size() || get32(&d[p]) != central_signature)
				return false;
			Entry e;
			e.flags = get16(&d[p + 8]), e.method = get16(&d[p + 10]);
			e.crc = get32(&d[p + 16]), e.packed = get32(&d[p + 20]), e.size = get32(&d[p + 24]), e.offset = get32(&d[p + 42]);
			const size_t name = get16(&d[p + 28]), rest = (size_t)get16(&d[p + 30]) + get16(&d[p + 32]);
			if (p + central_size + name + rest > d.size())
				return false;
			e.name = d.substr(p + central_size, name);
			std::replace(e.name.begin(), e.name.end(), '\\', '/');
			entries.push_back(std::move(e));
			p += central_size + name + rest;
		}
		return true;
	}

	// CON, NUL, COM1...: Windows opens the device, whatever the folder and the extension
	static bool is_device(std::string part)
	{
		part.resize(std::min(part.find('.'), part.size()));
		while (!part.empty() && part.back() == ' ')
			part.pop_back();
		for (char& c : part)
			c = (char)std::tolower((unsigned char)c);
		if (part == "con" || part == "prn" || part == "aux" || part == "nul" || part == "conin$" || part == "conout$")
			return true;
		// the digits 1, 2, 3 in superscript (C2 B9, C2 B2, C2 B3) count too
		if (part.compare(0, 3, "com") != 0 && part.compare(0, 3, "lpt") != 0)
			return false;
		const std::string n = part.substr(3);
		return (n.size() == 1 && n[0] >= '0' && n[0] <= '9') || n == "\xC2\xB9" || n == "\xC2\xB2" || n == "\xC2\xB3";
	}

	// Relative, without "..", drive, stream of a file (':') nor device
	static bool is_safe(const std::string& name)
	{
		if (name.empty() || name[0] == '/' || name.find(':') != std::string::npos || name.find('\0') != std::string::npos)
			return false;
		for (size_t at = 0; at <= name.size();)
		{
			const size_t end = std::min(name.find('/', at), name.size());
			if (name.compare(at, end - at, "..") == 0 || is_device(name.substr(at, end - at)))
				return false;
			at = end + 1;
		}
		return true;
	}

	// Writes one entry to `target` and checks its size and CRC
	static bool extract(std::ifstream& in, uint64_t length, const Entry& e, const fs::path& target)
	{
		char header[local_size];
		in.clear();
		in.seekg((std::streamoff)e.offset);
		if (!in.read(header, local_size) || get32(header) != local_signature)
			return false;
		const uint64_t start = (uint64_t)e.offset + local_size + get16(header + 26) + get16(header + 28);
		if (start + e.packed > length)
			return false;
		in.seekg((std::streamoff)start);
		fs::create_directories(target.parent_path());
		std::ofstream out(target, std::ios::binary | std::ios::trunc);
		uint32_t crc = 0;
		if (e.method == 0)
		{
			if (e.packed != e.size)
				return false;
			std::vector<char> block(1 << 20);
			for (uint64_t left = e.size; left > 0;)
			{
				const size_t n = (size_t)std::min<uint64_t>(left, block.size());
				if (!in.read(block.data(), (std::streamsize)n))
					return false;
				crc = crc32(crc, block.data(), n);
				out.write(block.data(), (std::streamsize)n);
				left -= n;
			}
		}
		else
		{
			// deflate shrinks 1032 times at most: a larger size is a forged one
			if (e.method != 8 || e.packed > INT32_MAX || e.size > INT32_MAX || e.size > (uint64_t)e.packed * 1032 + 1032)
				return false;
			std::string packed(e.packed, '\0'), data(e.size, '\0');
			if (!in.read(packed.data(), e.packed))
				return false;
			if (stbi_zlib_decode_noheader_buffer(data.data(), (int)e.size, packed.data(), (int)e.packed) != (int)e.size)
				return false;
			crc = crc32(0, data.data(), data.size());
			out.write(data.data(), (std::streamsize)data.size());
		}
		out.close();
		return out && crc == e.crc;
	}

	bool unpack(const std::string& archive, const std::string& folder, const std::string& root_file, std::string& error)
	{
		try
		{
			std::ifstream in(path_of(archive), std::ios::binary);
			std::vector<Entry> entries;
			if (!in)
				return error = "cannot read " + archive, false;
			const uint64_t length = fs::file_size(path_of(archive));
			if (!read_directory(in, length, entries))
				return error = archive + " is not a valid archive", false;

			// the folder of the root file, the shallowest one
			std::string root;
			bool found = false;
			uint64_t total = 0, packed = 0;
			for (const Entry& e : entries)
			{
				const size_t slash = e.name.rfind('/');
				const std::string parent = slash == std::string::npos ? "" : e.name.substr(0, slash + 1);
				if (e.name.substr(parent.size()) == root_file && (!found || parent.size() < root.size()))
					root = parent, found = true;
				total += e.size, packed += e.packed;
			}
			// entries that share the same bytes, or far larger than them
			if (packed > length || (total > max_expanded && total / max_ratio > length))
				return error = archive + " expands too much to be a presentation", false;
			if (!found)
				return error = "no " + root_file + " in " + archive, false;
			const fs::path target = path_of(folder);
			fs::create_directories(target);
			if (total > fs::space(target).available)
				return error = "not enough room on the disk to open " + archive, false;

			for (const Entry& e : entries)
			{
				if (e.name.compare(0, root.size(), root) != 0 || e.name.back() == '/')
					continue;								// outside the presentation, or a folder
				const std::string name = e.name.substr(root.size());
				if (!is_safe(name))
					return error = "unsafe name in " + archive + ": " + e.name, false;
				if (e.flags & encrypted_flag)
					return error = archive + " is encrypted", false;
				if (!extract(in, length, e, target / path_of(name)))
					return error = "damaged file in " + archive + ": " + e.name, false;
			}
			return true;
		}
		catch (const std::exception& e)
		{
			error = e.what();
			return false;
		}
	}
	bool extract_file(const std::string& archive, const std::string& name, const std::string& target, std::string& error)
	{
		try
		{
			std::ifstream in(path_of(archive), std::ios::binary);
			std::vector<Entry> entries;
			if (!in)
				return error = "cannot read " + archive, false;
			const uint64_t length = fs::file_size(path_of(archive));
			if (!read_directory(in, length, entries))
				return error = archive + " is not a valid archive", false;
			const Entry* best = nullptr;
			for (const Entry& e : entries)
				if ((e.name == name || (e.name.size() > name.size() && e.name.compare(e.name.size() - name.size() - 1, std::string::npos, "/" + name) == 0))
					&& (!best || e.name.size() < best->name.size()))
					best = &e;
			if (!best)
				return error = "no " + name + " in " + archive, false;
			if (best->flags & encrypted_flag)
				return error = archive + " is encrypted", false;
			if (best->size > max_single)
				return error = name + " is too large in " + archive, false;
			const fs::path file = path_of(target);
			if (file.has_parent_path())
				fs::create_directories(file.parent_path());
			if (!extract(in, length, *best, file))
				return error = "damaged file in " + archive + ": " + best->name, false;
			return true;
		}
		catch (const std::exception& e)
		{
			error = e.what();
			return false;
		}
	}
}
