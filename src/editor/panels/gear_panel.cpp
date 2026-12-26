// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/gear_panel.h"
#include "editor/panels/rows.h"
#include "model/fields.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/logic.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

namespace w = imgui_widgets;

namespace ui
{
	void GearPanel::draw(model::GearWidget& g)
	{
		label_row("PROP_GEAR_TEETH");
		double teeth = g.teeth;
		if (w::number("##teeth", teeth, 0.1f, 3.0, 400.0, "%.0f"))
			g.teeth = (int)teeth, _host.touch();
		label_row("PROP_GEAR_PRESSURE");
		if (w::number("##pressure", g.pressure, 0.1f, 1.0, 44.0, "%.1f")) _host.touch();
		label_row("PROP_GEAR_DEDENDUM");
		if (w::number("##dedendum", g.dedendum, 0.01f, 0.1, 3.0, "%.2f")) _host.touch();
		label_row("PROP_GEAR_SHIFT");
		if (w::number("##shift", g.shift, 0.01f, -10.0, 10.0, "%.2f")) _host.touch();
		label_row("PROP_GEAR_TIP");
		if (w::number("##tip", g.tip, 0.01f, -2.0, 4.0, "%.2f")) _host.touch();
		label_row("PROP_GEAR_SPOKES");
		double spokes = g.spokes;
		if (w::number("##spokes", spokes, 0.05f, 0.0, 12.0, "%.0f"))
			g.spokes = (int)spokes, _host.touch();
		label_row("PROP_GEAR_HUB");
		if (w::number("##hub", g.hub, 0.005f, 0.0, 0.8, "%.2f")) _host.touch();

		// how it turns: by itself, or meshed with another gear
		std::vector<std::string> drivers = { TR("GEAR_BY_ITSELF") };
		int chosen = 0;
		for (const auto& w : _host.slide().widgets)
			if (w.get() != &g && w->type() == model::WidgetType::Gear && !static_cast<const model::GearWidget&>(*w).output.empty())
			{
				drivers.push_back(static_cast<const model::GearWidget&>(*w).output);
				if (drivers.back() == g.mesh)
					chosen = (int)drivers.size() - 1;
			}
		label_row("PROP_GEAR_MESH");
		if (w::combo("##mesh", drivers, chosen))
		{
			g.mesh = chosen == 0 ? std::string() : drivers[chosen];
			if (!g.mesh.empty())
				_host.place_gear(g);
			_host.touch();
		}
		if (g.mesh.empty())
		{
			label_row("PROP_GEAR_SPEED");
			if (w::number("##speed", g.speed, 0.1f, -1e6, 1e6, "%g")) _host.touch();
			if (_host.channel_rows(g.channel, false, "PROP_CHANNEL", { Expected::Number, 0.0, 0.0, TR("PROP_GEAR_SPEED") }))
				_host.touch();
		}
		else
		{
			w::row("");
			if (ImGui::Button(TR("BTN_GEAR_PLACE")))
				_host.place_gear(g);
			ImGui::SetItemTooltip("%s", TR("BTN_GEAR_PLACE_TIP"));
		}
		label_row("PROP_BLOCK_OUTPUT");
		ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
		if (w::input("##gear_out", g.output, TR("PROP_CHANNEL_HINT"))) _host.touch();
		_host.channel_tip(g.output, { Expected::Number, -180.0, 180.0, TR("QTY_ANGLE") });
		ImGui::SameLine();
		ImGui::PushID("gear_output");
		if (_host.pick_channel(g.output)) _host.touch();
		ImGui::PopID();
		label_row("PROP_COLOR");
		if (color_edit("##gear_color", g.color)) _host.touch();
		label_row("PROP_GEAR_EDGE");
		if (color_edit("##gear_edge", g.edge)) _host.touch();
		label_row("PROP_GEAR_HOLE");
		if (color_edit("##gear_hole", g.hole)) _host.touch();
	}
}
