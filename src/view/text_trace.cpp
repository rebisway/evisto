// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/text_trace.h"
#include "imgui_internal.h"
#include <cmath>

namespace view
{
	static constexpr float least_px = 5.0f;				// smaller, a text cannot be read: the slides of the whole view

	static TextTrace* g_trace = nullptr;

	TextTrace::TextTrace() : _previous(g_trace) { g_trace = this; }
	TextTrace::~TextTrace() { g_trace = _previous; }
	TextTrace* TextTrace::current() { return g_trace; }
	TextTracePause::TextTracePause() : _paused(g_trace) { g_trace = nullptr; }
	TextTracePause::~TextTracePause() { g_trace = _paused; }

	void TextTrace::turn(size_t first, const ImVec2& c, float angle)
	{
		const float cs = std::cos(angle), sn = std::sin(angle);
		for (size_t i = first; i < texts.size(); i++)
		{
			TracedText& t = texts[i];
			const float x = t.base.x - c.x, y = t.base.y - c.y;
			t.base = ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs);
			t.angle += angle;
		}
	}

	void TextTrace::cover(const ImVec2 q[4])
	{
		std::erase_if(texts, [&](const TracedText& t) {
			// from the left end of the baseline to the middle of the text
			const float along = t.width * 0.5f, up = t.size * 0.35f, cs = std::cos(t.angle), sn = std::sin(t.angle);
			const ImVec2 m(t.base.x + along * cs + up * sn, t.base.y + along * sn - up * cs);
			int left = 0;
			for (int i = 0; i < 4; i++)
			{
				const ImVec2& a = q[i], & b = q[(i + 1) % 4];
				left += (b.x - a.x) * (m.y - a.y) - (b.y - a.y) * (m.x - a.x) > 0.0f;
			}
			return left == 0 || left == 4;
		});
	}

	void trace_text(ImFont* font, float px, const ImVec2& pos, const char* b, const char* e, const ImVec4& clip)
	{
		if (!g_trace || !font || px < least_px || b == e)
			return;
		ImFontBaked* baked = font->GetFontBaked(px);
		TracedText t;
		for (const char* s = b; s < e;)
		{
			unsigned int c = 0;
			const int n = ImTextCharFromUtf8(&c, s, e);
			if (n <= 0)
				break;
			if (c >= 32)
			{
				t.text.append(s, n);
				t.advances.push_back(baked->GetCharAdvance((ImWchar)c) / baked->Size);
				t.width += t.advances.back() * px;
			}
			s += n;
		}
		const float middle = pos.y + px * 0.5f;
		if (t.width <= 0.0f || middle < clip.y || middle > clip.w || pos.x >= clip.z || pos.x + t.width <= clip.x)
			return;
		t.base = ImVec2(pos.x, pos.y + baked->Ascent * px / baked->Size);
		t.size = px;
		g_trace->texts.push_back(std::move(t));
	}
}
