// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "export/pdf.h"
#include <cstdio>
#include <filesystem>
#include <fstream>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"

namespace exporter
{
	bool Pdf::add_page(const uint8_t* rgba, int width, int height, float width_pt, int quality)
	{
		if (!rgba || width <= 0 || height <= 0)
			return false;
		Page page;
		page.width = width, page.height = height;
		page.width_pt = width_pt, page.height_pt = width_pt * height / width;
		auto append = [](void* context, void* data, int size) {
			auto& out = *(std::vector<uint8_t>*)context;
			out.insert(out.end(), (const uint8_t*)data, (const uint8_t*)data + size);
		};
		// JPEG has no alpha: the pixels go as RGB
		std::vector<uint8_t> rgb((size_t)width * height * 3);
		for (size_t i = 0, n = (size_t)width * height; i < n; i++)
			rgb[i * 3] = rgba[i * 4], rgb[i * 3 + 1] = rgba[i * 4 + 1], rgb[i * 3 + 2] = rgba[i * 4 + 2];
		if (!stbi_write_jpg_to_func(append, &page.jpeg, width, height, 3, rgb.data(), quality))
			return false;
		_pages.push_back(std::move(page));
		return true;
	}

	// A string of the document information, as UTF-16BE between angle brackets: any character goes through
	static std::string pdf_text(const std::string& utf8)
	{
		std::string out = "<FEFF";
		char hex[8];
		for (size_t i = 0; i < utf8.size(); )
		{
			const unsigned char c = utf8[i];
			unsigned cp = c;
			int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
			if (extra)
				cp = c & (0x3F >> extra);
			i++;
			for (; extra > 0 && i < utf8.size(); extra--, i++)
				cp = cp << 6 | (utf8[i] & 0x3F);
			if (cp >= 0x10000)
			{
				cp -= 0x10000;
				snprintf(hex, sizeof(hex), "%04X", 0xD800 + (cp >> 10));
				out += hex;
				cp = 0xDC00 + (cp & 0x3FF);
			}
			snprintf(hex, sizeof(hex), "%04X", cp);
			out += hex;
		}
		return out + ">";
	}

	bool Pdf::save(const std::string& path, const std::string& title, std::string& error) const
	{
		if (_pages.empty())
		{
			error = "no page";
			return false;
		}
		// objects: 1 catalog, 2 page tree, 3 information, then per page: page, content, image
		std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
		std::vector<size_t> offsets;
		auto object = [&](const std::string& body) {
			offsets.push_back(out.size());
			out += std::to_string(offsets.size()) + " 0 obj\n" + body + "\nendobj\n";
		};
		const int n = (int)_pages.size();
		std::string kids;
		for (int i = 0; i < n; i++)
			kids += std::to_string(4 + i * 3) + " 0 R ";
		object("<< /Type /Catalog /Pages 2 0 R >>");
		object("<< /Type /Pages /Count " + std::to_string(n) + " /Kids [ " + kids + "] >>");
		object("<< /Title " + pdf_text(title) + " /Producer (Evisto) >>");
		char buffer[256];
		for (int i = 0; i < n; i++)
		{
			const Page& p = _pages[i];
			const int page = 4 + i * 3;
			snprintf(buffer, sizeof(buffer), "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.2f %.2f] /Contents %d 0 R "
				"/Resources << /XObject << /Im0 %d 0 R >> >> >>", p.width_pt, p.height_pt, page + 1, page + 2);
			object(buffer);
			snprintf(buffer, sizeof(buffer), "q %.2f 0 0 %.2f 0 0 cm /Im0 Do Q", p.width_pt, p.height_pt);
			const std::string content = buffer;
			object("<< /Length " + std::to_string(content.size()) + " >>\nstream\n" + content + "\nendstream");
			snprintf(buffer, sizeof(buffer), "<< /Type /XObject /Subtype /Image /Width %d /Height %d /ColorSpace /DeviceRGB "
				"/BitsPerComponent 8 /Filter /DCTDecode /Length %zu >>\nstream\n", p.width, p.height, p.jpeg.size());
			offsets.push_back(out.size());
			out += std::to_string(offsets.size()) + " 0 obj\n" + buffer;
			out.append((const char*)p.jpeg.data(), p.jpeg.size());
			out += "\nendstream\nendobj\n";
		}
		const size_t xref = out.size();
		out += "xref\n0 " + std::to_string(offsets.size() + 1) + "\n0000000000 65535 f \n";
		for (size_t o : offsets)
		{
			snprintf(buffer, sizeof(buffer), "%010zu 00000 n \n", o);
			out += buffer;
		}
		out += "trailer\n<< /Size " + std::to_string(offsets.size() + 1) + " /Root 1 0 R /Info 3 0 R >>\nstartxref\n"
			+ std::to_string(xref) + "\n%%EOF\n";

		std::ofstream f(std::filesystem::u8path(path), std::ios::binary);
		if (!f || !f.write(out.data(), (std::streamsize)out.size()))
		{
			error = "cannot write " + path;
			return false;
		}
		return true;
	}
}
