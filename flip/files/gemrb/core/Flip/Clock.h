// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_CLOCK_H
#define FLIP_CLOCK_H

#include "globals.h"

namespace GemRB {
namespace Flip {

	extern bool hurrying;
	extern tick_t frameTime; // when this frame began

	// Don't change ticksPerSec to hurry: scripts use it to turn durations into
	// numbers of game ticks.
	inline unsigned int TickLength(unsigned int ticksPerSec)
	{
		return (hurrying ? 500 : 1000) / ticksPerSec;
	}

	// How long after a tick the next one may come. The outer frame gate and the
	// simulation timer must agree.
	unsigned int TickInterval(unsigned int ticksPerSec);

}
}

#endif
