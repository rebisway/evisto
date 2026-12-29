// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/app.h"
#include "editor/panels/project_panel.h"
#include "editor/panels/rows.h"
#include "app/runtime/channel_manager.h"
#include "app/fields.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/project.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <functional>
#include <cfloat>

namespace ui
{
	namespace w = imgui_widgets;
	namespace
	{
		using Task = model::ProjectTask;
		using Project = model::Project;
		const char* priority_keys[] = {"PROJECT_LOW","PROJECT_NORMAL","PROJECT_HIGH"};
		const char* dependency_keys[] = {"PROJECT_FS","PROJECT_SS","PROJECT_FF","PROJECT_SF"};
		const char* weekday_keys[] = {"PROJECT_MON","PROJECT_TUE","PROJECT_WED","PROJECT_THU","PROJECT_FRI","PROJECT_SAT","PROJECT_SUN"};
		const ImU32 colors[] = {IM_COL32(105,119,145,255),IM_COL32(70,151,226,255),IM_COL32(221,164,72,255),IM_COL32(72,174,122,255)};
		const uint32_t group_color=0x555E73FF;
		ImU32 group_fill(uint32_t rgba)
		{
			const uint32_t c=rgba?rgba:group_color;
			return IM_COL32(c>>24&0xFF,c>>16&0xFF,c>>8&0xFF,c&0xFF);
		}
		struct Payload { int project,task; };
		bool matches(const model::ProjectWidget& view,const Project& p,const Task& t)
		{
			return (view.show_archived || !t.archived) && p.inside(t,view.group) && (view.state_filter<0 || t.group || t.status==view.state_filter)
				&& (view.filter.empty() || t.title.find(view.filter)!=std::string::npos || t.owner.find(view.filter)!=std::string::npos || t.tags.find(view.filter)!=std::string::npos);
		}
		bool date_field(const char* label,int& day,bool optional=false)
		{
			ImGui::PushID(label);
			std::string value=optional && day<0?std::string():model::project_date(day);
			ImGui::SetNextItemWidth(-FLT_MIN); const bool edited=w::input("##date",value,"YYYY-MM-DD");
			int new_day=day; bool valid=optional && value.empty(); if(valid) new_day=-1; else valid=model::project_day(value,new_day);
			ImGui::PopID();
			if(edited && valid && new_day!=day) { day=new_day; return true; } return false;
		}
		bool dates_editor(std::vector<int>& days)
		{
			bool changed=false; int remove=-1;
			for(int i=0;i<(int)days.size();++i) { ImGui::PushID(i); ImGui::SetNextItemWidth(ImGui::GetFontSize()*9); std::string value=model::project_date(days[i]); int day=days[i]; if(w::input("##off",value) && model::project_day(value,day)) { days[i]=day; changed=true; } ImGui::SameLine(); if(ImGui::SmallButton("x")) remove=i; ImGui::PopID(); }
			if(remove>=0) { days.erase(days.begin()+remove); changed=true; }
			if(ImGui::Button(TR("PROJECT_ADD_DAY"))) { days.push_back(model::project_today()); changed=true; }
			return changed;
		}
	}

	void App::project_task_editor(Project& p,int id)
	{
		Task* t=p.task(id); if(!t) return;
		bool changed=false;
		ImGui::TextUnformatted(t->title.c_str());
		if(ImGui::BeginTabBar("##task_tabs")) {
			if(ImGui::BeginTabItem(TR("PROJECT_GENERAL"))) {
				ImGui::TextUnformatted(TR("PROP_TITLE")); changed|=w::input("##title",t->title);
				ImGui::TextUnformatted(TR("PROJECT_DESCRIPTION")); changed|=multiline_field("##description",t->description,ImVec2(-FLT_MIN,ImGui::GetTextLineHeight()*3));
				ImGui::TextUnformatted(TR("PROJECT_GROUP")); changed|=group_combo("##parent",p,t->parent,t);
				ImGui::TextUnformatted(TR("PROJECT_OWNER")); changed|=w::input("##owner",t->owner);
				ImGui::TextUnformatted(TR("PROJECT_TAGS")); changed|=w::input("##tags",t->tags);
				ImGui::TextUnformatted(TR("PROJECT_LINK")); changed|=w::input("##link",t->link);
				if(t->group) {
					ImGui::TextUnformatted(TR("PROJECT_COLOR"));
					uint32_t color=t->color?t->color:group_color;
					if(color_edit("##color",color)) t->color=color,changed=true;
					ImGui::SameLine(); if(ImGui::SmallButton(TR("PROJECT_COLOR_DEFAULT"))) t->color=0,changed=true;
				}
				changed|=ImGui::Checkbox(TR("PROJECT_ARCHIVED"),&t->archived);
				ImGui::EndTabItem();
			}
			if(!t->group && ImGui::BeginTabItem(TR("PROJECT_PLANNING"))) {
				ImGui::TextUnformatted(TR("PROJECT_STATUS")); if(ImGui::BeginCombo("##status",project_status_text(p,t->status).c_str())) { for(int i=0;i<4;++i) if(ImGui::Selectable(project_status_text(p,i).c_str(),i==t->status)) { p.set_status(*t,i); changed=true; } ImGui::EndCombo(); }
				const char* priorities[]={TR(priority_keys[0]),TR(priority_keys[1]),TR(priority_keys[2])}; ImGui::TextUnformatted(TR("PROJECT_PRIORITY")); changed|=ImGui::Combo("##priority",&t->priority,priorities,3);
				ImGui::TextUnformatted(TR("PROJECT_PROGRESS")); if(ImGui::SliderInt("##progress",&t->progress,0,100,"%d%%")) { if(t->progress==100) p.set_status(*t,3); else if(t->status==3 || (t->progress>0 && t->status==0)) p.set_status(*t,1); changed=true; }
				ImGui::TextUnformatted(TR("PROJECT_START")); if(date_field("start",t->start)) { t->planned_start=t->start; changed=true; }
				ImGui::TextUnformatted(TR("PROJECT_WORK_DURATION")); if(ImGui::InputInt("##duration",&t->duration)) { t->duration=std::clamp(t->duration,1,36500); changed=true; }
				ImGui::Text("%s %s",TR("PROJECT_FINISH"),model::project_date(p.finish(*t)-(t->milestone?0:1)).c_str());
				ImGui::TextUnformatted(TR("PROJECT_DEADLINE")); changed|=date_field("deadline",t->deadline,true);
				changed|=ImGui::Checkbox(TR("PROJECT_MILESTONE"),&t->milestone); ImGui::SameLine(); changed|=ImGui::Checkbox(TR("PROJECT_BLOCKED"),&t->blocked);
				ImGui::EndTabItem();
			}
			if(!t->group && ImGui::BeginTabItem(TR("PROJECT_DEPENDENCIES"))) {
				int remove=0;
				for(auto& d:t->predecessors) if(const auto* dependency=p.task(d.predecessor)) {
					ImGui::PushID(d.predecessor); ImGui::TextUnformatted(dependency->title.c_str()); ImGui::SameLine(); if(ImGui::SmallButton("x")) remove=d.predecessor;
					const char* kinds[]={TR(dependency_keys[0]),TR(dependency_keys[1]),TR(dependency_keys[2]),TR(dependency_keys[3])}; int kind=(int)d.kind;
					ImGui::SetNextItemWidth(-FLT_MIN); if(ImGui::Combo("##kind",&kind,kinds,4)) { d.kind=(model::DependencyKind)kind; changed=true; }
					ImGui::TextUnformatted(TR("PROJECT_LAG")); if(ImGui::InputInt("##lag",&d.lag)) { d.lag=std::clamp(d.lag,-36500,36500); changed=true; } ImGui::Separator(); ImGui::PopID();
				}
				if(remove) { std::erase_if(t->predecessors,[&](const auto& d){return d.predecessor==remove;}); changed=true; }
				if(ImGui::BeginCombo("##dependency",TR("PROJECT_ADD_DEPENDENCY"))) {
					for(const auto& other:p.tasks) if(!other.group && other.id!=id && std::none_of(t->predecessors.begin(),t->predecessors.end(),[&](const auto& d){return d.predecessor==other.id;})) { ImGui::PushID(other.id); if(ImGui::Selectable(other.title.c_str())) { if(p.add_dependency(other.id,id)) changed=true; else status(TR("PROJECT_CYCLE"),true); } ImGui::PopID(); }
					ImGui::EndCombo();
				}
				if(p.conflict(*t)) ImGui::TextColored(ImVec4(1,.4f,.4f,1),"%s",TR("PROJECT_CONFLICT"));
				ImGui::EndTabItem();
			}
			if(!t->group && ImGui::BeginTabItem(TR("PROJECT_RESOURCES"))) {
				int remove=0;
				for(auto& allocation:t->allocations) if(const auto* resource=p.resource(allocation.resource)) {
					ImGui::PushID(resource->id); ImGui::TextUnformatted(resource->name.c_str()); ImGui::SameLine(); if(ImGui::SmallButton("x")) remove=resource->id;
					ImGui::TextUnformatted(TR("PROJECT_HOURS_DAY")); float hours=(float)allocation.hours; if(ImGui::DragFloat("##hours",&hours,.25f,0,24,"%.2f")) { allocation.hours=std::clamp(hours,0.0f,24.0f); changed=true; } ImGui::PopID();
				}
				if(remove) { std::erase_if(t->allocations,[&](const auto& a){return a.resource==remove;}); changed=true; }
				if(ImGui::BeginCombo("##allocation",TR("PROJECT_ASSIGN_RESOURCE"))) { for(const auto& resource:p.resources) if(std::none_of(t->allocations.begin(),t->allocations.end(),[&](const auto& a){return a.resource==resource.id;})) { ImGui::PushID(resource.id); if(ImGui::Selectable(resource.name.c_str())) { t->allocations.push_back({resource.id,resource.capacity}); changed=true; } ImGui::PopID(); } ImGui::EndCombo(); }
				ImGui::EndTabItem();
			}
			if(!t->group && ImGui::BeginTabItem(TR("PROJECT_TRACKING"))) {
				ImGui::TextUnformatted(TR("PROJECT_ACTUAL_START")); changed|=date_field("actual_start",t->actual_start,true);
				ImGui::TextUnformatted(TR("PROJECT_ACTUAL_END")); changed|=date_field("actual_end",t->actual_end,true);
				ImGui::TextUnformatted(TR("PROJECT_ACTUAL_HOURS")); float hours=(float)t->actual_hours; if(ImGui::DragFloat("##actual_hours",&hours,.5f,0,1000000,"%.1f")) { t->actual_hours=std::clamp(hours,0.0f,1000000.0f); changed=true; }
				double estimated=0; for(const auto& a:t->allocations) estimated+=a.hours*(t->milestone?0:t->duration);
				ImGui::Text("%s %.1f h",TR("PROJECT_ESTIMATED_HOURS"),estimated);
				ImGui::Text("%s %+.1f h",TR("PROJECT_HOURS_VARIANCE"),t->actual_hours-estimated);
				if(t->baseline_start>=0) ImGui::Text("%s %+d d | %s %+.0f d",TR("PROJECT_START_VARIANCE"),t->start-t->baseline_start,TR("PROJECT_FINISH_VARIANCE"),double((t->actual_end>=0?t->actual_end+(t->milestone?0:1):p.finish(*t))-t->baseline_finish));
				const auto slack=p.slack(); if(auto it=slack.find(id);it!=slack.end()) ImGui::Text("%s %d d",TR("PROJECT_SLACK"),it->second);
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
		if(changed) { p.schedule(p.automatic); touch(); }
		ImGui::Separator();
		if(ImGui::Button(TR("PROJECT_DUPLICATE"))) { Task copy=*t; copy.id=p.next_id++; copy.title+=" (2)"; p.tasks.push_back(std::move(copy)); p.selected=p.tasks.back().id; touch(); ImGui::CloseCurrentPopup(); }
		ImGui::SameLine(); if(ImGui::Button(TR("PROJECT_DELETE"))) ImGui::OpenPopup("##confirm_task_delete");
		ImGui::SameLine(); if(ImGui::Button(TR("BTN_CLOSE"))) ImGui::CloseCurrentPopup();
		if(ImGui::BeginPopup("##confirm_task_delete")) {
			if(ImGui::Button(TR("PROJECT_DELETE"))) {
				project_remove(p,id); ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
	}

	// A task or a group removed: the tasks of a group go to its parent, and the views which showed it follow
	void App::project_remove(Project& p,int id)
	{
		const int parent=p.task(id)?p.task(id)->parent:0;
		for(auto& slide:_presentation.slides) for(auto& widget:slide.widgets) if(widget->type()==model::WidgetType::Gantt || widget->type()==model::WidgetType::Kanban) {
			auto& view=static_cast<model::ProjectWidget&>(*widget); if(view.project_id==p.id) { if(view.group==id) view.group=parent; std::erase(view.collapsed_groups,id); }
		}
		p.remove(id); p.schedule(p.automatic); touch();
	}

	void App::project_settings(Project& p)
	{
		bool changed=false;
		if(ImGui::BeginTabBar("##project_tabs")) {
			if(ImGui::BeginTabItem(TR("PROJECT_CALENDAR"))) {
				for(int i=0;i<7;++i) { ImGui::PushID(i); bool day=p.workdays[i]; if(ImGui::Checkbox(TR(weekday_keys[i]),&day)) { if(day || std::count(p.workdays.begin(),p.workdays.end(),true)>1) p.workdays[i]=day,changed=true; } if(i%3!=2 && i!=6) ImGui::SameLine(); ImGui::PopID(); }
				ImGui::Separator(); ImGui::TextUnformatted(TR("PROJECT_HOLIDAYS")); changed|=dates_editor(p.holidays); ImGui::EndTabItem();
			}
			if(ImGui::BeginTabItem(TR("PROJECT_RESOURCES"))) {
				int remove=0;
				for(auto& r:p.resources) { ImGui::PushID(r.id); if(ImGui::CollapsingHeader((r.name+"###resource").c_str())) {
					changed|=w::input("##name",r.name); ImGui::TextUnformatted(TR("PROJECT_CAPACITY")); float capacity=(float)r.capacity;
					if(ImGui::DragFloat("##capacity",&capacity,.25f,.5f,24,"%.2f h")) { r.capacity=std::clamp(capacity,.5f,24.0f); changed=true; }
					ImGui::TextUnformatted(TR("PROJECT_DAYS_OFF")); changed|=dates_editor(r.days_off); if(ImGui::Button(TR("PROJECT_DELETE"))) remove=r.id;
				} ImGui::PopID(); }
				if(remove) { std::erase_if(p.resources,[&](const auto& r){return r.id==remove;}); for(auto& t:p.tasks) std::erase_if(t.allocations,[&](const auto& a){return a.resource==remove;}); changed=true; }
				if(ImGui::Button(TR("PROJECT_ADD_RESOURCE"))) { p.resources.push_back({p.next_resource++,TR("PROJECT_RESOURCE"),8,{}}); changed=true; }
				ImGui::EndTabItem();
			}
			if(ImGui::BeginTabItem(TR("PROJECT_LOAD"))) {
				if(ImGui::BeginTable("##resource_load",4,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg)) {
					for(const char* key:{"PROJECT_RESOURCE","PROJECT_TOTAL_HOURS","PROJECT_PEAK","PROJECT_OVERLOAD"}) ImGui::TableSetupColumn(TR(key)); ImGui::TableHeadersRow();
					for(const auto& resource:p.resources) { const auto load=p.load(resource.id); ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted(resource.name.c_str()); ImGui::TableNextColumn(); ImGui::Text("%.1f h",load.total); ImGui::TableNextColumn(); ImGui::Text("%.1f/%.1f h",load.peak,resource.capacity); ImGui::TableNextColumn(); if(load.overload_days) ImGui::TextColored(ImVec4(1,.4f,.4f,1),"%d d",load.overload_days); else ImGui::TextUnformatted("0"); }
					ImGui::EndTable();
				}
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
		if(changed) { p.schedule(p.automatic); touch(); }
		if(ImGui::Button(TR("BTN_CLOSE"))) ImGui::CloseCurrentPopup();
	}

	void App::project_view(model::ProjectWidget& view,bool interactive)
	{
		auto* p=_presentation.project(view.project_id); if(!p) { ImGui::TextWrapped("%s",TR("PROJECT_MISSING")); return; }
		ImGui::PushID(&view); const bool edit=interactive && view.editable;
		const auto summary=p->summary(view.group);
		const ProjectCommands asked=project_commands(view,*p,edit);
		if(asked.editor) ImGui::OpenPopup("##task_editor");
		if(asked.settings) ImGui::OpenPopup("##project_settings");
		if(asked.remove) ImGui::OpenPopup("##remove_task"), _remove_task=asked.remove;
		if(ImGui::BeginPopupModal("##remove_task",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoTitleBar)) {
			if(const auto* t=p->task(_remove_task)) {
				ImGui::Text("%s : %s",TR("PROJECT_DELETE"),t->title.c_str());
				if(t->group) ImGui::TextDisabled("%s",TR("PROJECT_DELETE_GROUP_NOTE"));
			}
			if(ImGui::Button(TR("PROJECT_DELETE"))) { project_remove(*p,_remove_task); ImGui::CloseCurrentPopup(); }
			ImGui::SameLine(); if(ImGui::Button(TR("BTN_CLOSE"))) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if(view.chrome) {
		ImGui::Text("%s | %s",p->title.c_str(),TR(view.gantt?"PROJECT_GANTT":"PROJECT_KANBAN"));
		ImGui::ProgressBar((float)summary.progress/100.0f,ImVec2(-FLT_MIN,0));
		ImGui::BeginDisabled(!edit);
		if(ImGui::Button(TR("PROJECT_ADD_TASK"))) { p->add(TR("PROJECT_TASK"),view.group); touch(); ImGui::OpenPopup("##task_editor"); }
		ImGui::SameLine(); if(ImGui::Button(TR("PROJECT_ADD_GROUP"))) { p->add(TR("PROJECT_GROUP"),view.group,true); touch(); ImGui::OpenPopup("##task_editor"); }
		ImGui::SameLine(); if(ImGui::Button(TR("PROJECT_EDIT")) && p->task(p->selected)) ImGui::OpenPopup("##task_editor");
		if(view.gantt) { ImGui::SameLine(); if(ImGui::Button(TR("PROJECT_BASELINE"))) { for(auto& t:p->tasks) { t.baseline_start=t.start; t.baseline_duration=t.milestone?0:t.duration; t.baseline_finish=p->finish(t); } touch(); } }
		ImGui::SameLine(); if(ImGui::Button(TR("PROJECT_SETTINGS"))) ImGui::OpenPopup("##project_settings");
		ImGui::EndDisabled();
		ImGui::BeginDisabled(!interactive);
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x*0.32f); if(w::input("##search",view.filter,TR("PROJECT_SEARCH"))) touch();
		ImGui::SameLine(); ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x*0.48f); if(group_combo("##filter_group",*p,view.group)) touch();
		ImGui::SameLine(); if(view.gantt) { const char* scales[]={TR("PROJECT_DAY"),TR("PROJECT_WEEK"),TR("PROJECT_MONTH"),TR("PROJECT_QUARTER"),TR("PROJECT_YEAR")}; ImGui::SetNextItemWidth(-FLT_MIN); if(ImGui::Combo("##scale",&view.timeline_scale,scales,5)) touch(); }
		else { const char* groups[]={TR("PROJECT_STATUS"),TR("PROJECT_OWNER"),TR("PROJECT_PRIORITY"),TR("PROJECT_GROUP")}; ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x*0.5f); if(ImGui::Combo("##grouping",&view.grouping,groups,4)) touch();
			const char* lanes[]={TR("PROJECT_NO_LANES"),TR("PROJECT_OWNER"),TR("PROJECT_PRIORITY"),TR("PROJECT_GROUP")}; ImGui::SameLine(); ImGui::SetNextItemWidth(-FLT_MIN); if(ImGui::Combo("##lanes",&view.lanes,lanes,4)) touch(); }
		ImGui::EndDisabled();
		}
		if(view.gantt) gantt_view(view,*p,edit); else kanban_view(view,*p,edit);
		if(view.edit_requested) { view.edit_requested=false; ImGui::OpenPopup("##task_editor"); }
		const ImVec2 popup_size(std::min(560.0f,ImGui::GetMainViewport()->WorkSize.x*.9f),std::min(500.0f,ImGui::GetMainViewport()->WorkSize.y*.8f));
		if(ImGui::IsPopupOpen("##task_editor")) ImGui::SetNextWindowSize(popup_size,ImGuiCond_Appearing);
		if(ImGui::BeginPopup("##task_editor")) { ImGui::PushFont(_window.font("text"),16.0f); ImGui::BeginDisabled(!edit); project_task_editor(*p,p->selected); ImGui::EndDisabled(); ImGui::PopFont(); ImGui::EndPopup(); }
		if(ImGui::IsPopupOpen("##project_settings")) ImGui::SetNextWindowSize(popup_size,ImGuiCond_Appearing);
		if(ImGui::BeginPopup("##project_settings")) { ImGui::PushFont(_window.font("text"),16.0f); ImGui::BeginDisabled(!edit); project_settings(*p); ImGui::EndDisabled(); ImGui::PopFont(); ImGui::EndPopup(); }
		ImGui::PopID();
	}

	void App::kanban_view(model::ProjectWidget& view,Project& p,bool interactive)
	{
		// a column or a swimlane: the tasks which share a status, an owner, a priority or a group
		struct Column { std::string name,key; int value=0; std::vector<int> tasks; };
		auto buckets=[&](int by) {
			std::vector<Column> found;
			if(by==0) for(int i=0;i<4;++i) found.push_back({project_status_text(p,i),{},i,{}});
			else if(by==2) for(int i=0;i<3;++i) found.push_back({TR(priority_keys[i]),{},i,{}});
			else if(by==3) { found.push_back({TR("PROJECT_ALL"),{},0,{}}); for(const auto& t:p.tasks) if(t.group) found.push_back({t.title,{},t.id,{}}); }
			else { found.push_back({TR("PROJECT_UNASSIGNED"),{},0,{}}); for(const auto& t:p.tasks) if(!t.owner.empty() && std::none_of(found.begin(),found.end(),[&](const auto& c){return c.key==t.owner;})) found.push_back({t.owner,t.owner,0,{}}); }
			return found;
		};
		auto belongs=[](int by,const Column& c,const Task& t) { return by==0?c.value==t.status : by==1?c.key==t.owner : by==2?c.value==t.priority : c.value==t.parent; };
		auto assign=[&](int by,const Column& c,Task& t) {
			if(by==0) p.set_status(t,c.value); else if(by==1) t.owner=c.key; else if(by==2) t.priority=c.value; else if(p.parent_allowed(t,c.value)) t.parent=c.value;
		};
		// swimlanes of the columns' own kind would repeat them
		const bool laned=view.lanes>0 && view.lanes!=view.grouping;
		std::vector<Column> columns=buckets(view.grouping), lanes=laned?buckets(view.lanes):std::vector<Column>{{}};
		const auto slack=p.slack(); std::map<int,int> overload;
		for(const auto& resource:p.resources) overload[resource.id]=p.load(resource.id).overload_days;
		for(const auto& t:p.tasks) if(!t.group && matches(view,p,t)) {
			for(auto& c:columns) if(belongs(view.grouping,c,t)) { c.tasks.push_back(t.id); break; }
			if(laned) for(auto& l:lanes) if(belongs(view.lanes,l,t)) { l.tasks.push_back(t.id); break; }
		}
		// lanes without a task take no room
		if(laned) std::erase_if(lanes,[](const Column& l){return l.tasks.empty();});
		if(columns.empty()) return;
		int dropped=0,destination=-1,lane_destination=-1,before=0; const float height=std::max(40.0f,ImGui::GetContentRegionAvail().y);
		const int count=std::min<int>((int)columns.size(),64);
		if(ImGui::BeginTable("##kanban",count,ImGuiTableFlags_BordersInnerV|ImGuiTableFlags_ScrollY|(view.chrome?ImGuiTableFlags_ScrollX|ImGuiTableFlags_SizingFixedFit:ImGuiTableFlags_SizingStretchSame),ImVec2(0,height))) {
			const float width=std::max(ImGui::GetFontSize()*11.0f,ImGui::GetContentRegionAvail().x/count);
			for(int i=0;i<count;++i) ImGui::TableSetupColumn(columns[i].name.c_str(),view.chrome?ImGuiTableColumnFlags_WidthFixed:ImGuiTableColumnFlags_WidthStretch,view.chrome?width:1.0f);
			ImGui::TableSetupScrollFreeze(0,1);
			ImGui::TableNextRow();
			for(int i=0;i<count;++i) {
				ImGui::TableSetColumnIndex(i); const auto& column=columns[i];
				const int limit=view.grouping==0?p.limits[column.value]:0;
				if(limit && (int)column.tasks.size()>limit) ImGui::TextColored(ImVec4(1,.48f,.4f,1),"%s %zu/%d",column.name.c_str(),column.tasks.size(),limit); else ImGui::Text("%s (%zu)",column.name.c_str(),column.tasks.size());
			}
			for(int lane=0;lane<(int)lanes.size();++lane) {
			if(laned) { ImGui::TableNextRow(); ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0,IM_COL32(128,140,160,50)); ImGui::TableSetColumnIndex(0); ImGui::Text("%s (%zu)",lanes[lane].name.c_str(),lanes[lane].tasks.size()); }
			ImGui::TableNextRow(); ImGui::PushID(lane);
			for(int i=0;i<count;++i) {
				ImGui::TableSetColumnIndex(i); ImGui::PushID(i); auto& column=columns[i];
				for(int id:column.tasks) if(auto* t=p.task(id); t && (!laned || belongs(view.lanes,lanes[lane],*t))) {
					ImGui::PushID(id); ImGui::PushStyleColor(ImGuiCol_Header,ImGui::ColorConvertU32ToFloat4(colors[t->status]));
					// a card: its content first, then the plate behind it, with the colour of its priority on the edge
					ImDrawList* draw=ImGui::GetWindowDrawList(); ImDrawListSplitter layers; layers.Split(draw,2); layers.SetCurrentChannel(draw,1);
					const float pad=ImGui::GetFontSize()*.6f, wide=ImGui::GetContentRegionAvail().x; const ImVec2 corner=ImGui::GetCursorScreenPos();
					ImGui::Dummy(ImVec2(0,pad*.2f)); ImGui::Indent(pad);
					if(ImGui::Selectable(t->title.c_str(),p.selected==id,ImGuiSelectableFlags_AllowDoubleClick,ImVec2(wide-pad*2,0))) { p.selected=id; if(interactive && ImGui::IsMouseDoubleClicked(0)) view.edit_requested=true; }
					ImGui::PopStyleColor();
					if(interactive && ImGui::BeginDragDropSource()) { const Payload payload{p.id,id}; ImGui::SetDragDropPayload("EVISTO_TASK",&payload,sizeof(payload)); ImGui::TextUnformatted(t->title.c_str()); ImGui::EndDragDropSource(); }
					if(interactive && ImGui::BeginDragDropTarget()) { if(const auto* payload=ImGui::AcceptDragDropPayload("EVISTO_TASK")) { const auto& d=*static_cast<const Payload*>(payload->Data); if(d.project==p.id) dropped=d.task,destination=i,lane_destination=lane,before=id; } ImGui::EndDragDropTarget(); }
					
					ImGui::TextDisabled("%s | %s",t->owner.c_str(),model::project_date(t->deadline>=0?t->deadline:p.finish(*t)-(t->milestone?0:1)).c_str());
					if(t->blocked || p.waiting(*t)) ImGui::TextColored(ImVec4(1,.6f,.3f,1),"%s",TR("PROJECT_BLOCKED"));
					if(t->status!=3 && ((t->deadline>=0?t->deadline+1:p.finish(*t))<=model::project_today() || (t->deadline>=0 && p.finish(*t)>t->deadline+1))) ImGui::TextColored(ImVec4(1,.4f,.4f,1),"%s",TR("PROJECT_LATE"));
					if(!t->tags.empty()) ImGui::TextWrapped("%s",t->tags.c_str());
					if(auto critical=slack.find(id);critical!=slack.end() && critical->second<=0) ImGui::TextColored(ImVec4(1,.4f,.4f,1),"%s",TR("PROJECT_CRITICAL"));
					if(std::any_of(t->allocations.begin(),t->allocations.end(),[&](const auto& a){return overload[a.resource]>0;})) ImGui::TextColored(ImVec4(1,.6f,.3f,1),"%s",TR("PROJECT_OVERLOAD"));
					ImGui::ProgressBar(t->progress/100.0f,ImVec2(wide-pad*2,ImGui::GetFontSize()*.4f),"");
					ImGui::Unindent(pad); ImGui::Dummy(ImVec2(0,pad*.2f));
					const ImVec2 end(corner.x+wide,ImGui::GetItemRectMax().y);
					static const ImU32 edges[]={IM_COL32(120,140,170,255),IM_COL32(90,160,255,255),IM_COL32(240,110,100,255)};
					layers.SetCurrentChannel(draw,0);
					draw->AddRectFilled(corner,end,IM_COL32(255,255,255,p.selected==id?34:18),pad*.6f);
					draw->AddRectFilled(corner,ImVec2(corner.x+pad*.35f,end.y),edges[std::clamp(t->priority,0,2)],pad*.6f,ImDrawFlags_RoundCornersLeft);
					layers.Merge(draw);
					ImGui::Spacing(); ImGui::PopID();
				}
				ImGui::Selectable(TR("PROJECT_DROP"),false,0,ImVec2(0,ImGui::GetFontSize()*1.8f));
				if(interactive && ImGui::BeginDragDropTarget()) { if(const auto* payload=ImGui::AcceptDragDropPayload("EVISTO_TASK")) { const auto& d=*static_cast<const Payload*>(payload->Data); if(d.project==p.id) dropped=d.task,destination=i,lane_destination=lane; } ImGui::EndDragDropTarget(); }
				ImGui::PopID();
			}
			ImGui::PopID();
			}
			ImGui::EndTable();
		}
		if(dropped && destination>=0) if(auto* t=p.task(dropped)) {
			assign(view.grouping,columns[destination],*t);
			if(laned && lane_destination>=0) assign(view.lanes,lanes[lane_destination],*t);
			if(before && before!=dropped) { auto from=std::find_if(p.tasks.begin(),p.tasks.end(),[&](const auto& x){return x.id==dropped;}); auto to=std::find_if(p.tasks.begin(),p.tasks.end(),[&](const auto& x){return x.id==before;}); if(from!=p.tasks.end() && to!=p.tasks.end()) { if(from<to) std::rotate(from,from+1,to+1); else std::rotate(to,from,from+1); } }
			p.selected=dropped; touch();
		}
	}

	void App::gantt_view(model::ProjectWidget& view,Project& p,bool interactive)
	{
		const auto summary=p.summary(view.group); const auto slack=p.slack(); const int today=model::project_today();
		const int first=summary.count?std::min(summary.first,today)-3:today-3, last=summary.count?std::max(summary.last,today)+7:today+30;
		const float font=ImGui::GetFontSize(), label_width=font*11, row_height=font*1.65f;
		const float pixels[]={font*2.7f,font*.8f,font*.28f,font*.11f,font*.04f}; const float day_width=pixels[view.timeline_scale];
		const float timeline=std::min(500000.0f,std::max(font*12,(last-first)*day_width));
		ImGui::SetNextWindowContentSize(ImVec2(label_width+timeline,0));
		if(!ImGui::BeginChild("##timeline",ImVec2(0,0),0,ImGuiWindowFlags_HorizontalScrollbar)) { ImGui::EndChild(); return; }
		ImDrawList* dl=ImGui::GetWindowDrawList(); const ImVec2 origin=ImGui::GetCursorScreenPos();
		const float x0=origin.x+label_width;
		ImGui::Dummy(ImVec2(label_width+timeline,row_height));
		const int interval[]={1,7,30,90,365};
		const int tick=interval[view.timeline_scale];
		std::vector<int> ticks;
		if(view.timeline_scale<2) for(int day=first;day<=last;day+=tick) ticks.push_back(day);
		else {
			using namespace std::chrono;
			const year_month_day date{sys_days{days{first}}};
			year_month month=date.year()/date.month(); const int step=view.timeline_scale==2?1:view.timeline_scale==3?3:12;
			if(step>1) month=date.year()/std::chrono::month{((unsigned)date.month()-1)/(unsigned)step*(unsigned)step+1};
			for(;;month+=months{step}) { const int day=(int)sys_days{month/std::chrono::day{1}}.time_since_epoch().count(); if(day>last) break; if(day>=first) ticks.push_back(day); }
		}
		std::vector<std::pair<int,int>> ordered;
		std::function<void(int,int)> descend=[&](int parent,int depth) {
			if(depth>(int)p.tasks.size()) return;
			for(const auto& task:p.tasks) if(task.parent==parent) {
				if(matches(view,p,task)) ordered.emplace_back(task.id,depth);
				if(task.group && std::find(view.collapsed_groups.begin(),view.collapsed_groups.end(),task.id)==view.collapsed_groups.end()) descend(task.id,depth+1);
			}
		};
		descend(view.group,0);
		const float bottom=origin.y+row_height+(row_height+ImGui::GetStyle().ItemSpacing.y)*ordered.size();
		const float visible_left=ImGui::GetWindowPos().x,visible_right=visible_left+ImGui::GetWindowWidth();
		const int from=std::max(first,first+(int)std::floor((visible_left-x0)/day_width)), to=std::min(last,first+(int)std::ceil((visible_right-x0)/day_width));
		if(day_width>=1.0f) for(int day=from;day<=to;++day) if(!p.working(day)) { const float x=x0+(day-first)*day_width; dl->AddRectFilled(ImVec2(x,origin.y+row_height),ImVec2(x+day_width,bottom),IM_COL32(130,145,160,24)); }
		float label_end=-FLT_MAX;
		for(int day:ticks) {
			const float x=x0+(day-first)*day_width; if(x>visible_right) break; if(x+font*8<visible_left) continue;
			std::string label=model::project_date(day); if(view.timeline_scale<2) label=label.substr(5); else if(view.timeline_scale==4) label=label.substr(0,4); else label=label.substr(0,7);
			if(x>=label_end) { dl->AddText(ImVec2(x,origin.y),IM_COL32(180,195,210,255),label.c_str()); label_end=x+ImGui::CalcTextSize(label.c_str()).x+font*.4f; }
			dl->AddLine(ImVec2(x,origin.y+row_height),ImVec2(x,bottom),IM_COL32(130,145,160,40));
		}
		std::map<int,std::pair<ImVec2,ImVec2>> bars; int dependency_before=0,dependency_after=0;
		for(const auto& [id,depth]:ordered) {
			auto* task=p.task(id); if(!task) continue; auto& t=*task;
			ImGui::PushID(t.id); const ImVec2 row=ImGui::GetCursorScreenPos();
			const std::string name=std::string(std::min(depth,8)*2,' ')+t.title;
			float name_width=label_width;
			if(t.group) {
				const bool collapsed=std::find(view.collapsed_groups.begin(),view.collapsed_groups.end(),id)!=view.collapsed_groups.end();
				if(ImGui::SmallButton(collapsed?">":"v")) { if(collapsed) std::erase(view.collapsed_groups,id); else view.collapsed_groups.push_back(id); touch(); }
				const float breath=ImGui::GetFontSize()*.4f; name_width-=ImGui::GetItemRectSize().x+breath; ImGui::SameLine(0,breath);
			}
			if(ImGui::Selectable(name.c_str(),p.selected==t.id,ImGuiSelectableFlags_AllowDoubleClick,ImVec2(name_width,row_height))) { p.selected=t.id; if(interactive && ImGui::IsMouseDoubleClicked(0)) view.edit_requested=true; }
			if(interactive && !t.group && ImGui::BeginDragDropSource()) { const Payload payload{p.id,t.id}; ImGui::SetDragDropPayload("EVISTO_DEPENDENCY",&payload,sizeof(payload)); ImGui::TextUnformatted(TR("PROJECT_ADD_DEPENDENCY")); ImGui::EndDragDropSource(); }
			if(interactive && !t.group && ImGui::BeginDragDropTarget()) { if(const auto* payload=ImGui::AcceptDragDropPayload("EVISTO_DEPENDENCY")) { const auto& d=*static_cast<const Payload*>(payload->Data); if(d.project==p.id) dependency_before=d.task,dependency_after=t.id; } ImGui::EndDragDropTarget(); }
			
			ImGui::SameLine(0,0); ImGui::InvisibleButton("##bar",ImVec2(timeline,row_height));
			const auto group_summary=t.group?p.summary(t.id):Project::Summary{};
			int start=t.group && group_summary.count?group_summary.first:t.start;
			int end=t.group && group_summary.count?group_summary.last:p.finish(t), duration=t.duration;
			float x=x0+(start-first)*day_width, width=std::max(font*.6f,(end-start)*day_width);
			const auto& io=ImGui::GetIO();
			if(interactive && !t.group && ImGui::IsItemActivated() && io.MousePos.x>=x && io.MousePos.x<=x+width) { view.drag_task=t.id; view.drag_start=t.start; view.drag_duration=t.duration; view.drag_mode=!t.milestone && io.MousePos.x>x+width-std::min(font*.55f,width*.3f)?2:1; view.drag_mouse=io.MousePos.x; p.selected=t.id; }
			if(view.drag_task==t.id) {
				const int delta=(int)std::round((io.MousePos.x-view.drag_mouse)/day_width);
				start=view.drag_start+(view.drag_mode==1?delta:0);
				if(view.drag_mode==1 && p.automatic) start=p.next_work(start,t);
				Task preview=t; preview.start=start; preview.duration=view.drag_duration;
				if(view.drag_mode==2 && !t.milestone) preview.duration=p.working_duration(t,start,p.finish_at(t,view.drag_start)+delta);
				duration=preview.duration; end=p.finish_at(preview,start);
				x=x0+(start-first)*day_width; width=std::max(font*.6f,(end-start)*day_width);
				if(!ImGui::IsMouseDown(0)) { if(interactive && (t.start!=start || (!t.milestone && t.duration!=duration))) { if(view.drag_mode==1) t.start=t.planned_start=std::clamp(start,-25567,84005); if(!t.milestone) t.duration=std::clamp(duration,1,36500); p.schedule(p.automatic); touch(); } view.drag_task=0; }
			}
			const float y=row.y+row_height*.22f,h=row_height*.6f;
			if(t.baseline_start>=0 && !t.group) { const float bx=x0+(t.baseline_start-first)*day_width; dl->AddRectFilled(ImVec2(bx,y+h+1),ImVec2(bx+std::max(2.0f,(t.baseline_finish-t.baseline_start)*day_width),y+h+3),IM_COL32(145,150,165,255)); }
			if(t.actual_start>=0 && !t.group) { const float ax=x0+(t.actual_start-first)*day_width, ae=x0+((t.actual_end>=0?t.actual_end+1:today+1)-first)*day_width; dl->AddRectFilled(ImVec2(ax,y-3),ImVec2(std::max(ax+2,ae),y-1),IM_COL32(69,205,147,255)); }
			if(t.milestone) { const ImVec2 pts[]={{x,y+h*.5f},{x+h*.5f,y},{x+h,y+h*.5f},{x+h*.5f,y+h}}; dl->AddConvexPolyFilled(pts,4,colors[t.status]); }
			else { dl->AddRectFilled(ImVec2(x,y),ImVec2(x+width,y+h),t.group?group_fill(t.color):colors[t.status],3); dl->AddRectFilled(ImVec2(x,y),ImVec2(x+width*(float)(t.group?group_summary.progress:t.progress)/100.0f,y+h),IM_COL32(230,240,255,90),3); }
			const auto margin=slack.find(t.id); const bool critical=margin!=slack.end() && margin->second<=0;
			if(critical) dl->AddLine(ImVec2(x,y),ImVec2(x+width,y),IM_COL32(255,87,87,255),3);
			if(p.conflict(t)) dl->AddRect(ImVec2(x,y),ImVec2(x+width,y+h),IM_COL32(244,100,100,255),3,0,2);
			if(p.selected==t.id) dl->AddRect(ImVec2(x,y),ImVec2(x+width,y+h),IM_COL32_WHITE,3);
			bars[t.id]={{x,y+h*.5f},{x+width,y+h*.5f}};
			if(ImGui::IsItemHovered() && io.MousePos.x>=x && io.MousePos.x<=x+width) {
				ImGui::BeginTooltip(); ImGui::TextUnformatted(t.title.c_str()); ImGui::Text("%s - %s",model::project_date(start).c_str(),model::project_date(end-(t.milestone?0:1)).c_str());
				if(margin!=slack.end()) ImGui::Text("%s %d d",TR("PROJECT_SLACK"),margin->second);
				if(t.baseline_finish>=0) ImGui::Text("%s %+d d",TR("PROJECT_FINISH_VARIANCE"),end-t.baseline_finish);
				ImGui::EndTooltip();
			}
			if(t.deadline>=0) { const float deadline=x0+(t.deadline-first+1)*day_width; dl->AddLine(ImVec2(deadline,y),ImVec2(deadline,y+h),IM_COL32(240,110,110,255),2); }
			ImGui::PopID();
		}
		for(const auto& t:p.tasks) if(bars.count(t.id)) for(const auto& d:t.predecessors) if(bars.count(d.predecessor)) {
			using K=model::DependencyKind;
			const bool from_finish=d.kind==K::FinishStart || d.kind==K::FinishFinish, to_finish=d.kind==K::FinishFinish || d.kind==K::StartFinish;
			const ImVec2 a=from_finish?bars[d.predecessor].second:bars[d.predecessor].first, b=to_finish?bars[t.id].second:bars[t.id].first;
			const float pull=std::max(font*.75f,std::fabs(b.x-a.x)*.5f),out=from_finish?1.0f:-1.0f,in=to_finish?1.0f:-1.0f;
			const bool critical=slack.count(t.id) && slack.count(d.predecessor) && slack.at(t.id)<=0 && slack.at(d.predecessor)<=0;
			const ImU32 color=critical?IM_COL32(255,100,100,255):IM_COL32(170,186,202,210);
			dl->AddBezierCubic(a,ImVec2(a.x+out*pull,a.y),ImVec2(b.x+in*pull,b.y),b,color,1.5f); dl->AddTriangleFilled(b,ImVec2(b.x+in*6,b.y-3),ImVec2(b.x+in*6,b.y+3),color);
			if(d.lag) { char label[24]; std::snprintf(label,sizeof(label),"%+d",d.lag); dl->AddText(ImVec2((a.x+b.x)*.5f,(a.y+b.y)*.5f),color,label); }
		}
		const float now=x0+(today-first)*day_width; dl->AddLine(ImVec2(now,origin.y+row_height),ImVec2(now,ImGui::GetCursorScreenPos().y),IM_COL32(244,187,78,220),1.5f);
		ImGui::EndChild();
		if(dependency_before && dependency_after) { if(p.add_dependency(dependency_before,dependency_after)) touch(); else status(TR("PROJECT_CYCLE"),true); }
	}
}
