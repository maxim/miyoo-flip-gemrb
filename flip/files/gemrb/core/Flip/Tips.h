// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// What to press, the first time it's useful. Each tip shows once, ever.

#ifndef FLIP_TIPS_H
#define FLIP_TIPS_H

namespace GemRB {
namespace Flip {

	// The config remembers them by number, so new ones go last.
	enum class Tip {
		Guide,
		Fight,
		Orders,
		Hurry,
		Everyone,
		Names,
		LevelUp
	};

	// Cheap enough for every frame. Does nothing while another tip is showing.
	void ShowTip(Tip tip);

}
}

#endif
