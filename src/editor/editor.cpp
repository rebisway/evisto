// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/editor.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <map>

namespace ui
{
	static constexpr float pi = 3.14159265358979f;

	Editor::Editor(model::Presentation& presentation, int& slide, int& widget)
		: _presentation(presentation), _slide(slide), _widget(widget) {}

	// ---- Selection ----

	// EditorBox of a widget in slide units, its angle included
	EditorBox Editor::box_of(const model::Widget& w)
	{
		const float a = w.angle * pi / 180.0f, cs = std::fabs(std::cos(a)), sn = std::fabs(std::sin(a));
		const float hw = (w.frame.w * cs + w.frame.h * sn) * 0.5f, hh = (w.frame.w * sn + w.frame.h * cs) * 0.5f;
		const float cx = w.frame.x + w.frame.w * 0.5f, cy = w.frame.y + w.frame.h * 0.5f;
		return { { cx - hw, cy - hh }, { cx + hw, cy + hh } };
	}

	// EditorBox around several widgets
	EditorBox Editor::box_of(const std::vector<std::unique_ptr<model::Widget>>& widgets, const std::vector<int>& indices)
	{
		EditorBox all{ { FLT_MAX, FLT_MAX }, { -FLT_MAX, -FLT_MAX } };
		for (int i : indices)
		{
			const EditorBox b = box_of(*widgets[i]);
			for (int k = 0; k < 2; k++)
				all.lo[k] = std::min(all.lo[k], b.lo[k]), all.hi[k] = std::max(all.hi[k], b.hi[k]);
		}
		return all;
	}

	std::vector<int> Editor::selection() const
	{
		std::vector<int> out;
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return out;
		const auto& widgets = _presentation.slides[_slide].widgets;
		const int n = (int)widgets.size();
		if (_widget < 0 || _widget >= n)
			return out;
		std::vector<char> in(n, 0);
		in[_widget] = 1;
		if (_more_slide == _slide && _more_widget == _widget)
			for (int k : _more)
				if (k >= 0 && k < n)
					in[k] = 1;
		for (int i = 0; i < n; i++)
			if (in[i] && widgets[i]->group)
				for (int k = 0; k < n; k++)
					if (widgets[k]->group == widgets[i]->group)
						in[k] = 1;
		for (int i = 0; i < n; i++)
			if (in[i])
				out.push_back(i);
		return out;
	}

	bool Editor::is_locked(int slide, int widget) const
	{
		if (slide < 0 || slide >= (int)_presentation.slides.size())
			return false;
		const model::Slide& s = _presentation.slides[slide];
		if (s.locked || widget < 0 || widget >= (int)s.widgets.size())
			return s.locked;
		const model::Widget& w = *s.widgets[widget];
		return w.locked || (!w.layer.empty() && _presentation.locked_layers.count(w.layer));
	}

	std::vector<int> Editor::free_selection() const
	{
		std::vector<int> s = selection();
		s.erase(std::remove_if(s.begin(), s.end(), [&](int i) { return is_locked(_slide, i); }), s.end());
		return s;
	}

	bool Editor::is_selected(int slide, int widget) const
	{
		if (slide != _slide)
			return false;
		const std::vector<int> s = selection();
		return std::find(s.begin(), s.end(), widget) != s.end();
	}

	void Editor::select(int slide, const std::vector<int>& widgets)
	{
		slide_list_reveal = widget_list_reveal = true;
		_slide = _more_slide = slide;
		_widget = _more_widget = widgets.empty() ? -1 : widgets.back();
		_more = widgets;
	}

	// Ctrl+click or Shift+click: adds the widget to the selection or takes it out
	void Editor::toggle_selected(int slide, int widget)
	{
		std::vector<int> s = slide == _slide ? selection() : std::vector<int>();
		if (std::find(s.begin(), s.end(), widget) == s.end())
			s.push_back(widget);
		else
		{
			// a group leaves whole
			const auto& widgets = _presentation.slides[slide].widgets;
			const int group = widgets[widget]->group;
			s.erase(std::remove_if(s.begin(), s.end(), [&](int i) { return i == widget || (group && widgets[i]->group == group); }), s.end());
		}
		select(slide, s);
	}

	void Editor::select_all()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return;
		std::vector<int> all;
		for (int i = 0; i < (int)_presentation.slides[_slide].widgets.size(); i++)
			all.push_back(i);
		select(_slide, all);
	}

	// The locked widgets stay, with a message
	bool Editor::delete_selection()
	{
		const std::vector<int> s = free_selection();
		if (s.empty())
			return false;
		auto& widgets = _presentation.slides[_slide].widgets;
		for (size_t i = s.size(); i-- > 0; )
			widgets.erase(widgets.begin() + s[i]);
		select(_slide, {});
		return true;
	}

	void Editor::insert_widgets(std::vector<std::unique_ptr<model::Widget>> added)
	{
		for (auto& w : added)
			w->locked = false;
		auto& widgets = _presentation.slides[_slide].widgets;
		// the groups of the copies are not the ones of their originals
		int next = 1;
		for (const auto& w : widgets)
			next = std::max(next, w->group + 1);
		std::map<int, int> groups;
		for (auto& w : added)
			if (w->group)
			{
				const auto it = groups.emplace(w->group, next);
				if (it.second)
					next++;
				w->group = it.first->second;
			}
		// so are their numbers: a connector follows the copies, or stays in place when its widgets were not copied
		std::map<int, int> ids;
		next = 1;
		for (const auto& w : widgets)
			next = std::max(next, w->id + 1);
		for (auto& w : added)
			if (w->id)
				w->id = ids[w->id] = next++;
		for (auto& w : added)
			if (model::is_connector(*w))
				for (auto& end : static_cast<model::ShapeWidget&>(*w).ends)
				{
					const auto it = ids.find(end.id);
					end.id = it == ids.end() ? 0 : it->second;
				}
		const std::vector<int> s = selection();
		const int at = s.empty() ? (int)widgets.size() : s.back() + 1;
		std::vector<int> inserted;
		for (int i = 0; i < (int)added.size(); i++)
			inserted.push_back(at + i);
		widgets.insert(widgets.begin() + at, std::make_move_iterator(added.begin()), std::make_move_iterator(added.end()));
		select(_slide, inserted);
	}

	// Groups the selected widgets, or ungroups them
	bool Editor::group_selection(bool on)
	{
		const std::vector<int> s = selection();
		if (s.empty() || (on && s.size() < 2))
			return false;
		auto& widgets = _presentation.slides[_slide].widgets;
		int group = 0;
		if (on)
			for (const auto& w : widgets)
				group = std::max(group, w->group);
		for (int i : s)
			widgets[i]->group = on ? group + 1 : 0;
		select(_slide, s);
		return true;
	}

	// Moves the selected widgets to the front or to the back; their relative order is kept
	bool Editor::order_selection(EditorOrder order)
	{
		const std::vector<int> s = selection();
		if (s.empty())
			return false;
		auto& widgets = _presentation.slides[_slide].widgets;
		const int n = (int)widgets.size();
		std::vector<int> rank;									// indices in their new order
		std::vector<char> in(n, 0);
		for (int i : s)
			in[i] = 1;
		for (int i = 0; i < n; i++)
			rank.push_back(i);
		if (order == EditorOrder::Front || order == EditorOrder::Back)
			std::stable_partition(rank.begin(), rank.end(), [&](int i) { return (in[i] != 0) == (order == EditorOrder::Back); });
		else if (order == EditorOrder::Forward)
		{
			for (int i = n - 2; i >= 0; i--)
				if (in[rank[i]] && !in[rank[i + 1]])
					std::swap(rank[i], rank[i + 1]);
		}
		else
			for (int i = 1; i < n; i++)
				if (in[rank[i]] && !in[rank[i - 1]])
					std::swap(rank[i], rank[i - 1]);
		if (std::is_sorted(rank.begin(), rank.end()))
			return false;
		std::vector<std::unique_ptr<model::Widget>> sorted;
		std::vector<int> selected;
		int primary = -1;
		for (int i : rank)
		{
			if (in[i] && i != _widget)
				selected.push_back((int)sorted.size());
			if (i == _widget)
				primary = (int)sorted.size();
			sorted.push_back(std::move(widgets[i]));
		}
		selected.push_back(primary);							// last: it stays the one of the properties
		widgets = std::move(sorted);
		select(_slide, selected);
		return true;
	}

	// Aligns or distributes the selection; a widget alone is aligned on the slide
	bool Editor::align_selection(EditorAlign align)
	{
		std::vector<int> s = free_selection();
		if (s.empty())
			return false;
		auto& widgets = _presentation.slides[_slide].widgets;
		// the connectors follow
		s.erase(std::remove_if(s.begin(), s.end(), [&](int i) { return model::is_connector(*widgets[i]); }), s.end());
		if (s.empty())
			return false;
		// a group moves as one
		std::vector<std::vector<int>> units;
		for (int i : s)
		{
			const int group = widgets[i]->group;
			auto it = std::find_if(units.begin(), units.end(), [&](const std::vector<int>& u) { return group && widgets[u[0]]->group == group; });
			if (it == units.end())
				units.push_back({ i });
			else
				it->push_back(i);
		}
		auto move = [&](const std::vector<int>& unit, int axis, float by) {
			for (int i : unit)
				(axis == 0 ? widgets[i]->frame.x : widgets[i]->frame.y) += by;
		};
		if (align == EditorAlign::SpreadH || align == EditorAlign::SpreadV)
		{
			const int axis = align == EditorAlign::SpreadH ? 0 : 1;
			if (units.size() < 3)
				return false;
			// the first and the last stay, the gaps between become equal
			std::sort(units.begin(), units.end(), [&](const auto& a, const auto& b) {
				const EditorBox p = box_of(widgets, a), q = box_of(widgets, b);
				return p.lo[axis] + p.hi[axis] < q.lo[axis] + q.hi[axis];
			});
			float sum = 0.0f;
			for (const auto& u : units)
				sum += box_of(widgets, u).hi[axis] - box_of(widgets, u).lo[axis];
			float at = box_of(widgets, units.front()).lo[axis];
			const float gap = (box_of(widgets, units.back()).hi[axis] - at - sum) / (units.size() - 1);
			for (const auto& u : units)
			{
				const EditorBox b = box_of(widgets, u);
				move(u, axis, at - b.lo[axis]);
				at += b.hi[axis] - b.lo[axis] + gap;
			}
		}
		else
		{
			// one alone goes to the edge of the slide, several to the box around them
			const int axis = align >= EditorAlign::Top ? 1 : 0, place = ((int)align) % 3;
			const model::Slide& slide = _presentation.slides[_slide];
			const bool own = slide.is_free(_presentation.layout);
			const float d = _presentation.slide_diameter;
			const EditorBox all = units.size() == 1 ? EditorBox{ { 0.0f, 0.0f }, { own && slide.width > 0.0f ? slide.width : d, own && slide.height > 0.0f ? slide.height : d } } : box_of(widgets, s);
			for (const auto& u : units)
			{
				const EditorBox b = box_of(widgets, u);
				move(u, axis, place == 0 ? all.lo[axis] - b.lo[axis] : place == 2 ? all.hi[axis] - b.hi[axis]
					: (all.lo[axis] + all.hi[axis] - b.lo[axis] - b.hi[axis]) * 0.5f);
			}
		}
		return true;
	}

}
