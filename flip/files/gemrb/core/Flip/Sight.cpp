// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Sight.h"

#include "Interface.h"
#include "Map.h"

namespace GemRB {
namespace Flip {

	bool Sight::Update(Map& map, const std::vector<Eyes>& now)
	{
		// What was seen during a cutscene stays visible until it ends.
		bool scene = core->InCutSceneMode();
		if (!scene && !disturbed && now == eyes) return !eyes.empty();

		if (!scene) map.VisibleBitmap.fill(0);
		bool explored = false;
		for (const Eyes& each : now) explored |= map.ExploreMapChunk(each.pos, each.range, 1, false);
		eyes = now;
		disturbed = scene; // set by exploring too
		return explored;
	}

}
}
