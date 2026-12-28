// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The public key which signs the module packages (BCRYPT_ECCPUBLIC_BLOB of ECDSA P-256, in hexadecimal), written by
// tools/module.ps1 -NewKey. Empty: no package is accepted.

#pragma once

inline constexpr const char* module_public_key = "";
