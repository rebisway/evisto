// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#ifndef REMOTE_MCP_H
#define REMOTE_MCP_H

// The programs an assistant or another program starts to drive the open window. They have no window themselves.

#include <string>
#include <vector>

namespace remote
{
	// evisto --mcp: server of the Model Context Protocol on the standard input and output, one JSON-RPC message per line.
	// Each tool is done by the open window, which is started when there is none.
	int serve_mcp();
	// evisto --set NAME=VALUE...: new values for the fields and the scripts of the open presentation. 0 when they are taken.
	int set_values(const std::vector<std::string>& pairs);
	// What an assistant needs in its settings to start the server
	std::string client_settings();
}

#endif
