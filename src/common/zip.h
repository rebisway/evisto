// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Zip archives: a folder packed into one file, and back. Plain zip, without encryption nor zip64 (4 GB at most).

#pragma once
#ifndef _ZIP_H
#define _ZIP_H

#include <string>

namespace zip
{
	// Writes every file of a folder, subfolders included, into `archive`. The archive is replaced only once the new one is
	// complete: on failure the former one is left as it was and `error` says why.
	bool pack(const std::string& folder, const std::string& archive, std::string& error);

	// Extracts an archive into a folder, created if missing. `root_file` must be in the archive: at its root, or in a folder
	// which then becomes the root (a folder compressed by hand). No name may lead outside `folder`.
	bool unpack(const std::string& archive, const std::string& folder, const std::string& root_file, std::string& error);

	// Extracts the file `name` of an archive, at its root or in the shallowest folder, to the file `target`
	bool extract_file(const std::string& archive, const std::string& name, const std::string& target, std::string& error);
}

#endif
