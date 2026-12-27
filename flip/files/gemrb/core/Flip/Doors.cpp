// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Interface.h"
#include "Map.h"
#include "TileMap.h"

#include "Flip/World.h"
#include "GameScript/GameScript.h"
#include "Scriptable/Actor.h"
#include "Scriptable/Door.h"
#include "Scriptable/InfoPoint.h"

namespace GemRB {
namespace Flip {

	// The first spot in this direction where nobody can walk, if it's close.
	static Point Obstacle(const Actor& actor, float angle)
	{
		const TileProps& tiles = actor.GetCurrentArea()->tileProps;
		for (int distance = 6; distance <= 36; distance += 6) {
			Point spot = actor.Pos + Offset(angle, distance);
			PathMapFlags tile = tiles.QuerySearchMap(SearchmapPoint(spot));
			if (!bool(tile & PathMapFlags::PASSABLE) || bool(tile & PathMapFlags::DOOR_IMPASSABLE)) return spot;
		}
		return Point(-1, -1);
	}

	static bool Blocks(const Door& door, const Point& spot, const Actor& actor)
	{
		const auto& tiles = door.Flags & DOOR_OPEN ? door.open_ib : door.closed_ib;
		if (std::find(tiles.begin(), tiles.end(), SearchmapPoint(spot)) != tiles.end()) return true;

		// Some doors block only a square or two, so standing before one also counts.
		unsigned int distance = 0;
		door.GetClosestApproach(&actor, distance);
		Region place = DoorPlace(door);
		place.ExpandAllSides(16);
		return distance <= MAX_OPERATING_DISTANCE && place.PointInside(spot);
	}

	static Scriptable* ClosedDoor(const Actor& actor, const Point& spot)
	{
		for (const auto& door : actor.GetCurrentArea()->TMap->GetDoors()) {
			// Those without a shape can't be clicked on. Only scripts open them.
			bool real = door->Visible() && door->outline;
			if (real && !door->IsOpen() && Blocks(*door, spot, actor)) return door.get();
		}
		return nullptr;
	}

	static bool Usable(const InfoPoint& exit)
	{
		return exit.Type == ST_TRAVEL && !SecretPortal(exit) && !(exit.Flags & (INFO_DOOR | TRAP_DEACTIVATED)) && (exit.GetInternalFlag() & IF_ACTIVE);
	}

	static Scriptable* Doorway(const Map& area, const Point& spot)
	{
		for (const auto& info : area.TMap->GetInfoPoints()) {
			bool inside = info->outline ? info->outline->PointIn(spot) : info->BBox.PointInside(spot);
			if (inside && Usable(*info) && !BehindDoor(area, *info)) return info.get();
		}
		return nullptr;
	}

	static bool NearExit(const Actor& actor)
	{
		const auto& infos = actor.GetCurrentArea()->TMap->GetInfoPoints();
		return std::any_of(infos.begin(), infos.end(), [&](const auto& info) {
			Region place = info->BBox;
			place.ExpandAllSides(24);
			return Usable(*info) && place.PointInside(actor.Pos);
		});
	}

	// What the leader walks into, if it opens or leads somewhere. Whoever only
	// follows a wall has nothing right in front of them.
	static Scriptable* InTheWay(const Actor& leader, StickPosition direction)
	{
		const Map& area = *leader.GetCurrentArea();
		const float angle = std::atan2(direction.y, direction.x);
		const Point spot = Obstacle(leader, angle);
		if (spot.IsInvalid()) return nullptr;

		if (Scriptable* door = ClosedDoor(leader, spot)) return door;
		for (int distance : { 0, 20, 40 }) {
			if (Scriptable* exit = Doorway(area, leader.Pos + Offset(angle, distance))) return exit;
		}
		return nullptr;
	}

	void World::Push(Actor& leader, StickPosition direction, float seconds)
	{
		// Whoever just came in stands in the doorway, and shouldn't go right back.
		if (leader.AreaName != arrivedIn) {
			arrivedIn = leader.AreaName;
			arriving = true;
		}
		if (arriving) arriving = NearExit(leader);

		Scriptable* object = InTheWay(leader, direction);
		ieDword id = object ? object->GetGlobalID() : 0;
		pushedFor = id == pushed ? pushedFor + seconds : 0;
		pushed = id;
		if (!object || pushedFor < 0.2F) return;

		if (auto* door = Scriptable::As<Door>(object)) {
			// What we know to be locked or trapped is only touched when asked.
			if (door->VisibleTrap(0) || (door->IsLocked() && !door->Highlightable::TryUnlock(&leader, false))) return;
			walking.Stop();
			Open(leader, *door);
			opening = id;
		} else if (auto* exit = Scriptable::As<InfoPoint>(object)) {
			if (arriving || Fighting()) return;
			Stop();
			Gather(leader, *exit);
		}
		pushed = 0;
	}

	// Whoever pushes a door waits while it opens, and then walks on.
	bool World::Opening(const Actor& leader, StickPosition direction)
	{
		bool busy = leader.GetCurrentAction() || leader.GetNextAction();
		if (direction.Centered() || !busy) opening = 0;
		return opening;
	}

	void World::Open(Actor& leader, Door& door)
	{
		// It would make them stop looking for traps.
		if (leader.Modal.State == Modal::DetectTraps) searcher = leader.GetGlobalID();
		core->GetGameControl()->HandleDoor(&door, &leader);
	}

}
}
