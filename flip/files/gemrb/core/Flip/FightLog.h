// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// The last few things that happened in a fight, above the prompts on the left.
// Everything else the game wrote is in the quick panels, under Messages.

#ifndef FLIP_FIGHTLOG_H
#define FLIP_FIGHTLOG_H

#include "exports.h"

#include "Region.h"

#include "Strings/String.h"

namespace GemRB {
namespace Flip {
	namespace FightLog {

		// Like "Ogre" and "Critical Hit".
		void Add(const String& name, const String& deed);

		// Time stands still for it while paused, so there's time to read.
		void Draw(int bottom, bool paused);

		// Where it is right now. Empty if it isn't.
		const Region& Area();

		// The fight log as text, one event per line.
		GEM_EXPORT String Text();

	}
}
}

#endif
