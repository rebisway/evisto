// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/widgets/generative.h"
#include "model/widgets/physics.h"
#include "app/script_manager.h"
#include "common/portable.h"
#include "common/sha256.h"
#include "common/logger.h"
#include "settings/preferences.h"
#include "model/widgets/script.h"
#include "model/widgets/form.h"
#include <algorithm>
#include <filesystem>

namespace ui
{
	std::string ScriptManager::scripts_hash(const model::Presentation& _presentation) const
	{
		std::string all;
		for (const std::string& code : script_codes(_presentation))
			all += code, all += '\0';
		return sha256::hex(all);
	}

	int ScriptManager::script_count(const model::Presentation& _presentation) const { return (int)script_codes(_presentation).size(); }

	const std::vector<pyscript::Finding>& ScriptManager::script_findings(const std::string& code)
	{
		auto it = findings.find(code);
		if (it != findings.end())
			return it->second;
		if (findings.size() > 64)
			findings.clear();								// codes typed one key after another
		std::vector<pyscript::Finding> found;
		std::string error;
		if (!pyscript::analyze(code, found, error))
			found.push_back({ 0, 1, "unavailable", error });
		return findings[code] = std::move(found);
	}

	std::vector<std::string> ScriptManager::script_codes(const model::Presentation& _presentation) const
	{
		std::vector<std::string> codes;
		for (const model::Slide& slide : _presentation.slides)
			for (const auto& w : slide.widgets)
				if (w->type() == model::WidgetType::Script)
					codes.push_back(static_cast<const model::ScriptWidget&>(*w).code);
				// the shaders of the presentation are code too: they run on the graphics card
				else if (w->type() == model::WidgetType::Generative)
				{
					const auto& g = static_cast<const model::GenerativeWidget&>(*w);
					if ((g.kind == model::GenerativeWidget::Kind::Shader || g.kind == model::GenerativeWidget::Kind::Solid) && !g.code.empty())
						codes.push_back(g.code);
				}
				else if (w->type() == model::WidgetType::Physics && !static_cast<const model::PhysicsWidget&>(*w).code.empty())
					codes.push_back(static_cast<const model::PhysicsWidget&>(*w).code);
		return codes;
	}

	void ScriptManager::keep_talk_state(const model::Presentation& _presentation, const std::string& key)
	{
		TalkState state{ _presentation.script_data, {} };
		for (const auto& slide : _presentation.slides)
			for (const auto& w : slide.widgets)
				if (w->type() == model::WidgetType::Poll)
					state.votes[static_cast<const model::PollWidget&>(*w).id] = static_cast<const model::PollWidget&>(*w).counts;
		talk_states[key] = std::move(state);
	}

	void ScriptManager::restore_talk_state(model::Presentation& _presentation, const std::string& key)
	{
		const auto found = talk_states.find(key);
		if (found == talk_states.end())
			return;
		_presentation.script_data = found->second.data;
		for (auto& slide : _presentation.slides)
			for (auto& w : slide.widgets)
				if (w->type() == model::WidgetType::Poll)
					if (const auto votes = found->second.votes.find(static_cast<model::PollWidget&>(*w).id); votes != found->second.votes.end())
						static_cast<model::PollWidget&>(*w).counts = votes->second;
		talk_changed = true;
	}

	void ScriptManager::trust_scripts(const model::Presentation& presentation, Preferences& prefs, const std::string& path)
	{
		if (!scripts_allowed || !scripts_trusted || script_count(presentation) == 0)
			return;
		const std::string hash = scripts_hash(presentation);
		if (prefs.trusts(hash))
			return;
		std::string title = presentation.title;
		if (title.empty())
		{
			const std::u8string name = portable::utf8_path(path).filename().u8string();
			title.assign(name.begin(), name.end());
		}
		prefs.trust(hash, title);
		Logger::log("Scripts trusted: " + hash);
	}

	void ScriptManager::hold_unreviewed_scripts(const model::Presentation& presentation, const Preferences& prefs)
	{
		if (unreviewed.empty() || !scripts_allowed || scripts_allowed.always())
			return;
		const std::vector<std::string> codes = script_codes(presentation);
		if (std::none_of(codes.begin(), codes.end(), [&](const std::string& c) { return unreviewed.count(c) > 0; }) || prefs.trusts(scripts_hash(presentation)))
			return;
		scripts_allowed = scripts_trusted = false;
		pyscript::forget_all();
		open_scripts_dialog = true;
	}
}
