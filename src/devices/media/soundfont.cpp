// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/media/soundfont.h"
#include "common/portable.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>

#define TSF_IMPLEMENTATION
#include "../../../third/tsf/tsf.h"

namespace media::soundfont
{
	static tsf* bank(const Font& font) { return static_cast<tsf*>(font.get()); }

	Font load(const std::string& path, int rate)
	{
		// through a stream, for the names outside of the code page of Windows
		std::ifstream file(portable::utf8_path(path), std::ios::binary);
		const std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		tsf* f = data.empty() ? nullptr : tsf_load_memory(data.data(), (int)data.size());
		if (!f)
			return nullptr;
		// allocated now, so that nothing is while playing
		tsf_set_output(f, TSF_STEREO_INTERLEAVED, rate, 0.0f);
		tsf_set_max_voices(f, 64);
		for (int channel = 15; channel >= 0; channel--)
			tsf_channel_set_presetindex(f, channel, 0);
		return Font(f, [](void* p) { tsf_close(static_cast<tsf*>(p)); });
	}

	const std::vector<std::string>& instruments(const std::string& path)
	{
		static std::map<std::string, std::vector<std::string>> known;
		const auto found = known.find(path);
		if (found != known.end())
			return found->second;
		std::vector<std::string>& names = known[path];
		if (const Font font = load(path, 44100))
			for (int i = 0; i < tsf_get_presetcount(bank(font)); i++)
				names.emplace_back(tsf_get_presetname(bank(font), i));
		return names;
	}

	void event(const Font& font, int instrument, const unsigned char (&bytes)[3])
	{
		tsf* f = bank(font);
		const int kind = bytes[0] & 0xF0, channel = bytes[0] & 15, first = bytes[1] & 127, second = bytes[2] & 127;
		if (kind == 0x90 && second)
		{
			tsf_channel_set_presetindex(f, channel, std::clamp(instrument, 0, std::max(tsf_get_presetcount(f) - 1, 0)));
			tsf_channel_note_on(f, channel, first, second / 127.0f);
		}
		else if (kind == 0x80 || kind == 0x90)
			tsf_channel_note_off(f, channel, first);
		else if (kind == 0xB0)
			tsf_channel_midi_control(f, channel, first, second);
		else if (kind == 0xE0)
			tsf_channel_set_pitchwheel(f, channel, first | (second << 7));
	}

	void render(const Font& font, float* out, int frames)
	{
		tsf_render_float(bank(font), out, frames, 0);
	}
}
