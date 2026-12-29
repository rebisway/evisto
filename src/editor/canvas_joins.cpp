// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Links between any two slides, chosen by the user: the tool that makes them and their properties

#include "editor/canvas_editor.h"
#include "model/presentation.h"
#include "view/camera.h"
#include "view/layout.h"
#include "app/fields.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace w = imgui_widgets;

namespace ui
{
	static const ImU32 join_color = IM_COL32(90, 160, 255, 255);

	static std::string slide_label(const model::Presentation& p, int i)
	{
		return std::to_string(i + 1) + "  " + p.slides[i].title;
	}

	void CanvasEditor::start_join()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || refuse_locked(_slide))
			return;
		_join_from = _slide;
		set_tool(Tool::Join);
		_actions.overview();										// the other slide has to be in sight
		status(TR("JOIN_HELP"));
	}

	void CanvasEditor::join_slides(int from, int to)
	{
		if (from < 0 || from >= (int)_presentation.slides.size() || refuse_locked(from))
			return;
		const int link = _presentation.link_slides(from, to);
		if (link < 0)
			return;
		select(from, {});
		_join = link, _join_slide = from;
		_show_widget = true;
		_actions.name_step(i18n::fmt(TR("HIST_JOINED"), std::to_string(from + 1).c_str(), std::to_string(to + 1).c_str()));
		touch();
	}

	bool CanvasEditor::join_input()
	{
		if (_join_from < 0 || _join_from >= (int)_presentation.slides.size() || (!text_editing() && ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
		{
			_tool = Tool::None;
			status("");
			return false;
		}
		const ImGuiIO& io = ImGui::GetIO();
		if (io.WantCaptureMouse)
			return false;
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			return false;
		// a click beside the slides gives up
		_tool = Tool::None;
		status("");
		join_slides(_join_from, _layout.slide_at(_camera.to_world(io.MousePos)));
		return true;
	}

	bool CanvasEditor::select_join(const ImVec2& screen)
	{
		const float reach = std::max(8.0f / _camera.scale(), _presentation.slide_diameter * 0.01f);
		const int k = _layout.join_at(_camera.to_world(screen), reach);
		if (k < 0)
			return false;
		const view::Join join = _layout.joins[k];
		select(join.from, {});
		_join = join.index, _join_slide = join.from;
		_show_widget = true;
		return true;
	}

	// While the other slide is being chosen: a line to the mouse, and the slide under it. Otherwise the link of the properties
	void CanvasEditor::draw_join_tool(ImDrawList* dl) const
	{
		if (_tool == Tool::Join && _join_from >= 0 && _join_from < (int)_layout.centers.size())
		{
			const ImVec2 mouse = ImGui::GetIO().MousePos;
			const int under = ImGui::GetIO().WantCaptureMouse ? -1 : _layout.slide_at(_camera.to_world(mouse));
			const ImVec2 from = _camera.to_screen(_layout.centers[_join_from]);
			dl->AddLine(from, mouse, join_color, 2.0f);
			dl->AddCircleFilled(from, 5.0f, join_color);
			if (under >= 0 && under != _join_from)
				dl->AddCircle(_camera.to_screen(_layout.centers[under]), _layout.diameter * _layout.scales[under] * 0.5f * _camera.scale() + 6.0f, join_color, 0, 3.0f);
			return;
		}
		if (_tool != Tool::None || !_show_widget || _join < 0 || _join_slide != _slide)
			return;
		for (const view::Join& join : _layout.joins)
			if (join.from == _slide && join.index == _join)
				for (std::vector<ImVec2>& line : _layout.join_path(join, true))
				{
					for (ImVec2& q : line)
						q = _camera.to_screen(q);
					dl->AddPolyline(line.data(), (int)line.size(), IM_COL32(255, 255, 255, 200), 0, 1.5f);
				}
	}

	bool CanvasEditor::join_rows(model::Slide& slide)
	{
		using Shape = model::ShapeWidget;
		if (_join_slide != _slide)
			_join = -1, _join_slide = _slide;
		const int self = _slide, count = (int)_presentation.slides.size();
		bool changed = false;
		int removed = -1;
		for (int i = 0; i < (int)slide.links.size(); i++)
		{
			const int to = _presentation.slide_of(slide.links[i].to);
			if (to < 0)
				continue;
			ImGui::PushID(i);
			label_row("PROP_JOIN");
			if (ImGui::ArrowButton("##unfold", _join == i ? ImGuiDir_Down : ImGuiDir_Right))
				_join = _join == i ? -1 : i;
			ImGui::SameLine();
			const float button = ImGui::GetFrameHeight();
			ImGui::SetNextItemWidth(-button - ImGui::GetStyle().ItemSpacing.x);
			if (ImGui::BeginCombo("##to", slide_label(_presentation, to).c_str()))
			{
				for (int k = 0; k < count; k++)
				{
					if (k == self)
						continue;
					ImGui::PushID(k);
					if (ImGui::Selectable(slide_label(_presentation, k).c_str(), k == to) && k != to)
					{
						// the link keeps its look; nothing when there is already one to that slide
						const size_t before = slide.links.size();
						_presentation.link_slides(self, k);
						if (slide.links.size() > before)
						{
							slide.links[i].to = slide.links.back().to;
							slide.links.pop_back();
							changed = true;
						}
					}
					ImGui::PopID();
				}
				ImGui::EndCombo();
			}
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(button, 0.0f)))
				removed = i;
			ImGui::SetItemTooltip("%s", TR("BTN_DELETE"));
			if (_join == i)
			{
				model::SlideLink& l = slide.links[i];
				float bend = l.bend * 100.0f;
				label_row("PROP_BEND");
				if (number("##bend", bend, 0.5f, -100.0, 100.0, "%.0f %%"))
					l.bend = bend / 100.0f, changed = true;
				label_row("PROP_STROKE");
				changed |= color_edit("##join_color", l.color);
				label_row("PROP_STROKE_WIDTH");
				changed |= number("##join_width", l.width, 0.2f, 1.0, 500.0, "%.1f");
				label_row("PROP_DASH");
				int dash = (int)l.dash;
				if (w::combo("##join_dash", { TR("DASH_SOLID"), TR("DASH_DASHED"), TR("DASH_DOTTED") }, dash))
					l.dash = (Shape::Dash)dash, changed = true;
				const std::vector<std::string> names = { TR("HEAD_NONE"), TR("HEAD_TRIANGLE"), TR("HEAD_STEALTH"), TR("HEAD_OPEN"), TR("HEAD_CIRCLE"), TR("HEAD_DIAMOND"), TR("HEAD_BAR") };
				for (int e = 0; e < 2; e++)
				{
					label_row(e == 0 ? "PROP_HEAD_START" : "PROP_HEAD_END");
					int head = (int)l.heads[e];
					if (w::combo(e == 0 ? "##join_head0" : "##join_head1", names, head))
						l.heads[e] = (Shape::Head)head, changed = true;
				}
			}
			ImGui::PopID();
		}
		if (removed >= 0)
		{
			slide.links.erase(slide.links.begin() + removed);
			_join = -1, changed = true;
		}
		// the links that arrive here belong to the other slide
		int other = -1;
		for (int k = 0; slide.id && k < count; k++)
			for (const model::SlideLink& l : _presentation.slides[k].links)
				if (l.to == slide.id && k != self)
				{
					ImGui::PushID(k);
					label_row("PROP_JOINED_FROM");
					if (ImGui::Button(slide_label(_presentation, k).c_str(), ImVec2(-FLT_MIN, 0.0f)))
						other = k;
					ImGui::PopID();
				}
		w::row("");
		ImGui::BeginDisabled(count < 2);
		if (ImGui::Button(TR("BTN_JOIN"), ImVec2(-FLT_MIN, 0.0f)))
			start_join();
		ImGui::EndDisabled();
		if (other >= 0)
			select(other, {});
		return changed;
	}
}
