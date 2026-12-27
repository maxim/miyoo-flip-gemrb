// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// Reads the Miyoo Flip's built-in gamepad for the handheld layer.

#ifndef FLIP_PAD_H
#define FLIP_PAD_H

#include <SDL.h>

namespace FlipPad {

void Open();
// True if the event came from the pad.
bool Handle(const SDL_Event& event);

}

#endif
