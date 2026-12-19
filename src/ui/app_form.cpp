// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Form widgets: fields placed with the mouse, drawn in a window over the widget like the controls of a script, and
// writing their values to ui.data. Also the panel of properties that edits the fields.

#include "ui/app.h"
#include "ui/fields.h"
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
		std::string data, shared;
		// before any script runs: the values saved with the presentation
		if (!pyscript::values(data, shared))
			data = _playing ? _play_data : _presentation.script_data, shared = _shared_start;
		_fields.set(data, shared);
		json::Value defaults = json::Value::object();
		for (const auto& slide : _presentation.slides)
			for (const auto& w : slide.widgets)
				if (w->type() == model::WidgetType::Form)
				{
					for (const Field& f : static_cast<const FormWidget&>(*w).fields)
						if (f.kind != Field::Kind::Copy && !f.name.empty())
							defaults.set(f.name, f.initial());
				}
				else if (w->type() == model::WidgetType::Control)
				{
					const auto& c = static_cast<const model::ControlWidget&>(*w);
					if (!c.channel.empty())
						defaults.set(c.channel, json::Value::of(c.value));
				}
		_fields.set_defaults(std::move(defaults));
	}

	// Writes one value of ui.data. `user`: a value changed by the user, who has work to save; a first value is not
	void App::form_set(const std::string& name, json::Value value, bool user)
	{
		json::Value one = json::Value::object();
		one.set(name, value);
		const bool live = pyscript::set_values(json::dump(one, false), true);
		if (!live)
		{
			// no script has run: the values are the ones kept in the presentation, or those of the playback, which leaves it as it is
			std::string& kept = _playing ? _play_data : _presentation.script_data;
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
			if (user && !_playing)
				mark_used();
		}
		else if (user)
			_scripts_used = true, _used_in_creation |= _editing;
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
			const json::Value* stored = _fields.value(f.name);
			// the first value, written when the talk shows the form
			if (!stored && !_editing)
				form_set(f.name, f.initial(), false), stored = _fields.value(f.name);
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
				bool on = current.type == json::Value::Bool ? current.boolean : f.value != 0.0;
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

	// ---- Properties ----

	static const char* kind_key(Field::Kind k)
	{
		static const char* const keys[] = { "FIELD_TEXT", "FIELD_NUMBER", "FIELD_CHOICE", "FIELD_CHECK", "FIELD_SLIDER", "FIELD_BUTTON", "FIELD_COPY" };
		return keys[(int)k];
	}

	// A name that is free in the form, from the one asked: no space or dot, which a {{name}} would not read
	static std::string free_name(const FormWidget& form, std::string name, const Field* except)
	{
		for (char& c : name)
			if (c == ' ' || c == '.' || c == '{' || c == '}')
				c = '_';
		std::string candidate = name;
		for (int n = 2;; n++)
		{
			bool taken = false;
			for (const Field& f : form.fields)
				taken |= &f != except && f.name == candidate;
			if (!taken && !candidate.empty())
				return candidate;
			candidate = (name.empty() ? std::string("field") : name) + std::to_string(n);
		}
	}

	void App::form_properties(FormWidget& form)
	{
		label_row("PROP_SIZE");
		if (number("##form_size", form.size, 0.5f, 1.0, 5000.0, "%.1f"))
			touch();
		label_row("PROP_FIELDS");
		_form_field = std::clamp(_form_field, 0, std::max((int)form.fields.size() - 1, 0));
		if (ImGui::BeginChild("##fields", ImVec2(-1.0f, ImGui::GetTextLineHeightWithSpacing() * 6.0f), ImGuiChildFlags_Borders))
			for (int i = 0; i < (int)form.fields.size(); i++)
			{
				const Field& f = form.fields[i];
				const std::string row = std::string(TR(kind_key(f.kind))) + " - " + f.name;
				if (ImGui::Selectable((row + "##" + std::to_string(i)).c_str(), i == _form_field))
					_form_field = i;
			}
		ImGui::EndChild();
		w::row("");
		if (ImGui::Button(TR("BTN_ADD_FIELD")))
		{
			Field f;
			f.kind = Field::Kind::Text;
			f.name = free_name(form, "field", nullptr);
			form.fields.insert(form.fields.begin() + (form.fields.empty() ? 0 : _form_field + 1), f);
			_form_field = form.fields.size() == 1 ? 0 : _form_field + 1;
			touch();
		}
		const bool any = !form.fields.empty();
		ImGui::BeginDisabled(!any);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE_FIELD")))
		{
			form.fields.erase(form.fields.begin() + _form_field);
			touch();
		}
		ImGui::SameLine();
		if (ImGui::ArrowButton("##field_up", ImGuiDir_Up) && _form_field > 0)
			std::swap(form.fields[_form_field], form.fields[_form_field - 1]), _form_field--, touch();
		ImGui::SameLine();
		if (ImGui::ArrowButton("##field_down", ImGuiDir_Down) && _form_field + 1 < (int)form.fields.size())
			std::swap(form.fields[_form_field], form.fields[_form_field + 1]), _form_field++, touch();
		ImGui::EndDisabled();
		if (!any)
			return;

		Field& f = form.fields[_form_field];
		label_row("PROP_FIELD_KIND");
		std::vector<std::string> kinds;
		for (int k = 0; k < Field::kinds; k++)
			kinds.push_back(TR(kind_key((Field::Kind)k)));
		int kind = (int)f.kind;
		if (w::combo("##field_kind", kinds, kind))
			f.kind = (Field::Kind)kind, touch();
		label_row("PROP_FIELD_NAME");
		std::string name = f.name;
		if (w::input("##field_name", name) && !name.empty())
			f.name = free_name(form, name, &f), touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_FIELD_NAME_TIP"));
		label_row("PROP_FIELD_LABEL");
		if (w::input("##field_label", f.label, f.name.c_str()))
			touch();
		switch (f.kind)
		{
		case Field::Kind::Text:
			label_row("PROP_FIELD_FIRST");
			if (w::input("##field_text", f.text))
				touch();
			break;
		case Field::Kind::Choice:
		{
			label_row("PROP_FIELD_OPTIONS");
			std::string options;
			for (const std::string& o : f.options)
				options += (options.empty() ? "" : "\n") + o;
			char buffer[2048];
			std::snprintf(buffer, sizeof(buffer), "%s", options.c_str());
			if (ImGui::InputTextMultiline("##field_options", buffer, sizeof(buffer), ImVec2(-1.0f, ImGui::GetTextLineHeight() * 5.0f)))
			{
				options = buffer;
				f.options.clear();
				size_t from = 0;
				while (from <= options.size())
				{
					const size_t end = std::min(options.find('\n', from), options.size());
					if (end > from)
						f.options.push_back(options.substr(from, end - from));
					from = end + 1;
				}
				touch();
			}
			label_row("PROP_FIELD_FIRST");
			if (w::combo("##field_first", f.options, f.text))
				touch();
			break;
		}
		case Field::Kind::Number:
		case Field::Kind::Slider:
			label_row("PROP_FIELD_MIN");
			if (w::number("##field_min", f.min, 0.1f, -1e12, 1e12, "%.6g"))
				touch();
			label_row("PROP_FIELD_MAX");
			if (w::number("##field_max", f.max, 0.1f, -1e12, 1e12, "%.6g"))
				touch();
			if (f.kind == Field::Kind::Number)
			{
				label_row("PROP_FIELD_STEP");
				if (w::number("##field_step", f.step, 0.01f, 0.0, 1e12, "%.6g"))
					touch();
			}
			label_row("PROP_FIELD_FIRST");
			if (w::number("##field_value", f.value, 0.1f, std::min(f.min, f.max), std::max(f.min, f.max), "%.6g"))
				touch();
			break;
		case Field::Kind::Check:
		{
			label_row("PROP_FIELD_FIRST");
			bool on = f.value != 0.0;
			if (ImGui::Checkbox("##field_check", &on))
				f.value = on ? 1.0 : 0.0, touch();
			break;
		}
		case Field::Kind::Button:
			w::row("");
			ImGui::TextDisabled("%s", TR("PROP_FIELD_BUTTON_TIP"));
			break;
		case Field::Kind::Copy:
			w::row("");
			ImGui::TextDisabled("%s", TR("PROP_FIELD_COPY_TIP"));
			break;
		}
	}
}
