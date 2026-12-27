// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_REST_H
#define FLIP_REST_H

#include "globals.h"

#include "Region.h"

#include <deque>

namespace GemRB {

class View;
class Window;

namespace Flip {

	// While the game is paused or a big window is open, the picture stays the same
	// until somebody presses a button. So after a second we only draw it a few times
	// per second, and still look at the buttons as often as ever.

	// Something on the screen moves or fades, or a button was pressed.
	void Stir();
	// The same, for a part of a window that says so itself.
	void Animates(const View& view);

	// Something was drawn in one of the pulsing colors, which change 8 times a second.
	void Pulse();

	// While this exists, nothing counts if it's out of view.
	class Unseen {
	public:
		explicit Unseen(bool outOfView);
		Unseen(const Unseen&) = delete;
		~Unseen();

	private:
		bool outOfView;
		bool stirredBefore;
		bool pulsingBefore;
	};

	// Whether this frame can go without a picture.
	bool Resting(tick_t now);

	// Whether a big window, like the inventory, and the columns of buttons at its
	// sides cover the whole screen.
	bool HidesWorld(const std::deque<Window*>& windows, const Size& screen);

}
}

#endif
