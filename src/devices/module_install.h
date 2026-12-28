// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Modules installed apart from Evisto, in the data folder of the user: a signed zip with module.json, the program of the
// module and its example. The list of the modules is modules.txt of the repository evisto-modules, one line each:
//     name version protocol system path
// the path of the package (its signature beside it, ".sig") being relative to the repository. Both are read only when the
// user asks for them.

#pragma once
#ifndef _MODULE_INSTALL_H
#define _MODULE_INSTALL_H

#include <string>
#include <vector>

namespace modules
{
	// The folder of the installed modules, one folder per module
	std::string folder();
	// The examples brought by the installed modules
	std::vector<std::string> examples();

	// Installs a package whose signature is in the file beside it (package + ".sig"); false with why
	bool install(const std::string& package, std::string& error);

	// The modules of the list which run on this system, after list(); empty before
	struct Entry { std::string name, version, path; };
	std::vector<Entry> catalog();

	// Reads the list on a thread of its own; download() then installs the module `name` of it
	void list();
	void download(const std::string& name);
	bool downloading();
	std::string download_error();
	// How many packages were installed since the start: what depends on the modules is read again when it changes
	int installed();
}

#endif
