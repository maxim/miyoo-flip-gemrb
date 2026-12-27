// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Stencils.h"

#include "Map.h"

namespace GemRB {
namespace Flip {

	void Stencils::Stencil::Draw(const Map& map)
	{
		if (buffer && buffer->Size() == area.size) {
			buffer->Clear();
		} else {
			buffer = VideoDriver->CreateBuffer(Region(Point(), area.size), Video::BufferFormat::DISPLAY_ALPHA);
		}

		const Region clip = VideoDriver->GetScreenClip();
		const Region whole(Point(), area.size);
		VideoDriver->SetScreenClip(&whole, false);
		map.DrawStencil(buffer, area, walls);
		VideoDriver->SetScreenClip(&clip, false);
	}

	const VideoBufferPtr& Stencils::Screen(const Map& map, const Region& view)
	{
		constexpr int room = 96;
		Size size(view.w + 2 * room, view.h + 2 * room);
		if (!screen.buffer || screen.area.size != size || !screen.area.RectInside(view)) {
			screen.area = Region(view.origin - Point(room, room), size);
			screen.walls = map.WallsIntersectingRegion(screen.area, false).first;
			screen.Draw(map);

			// Forget about whoever has left since the last time.
			for (auto object = objects.begin(); object != objects.end();) {
				if (object->second.used) {
					object->second.used = false;
					++object;
				} else {
					object = objects.erase(object);
				}
			}
		}
		screen.buffer->SetOrigin(screen.area.origin - view.origin);
		return screen.buffer;
	}

	const VideoBufferPtr& Stencils::Behind(const Map& map, const WallPolygonGroup& walls, const void* object, const Region& place, const Point& view)
	{
		Stencil& stencil = objects[object];
		stencil.used = true;
		if (!stencil.buffer || stencil.walls != walls || !stencil.area.RectInside(place)) {
			// In steps, because the next picture of somebody can be a bit larger.
			constexpr int room = 16;
			constexpr int step = 64;
			Size size(CeilDiv(place.w + 2 * room, step) * step, CeilDiv(place.h + 2 * room, step) * step);
			stencil.area = Region(place.Center() - size.Center(), size);
			stencil.walls = walls;
			stencil.Draw(map);
		}
		stencil.buffer->SetOrigin(stencil.area.origin - view);
		return stencil.buffer;
	}

	void Stencils::Reset()
	{
		screen.area = Region();
		objects.clear();
	}

}
}
