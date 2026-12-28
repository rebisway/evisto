// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/project_panel.h"
#include "editor/panels/rows.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/project.h"
#include <algorithm>
#include <cfloat>

namespace w = imgui_widgets;

namespace ui
{
	const char* const project_status_keys[] = {"PROJECT_TODO","PROJECT_DOING","PROJECT_REVIEW","PROJECT_DONE"};

	std::string project_status_text(const model::Project& p,int i) { return p.statuses[i].empty()?TR(project_status_keys[i]):p.statuses[i]; }

	bool group_combo(const char* id,const model::Project& p,int& group,const model::ProjectTask* task)
	{
		const auto* current=p.task(group); bool changed=false;
		if(ImGui::BeginCombo(id,current?current->title.c_str():TR("PROJECT_ALL"))) {
			if(ImGui::Selectable(TR("PROJECT_ALL"),group==0)) group=0,changed=true;
			for(const auto& t:p.tasks) if(t.group && (!task || p.parent_allowed(*task,t.id))) {
				ImGui::PushID(t.id); if(ImGui::Selectable(t.title.c_str(),group==t.id)) group=t.id,changed=true; ImGui::PopID();
			}
			ImGui::EndCombo();
		} return changed;
	}

	void ProjectPanel::draw(model::ProjectWidget& view)
	{
		w::row(TR("PROJECT_CATEGORY"));
		auto* project=_host.presentation().project(view.project_id);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if(ImGui::BeginCombo("##project",project?project->title.c_str():TR("PROJECT_NEW"))) {
			for(const auto& p:_host.presentation().projects) { ImGui::PushID(p.id); if(ImGui::Selectable(p.title.c_str(),p.id==view.project_id)) { view.project_id=p.id; view.group=0; view.collapsed_groups.clear(); _host.touch(); } ImGui::PopID(); }
			ImGui::EndCombo();
		}
		w::row("");
		if(ImGui::Button(TR("PROJECT_NEW"))) {
			model::Project p; for(const auto& other:_host.presentation().projects) p.id=std::max(p.id,other.id+1);
			p.title=TR("PROJECT_NEW"); p.channel_prefix="project"+std::to_string(p.id); view.project_id=p.id; view.group=0; _host.presentation().projects.push_back(std::move(p)); _host.touch();
		}
		project=_host.presentation().project(view.project_id); if(!project) return;
		w::row(TR("PROP_TITLE")); if(w::input("##project_title",project->title)) _host.touch();
		w::row(TR("PROJECT_GROUP")); ImGui::SetNextItemWidth(-FLT_MIN); if(group_combo("##group",*project,view.group)) _host.touch();
		w::row(TR("PROJECT_EDITABLE")); if(ImGui::Checkbox("##editable",&view.editable)) _host.touch();
		w::row(TR("PROJECT_CHROME")); if(ImGui::Checkbox("##chrome",&view.chrome)) _host.touch();
		w::row(TR("PROJECT_COMMANDS")); if(w::input("##commands",view.commands,"plan")) _host.touch();
		w::row(TR("PROJECT_ARCHIVED")); if(ImGui::Checkbox("##show_archived",&view.show_archived)) _host.touch();
		w::row(TR("PROJECT_STATUS")); ImGui::SetNextItemWidth(-FLT_MIN);
		if(ImGui::BeginCombo("##state_filter",view.state_filter<0?TR("PROJECT_ALL"):project_status_text(*project,view.state_filter).c_str())) {
			if(ImGui::Selectable(TR("PROJECT_ALL"),view.state_filter<0)) view.state_filter=-1,_host.touch();
			for(int i=0;i<4;++i) if(ImGui::Selectable(project_status_text(*project,i).c_str(),view.state_filter==i)) view.state_filter=i,_host.touch();
			ImGui::EndCombo();
		}
		w::row(TR("PROJECT_AUTOMATIC")); if(ImGui::Checkbox("##automatic",&project->automatic)) { project->schedule(project->automatic); _host.touch(); }
		w::row(TR("PROJECT_ACTUAL_DATES")); if(ImGui::Checkbox("##actual_dates",&project->actual_dates)) _host.touch();
		w::row(TR("PROJECT_CHANNEL_PREFIX")); if(w::input("##prefix",project->channel_prefix)) _host.touch();
		for(int i=0;i<4;++i) {
			ImGui::PushID(i); w::row(TR(project_status_keys[i])); if(w::input("##status",project->statuses[i],TR(project_status_keys[i]))) _host.touch();
			w::row(TR("PROJECT_WIP")); if(ImGui::InputInt("##limit",&project->limits[i])) { project->limits[i]=std::clamp(project->limits[i],0,10000); _host.touch(); } ImGui::PopID();
		}
	}
}
