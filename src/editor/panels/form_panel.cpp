// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/form_panel.h"
#include "editor/panels/rows.h"
#include "common/i18n.h"
#include "editor/panels/translation_popup.h"
#include "imgui_widgets.h"
#include "model/widgets/form.h"
#include <algorithm>
#include <cstdio>

namespace w = imgui_widgets;

namespace ui
{
	using model::FormWidget;
	using Field = model::FormWidget::Field;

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

	void FormPanel::draw(FormWidget& form)
	{
		label_row("PROP_SIZE");
		if (number("##form_size", form.size, 0.5f, 1.0, 5000.0, "%.1f"))
			_host.touch();
		w::row("");
		std::vector<Translatable> texts;
		for (Field& f : form.fields)
		{
			texts.push_back({ f.name, &f.label, f.name });
			for (std::string& option : f.options)
				texts.push_back({ f.name + " - " + option, &option });
		}
		translations_button(_host, texts);
		label_row("PROP_FIELDS");
		_field = std::clamp(_field, 0, std::max((int)form.fields.size() - 1, 0));
		if (ImGui::BeginChild("##fields", ImVec2(-1.0f, ImGui::GetTextLineHeightWithSpacing() * 6.0f), ImGuiChildFlags_Borders))
			for (int i = 0; i < (int)form.fields.size(); i++)
			{
				const Field& f = form.fields[i];
				const std::string row = std::string(TR(kind_key(f.kind))) + " - " + f.name;
				if (ImGui::Selectable((row + "##" + std::to_string(i)).c_str(), i == _field))
					_field = i;
			}
		ImGui::EndChild();
		w::row("");
		if (ImGui::Button(TR("BTN_ADD_FIELD")))
		{
			Field f;
			f.kind = Field::Kind::Text;
			f.name = free_name(form, "field", nullptr);
			form.fields.insert(form.fields.begin() + (form.fields.empty() ? 0 : _field + 1), f);
			_field = form.fields.size() == 1 ? 0 : _field + 1;
			_host.touch();
		}
		const bool any = !form.fields.empty();
		ImGui::BeginDisabled(!any);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE_FIELD")))
		{
			form.fields.erase(form.fields.begin() + _field);
			_host.touch();
		}
		ImGui::SameLine();
		if (ImGui::ArrowButton("##field_up", ImGuiDir_Up) && _field > 0)
			std::swap(form.fields[_field], form.fields[_field - 1]), _field--, _host.touch();
		ImGui::SameLine();
		if (ImGui::ArrowButton("##field_down", ImGuiDir_Down) && _field + 1 < (int)form.fields.size())
			std::swap(form.fields[_field], form.fields[_field + 1]), _field++, _host.touch();
		ImGui::EndDisabled();
		if (!any)
			return;

		Field& f = form.fields[_field];
		label_row("PROP_FIELD_KIND");
		std::vector<std::string> kinds;
		for (int k = 0; k < Field::kinds; k++)
			kinds.push_back(TR(kind_key((Field::Kind)k)));
		int kind = (int)f.kind;
		if (w::combo("##field_kind", kinds, kind))
			f.kind = (Field::Kind)kind, _host.touch();
		label_row("PROP_FIELD_NAME");
		std::string name = f.name;
		if (w::input("##field_name", name) && !name.empty())
			f.name = free_name(form, name, &f), _host.touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_FIELD_NAME_TIP"));
		label_row("PROP_FIELD_LABEL");
		if (w::input("##field_label", f.label, f.name.c_str()))
			_host.touch();
		switch (f.kind)
		{
		case Field::Kind::Text:
			label_row("PROP_FIELD_FIRST");
			if (w::input("##field_text", f.text))
				_host.touch();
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
				_host.touch();
			}
			label_row("PROP_FIELD_FIRST");
			if (w::combo("##field_first", f.options, f.text))
				_host.touch();
			break;
		}
		case Field::Kind::Number:
		case Field::Kind::Slider:
			label_row("PROP_FIELD_MIN");
			if (w::number("##field_min", f.min, 0.1f, -1e12, 1e12, "%.6g"))
				_host.touch();
			label_row("PROP_FIELD_MAX");
			if (w::number("##field_max", f.max, 0.1f, -1e12, 1e12, "%.6g"))
				_host.touch();
			if (f.kind == Field::Kind::Number)
			{
				label_row("PROP_FIELD_STEP");
				if (w::number("##field_step", f.step, 0.01f, 0.0, 1e12, "%.6g"))
					_host.touch();
			}
			label_row("PROP_FIELD_FIRST");
			if (w::number("##field_value", f.value, 0.1f, std::min(f.min, f.max), std::max(f.min, f.max), "%.6g"))
				_host.touch();
			break;
		case Field::Kind::Check:
		{
			label_row("PROP_FIELD_FIRST");
			bool on = f.value != 0.0;
			if (ImGui::Checkbox("##field_check", &on))
				f.value = on ? 1.0 : 0.0, _host.touch();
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
