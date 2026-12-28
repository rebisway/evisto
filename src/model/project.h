// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "common/json.h"
#include <cstdint>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <map>
#include <set>
#include <limits>
#include <string>
#include <vector>

namespace model
{
	// colours as written in the files (model/widget.h)
	std::string color_to_text(uint32_t rgba);
	uint32_t color_from_text(const std::string& text, uint32_t fallback);

	// Dates are whole days since 1970-01-01. Task durations are working days; finishes are exclusive.
	inline int project_today()
	{
		return (int)std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()).time_since_epoch().count();
	}
	inline std::string project_date(int day)
	{
		const std::chrono::year_month_day date{std::chrono::sys_days{std::chrono::days{day}}};
		char text[20]; std::snprintf(text,sizeof(text),"%04d-%02u-%02u",(int)date.year(),(unsigned)date.month(),(unsigned)date.day());
		return text;
	}
	inline bool project_day(const std::string& text, int& day)
	{
		int y=0,m=0,d=0; char extra=0;
		if (std::sscanf(text.c_str(),"%d-%d-%d%c",&y,&m,&d,&extra)!=3 || y<1900 || y>2200) return false;
		const std::chrono::year_month_day date{std::chrono::year{y},std::chrono::month{(unsigned)m},std::chrono::day{(unsigned)d}};
		if (!date.ok()) return false;
		day=(int)std::chrono::sys_days{date}.time_since_epoch().count(); return true;
	}
	enum class DependencyKind { FinishStart, StartStart, FinishFinish, StartFinish };
	struct ProjectDependency { int predecessor=0; DependencyKind kind=DependencyKind::FinishStart; int lag=0; };
	struct ProjectAllocation { int resource=0; double hours=8; };
	struct ProjectResource
	{
		int id=0;
		std::string name;
		double capacity=8;
		std::vector<int> days_off;
	};
	struct ProjectTask
	{
		int id=0,parent=0,status=0,priority=1,progress=0,start=0,duration=1,deadline=-1;
		int actual_start=-1,actual_end=-1,baseline_start=-1,baseline_duration=0;
		int planned_start=-25568; // Author-selected earliest start, before dependency scheduling.
		int baseline_finish=-1;
		double actual_hours=0;
		std::vector<ProjectAllocation> allocations;
		bool group=false,milestone=false,blocked=false,archived=false;
		std::string title,description,owner,tags,link;
		uint32_t color=0;		// bar of a group in the Gantt chart, 0xRRGGBBAA; 0 for the default one
		std::vector<ProjectDependency> predecessors;
		json::Value to_json() const
		{
			json::Value links=json::Value::array(), resources=json::Value::array();
			for(const auto& d:predecessors) links.add(json::Value::object().set("id",d.predecessor).set("kind",(int)d.kind).set("lag",d.lag));
			for(const auto& a:allocations) resources.add(json::Value::object().set("resource",a.resource).set("hours",a.hours));
			return json::Value::object().set("id",id).set("parent",parent).set("title",title).set("description",description).set("owner",owner).set("tags",tags).set("link",link)
				.set("status",status).set("priority",priority).set("progress",progress).set("start",start).set("planned_start",planned_start).set("duration",duration).set("deadline",deadline)
				.set("actual_start",actual_start).set("actual_end",actual_end).set("baseline_start",baseline_start).set("baseline_duration",baseline_duration).set("baseline_finish",baseline_finish).set("actual_hours",actual_hours).set("allocations",resources)
				.set("group",group).set("color",color?color_to_text(color):std::string()).set("milestone",milestone).set("blocked",blocked).set("archived",archived).set("predecessors",links);
		}
		static ProjectTask read(const json::Value& v)
		{
			ProjectTask t; t.color=color_from_text(v.str("color"),0); t.id=(int)v.num("id"); t.parent=(int)v.num("parent"); t.title=v.str("title"); t.description=v.str("description"); t.owner=v.str("owner"); t.tags=v.str("tags"); t.link=v.str("link");
			t.status=std::clamp((int)v.num("status"),0,3); t.priority=std::clamp((int)v.num("priority",1),0,2); t.progress=std::clamp((int)v.num("progress"),0,100);
			t.start=std::clamp((int)v.num("start",project_today()),-25567,84005); t.duration=std::clamp((int)v.num("duration",1),1,36500); t.planned_start=std::clamp((int)v.num("planned_start",t.start),-25568,84005);
			t.deadline=(int)v.num("deadline",-1); t.actual_start=(int)v.num("actual_start",-1); t.actual_end=(int)v.num("actual_end",-1);
			t.baseline_start=(int)v.num("baseline_start",-1); t.baseline_duration=std::clamp((int)v.num("baseline_duration"),0,36500);
			t.group=v.flag("group"); t.milestone=v.flag("milestone"); t.blocked=v.flag("blocked"); t.archived=v.flag("archived");
			t.baseline_finish=(int)v.num("baseline_finish",t.baseline_start<0?-1:t.baseline_start+t.baseline_duration);
			t.actual_hours=std::clamp(v.num("actual_hours"),0.0,1000000.0);
			for(const auto& item:v.get("predecessors").items) {
				if(item.type==json::Value::Number) t.predecessors.push_back({(int)item.number}); // Original finish-to-start format.
				else if(item.type==json::Value::Object) t.predecessors.push_back({(int)item.num("id"),(DependencyKind)std::clamp((int)item.num("kind"),0,3),std::clamp((int)item.num("lag"),-36500,36500)});
			}
			for(const auto& item:v.get("allocations").items) if(item.type==json::Value::Object) t.allocations.push_back({(int)item.num("resource"),std::clamp(item.num("hours",8),0.0,24.0)});
			return t;
		}
	};
	struct Project
	{
		int id=1,next_id=1,selected=0;
		std::string title,channel_prefix;
		std::array<std::string,4> statuses{};
		std::array<int,4> limits{};
		bool automatic=true,actual_dates=true;
		std::vector<ProjectTask> tasks;
		std::array<bool,7> workdays={true,true,true,true,true,false,false}; // Monday to Sunday.
		std::vector<int> holidays;
		std::vector<ProjectResource> resources;
		int next_resource=1;
		const ProjectResource* resource(int id) const { for(const auto& r:resources) if(r.id==id) return &r; return nullptr; }
		bool working(int day,const ProjectTask* task=nullptr) const
		{
			const unsigned weekday=std::chrono::weekday{std::chrono::sys_days{std::chrono::days{day}}}.iso_encoding()-1;
			if(!workdays[weekday] || std::find(holidays.begin(),holidays.end(),day)!=holidays.end()) return false;
			if(task) for(const auto& a:task->allocations) if(a.hours>0) if(const auto* r=resource(a.resource);r && std::find(r->days_off.begin(),r->days_off.end(),day)!=r->days_off.end()) return false;
			return true;
		}
		int next_work(int day,const ProjectTask& t) const { while(!working(day,&t)) ++day; return day; }
		int previous_work(int day,const ProjectTask& t) const { while(!working(day,&t)) --day; return day; }
		int finish_at(const ProjectTask& t,int start) const
		{
			if(t.milestone) return start;
			int day=start; for(int left=t.duration;left>0;++day) if(working(day,&t)) --left;
			return day;
		}
		int finish(const ProjectTask& t) const { return finish_at(t,t.start); }
		int latest_start_for_finish(const ProjectTask& t,int end) const
		{
			if(t.milestone) return previous_work(end,t);
			int day=end; for(int left=t.duration;left>0;) { --day; if(working(day,&t)) --left; } return day;
		}
		int earliest_start_for_finish(const ProjectTask& t,int end) const
		{
			if(t.milestone) return next_work(end,t);
			int day=latest_start_for_finish(t,end);
			if(finish_at(t,day)<end) day=next_work(day+1,t);
			return day;
		}
		int working_duration(const ProjectTask& t,int start,int finish) const
		{
			int count=0; for(int day=start;day<finish;++day) if(working(day,&t)) ++count; return std::max(1,count);
		}
		int required_start(const ProjectTask& t,const ProjectTask& prev,const ProjectDependency& d) const
		{
			const bool from_finish=d.kind==DependencyKind::FinishStart || d.kind==DependencyKind::FinishFinish;
			const bool to_finish=d.kind==DependencyKind::FinishFinish || d.kind==DependencyKind::StartFinish;
			const int bound=(from_finish?finish(prev):prev.start)+d.lag;
			return to_finish?earliest_start_for_finish(t,bound):next_work(bound,t);
		}
		bool conflict(const ProjectTask& t) const { for(const auto& d:t.predecessors) if(const auto* prev=task(d.predecessor);prev && t.start<required_start(t,*prev,d)) return true; return false; }
		ProjectTask* task(int id) { for(auto& t:tasks) if(t.id==id) return &t; return nullptr; }
		const ProjectTask* task(int id) const { for(const auto& t:tasks) if(t.id==id) return &t; return nullptr; }
		bool inside(const ProjectTask& t,int group) const
		{
			if(!group) return true;
			int parent=t.parent;
			for(size_t i=0;parent && i<tasks.size();++i) { if(parent==group) return true; const auto* p=task(parent); if(!p) break; parent=p->parent; }
			return false;
		}
		bool parent_allowed(const ProjectTask& t,int parent) const
		{
			if(!parent) return true;
			const auto* p=task(parent); return p && p->group && p->id!=t.id && !inside(*p,t.id);
		}
		ProjectTask& add(std::string name,int parent=0,bool group=false)
		{
			ProjectTask t; t.id=next_id++; t.title=std::move(name); t.parent=parent; t.group=group; t.start=t.planned_start=project_today(); tasks.push_back(std::move(t)); selected=tasks.back().id; return tasks.back();
		}
		void set_status(ProjectTask& t,int state)
		{
			t.status=std::clamp(state,0,3);
			if(t.status==3) t.progress=100;
			else if(t.progress==100) t.progress=t.status==0?0:99;
			if(t.status==0) t.progress=0;
			if(actual_dates) {
				if(t.status>0 && t.actual_start<0) t.actual_start=project_today();
				if(t.status==3) { if(t.actual_end<0) t.actual_end=project_today(); } else t.actual_end=-1;
				if(t.status==0) t.actual_start=-1;
			}
		}
		// Validate the relation graph and produce a stable topological order.
		std::vector<int> order() const
		{
			std::map<int,int> degree;
			std::map<int,std::vector<int>> successors;
			for(const auto& t:tasks) if(!t.group) degree[t.id]=0;
			for(const auto& t:tasks) if(!t.group) for(const auto& d:t.predecessors) {
				if(!degree.count(d.predecessor) || d.predecessor==t.id) return {};
				++degree[t.id]; successors[d.predecessor].push_back(t.id);
			}
			std::vector<int> queue; for(const auto& [id,n]:degree) if(!n) queue.push_back(id);
			for(size_t i=0;i<queue.size();++i) for(int next:successors[queue[i]]) if(!--degree[next]) queue.push_back(next);
			if(queue.size()!=degree.size()) return {};
			return queue;
		}
		bool schedule(bool apply)
		{
			if(!std::any_of(workdays.begin(),workdays.end(),[](bool day){return day;})) return false;
			const auto queue=order();
			if(queue.empty() && std::any_of(tasks.begin(),tasks.end(),[](const auto& t){return !t.group;})) return false;
			if(apply) for(int id:queue) {
				auto* t=task(id);
				if(t->planned_start==-25568) t->planned_start=t->start;
				t->start=next_work(t->planned_start,*t);
				for(const auto& d:t->predecessors) t->start=std::max(t->start,required_start(*t,*task(d.predecessor),d));
			}
			return true;
		}
		bool add_dependency(int before,int after,DependencyKind kind=DependencyKind::FinishStart,int lag=0)
		{
			auto* t=task(after); const auto* p=task(before);
			if(!t || !p || t->group || p->group || before==after) return false;
			if(std::any_of(t->predecessors.begin(),t->predecessors.end(),[&](const auto& d){return d.predecessor==before;})) return true;
			t->predecessors.push_back({before,kind,lag}); if(!schedule(automatic)) { t->predecessors.pop_back(); return false; } return true;
		}
		bool waiting(const ProjectTask& t) const
		{
			for(const auto& d:t.predecessors) if(const auto* p=task(d.predecessor);p) {
				if(d.kind==DependencyKind::FinishStart && p->status!=3) return true;
				if(d.kind==DependencyKind::StartStart && p->status==0) return true;
			}
			return false;
		}
		// Latest dates are propagated backwards from the project finish and contractual deadlines.
		std::map<int,int> slack() const
		{
			const auto queue=order(); std::map<int,int> latest, result; if(queue.empty()) return result;
			int end=finish(*task(queue.front())); for(int id:queue) end=std::max(end,finish(*task(id)));
			for(auto it=queue.rbegin();it!=queue.rend();++it) {
				const auto& t=*task(*it); const int deadline=t.deadline>=0?std::min(end,t.deadline+(t.milestone?0:1)):end;
				int start=latest_start_for_finish(t,deadline);
				if(latest.count(t.id)) start=std::min(start,latest[t.id]); latest[t.id]=start; result[t.id]=start-t.start;
				const int end_at=finish_at(t,start);
				for(const auto& d:t.predecessors) {
					const auto& prev=*task(d.predecessor);
					const bool to_finish=d.kind==DependencyKind::FinishFinish || d.kind==DependencyKind::StartFinish;
					const bool from_finish=d.kind==DependencyKind::FinishStart || d.kind==DependencyKind::FinishFinish;
					const int bound=(to_finish?end_at:start)-d.lag;
					const int limit=from_finish?latest_start_for_finish(prev,bound):previous_work(bound,prev);
					if(latest.count(prev.id)) latest[prev.id]=std::min(latest[prev.id],limit); else latest[prev.id]=limit;
				}
			}
			return result;
		}
		struct ResourceLoad { double total=0,peak=0; int overload_days=0; };
		ResourceLoad load(int resource_id) const
		{
			ResourceLoad result; const auto* r=resource(resource_id); if(!r) return result;
			std::map<int,double> daily;
			for(const auto& t:tasks) if(!t.group && !t.archived && !t.milestone) for(const auto& a:t.allocations) if(a.resource==resource_id && a.hours>0) {
				const int end=finish(t); for(int day=t.start;day<end;++day) if(working(day,&t)) daily[day]+=a.hours;
			}
			for(const auto& [day,hours]:daily) { result.total+=hours; result.peak=std::max(result.peak,hours); result.overload_days+=hours>r->capacity+1e-6; }
			return result;
		}

		void remove(int id)
		{
			const auto* t=task(id); if(!t) return; const int parent=t->parent;
			for(auto& x:tasks) { if(x.parent==id) x.parent=parent; std::erase_if(x.predecessors,[&](const auto& d){return d.predecessor==id;}); }
			std::erase_if(tasks,[&](const auto& x){return x.id==id;}); if(selected==id) selected=0;
		}
		struct Summary { int count=0,remaining=0,late=0,milestones=0,work=0,first=0,last=0; double progress=0; };
		Summary summary(int group=0) const
		{
			Summary s; double weighted=0,weights=0;
			for(const auto& t:tasks) if(!t.group && !t.archived && inside(t,group)) {
				if(!s.count) s.first=t.start,s.last=finish(t); else s.first=std::min(s.first,t.start),s.last=std::max(s.last,finish(t));
				++s.count; s.remaining+=t.status!=3; s.late+=t.status!=3 && (t.deadline>=0?t.deadline+1:finish(t))<=project_today(); s.milestones+=t.milestone && t.status==3;
				const int weight=t.milestone?1:std::max(1,t.duration); s.work+=t.milestone?0:t.duration; weights+=weight; weighted+=double(weight)*t.progress;
			}
			s.progress=weights?weighted/weights:0; return s;
		}
		json::Value to_json() const
		{
			json::Value list=json::Value::array(),states=json::Value::array(),wip=json::Value::array(),days=json::Value::array(),off=json::Value::array(),people=json::Value::array();
			for(bool day:workdays) days.add(json::Value::of(day)); for(int day:holidays) off.add(json::Value::of(day));
			for(const auto& r:resources) { json::Value leave=json::Value::array(); for(int day:r.days_off) leave.add(json::Value::of(day)); people.add(json::Value::object().set("id",r.id).set("name",r.name).set("capacity",r.capacity).set("days_off",leave)); }
			for(const auto& t:tasks) list.add(t.to_json()); for(const auto& x:statuses) states.add(json::Value::of(x)); for(int x:limits) wip.add(json::Value::of(x));
			return json::Value::object().set("id",id).set("next_id",next_id).set("title",title).set("channel_prefix",channel_prefix).set("automatic",automatic).set("actual_dates",actual_dates).set("statuses",states).set("limits",wip).set("tasks",list).set("workdays",days).set("holidays",off).set("resources",people).set("next_resource",next_resource);
		}
		static Project read(const json::Value& v)
		{
			Project p; p.id=(int)v.num("id",1); p.next_id=std::clamp((int)v.num("next_id",1),1,1000000000); p.title=v.str("title"); p.channel_prefix=v.str("channel_prefix"); p.automatic=v.flag("automatic",true); p.actual_dates=v.flag("actual_dates",true);
			const auto& days=v.get("workdays").items;
			if(days.size()==7) { for(int i=0;i<7;++i) p.workdays[i]=days[i].boolean; if(!std::any_of(p.workdays.begin(),p.workdays.end(),[](bool day){return day;})) p.workdays[0]=true; }
			else p.workdays.fill(true); // Preserve schedules made before working calendars existed.
			for(const auto& day:v.get("holidays").items) if(day.type==json::Value::Number) p.holidays.push_back((int)day.number);
			p.next_resource=std::max(1,(int)v.num("next_resource",1));
			for(const auto& x:v.get("resources").items) { ProjectResource resource; resource.id=(int)x.num("id"); if(resource.id<=0 || p.resource(resource.id)) continue; resource.name=x.str("name"); resource.capacity=std::clamp(x.num("capacity",8),0.5,24.0); for(const auto& day:x.get("days_off").items) if(day.type==json::Value::Number) resource.days_off.push_back((int)day.number); p.next_resource=std::max(p.next_resource,resource.id+1); p.resources.push_back(std::move(resource)); }
			for(int i=0;i<4;++i) { const auto& s=v.get("statuses").items; if(i<(int)s.size()) p.statuses[i]=s[i].string; const auto& l=v.get("limits").items; if(i<(int)l.size()) p.limits[i]=std::clamp((int)l[i].number,0,10000); }
			for(const auto& x:v.get("tasks").items) { auto t=ProjectTask::read(x); if(t.id<=0 || t.id>=1000000000 || p.task(t.id)) continue; p.next_id=std::max(p.next_id,t.id+1); p.tasks.push_back(std::move(t)); }
			for(auto& t:p.tasks) if(!p.parent_allowed(t,t.parent)) t.parent=0;
			std::vector<std::pair<ProjectDependency,int>> links; for(auto& t:p.tasks) { for(const auto& d:t.predecessors) links.emplace_back(d,t.id); t.predecessors.clear(); }
			const bool automatic=p.automatic; p.automatic=false; for(const auto& [d,after]:links) p.add_dependency(d.predecessor,after,d.kind,d.lag); p.automatic=automatic;
			for(auto& t:p.tasks) { std::set<int> seen; std::erase_if(t.allocations,[&](const auto& a){return !p.resource(a.resource) || !seen.insert(a.resource).second;}); }
			return p;
		}
	};
}
