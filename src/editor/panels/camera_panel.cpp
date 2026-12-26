// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/camera_panel.h"
#include "editor/panels/rows.h"
#include "devices/media/camera.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/clock.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

namespace w = imgui_widgets;

namespace ui
{
	bool camera_combo(const char* id, std::string& name, std::vector<std::string>& known, const char* none_label)
	{
		bool changed = false;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (!ImGui::BeginCombo(id, name.empty() ? none_label : name.c_str()))
			return false;
		if (ImGui::IsWindowAppearing())
			known = media::Camera::list();
		if (ImGui::Selectable(none_label, name.empty()) && !name.empty())
			name.clear(), changed = true;
		for (const std::string& k : known)
			if (ImGui::Selectable(k.c_str(), k == name) && k != name)
				name = k, changed = true;
		ImGui::EndCombo();
		return changed;
	}

	void CameraPanel::draw(model::CameraWidget& c)
	{
		label_row("WIDGET_CAMERA");
		if (camera_combo("##device", c.device, _names, TR("CAMERA_DEFAULT")))
			_host.touch();
		w::row("");
		if (ImGui::Button(_preview ? TR("BTN_CAMERA_STOP") : TR("BTN_CAMERA_START")))
			_preview = !_preview;
		const std::string error = _host.camera_error(c);
		if (!error.empty())
			ImGui::TextWrapped("%s", TR(error.c_str()));
		label_row("PROP_MIRROR");
		if (ImGui::Checkbox("##mirror", &c.mirror))
			_host.touch();
		label_row("PROP_CIRCLE");
		if (ImGui::Checkbox("##circle", &c.circle))
			_host.touch();
		auto value = [&](const char* label, const char* id, float& v, float speed, double lo, double hi, const char* format) {
			label_row(label);
			double d = v;
			if (w::number(id, d, speed, lo, hi, format))
				v = (float)d, _host.touch();
		};
		if (!c.circle)
			value("PROP_RADIUS", "##radius", c.radius, 1.0f, 0.0, 2000.0, "%.0f");
		value("PROP_CAMERA_ZOOM", "##zoom", c.zoom, 0.01f, 1.0, 8.0, "%.2f");
		value("PROP_BORDER", "##border", c.border, 0.2f, 0.0, 200.0, "%.0f");
	}
}
