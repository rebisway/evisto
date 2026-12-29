// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/annotations.h"
#include "model/recording.h"
#include "script/pyscript.h"
#include "app/camera_controller.h"
#include "app/recording_manager.h"
#include "view/path.h"
#include "common/i18n.h"
#include "editor/shape_edit.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <utility>

namespace ui
{
	static constexpr float highlighter_factor = 5.0f;	// a highlighter stroke is this many times as thick as a pen stroke
	static constexpr uint8_t highlighter_alpha = 0x66;
	static constexpr float keep_tolerance = 1.2f;		// pixels between a stroke and its points once kept as a shape
	static constexpr uint32_t palette[] = { 0xFF3B30FF, 0xFFC84AFF, 0x34C759FF, 0x5AA0FFFF, 0xFFFFFFFF, 0x111111FF };

	static float distance_to_segment(const ImVec2& p, const ImVec2& a, const ImVec2& b)
	{
		const float ux = b.x - a.x, uy = b.y - a.y, vx = p.x - a.x, vy = p.y - a.y;
		const float len = ux * ux + uy * uy;
		const float t = len > 0.0f ? std::clamp((vx * ux + vy * uy) / len, 0.0f, 1.0f) : 0.0f;
		return std::hypot(vx - ux * t, vy - uy * t);
	}

	static ImU32 to_color(uint32_t rgba)
	{
		return IM_COL32(rgba >> 24 & 0xFF, rgba >> 16 & 0xFF, rgba >> 8 & 0xFF, rgba & 0xFF);
	}

	Annotations::Annotations(model::Presentation& presentation, CameraController& camera_controller, RecordingManager& recording, const bool& presenting, Actions actions)
		: _presentation(presentation), _camera_controller(camera_controller), _camera(camera_controller.camera), _layout(camera_controller.layout),
		  _recording(recording), _presenting(presenting), _actions(std::move(actions))
	{
	}

	void Annotations::put_away()
	{
		set(Ink::Off);
		_away_frame = ImGui::GetFrameCount();
	}

	bool Annotations::just_put_away() const { return _away_frame == ImGui::GetFrameCount(); }

	void Annotations::reset()
	{
		clear();
		_ink = Ink::Off;
	}

	// The annotations need the mouse of the user: a talk, or a recording paused
	bool Annotations::available() const
	{
		return _presenting && (!_recording.playback.playing || _recording.playback.paused);
	}

	void Annotations::record(int op, int b, const ImVec2& at, float size, const std::string& color)
	{
		if (!_recording.recording_now)
			return;
		model::RecordedEvent e;
		e.kind = model::RecordedEvent::Ink;
		e.a = op, e.b = b, e.x = at.x, e.y = at.y, e.size = size, e.key = color;
		_actions.add_event(e);
	}

	void Annotations::play(const model::RecordedEvent& e)
	{
		using E = model::RecordedEvent;
		switch (e.a)
		{
		case E::InkTool: _ink = (Ink)std::clamp(e.b, 0, (int)Ink::Eraser); _current.points.clear(); break;
		case E::InkBegin:
			_current = Stroke();
			_current.highlighter = e.b != 0;
			_current.color = model::color_from_text(e.key, _ink_color);
			_current.width = e.size;
			_current.points.push_back(ImVec2(e.x, e.y));
			break;
		case E::InkPoint:
			if (!_current.points.empty())
				_current.points.push_back(ImVec2(e.x, e.y));
			break;
		case E::InkEnd:
			if (!_current.points.empty())
				_strokes.push_back(std::move(_current));
			_current = Stroke();
			break;
		case E::InkErase:
			if (e.b >= 0 && e.b < (int)_strokes.size())
				_strokes.erase(_strokes.begin() + e.b);
			break;
		case E::InkUndo:
			if (!_strokes.empty())
				_strokes.pop_back();
			break;
		case E::InkClear: _strokes.clear(); _current.points.clear(); break;
		default: break;
		}
	}

	void Annotations::set(Ink ink)
	{
		if (ink != _ink)
			record(model::RecordedEvent::InkTool, (int)ink);
		_ink = ink;
		_inking = false;
		_current.points.clear();
	}

	void Annotations::clear()
	{
		_strokes.clear();
		_current.points.clear();
		_inking = false;
	}

	// Mouse of the pen and of the eraser. True when the mouse is theirs: the click does not move the talk
	bool Annotations::input()
	{
		// a playback draws its strokes itself: the clicks it replays with the pen out are not steps of the talk
		if (_recording.playback.playing && !_recording.playback.paused && _ink != Ink::Off)
			return !ImGui::GetIO().WantCaptureMouse;
		if (_ink == Ink::Off || !available())
		{
			_inking = false;
			return false;
		}
		const ImGuiIO& io = ImGui::GetIO();
		const float scale = _camera.scale();
		const float thickness = _ink_width / scale;						// world units
		if (!_inking)
		{
			if (io.WantCaptureMouse || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				return !io.WantCaptureMouse;
			_inking = true;
			_ink_last = io.MousePos;
			_camera_controller.pressed = _camera_controller.dragged = false;
			if (_ink != Ink::Eraser)
			{
				_current = Stroke();
				_current.highlighter = _ink == Ink::Highlighter;
				_current.color = _ink_color;
				_current.width = _current.highlighter ? thickness * highlighter_factor : thickness;
				_current.points.push_back(_camera.to_world(io.MousePos));
				record(model::RecordedEvent::InkBegin, _current.highlighter, _current.points.back(), _current.width, model::color_to_text(_current.color));
			}
		}
		if (_inking && ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			if (_ink == Ink::Eraser)
			{
				// a stroke touched by the eraser goes
				// everything the mouse went over since the last frame, whatever its speed
				const float reach = std::max(10.0f, _ink_width * 1.5f);
				const ImVec2 from = _ink_last;
				const int samples = std::max(1, (int)std::ceil(std::hypot(io.MousePos.x - from.x, io.MousePos.y - from.y) / (reach * 0.5f)));
				for (int k = 1; k <= samples; k++)
				{
					const ImVec2 at(from.x + (io.MousePos.x - from.x) * k / samples, from.y + (io.MousePos.y - from.y) * k / samples);
					auto touched = [&](const Stroke& s) {
						const float r = reach + s.width * scale * 0.5f;
						if (s.points.size() == 1)
							return std::hypot(at.x - _camera.to_screen(s.points[0]).x, at.y - _camera.to_screen(s.points[0]).y) <= r;
						for (size_t i = 1; i < s.points.size(); i++)
							if (distance_to_segment(at, _camera.to_screen(s.points[i - 1]), _camera.to_screen(s.points[i])) <= r)
								return true;
						return false;
					};
					// one by one, so that a recording takes them away in the same order
					for (int i = (int)_strokes.size() - 1; i >= 0; i--)
						if (touched(_strokes[i]))
						{
							_strokes.erase(_strokes.begin() + i);
							record(model::RecordedEvent::InkErase, i);
						}
				}
			}
			else if (!_current.points.empty())
			{
				const ImVec2 last = _camera.to_screen(_current.points.back());
				if (std::hypot(io.MousePos.x - last.x, io.MousePos.y - last.y) >= 2.0f)
				{
					_current.points.push_back(_camera.to_world(io.MousePos));
					record(model::RecordedEvent::InkPoint, 0, _current.points.back());
				}
			}
			_ink_last = io.MousePos;
			return true;
		}
		if (_inking)
		{
			// released
			if (_ink != Ink::Eraser && !_current.points.empty())
			{
				_strokes.push_back(std::move(_current));
				record(model::RecordedEvent::InkEnd);
			}
			_current = Stroke();
			_inking = false;
		}
		return true;
	}

	void Annotations::draw(ImDrawList* dl, const view::Camera& cam) const
	{
		if (_strokes.empty() && _current.points.empty())
			return;
		auto draw = [&](const Stroke& s) {
			ImU32 color = to_color(s.color);
			if (s.highlighter)
				color = (color & ~IM_COL32_A_MASK) | (ImU32)highlighter_alpha << IM_COL32_A_SHIFT;
			const float width = std::max(s.width * cam.scale(), 1.0f);
			if (s.points.size() == 1)
			{
				dl->AddCircleFilled(cam.to_screen(s.points[0]), width * 0.5f, color);
				return;
			}
			std::vector<ImVec2> points;
			for (const ImVec2& p : s.points)
				points.push_back(cam.to_screen(p));
			dl->AddPolyline(points.data(), (int)points.size(), color, ImDrawFlags_RoundCornersAll, width);
		};
		// highlighters under the ink, as on paper
		for (int pass = 0; pass < 2; pass++)
		{
			for (const Stroke& s : _strokes)
				if (s.highlighter == (pass == 0))
					draw(s);
			if (!_current.points.empty() && _current.highlighter == (pass == 0))
				draw(_current);
		}
	}

	// Strokes become free shapes on the slide where they start, kept by the presentation
	void Annotations::keep()
	{
		int kept = 0;
		std::vector<Stroke> left;
		for (const Stroke& s : _strokes)
		{
			// a stroke belongs to the slide under its start; the others, drawn in the empty space, stay annotations
			const int slide = _layout.slide_at(s.points.front());
			if (slide < 0 || slide >= (int)_presentation.slides.size() || _presentation.slides[slide].locked)
			{
				left.push_back(s);
				continue;
			}
			std::vector<ImVec2> points = s.points;
			if (points.size() == 1)
				points.push_back(ImVec2(points[0].x + 0.01f, points[0].y));
			points = view::simplified(points, keep_tolerance / _camera.scale());
			auto shape = std::make_unique<model::ShapeWidget>();
			shape->kind = model::ShapeWidget::Kind::Freehand;
			shape->smooth = true;
			shape->closed = false;
			shape->focusable = false;
			shape->stroke = s.highlighter ? (s.color & 0xFFFFFF00) | highlighter_alpha : s.color;
			shape->stroke_width = s.width / _layout.scales[slide];
			shape->fill = 0;
			const ImVec2 origin = _layout.slide_min(slide);
			for (ImVec2& p : points)
				p = _layout.to_slide(slide, p), p = ImVec2(p.x - origin.x, p.y - origin.y);
			fit_points(*shape, ImVec2(0.0f, 0.0f), points);
			_presentation.slides[slide].widgets.push_back(std::move(shape));
			kept++;
		}
		if (kept > 0)
			_actions.touch();
		_strokes.swap(left);
		// a recording sees the strokes kept go: the ones left are drawn again
		if (_recording.recording_now && kept > 0)
		{
			record(model::RecordedEvent::InkClear);
			for (const Stroke& s : _strokes)
			{
				record(model::RecordedEvent::InkBegin, s.highlighter, s.points.front(), s.width, model::color_to_text(s.color));
				for (size_t i = 1; i < s.points.size(); i++)
					record(model::RecordedEvent::InkPoint, 0, s.points[i]);
				record(model::RecordedEvent::InkEnd);
			}
		}
		_actions.status(i18n::fmt(TR("MSG_INK_KEPT"), kept));
	}

	// Keys and bar of the annotations
	void Annotations::draw_bar(bool keyboard_taken)
	{
		if (!available())
		{
			if (!_presenting)
				reset();
			return;
		}
		const ImGuiIO& io = ImGui::GetIO();
		if (!io.WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) && !io.KeyCtrl && !io.KeyAlt)
		{
			auto pressed = [](ImGuiKey key) { return !pyscript::key_claimed(key) && ImGui::IsKeyPressed(key, false); };
			auto choose = [&](Ink ink) { set(_ink == ink ? Ink::Off : ink); };
			if (pressed(ImGuiKey_P))
				choose(Ink::Pen);
			if (!keyboard_taken && pressed(ImGuiKey_H))
				choose(Ink::Highlighter);
			if (!keyboard_taken && pressed(ImGuiKey_E))
				choose(Ink::Eraser);
		}
		if (_ink == Ink::Off)
			return;
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z) && !_strokes.empty())
			_strokes.pop_back(), record(model::RecordedEvent::InkUndo);

		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y - em), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
		ImGui::SetNextWindowBgAlpha(0.92f);
		if (ImGui::Begin("##ink", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav))
		{
			auto tool = [&](const char* label, Ink ink) {
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(_ink == ink ? ImGuiCol_ButtonActive : ImGuiCol_Button));
				if (ImGui::Button(label))
					set(ink);
				ImGui::PopStyleColor();
				ImGui::SameLine();
			};
			tool(TR("INK_PEN"), Ink::Pen);
			tool(TR("INK_HIGHLIGHTER"), Ink::Highlighter);
			tool(TR("INK_ERASER"), Ink::Eraser);
			ImGui::BeginDisabled(_ink == Ink::Eraser);
			for (int i = 0; i < (int)std::size(palette); i++)
			{
				const ImU32 c = to_color(palette[i]);
				ImGui::PushID(i);
				if (ImGui::ColorButton("##color", ImGui::ColorConvertU32ToFloat4(c), ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoAlpha, ImVec2(em * 1.3f, em * 1.3f)))
					_ink_color = palette[i];
				if (_ink_color == palette[i])
				{
					const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
					ImGui::GetWindowDrawList()->AddRect(a, b, IM_COL32(90, 160, 255, 255), 0.0f, 0, 3.0f);
				}
				ImGui::PopID();
				ImGui::SameLine();
			}
			ImGui::EndDisabled();
			ImGui::SetNextItemWidth(em * 6.0f);
			ImGui::SliderFloat("##thickness", &_ink_width, 1.0f, 24.0f, TR("INK_THICKNESS"));
			ImGui::SameLine();
			ImGui::BeginDisabled(_strokes.empty());
			if (ImGui::Button(TR("INK_UNDO")))
				_strokes.pop_back(), record(model::RecordedEvent::InkUndo);
			ImGui::SameLine();
			if (ImGui::Button(TR("INK_CLEAR")))
				_strokes.clear(), record(model::RecordedEvent::InkClear);
			ImGui::SameLine();
			if (ImGui::Button(TR("INK_KEEP")))
				keep();
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("INK_KEEP_TIP"));
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button(TR("INK_CLOSE")))
				set(Ink::Off);
		}
		ImGui::End();
	}
}
