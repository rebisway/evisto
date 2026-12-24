// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/vote_server.h"
#include "common/json.h"
#include <algorithm>
#include <chrono>
#include <cstring>

#ifdef _WIN32
#	define WIN32_LEAN_AND_MEAN
#	include <winsock2.h>
#	include <ws2tcpip.h>
#	pragma comment(lib, "ws2_32.lib")
using socklen = int;
static void close_socket(intptr_t s) { closesocket((SOCKET)s); }
#else
#	include <arpa/inet.h>
#	include <netinet/in.h>
#	include <sys/select.h>
#	include <sys/socket.h>
#	include <sys/time.h>
#	include <unistd.h>
using socklen = socklen_t;
static void close_socket(intptr_t s) { close((int)s); }
#endif

namespace net
{
	static constexpr size_t max_request = 8192;		// a vote is a few dozen bytes: anything larger is refused

	// The page of the phones: it asks the state every two seconds and sends the answer chosen. The texts come from the
	// server and are set with textContent, never as markup.
	static const char* const page = R"(<!DOCTYPE html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Evisto</title>
<style>
body{margin:0;font-family:system-ui,sans-serif;background:#1F2430;color:#EBEBF0;display:flex;min-height:100vh;align-items:center;justify-content:center}
main{width:100%;max-width:560px;padding:24px;box-sizing:border-box}
h1{font-size:1.5em;line-height:1.3;margin:0 0 24px}
button{display:block;width:100%;margin:0 0 12px;padding:18px;font-size:1.15em;border:2px solid #5AA0FF;border-radius:14px;background:#5AA0FF22;color:#fff;text-align:left}
button:active{background:#5AA0FF66}
p{font-size:1.2em;color:#AAB0BC}
</style></head>
<body><main><h1 id="q"></h1><div id="o"></div><p id="m"></p></main>
<script>
let voter=localStorage.getItem("evisto_voter");
if(!voter){voter=Math.random().toString(36).slice(2)+Date.now().toString(36);localStorage.setItem("evisto_voter",voter);}
let shown="";
function show(s){
  const done=s.id&&localStorage.getItem("evisto_voted_"+s.id);
  const key=s.id+"|"+(done?1:0)+"|"+s.question+"|"+s.options.join("|");
  if(key===shown)return;
  shown=key;
  document.getElementById("q").textContent=s.id?s.question:"";
  const o=document.getElementById("o");o.textContent="";
  const m=document.getElementById("m");
  if(!s.id){m.textContent=s.texts.waiting;return;}
  if(done){m.textContent=s.texts.thanks;return;}
  m.textContent="";
  s.options.forEach((t,i)=>{const b=document.createElement("button");b.textContent=t;b.onclick=()=>vote(s,i);o.appendChild(b);});
}
function vote(s,i){
  fetch("vote",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({id:s.id,choice:i,voter:voter})})
  .then(r=>{if(r.ok){localStorage.setItem("evisto_voted_"+s.id,"1");}return r.json();}).then(show).catch(()=>{});
}
function poll(){fetch("state").then(r=>r.json()).then(show).catch(()=>{}).finally(()=>setTimeout(poll,2000));}
poll();
</script></body></html>
)";

	// The address of this computer on the local network: the one a packet to the outside would leave from. A UDP socket
	// connected to a documentation address only chooses the route; nothing is sent.
	static std::string local_address()
	{
		const intptr_t s = (intptr_t)socket(AF_INET, SOCK_DGRAM, 0);
		if (s < 0)
			return {};
		sockaddr_in to{};
		to.sin_family = AF_INET;
		to.sin_port = htons(9);
		inet_pton(AF_INET, "192.0.2.1", &to.sin_addr);
		std::string found;
		if (connect((decltype(socket(0, 0, 0)))s, (const sockaddr*)&to, sizeof(to)) == 0)
		{
			sockaddr_in me{};
			socklen size = sizeof(me);
			char text[INET_ADDRSTRLEN] = {};
			if (getsockname((decltype(socket(0, 0, 0)))s, (sockaddr*)&me, &size) == 0 && inet_ntop(AF_INET, &me.sin_addr, text, sizeof(text)))
				found = text;
		}
		close_socket(s);
		return found == "0.0.0.0" ? std::string() : found;
	}

	bool VoteServer::start(int port, std::string& error)
	{
		if (_running)
			return true;
#ifdef _WIN32
		WSADATA data;
		if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
		{
			error = "network unavailable";
			return false;
		}
#endif
		const auto s = socket(AF_INET, SOCK_STREAM, 0);
		if ((intptr_t)s < 0)
		{
			error = "no socket";
			return false;
		}
#ifndef _WIN32
		int yes = 1;										// a port left by a previous run is free again at once
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));
#endif
		// on Windows, SO_REUSEADDR would let two programs share the port: a taken port must fail and be skipped
		constexpr int tries = 20;
		int chosen = 0;
		for (int p = port; p < port + tries && p <= 65535 && !chosen; p++)
		{
			sockaddr_in at{};
			at.sin_family = AF_INET;
			at.sin_port = htons((unsigned short)p);
			at.sin_addr.s_addr = htonl(INADDR_ANY);
			if (bind(s, (const sockaddr*)&at, sizeof(at)) == 0)
				chosen = p;
		}
		if (!chosen || listen(s, 32) != 0)
		{
			close_socket((intptr_t)s);
			error = "ports " + std::to_string(port) + "-" + std::to_string(port + tries - 1) + " are taken";
			return false;
		}
		_port = chosen;
		_socket = (intptr_t)s;
		const std::string ip = local_address();
		_address = "http://" + (ip.empty() ? std::string("localhost") : ip) + ":" + std::to_string(chosen) + "/";
		_running = true;
		_thread = std::thread([this] { serve(); });
		return true;
	}

	void VoteServer::stop()
	{
		if (!_running)
			return;
		_running = false;
		if (_thread.joinable())
			_thread.join();
		close_socket(_socket);
		_socket = -1;
#ifdef _WIN32
		WSACleanup();
#endif
	}

	void VoteServer::set_poll(const std::string& id, const std::string& question, const std::vector<std::string>& options)
	{
		std::lock_guard<std::mutex> hold(_lock);
		_id = id, _question = question, _options = options;
	}

	void VoteServer::reset_poll(const std::string& id)
	{
		std::lock_guard<std::mutex> hold(_lock);
		for (auto it = _voters.begin(); it != _voters.end();)
			it = it->first == id ? _voters.erase(it) : std::next(it);
	}

	void VoteServer::set_texts(const std::string& waiting, const std::string& thanks, const std::string& closed)
	{
		std::lock_guard<std::mutex> hold(_lock);
		_waiting = waiting, _thanks = thanks, _closed = closed;
	}

	std::vector<std::pair<std::string, int>> VoteServer::take_votes()
	{
		std::lock_guard<std::mutex> hold(_lock);
		std::vector<std::pair<std::string, int>> taken;
		taken.swap(_votes);
		return taken;
	}

	// Called with the lock held
	std::string VoteServer::state_json()
	{
		json::Value options = json::Value::array();
		for (const std::string& o : _options)
			options.add(json::Value::of(o));
		json::Value texts = json::Value::object().set("waiting", _waiting).set("thanks", _thanks).set("closed", _closed);
		return json::dump(json::Value::object().set("id", _id).set("question", _question).set("options", options).set("texts", texts), false);
	}

	// One connection after the other: each one is a short request, and a slow phone cannot hold the others for long
	void VoteServer::serve()
	{
		while (_running)
		{
			fd_set ready;
			FD_ZERO(&ready);
			FD_SET((decltype(socket(0, 0, 0)))_socket, &ready);
			timeval wait{ 0, 200000 };
			if (select((int)_socket + 1, &ready, nullptr, nullptr, &wait) <= 0)
				continue;
			const auto client = accept((decltype(socket(0, 0, 0)))_socket, nullptr, nullptr);
			if ((intptr_t)client < 0)
				continue;
#ifdef _WIN32
			DWORD timeout = 2000;
#else
			timeval timeout{ 2, 0 };
#endif
			setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
			setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));
			answer((intptr_t)client);
			close_socket((intptr_t)client);
		}
	}

	void VoteServer::answer(intptr_t client)
	{
		const auto s = (decltype(socket(0, 0, 0)))client;
		// the request: its head, then the body its length announces
		std::string request;
		char buffer[2048];
		size_t head_end = std::string::npos, length = 0;
		// a whole request within a few seconds: a phone that sends a byte now and then cannot hold the others back
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(4);
		while (request.size() < max_request)
		{
			if (std::chrono::steady_clock::now() > deadline)
				return;
			const int n = recv(s, buffer, sizeof(buffer), 0);
			if (n <= 0)
				return;
			request.append(buffer, (size_t)n);
			if (head_end == std::string::npos && (head_end = request.find("\r\n\r\n")) != std::string::npos)
			{
				std::string head = request.substr(0, head_end);
				std::transform(head.begin(), head.end(), head.begin(), [](unsigned char c) { return (char)std::tolower(c); });
				if (const size_t at = head.find("content-length:"); at != std::string::npos)
					length = std::min<size_t>(std::strtoul(head.c_str() + at + 15, nullptr, 10), max_request);
			}
			if (head_end != std::string::npos && request.size() >= head_end + 4 + length)
				break;
		}
		if (head_end == std::string::npos)
			return;
		const size_t space = request.find(' '), path_end = request.find(' ', space + 1);
		const std::string method = request.substr(0, space);
		std::string path = space == std::string::npos || path_end == std::string::npos ? "/" : request.substr(space + 1, path_end - space - 1);
		path = path.substr(0, path.find('?'));

		int status = 200;
		std::string type = "application/json", body;
		if (method == "GET" && path == "/")
			type = "text/html; charset=utf-8", body = page;
		else if (method == "GET" && path == "/state")
		{
			std::lock_guard<std::mutex> hold(_lock);
			body = state_json();
		}
		else if (method == "POST" && path == "/vote")
		{
			json::Value v;
			const bool read = json::parse(request.substr(head_end + 4, length), v);
			std::lock_guard<std::mutex> hold(_lock);
			const std::string id = read ? v.str("id") : std::string(), voter = read ? v.str("voter") : std::string();
			const int choice = read ? (int)v.num("choice", -1) : -1;
			// one answer per phone and per question, for the question being asked only
			if (id.empty() || id != _id || voter.empty() || voter.size() > 64 || choice < 0 || choice >= (int)_options.size())
				status = 400;
			else if (_voters.insert({ id, voter }).second)
				_votes.push_back({ id, choice });
			body = state_json();
		}
		else
			status = 404, type = "text/plain", body = "not found";

		const std::string reason = status == 200 ? "OK" : status == 400 ? "Bad Request" : "Not Found";
		const std::string reply = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\nContent-Type: " + type
			+ "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + body;
		for (size_t sent = 0; sent < reply.size();)
		{
#ifdef _WIN32
			const int n = send(s, reply.data() + sent, (int)(reply.size() - sent), 0);
#else
			const int n = (int)send(s, reply.data() + sent, reply.size() - sent, MSG_NOSIGNAL);	// a phone gone does not stop the program
#endif
			if (n <= 0)
				break;
			sent += (size_t)n;
		}
	}
}
