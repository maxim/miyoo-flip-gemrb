// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Glide.h"

#include "Interface.h"

#include "Flip/Clock.h"

namespace GemRB {
namespace Flip {

	void Glide::Step(const Point& from, const Point& to, double fractionX, double fractionY)
	{
		// The last step may not have been drawn to its end.
		start = At(from);
		end = { to.x + fractionX, to.y + fractionY };
		goal = to;
		began = frameTime;
	}

	Glide::Place Glide::At(const Point& pos) const
	{
		// Somebody who was moved without walking, like through a door, is just there.
		if (pos != goal) return { double(pos.x), double(pos.y) };

		double done = double(frameTime - began) / TickLength(core->Time.ticksPerSec);
		if (done >= 1) return end;
		return { start.x + (end.x - start.x) * done, start.y + (end.y - start.y) * done };
	}

}
}
