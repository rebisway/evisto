// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The public key which signs the module packages (BCRYPT_ECCPUBLIC_BLOB of ECDSA P-256, in hexadecimal), written by
// tools/module.ps1 -NewKey. Empty: no package is accepted.

#pragma once

inline constexpr const char* module_public_key = "45435331200000005367572aa8f349f3c0431a0789f3d4624e487f38ed122a2eb4c798bef66bda92adf1ee350814df6b0c31e909de309ceaaf95c222a16df36498257c1fa31e09e6";
