// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// Try to save the player's place on a normal spruceOS shutdown.
// Resume can fail, so this doesn't replace regular saves.

#ifndef FLIP_PLACE_H
#define FLIP_PLACE_H

#include "Flip/Flip.h"

namespace GemRB {
struct SelectOption;
struct DialogState;

namespace Flip {

	// Call every frame. The first call checks for a resume save.
	void WatchPower(tick_t now);

	bool PoweringOff();

	// True while loading and saving the player's place, as opposed to a normal
	// saved game.
	GEM_EXPORT bool Reopening();
	bool WritingPlace();

	// Tell us when the level-up window opens and closes.
	GEM_EXPORT void LevelUp(bool active);

	// A reply can depend on a die roll. Don't evaluate it twice.
	void RememberReplies(const std::vector<SelectOption>& options);
	bool RestoringDialogue();
	int RestoreReplies(const DialogState& state, std::vector<SelectOption>& options);

	// Writes or reads what a normal saved game leaves out: orders, conversations,
	// scenes and projectiles in flight.
	bool TransferContinuation(const std::string& path, bool reading);

	// Normally the first simulation tick does this. Without it a game that
	// comes back paused shows nobody.
	void PrepareDrawing();

}
}

#endif
