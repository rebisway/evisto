// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#ifndef REMOTE_TOOLS_H
#define REMOTE_TOOLS_H

// What an assistant can ask, as it is described to it. The window does them in ui/app_remote.cpp.
// Request: {"tool": NAME, "arguments": {...}}; answer: {"text": ..., "error": bool, "image": PNG in base64}.

#include <string>

namespace remote
{
	// JSON array of the tools, with the schema of their arguments
	const char* tools();
	// Read first by the assistant
	const char* instructions();
	// Page of the guide: format, scripts or live; empty when there is none of that name
	std::string guide(const std::string& topic);
}

#endif
