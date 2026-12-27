// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Map.h"

#include "Flip/Flip.h"
#include "Video/Video.h"

namespace GemRB {
namespace Flip {

	// Where a tile of the fog begins on the picture of the map, and what that pixel
	// is in the game.
	struct Tile {
		int pixel;
		int game;
	};

	// All tiles along one side, and the end of the last one.
	static std::vector<Tile> Split(int length, int pictureLength, int gameLength, int (*tileAt)(int))
	{
		std::vector<Tile> tiles;
		int last = 0;
		for (int pixel = 0; pixel < length; ++pixel) {
			int game = int(pixel * double(gameLength) / pictureLength);
			int tile = tileAt(game);
			if (tiles.empty() || tile != last) tiles.push_back({ pixel, game });
			last = tile;
		}
		tiles.push_back({ length, 0 });
		return tiles;
	}

	void DrawMapFog(const Map& map, const Region& frame, const Size& size)
	{
		// The game asks about every single pixel, and draws them one by one. The fog
		// has far fewer tiles, and most have the same neighbor to the right.
		const Size area = map.GetSize();
		const auto columns = Split(frame.w, size.w, area.w, [](int x) { return FogPoint(Point(x, 0)).x; });
		const auto rows = Split(frame.h, size.h, area.h, [](int y) { return FogPoint(Point(0, y)).y; });

		for (size_t row = 0; row + 1 < rows.size(); ++row) {
			int height = rows[row + 1].pixel - rows[row].pixel;
			int start = -1;
			for (size_t column = 0; column < columns.size(); ++column) {
				bool dark = column + 1 < columns.size() && !map.IsExplored(Point(columns[column].game, rows[row].game));
				int pixel = columns[column].pixel;
				if (dark && start < 0) start = pixel;
				if (!dark && start >= 0) {
					VideoDriver->DrawRect(Region(frame.x + start, frame.y + rows[row].pixel, pixel - start, height), ColorBlack);
					start = -1;
				}
			}
		}
	}

}
}
