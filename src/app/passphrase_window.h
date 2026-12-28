// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Asks the passphrase of a presentation which holds sealed connection data, once at its opening

#pragma once

namespace model { class Presentation; }

namespace ui
{
	void passphrase_window(model::Presentation& presentation);
}
