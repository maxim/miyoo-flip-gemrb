// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// The mouse pointer, moved by the right stick. It hides while other controls
// do the work.

#ifndef FLIP_POINTER_H
#define FLIP_POINTER_H

#include "Flip/Layer.h"

namespace GemRB {
namespace Flip {
	namespace Pointer {

		bool Shown();
		void Show();
		void Hide();

		Point Position();
		void MoveTo(const Point& screenPos);
		// Speeds up the longer the stick stays pushed. Fine aim is slow and steady.
		void Move(const StickPosition& stick, float seconds, bool fine);

		void Click(EventButton button = GEM_MB_ACTION);
		// For dragging.
		void Press(EventButton button, bool down);

	}
}
}

#endif
