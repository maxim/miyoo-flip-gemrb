// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_FACES_H
#define FLIP_FACES_H

// Torment's own pictures of people. Baldur's Gate has one portrait for each
// character. Torment paints how someone feels into the portraits of the party,
// and nearly everyone else has a painting in the journal.

#include "Sprite2D.h"

namespace GemRB {

class Actor;

namespace Flip {

	// The upper part of someone's painting, or nullptr.
	Holder<Sprite2D> Painting(const Actor& actor, const Size& size);

	// The portrait of a party member as they are now: poisoned, hurt, afraid,
	// turned to stone. Returns nullptr if there's only the one.
	Holder<Sprite2D> MoodPortrait(const Actor& actor, int mood);
	int Mood(const Actor& actor);

}
}

#endif
