// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace model
{
	class ConnectionWidget;
}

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
		// The messages of a connection since it runs
		struct Frame
		{
			double time = 0.0;						// seconds since the application started
			bool sent = false;
			std::string text;
		};
		struct Traffic
		{
			uint64_t received = 0, sent = 0;
			double last_received = 0.0, interval = 0.0;		// seconds; interval: mean between two messages received
			std::deque<Frame> frames;				// the last ones
		};
		// Keeps the values received from now on; recorded() gives them as a replay file, then forgets them
		void record(const model::ConnectionWidget& connection);
		bool recording(const model::ConnectionWidget& connection) const;
		std::string recorded(const model::ConnectionWidget& connection);
		const Traffic* traffic(const model::ConnectionWidget& connection) const;		// null before it runs
		bool allowed() const { return _allowed; }
		void set_allowed(bool allowed) { _allowed = allowed; }
		void update(const model::Presentation& presentation, const Preferences& prefs, ConnectionLink& channels);
		// -1 not allowed, 0 stopped, 1 connecting, 2 connected, 3 failed
		int status(const model::ConnectionWidget& connection) const;
		std::string error(const model::ConnectionWidget& connection) const;
		// The tables of a connected database, with their columns
		std::vector<std::pair<std::string, std::vector<std::string>>> schema(const model::ConnectionWidget& connection) const;
		// Whether nothing has come from the device for the time of its watch
		bool silent(const model::ConnectionWidget& connection) const;
		std::string last_topic(const model::ConnectionWidget& connection) const;
		std::string last_payload(const model::ConnectionWidget& connection) const;
		static std::string moving_input(int device);
		static std::vector<std::string> gamepad_inputs(int device);
		// Reads a named or raw input. Call from the main thread.
		static bool gamepad_input(int device, const std::string& name, double& value);
		static std::vector<std::pair<std::string, double>> serial_values(const std::string& line);

	private:
		struct State;
		std::unique_ptr<State> _state;
		bool _allowed = false;
	};
}
