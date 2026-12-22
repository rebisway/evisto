// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "export/pdf.h"
#include "common/portable.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"

namespace exporter
{
	bool Pdf::add_page(const uint8_t* rgba, int width, int height, float width_pt, std::vector<PageText> texts, int quality)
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
		page.texts = std::move(texts);
		_pages.push_back(std::move(page));
		return true;
	}

	static std::vector<unsigned> code_points(const std::string& utf8)
	{
		std::vector<unsigned> out;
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
			out.push_back(cp);
		}
		return out;
	}

	// UTF-16BE in hexadecimal
	static std::string utf16(unsigned cp)
	{
		char hex[12];
		if (cp >= 0x10000)
			snprintf(hex, sizeof(hex), "%04X%04X", 0xD800 + ((cp - 0x10000) >> 10), 0xDC00 + ((cp - 0x10000) & 0x3FF));
		else
			snprintf(hex, sizeof(hex), "%04X", cp);
		return hex;
	}

	// A string of the document information, as UTF-16BE between angle brackets: any character goes through
	static std::string pdf_text(const std::string& utf8)
	{
		std::string out = "<FEFF";
		for (const unsigned cp : code_points(utf8))
			out += utf16(cp);
		return out + ">";
	}

	// The fonts of the unseen text. Its characters have a width and a meaning but no drawing, so no font file goes into the PDF: they are
	// Type 3 fonts, of 256 characters each, filled in the order the characters are met.
	class TextFonts
	{
	public:
		struct Glyph { unsigned cp; int width; };	// thousandths of the size
		static constexpr int per_font = 256;

		// Index of a character among all; its width is the one of its first use, a line is stretched to its own width
		int index(unsigned cp, float advance)
		{
			const auto [it, added] = _index.try_emplace(cp, (int)glyphs.size());
			if (added)
				glyphs.push_back({ cp, std::max(1, (int)std::lround(advance * 1000.0f)) });
			return it->second;
		}
		int count() const { return ((int)glyphs.size() + per_font - 1) / per_font; }
		std::vector<Glyph> glyphs;

	private:
		std::map<unsigned, int> _index;
	};

	// The operators that write the texts of a page, `k` points per pixel
	static std::string text_content(const std::vector<PageText>& texts, float k, float height_pt, TextFonts& fonts)
	{
		std::string out = "BT 3 Tr\n";
		char buffer[160];
		for (const PageText& t : texts)
		{
			const std::vector<unsigned> cps = code_points(t.text);
			std::vector<int> codes;
			float natural = 0.0f;
			for (size_t i = 0; i < cps.size(); i++)
			{
				codes.push_back(fonts.index(cps[i], i < t.advances.size() ? t.advances[i] : 0.5f));
				natural += fonts.glyphs[codes.back()].width * 0.001f * t.size;
			}
			if (natural <= 0.0f)
				continue;
			// the y axis of a page goes up
			const float c = std::cos(t.angle), s = std::sin(t.angle);
			snprintf(buffer, sizeof(buffer), "%.4f %.4f %.4f %.4f %.2f %.2f Tm %.2f Tz\n", c, -s, s, c, t.x * k, height_pt - t.y * k, t.width / natural * 100.0f);
			out += buffer;
			for (size_t i = 0; i < codes.size();)
			{
				const int font = codes[i] / TextFonts::per_font;
				snprintf(buffer, sizeof(buffer), "/F%d %.2f Tf <", font, t.size * k);
				out += buffer;
				for (; i < codes.size() && codes[i] / TextFonts::per_font == font; i++)
				{
					snprintf(buffer, sizeof(buffer), "%02X", codes[i] % TextFonts::per_font);
					out += buffer;
				}
				out += "> Tj\n";
			}
		}
		return out + "ET";
	}

	// The dictionary of the fonts as the object `first`, then two objects per font (font, meaning of its codes), then the shapes: one per
	// width, empty. Its box gives the height of a selection.
	template <typename Object, typename Stream>
	static void write_fonts(const TextFonts& fonts, int first, Object&& object, Stream&& stream)
	{
		const int count = fonts.count();
		std::map<int, int> shapes;					// object of each width
		for (const TextFonts::Glyph& g : fonts.glyphs)
			shapes.try_emplace(g.width, 0);
		int next = first + 1 + count * 2;
		std::string procs;
		for (auto& [width, number] : shapes)
		{
			number = next++;
			procs += "/w" + std::to_string(width) + " " + std::to_string(number) + " 0 R ";
		}
		std::string dictionary = "<< ";
		for (int f = 0; f < count; f++)
			dictionary += "/F" + std::to_string(f) + " " + std::to_string(first + 1 + f * 2) + " 0 R ";
		object(dictionary + ">>");
		char hex[16];
		for (int f = 0; f < count; f++)
		{
			const int begin = f * TextFonts::per_font, end = std::min(begin + TextFonts::per_font, (int)fonts.glyphs.size());
			std::string names, widths, meaning;
			for (int i = begin; i < end; i++)
			{
				names += "/w" + std::to_string(fonts.glyphs[i].width) + " ";
				widths += std::to_string(fonts.glyphs[i].width) + " ";
				if ((i - begin) % 100 == 0)					// the most a block may hold
					meaning += (i > begin ? "endbfchar\n" : "") + std::to_string(std::min(100, end - i)) + " beginbfchar\n";
				snprintf(hex, sizeof(hex), "<%02X> <", i - begin);
				meaning += hex + utf16(fonts.glyphs[i].cp) + ">\n";
			}
			object("<< /Type /Font /Subtype /Type3 /FontBBox [0 -230 1000 930] /FontMatrix [0.001 0 0 0.001 0 0] /FirstChar 0 /LastChar "
				+ std::to_string(end - begin - 1) + " /Widths [ " + widths + "] /Encoding << /Type /Encoding /Differences [ 0 " + names + "] >> /CharProcs << "
				+ procs + ">> /Resources << >> /ToUnicode " + std::to_string(first + 2 + f * 2) + " 0 R >>");
			stream("/CIDInit /ProcSet findresource begin\n12 dict begin\nbegincmap\n/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def\n"
				"/CMapName /Adobe-Identity-UCS def\n/CMapType 2 def\n1 begincodespacerange\n<00> <FF>\nendcodespacerange\n" + meaning
				+ "endbfchar\nendcmap\nCMapName currentdict /CMap defineresource pop\nend\nend");
		}
		for (const auto& [width, number] : shapes)
			stream(std::to_string(width) + " 0 0 -230 " + std::to_string(width) + " 930 d1");
	}

	bool Pdf::save(const std::string& path, const std::string& title, std::string& error) const
	{
		if (_pages.empty())
		{
			error = "no page";
			return false;
		}
		// objects: 1 catalog, 2 page tree, 3 information, then per page: page, content, image, then the fonts of the text
		std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
		std::vector<size_t> offsets;
		auto object = [&](const std::string& body) {
			offsets.push_back(out.size());
			out += std::to_string(offsets.size()) + " 0 obj\n" + body + "\nendobj\n";
		};
		auto stream = [&](const std::string& content) { object("<< /Length " + std::to_string(content.size()) + " >>\nstream\n" + content + "\nendstream"); };
		const int n = (int)_pages.size(), fonts_object = 4 + n * 3;
		TextFonts fonts;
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
				"/Resources << /XObject << /Im0 %d 0 R >> /Font %d 0 R >> >>", p.width_pt, p.height_pt, page + 1, page + 2, fonts_object);
			object(buffer);
			snprintf(buffer, sizeof(buffer), "q %.2f 0 0 %.2f 0 0 cm /Im0 Do Q", p.width_pt, p.height_pt);
			stream(buffer + ("\n" + text_content(p.texts, p.width_pt / p.width, p.height_pt, fonts)));
			snprintf(buffer, sizeof(buffer), "<< /Type /XObject /Subtype /Image /Width %d /Height %d /ColorSpace /DeviceRGB "
				"/BitsPerComponent 8 /Filter /DCTDecode /Length %zu >>\nstream\n", p.width, p.height, p.jpeg.size());
			offsets.push_back(out.size());
			out += std::to_string(offsets.size()) + " 0 obj\n" + buffer;
			out.append((const char*)p.jpeg.data(), p.jpeg.size());
			out += "\nendstream\nendobj\n";
		}
		write_fonts(fonts, fonts_object, object, stream);
		const size_t xref = out.size();
		out += "xref\n0 " + std::to_string(offsets.size() + 1) + "\n0000000000 65535 f \n";
		for (size_t o : offsets)
		{
			snprintf(buffer, sizeof(buffer), "%010zu 00000 n \n", o);
			out += buffer;
		}
		out += "trailer\n<< /Size " + std::to_string(offsets.size() + 1) + " /Root 1 0 R /Info 3 0 R >>\nstartxref\n"
			+ std::to_string(xref) + "\n%%EOF\n";

		std::ofstream f(portable::utf8_path(path), std::ios::binary);
		if (!f || !f.write(out.data(), (std::streamsize)out.size()))
		{
			error = "cannot write " + path;
			return false;
		}
		return true;
	}
}
