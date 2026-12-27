// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_GLIDE_H
#define FLIP_GLIDE_H

#include "globals.h"

#include "Region.h"

#include <cmath>

namespace GemRB {
namespace Flip {

	// The game moves people 15 times a second, but the camera moves in every
	// frame. If we drew people where they are, they'd shake: a hop forward, then
	// back as the camera catches up. So we draw them on their way from the last
	// step to this one.
	class Glide {
	public:
		struct Place {
			double x;
			double y;

			Point Pixel() const { return Point(int(std::floor(x)), int(std::floor(y))); }
		};

		// Steps aren't whole pixels, so there's a fraction on top of the new position.
		void Step(const Point& from, const Point& to, double fractionX, double fractionY);

		// Where to draw somebody who's at pos.
		Place At(const Point& pos) const;

	private:
		Place start {};
		Place end {};
		Point goal; // end without the fraction
		tick_t began = 0;
	};

}
}

#endif
