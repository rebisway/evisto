// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Form widgets: fields placed with the mouse, drawn in a window over the widget like the controls of a script, and
// writing their values to ui.data. Also the panel of properties that edits the fields.

#include "app/app.h"
#include "app/recording_manager.h"
#include "app/script_manager.h"
#include "app/presentation_player.h"
#include "app/runtime/channel_manager.h"
#include "app/fields.h"
#include "script/pyscript.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

namespace w = imgui_widgets;

namespace ui
{
	using model::FormWidget;
	using Field = model::FormWidget::Field;

	void App::refresh_fields()
	{
		_channels->refresh(_presentation, _recording_manager->playback.playing ? _recording_manager->playback.data : _presentation.script_data);
	}

	// Writes one value of ui.data. `user`: a value changed by the user, who has work to save; a first value is not
	void App::form_set(const std::string& name, json::Value value, bool user)
	{
		if (model::Fields::constant(name))
			return;
		json::Value one = json::Value::object();
		one.set(name, value);
		const bool live = _channels->write(one, true);
		if (!live)
		{
			// no script has run: the values are the ones kept in the presentation, or those of the playback, which leaves it as it is
			std::string& kept = _recording_manager->playback.playing ? _recording_manager->playback.data : _presentation.script_data;
			json::Value all;
			if (!json::parse(kept, all) || all.type != json::Value::Object)
				all = json::Value::object();
			bool found = false;
			for (auto& m : all.members)
				if (m.first == name)
					m.second = value, found = true;
			if (!found)
				all.set(name, value);
			kept = json::dump(all, false);
			pyscript::set_data(kept);
			if (user && !_recording_manager->playback.playing)
				mark_used();
		}
		else if (user)
			_script_manager->scripts_used = true, _script_manager->used_in_creation |= _editing;
		refresh_fields();
	}

	void App::draw_form(const FormWidget& form)
	{
		const float label_w = ImGui::GetContentRegionAvail().x * 0.36f;
		int id = 0;
		for (const Field& f : form.fields)
		{
			ImGui::PushID(id++);
			const std::string label = f.label.empty() ? f.name : f.label;
			if (f.kind == Field::Kind::Copy)
			{
				// says for a moment that it is done
				const bool done = _form_copy_field == &f && ImGui::GetTime() - _form_copied < 1.5;
				if (ImGui::Button((done ? std::string(TR("MSG_CONTENT_COPIED")) + "###copy" : label + "###copy").c_str(), ImVec2(-FLT_MIN, 0.0f)) && copy_content(form))
					_form_copied = ImGui::GetTime(), _form_copy_field = &f;
				ImGui::PopID();
				continue;
			}
			const json::Value* stored = _channels->fields().value(f.name);
			// the first value, written when the talk shows the form
			if (!stored && !_editing && _channels->active(form))
				form_set(f.name, f.initial(), false), stored = _channels->fields().value(f.name);
			const json::Value current = stored ? *stored : f.initial();
			auto labelled = [&] {
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted(label.c_str());
				ImGui::SameLine(label_w);
				ImGui::SetNextItemWidth(-FLT_MIN);
			};
			switch (f.kind)
			{
			case Field::Kind::Text:
			{
				std::string text = current.type == json::Value::String ? current.string : std::string();
				labelled();
				if (w::input("##value", text))
					form_set(f.name, json::Value::of(text), true);
				break;
			}
			case Field::Kind::Number:
			case Field::Kind::Slider:
			{
				const double lo = std::min(f.min, f.max), hi = std::max(f.min, f.max);
				double v = current.type == json::Value::Number ? current.number : f.value;
				labelled();
				bool changed;
				if (f.kind == Field::Kind::Slider)
					changed = ImGui::SliderScalar("##value", ImGuiDataType_Double, &v, &lo, &hi, "%.4g");
				else
				{
					const double step = f.step > 0.0 ? f.step : 0.0;
					changed = ImGui::InputDouble("##value", &v, step, step * 10.0, "%.10g");
					if (changed)
						v = std::clamp(v, lo, hi);
				}
				if (changed)
					form_set(f.name, json::Value::of(v), true);
				break;
			}
			case Field::Kind::Choice:
			{
				std::string chosen = current.type == json::Value::String ? current.string : std::string();
				labelled();
				if (ImGui::BeginCombo("##value", chosen.c_str()))
				{
					for (const std::string& option : f.options)
						if (ImGui::Selectable(option.c_str(), option == chosen))
							form_set(f.name, json::Value::of(option), true);
					ImGui::EndCombo();
				}
				break;
			}
			case Field::Kind::Check:
			{
				bool on = current.type == json::Value::Bool ? current.boolean : current.type == json::Value::Number ? current.number != 0.0 : f.value != 0.0;
				if (ImGui::Checkbox(label.c_str(), &on))
					form_set(f.name, json::Value::of(on), true);
				break;
			}
			case Field::Kind::Button:
				if (ImGui::Button(label.c_str(), ImVec2(-FLT_MIN, 0.0f)))
					form_set(f.name, json::Value::of((int)(current.type == json::Value::Number ? current.number : 0.0) + 1), true);
				break;
			}
			ImGui::PopID();
		}
		if (form.fields.empty())
			ImGui::TextDisabled("%s", TR("FORM_EMPTY"));
	}
}
