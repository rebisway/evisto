// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Link of the channels with the dictionaries of the running scripts

#include "app/runtime/channel_manager.h"
#include "script/pyscript.h"
#include "model/widgets/connection.h"

namespace ui
{
	namespace
	{
		class PythonBridge : public ScriptBridge
		{
			bool values(std::string& data, std::string& shared) override { return pyscript::values(data, shared); }
			bool changes(std::string& data, std::string& shared, bool& whole) override { return pyscript::changes(data, shared, whole); }
			void resync() override { pyscript::resync(); }
			bool set_values(const std::string& json, bool saved) override { return pyscript::set_values(json, saved); }
			void set_shared(const std::string& json) override { pyscript::set_shared(json); }
			void registered_channels(const void* owner, const std::string& code, std::vector<std::string>& names) override
			{
				const auto& channels = pyscript::registered_channels(owner, code);
				names.insert(names.end(), channels.inputs.begin(), channels.inputs.end());
				names.insert(names.end(), channels.outputs.begin(), channels.outputs.end());
			}
		};
		PythonBridge python_bridge;
	}

	ChannelManager::ChannelManager() : ChannelStore(python_bridge) {}

	bool ChannelManager::active(const model::ConnectionWidget& c) { return ChannelStore::active(static_cast<const model::Widget&>(c)); }
}
