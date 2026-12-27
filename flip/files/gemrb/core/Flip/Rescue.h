// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// An error in a window's script leaves it half done: it can be impossible to
// close, or leave the game paused underneath. The player gets out anyway.

#ifndef FLIP_RESCUE_H
#define FLIP_RESCUE_H

#include "exports.h"

#include "Strings/String.h"

namespace GemRB {

class SaveGame;

namespace Flip {
	namespace Rescue {

		// How many errors there were, to tell whether something just caused one.
		int Failures();
		// Every frame. In the world, it puts back what a failed window left behind.
		void Tick(bool inWorld);
		// A message that's seen over a window, too.
		GEM_EXPORT void Tell(const String& text);
		bool Telling();

		// Whether files of a saved game are missing or cut short, by a dead battery
		// for example. Loading it would crash, or lose the current game for nothing.
		GEM_EXPORT bool Damaged(const SaveGame& save);

	}
}
}

#endif
