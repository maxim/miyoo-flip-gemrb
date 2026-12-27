// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_STENCILS_H
#define FLIP_STENCILS_H

#include "Polygon.h"

#include "Video/Video.h"

#include <unordered_map>

namespace GemRB {

class Map;

namespace Flip {

	// The shapes of walls, to hide whatever is behind them. The game draws them
	// all again whenever the view moves by a pixel, plus a new picture for everybody
	// who's in front of one wall and behind another. We draw a bit more than what's
	// in view, and keep it until that isn't enough.
	class Stencils {
	public:
		// All walls in view.
		const VideoBufferPtr& Screen(const Map& map, const Region& view);
		// Just these walls, for something that's in this place.
		const VideoBufferPtr& Behind(const Map& map, const WallPolygonGroup& walls, const void* object, const Region& place, const Point& view);
		// A door opened or closed.
		void Reset();

	private:
		struct Stencil {
			VideoBufferPtr buffer;
			Region area; // on the map
			WallPolygonGroup walls;
			bool used = true;

			void Draw(const Map& map);
		};

		Stencil screen;
		std::unordered_map<const void*, Stencil> objects;
	};

}
}

#endif
