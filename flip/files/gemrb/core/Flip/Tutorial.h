// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_TUTORIAL_H
#define FLIP_TUTORIAL_H

#include "Strings/String.h"

namespace GemRB {
namespace Flip {

	// Adapt mouse and keyboard instructions to the handheld buttons.
	// Leave text outside the matching phrases unchanged.
	String Tutorial(String text);

}
}

#endif
