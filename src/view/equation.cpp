// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/equation.h"
#include <algorithm>
#include <cstring>

namespace view
{
	namespace
	{
		struct Sign { const char* name; const char* text; };
		constexpr Sign signs[] = {
			{ "alpha", "\xce\xb1" }, { "beta", "\xce\xb2" }, { "gamma", "\xce\xb3" }, { "delta", "\xce\xb4" }, { "epsilon", "\xce\xb5" }, { "theta", "\xce\xb8" },
			{ "lambda", "\xce\xbb" }, { "mu", "\xce\xbc" }, { "pi", "\xcf\x80" }, { "rho", "\xcf\x81" }, { "sigma", "\xcf\x83" }, { "tau", "\xcf\x84" }, { "phi", "\xcf\x86" },
			{ "omega", "\xcf\x89" }, { "Delta", "\xce\x94" }, { "Sigma", "\xce\xa3" }, { "Omega", "\xce\xa9" }, { "sum", "\xe2\x88\x91" }, { "int", "\xe2\x88\xab" },
			{ "infty", "\xe2\x88\x9e" }, { "cdot", "\xc2\xb7" }, { "times", "\xc3\x97" }, { "pm", "\xc2\xb1" }, { "le", "\xe2\x89\xa4" }, { "ge", "\xe2\x89\xa5" },
			{ "ne", "\xe2\x89\xa0" }, { "approx", "\xe2\x89\x88" }, { "to", "\xe2\x86\x92" }, { "partial", "\xe2\x88\x82" } };

		// Lays a formula out from the left of its base line; draws it when `dl` is set. Returns its width, and widens
		// `up` and `down` to what it takes above and below that line
		struct Layout
		{
			ImDrawList* dl;
			ImU32 color;
			ImFont* font = ImGui::GetFont();

			float text(const std::string& s, float size, float x, float y, float& up, float& down)
			{
				if (s.empty())
					return 0.0f;
				up = std::max(up, size * 0.75f), down = std::max(down, size * 0.25f);
				if (dl)
					dl->AddText(font, size, ImVec2(x, y - size * 0.75f), color, s.c_str());
				return font->CalcTextSizeA(size, FLT_MAX, 0.0f, s.c_str()).x;
			}

			// A group in braces, or the single character or command which follows
			static std::string argument(const char*& p)
			{
				while (*p == ' ')
					p++;
				const char* start = p;
				if (*p == '{')
				{
					int depth = 0;
					for (start = ++p; *p && (*p != '}' || depth); p++)
						depth += *p == '{' ? 1 : *p == '}' ? -1 : 0;
					std::string inner(start, p);
					if (*p)
						p++;
					return inner;
				}
				if (*p == '\\')
					for (p++; (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'); p++) {}
				else if (*p)
					for (p++; (*p & 0xC0) == 0x80; p++) {}
				return std::string(start, p);
			}

			float row(const std::string& source, float size, float x, float y, float& up, float& down, int depth = 0)
			{
				if (depth > 8)
					return 0.0f;
				float at = x, base_end = x;
				std::string run;
				auto flush = [&] { at += text(run, size, at, y, up, down), run.clear(); };
				for (const char* p = source.c_str(); *p;)
				{
					if (*p == '^' || *p == '_')
					{
						flush();
						const bool above = *p++ == '^';
						const std::string inner = argument(p);
						const float small = size * 0.65f, shift = above ? -size * 0.42f : size * 0.22f;
						// an index and an exponent of the same letter stand one over the other
						const float from = (p[-1] != 0 && base_end > x) ? base_end : at;
						float u = 0.0f, d = 0.0f;
						const float w = row(inner, small, from, y + shift, u, d, depth + 1);
						up = std::max(up, u - shift), down = std::max(down, d + shift);
						base_end = (*p == '^' || *p == '_') ? from : x;
						if (!(*p == '^' || *p == '_'))
							at = std::max(at, from + w);
						continue;
					}
					if (*p != '\\')
					{
						run += *p++;
						continue;
					}
					const char* q = ++p;
					while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))
						p++;
					const std::string name(q, p);
					if (name == "frac")
					{
						flush();
						const std::string top = argument(p), bottom = argument(p);
						const float small = size * 0.85f, line = y - size * 0.28f;
						ImDrawList* kept = dl;
						dl = nullptr;
						float u1 = 0, d1 = 0, u2 = 0, d2 = 0;
						const float w1 = row(top, small, 0, 0, u1, d1, depth + 1), w2 = row(bottom, small, 0, 0, u2, d2, depth + 1);
						dl = kept;
						const float width = std::max(w1, w2) + size * 0.3f, y1 = line - d1 - size * 0.1f, y2 = line + u2 + size * 0.1f;
						float unused_up = 0, unused_down = 0;
						row(top, small, at + (width - w1) * 0.5f, y1, unused_up, unused_down, depth + 1);
						row(bottom, small, at + (width - w2) * 0.5f, y2, unused_up, unused_down, depth + 1);
						if (dl)
							dl->AddLine(ImVec2(at + size * 0.05f, line), ImVec2(at + width - size * 0.05f, line), color, std::max(1.0f, size * 0.05f));
						up = std::max(up, y - y1 + u1), down = std::max(down, y2 + d2 - y);
						at += width;
					}
					else if (name == "sqrt")
					{
						flush();
						const std::string inner = argument(p);
						float u = size * 0.75f, d = size * 0.25f;
						const float w = row(inner, size, at + size * 0.55f, y, u, d, depth + 1), top = y - u - size * 0.08f;
						if (dl)
						{
							const ImVec2 sign[] = { { at, y - size * 0.25f }, { at + size * 0.15f, y - size * 0.3f }, { at + size * 0.3f, y + d }, { at + size * 0.5f, top }, { at + size * 0.65f + w, top } };
							dl->AddPolyline(sign, 5, color, ImDrawFlags_None, std::max(1.0f, size * 0.05f));
						}
						up = std::max(up, y - top + size * 0.05f), down = std::max(down, d);
						at += w + size * 0.7f;
					}
					else
					{
						const Sign* found = std::find_if(std::begin(signs), std::end(signs), [&](const Sign& s) { return name == s.name; });
						if (found != std::end(signs))
							run += found->text;
						else if (name.empty() && *p)
							run += *p++;			// \{ \} and the like
						else
							run += name;
					}
					base_end = x;
				}
				flush();
				return at - x;
			}
		};
	}

	float markdown_math(const char* tex, const char* tex_end, float size, ImU32 color, ImDrawList* dl, ImVec2 pos, float* up, float* down, void*)
	{
		*up = *down = 0.0f;
		return Layout{ dl, color }.row(std::string(tex, tex_end), size, pos.x, pos.y, *up, *down);
	}

	ImVec2 equation_size(const std::string& source, float size)
	{
		float up = 0.0f, down = 0.0f;
		const float width = Layout{ nullptr, 0 }.row(source, size, 0, 0, up, down);
		return ImVec2(width, up + down);
	}

	std::vector<TextPart> split_formulas(const std::string& markdown)
	{
		std::vector<TextPart> parts;
		std::string text, formula;
		bool fenced = false, open = false;
		auto trim = [](const std::string& s) {
			const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
			return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
		};
		auto add = [&](bool is_formula, std::string& s) {
			if (!trim(s).empty() && s.find_first_not_of("\r\n") != std::string::npos)
				parts.push_back({ is_formula, s });
			s.clear();
		};
		for (size_t at = 0; at < markdown.size();)
		{
			const size_t end = std::min(markdown.find('\n', at), markdown.size());
			const std::string line = markdown.substr(at, end - at), bare = trim(line);
			at = end + 1;
			if (!open && bare.rfind("```", 0) == 0)
				fenced = !fenced;
			if (!fenced && open)
			{
				if (bare == "$$")
					open = false, add(true, formula);
				else
					formula += bare + " ";
			}
			else if (!fenced && bare == "$$")
				add(false, text), open = true;
			else if (!fenced && bare.size() > 4 && bare.rfind("$$", 0) == 0 && bare.compare(bare.size() - 2, 2, "$$") == 0)
			{
				add(false, text);
				formula = trim(bare.substr(2, bare.size() - 4));
				add(true, formula);
			}
			else
				text += line + "\n";
		}
		// a formula left open is shown as written
		if (open)
			text += "$$\n" + formula;
		add(false, text);
		return parts;
	}

	void draw_equation(ImDrawList* dl, const std::string& source, ImVec2 a, ImVec2 b, float size, ImU32 color)
	{
		const float W = b.x - a.x, H = b.y - a.y;
		if (size < 4.0f || W < 4.0f || H < 4.0f)
			return;
		float up = 0.0f, down = 0.0f;
		float width = Layout{ nullptr, color }.row(source, size, 0, 0, up, down);
		const float fit = std::min({ 1.0f, W * 0.95f / std::max(width, 1.0f), H * 0.95f / std::max(up + down, 1.0f) });
		size *= fit, width *= fit, up *= fit, down *= fit;
		float u = 0.0f, d = 0.0f;
		Layout{ dl, color }.row(source, size, a.x + (W - width) * 0.5f, a.y + (H + up - down) * 0.5f, u, d);
	}
}
