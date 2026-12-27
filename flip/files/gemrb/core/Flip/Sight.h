// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_SIGHT_H
#define FLIP_SIGHT_H

#include "Region.h"

#include <vector>

namespace GemRB {

class Map;

namespace Flip {

	// What the party sees of an area. The game works it out 15 times a second,
	// but it only changes when somebody moves or a door does.
	class Sight {
	public:
		struct Eyes {
			SearchmapPoint pos;
			int range;

			bool operator==(const Eyes& other) const { return pos == other.pos && range == other.range; }
		};

		// Returns whether anybody sees anything.
		bool Update(Map& map, const std::vector<Eyes>& now);
		// Something else changed what's visible, or what's in the way.
		void Disturb() { disturbed = true; }

	private:
		std::vector<Eyes> eyes;
		bool disturbed = true;
	};

}
}

#endif
