// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace model
{
	class Presentation;
	class ConnectionWidget;
}

namespace ui
{
	class ConnectionLink;
	struct Preferences;

	// Live connections of the presentation, including their permission and last received values.
	class ConnectionManager
	{
	public:
		ConnectionManager();
		~ConnectionManager();
		void reset();
		bool allowed() const { return _allowed; }
		void set_allowed(bool allowed) { _allowed = allowed; }
		void update(const model::Presentation& presentation, const Preferences& prefs, ConnectionLink& channels);
		// -1 not allowed, 0 stopped, 1 connecting, 2 connected, 3 failed
		int status(const model::ConnectionWidget& connection) const;
		std::string error(const model::ConnectionWidget& connection) const;
		std::string last_topic(const model::ConnectionWidget& connection) const;
		std::string last_payload(const model::ConnectionWidget& connection) const;
		static std::string moving_input(int device);
		static std::vector<std::string> gamepad_inputs(int device);
		static std::vector<std::pair<std::string, double>> serial_values(const std::string& line);

	private:
		struct State;
		std::unique_ptr<State> _state;
		bool _allowed = false;
	};
}
