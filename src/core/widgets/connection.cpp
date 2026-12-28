// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/connection.h"
#include "core/widgets/devices.h"
#include "common/json.h"

namespace core
{
	namespace
	{
		// The core only links rows to channels; the protocol belongs to the application
		struct Connection : Widget
		{
			struct Row { int index; std::string channel; };
			Devices* devices = nullptr;
			Place place;
			std::vector<Row> received, sent;
			bool continuous() const override { return true; }
			static std::vector<std::string> names(const std::vector<Row>& rows)
			{
				std::vector<std::string> result;
				for (const Row& row : rows)
					result.push_back(row.channel);
				return result;
			}
			std::vector<std::string> inputs() const override { return names(sent); }
			std::vector<std::string> outputs() const override { return names(received); }

			void update(Context& context, std::any&, double) const override
			{
				std::vector<Exchange> values;
				for (const Row& row : sent)
					if (const Value value = context.read(row.channel); !std::holds_alternative<std::monostate>(value))
						values.push_back({ row.index, value, row.channel });
				for (const Exchange& in : devices->exchange(place, values))
					for (const Row& row : received)
						if (row.index == in.row)
							context.write({ row.channel, in.value });
			}
			void idle(Context&, std::any&) const override { devices->close(place); }
		};
	}

	std::unique_ptr<Widget> create_connection(const json::Value& w, const Source& source)
	{
		if (!source.devices)
			return std::make_unique<Widget>();
		auto connection = std::make_unique<Connection>();
		connection->devices = source.devices;
		connection->place = source.place;
		// a statement of a database names other channels as {name}: they are sent along
		const bool database = w.str("protocol") == "database";
		int index = 0;
		for (const json::Value& row : w.get("rows").items)
		{
			if (database && row.str("direction") == "send")
			{
				const std::string sql = row.str("topic");
				for (size_t at = sql.find('{'); at != std::string::npos; at = sql.find('{', at + 1))
				{
					const size_t end = sql.find('}', at);
					if (end == std::string::npos)
						break;
					if (const std::string name = sql.substr(at + 1, end - at - 1); !name.empty() && name != "value" && name != "on")
						connection->sent.push_back({ -1, name });
				}
			}
			if (const std::string channel = row.str("channel"); !channel.empty())
				(row.str("direction") == "send" ? connection->sent : connection->received).push_back({ index, channel });
			++index;
		}
		return connection;
	}
}
