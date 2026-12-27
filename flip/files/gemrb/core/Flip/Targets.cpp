// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Targets.h"

#include "ie_stats.h"

#include "Game.h"
#include "GameData.h"
#include "Interface.h"
#include "Map.h"
#include "TileMap.h"
#include "WorldMap.h"

#include "Flip/Pointer.h"
#include "GUI/GameControl.h"
#include "Scriptable/Actor.h"
#include "Scriptable/Container.h"
#include "Scriptable/Door.h"
#include "Scriptable/InfoPoint.h"

namespace GemRB {
namespace Flip {

	// Improved invisibility only leaves a shimmer. That's enough to attack,
	// but not to aim a spell at, except for the one who has it.
	static bool Hidden(const Actor& actor, const Actor& leader, const Aim& aim)
	{
		bool ours = actor.GetStat(IE_EA) <= EA_CONTROLLABLE;
		if (!ours && actor.IsInvisibleTo(nullptr, 1)) return true;
		if (aim.mode == TargetMode::Cast) {
			return &actor != &leader && actor.Untargetable(core->GetGameControl()->spellName, &leader);
		}
		return !ours && actor.IsInvisibleTo(&leader);
	}

	// Torment has something to examine at every step, which would hide the rest.
	// Friends stand nearest, and nobody means to attack them.
	static int Rank(const Target& target)
	{
		return target.verb == Verb::Look ? 2 : target.inParty;
	}

	// Torment's companions have a lot to say, so they can be picked like anyone
	// else. In the other games they only talk when they feel like it.
	static bool IsCompanion(const Actor& actor, const Actor& leader)
	{
		// The Nameless One does the talking, whoever leads.
		const Game* game = core->GetGame();
		return InTorment() && actor.InParty && &actor != &leader && &actor != game->GetPC(0, false) && !game->CombatCounter;
	}

	static Verb ActorVerb(Actor& actor, Actor& leader, const Aim& aim, bool enemy)
	{
		const GameControl* gc = core->GetGameControl();
		int flags = GA_NO_UNSCHEDULED | (aim.mode == TargetMode::None ? GA_NO_DEAD : gc->targetTypes);
		if (!actor.ValidTarget(flags, &leader) || Hidden(actor, leader, aim) || actor.GetStat(IE_NOCIRCLE) ||
		    actor.GetStat(IE_AVATARREMOVAL) || actor.GetStat(IE_DONOTJUMP) == DNJ_BIRD) return Verb::None;

		switch (aim.mode) {
			case TargetMode::Cast:
				if (aim.locks) return Verb::None;
				if (!(flags & GA_NO_DEAD) && actor.ValidTarget(GA_NO_DEAD)) return Verb::None;
				return gc->spellOrItem < 0 ? Verb::Use : Verb::Cast;
			case TargetMode::Attack:
				return &actor == &leader ? Verb::None : Verb::Attack;
			case TargetMode::Defend:
				return &actor == &leader ? Verb::None : Verb::Defend;
			case TargetMode::Pick:
				return actor.InParty ? Verb::None : Verb::Steal;
			case TargetMode::Talk:
				if (&actor == &leader) return Verb::None;
				break;
			case TargetMode::None:
				if (enemy) return Verb::Attack;
				if (IsCompanion(actor, leader)) break;
				if (actor.GetStat(IE_EA) <= EA_CHARMED) return actor.ValidTarget(GA_SELECT) ? Verb::Select : Verb::None;
		}
		if (!actor.ValidTarget(GA_TALK)) return Verb::None;
		// In Torment, some with nothing to say still react to being spoken to.
		bool asked = InTorment() && aim.mode == TargetMode::Talk;
		if (actor.GetDialog().IsEmpty() && !asked) return Verb::None;
		return Verb::Talk;
	}

	// Who does it when nobody was asked: the best of those selected.
	Actor* BestThief(Actor& leader, unsigned int skill)
	{
		Actor* best = leader.GetThiefLevel() ? &leader : nullptr;
		for (Actor* actor : core->GetGame()->selected) {
			if (!actor->GetThiefLevel() || actor->GetCurrentArea() != leader.GetCurrentArea()) continue;
			if (!best || actor->GetStat(skill) > best->GetStat(skill)) best = actor;
		}
		return best;
	}

	// Whether a thief gets to work on it without being asked. The thieving
	// skill in the actions panel still allows what's hopeless here.
	static bool CanDisarm(const Highlightable& trap, Actor& leader)
	{
		const Actor* thief = BestThief(leader, IE_TRAPS);
		// See Highlightable::TryDisarm: half the skill, and a roll of up to the other half.
		return thief && int(thief->GetStat(IE_TRAPS)) > trap.TrapRemovalDiff;
	}

	static bool CanPick(const Highlightable& lock, int difficulty, Actor& leader)
	{
		// At 100 it only opens with a key, and a key opens it for anyone.
		return BestThief(leader, IE_LOCKPICKING) && difficulty < 100 && !lock.TryUnlock(&leader, false);
	}

	static Verb LockVerb(const Highlightable& object, int difficulty, Actor& leader, const Aim& aim, Verb normal)
	{
		if (aim.mode == TargetMode::Attack) return object.IsLocked() ? Verb::Attack : Verb::None;
		if (aim.mode == TargetMode::Cast && aim.locks && object.IsLocked()) return Verb::Cast;
		if (aim.mode == TargetMode::Pick || aim.mode == TargetMode::None) {
			bool asked = aim.mode == TargetMode::Pick;
			if (object.VisibleTrap(0) && (asked || CanDisarm(object, leader))) return Verb::Disarm;
			if (object.IsLocked() && (asked || CanPick(object, difficulty, leader))) return Verb::Pick;
		}
		return aim.mode == TargetMode::None ? normal : Verb::None;
	}

	// What the area's map calls a place, like "Candlekeep Inn" by its door.
	static String PlaceName(const Map& area, const Point& pos)
	{
		int nearest = 160;
		String name;
		for (unsigned int i = 0; i < area.GetMapNoteCount(); ++i) {
			const MapNote& note = area.GetMapNote(i);
			int distance = Distance(note.Pos, pos);
			if (distance >= nearest) continue;
			nearest = distance;
			name = note.text;
		}
		TrimString(name);
		return name;
	}

	// What Torment calls an area. Its world map only knows the district.
	static String AreaName(const ResRef& area)
	{
		AutoTable names = gamedata->LoadTable("mapname", true);
		if (!names) return {};
		auto row = names->GetRowIndex(area);
		return row == TableMgr::npos ? String() : core->GetString(names->QueryFieldAsStrRef(row, 0));
	}

	static bool BehindDoor(const Map& area, const Point& pos)
	{
		const Door* door = area.TMap->GetDoor(pos);
		return door && !door->IsOpen() && !(door->Flags & DOOR_TRANSPARENT);
	}

	const Region& DoorPlace(const Door& door)
	{
		return door.Flags & DOOR_OPEN ? door.OpenBBox : door.ClosedBBox;
	}

	// The way into a house lies in its doorway, so a closed door covers some of it.
	bool BehindDoor(const Map& area, const InfoPoint& exit)
	{
		const auto& doors = area.TMap->GetDoors();
		return std::any_of(doors.begin(), doors.end(), [&](const auto& door) {
			return !door->IsOpen() && DoorPlace(*door).IntersectsRegion(exit.BBox);
		});
	}

	bool SecretPortal(const InfoPoint& exit)
	{
		return exit.IsPortal() && !(exit.Trapped & PORTAL_CURSOR);
	}

	static Point Nearest(const Region& place, const Point& pos)
	{
		return { Clamp(pos.x, place.x, place.x + place.w - 1), Clamp(pos.y, place.y, place.y + place.h - 1) };
	}

	// Outdoors, the edge of the map leads to the world map.
	static Target MapEdge(const Map& area, const Actor& leader)
	{
		constexpr int reach = 6; // tiles
		Target result;
		result.distance = INT_MAX;
		for (int y = -reach; y <= reach; ++y) {
			for (int x = -reach; x <= reach; ++x) {
				SearchmapPoint tile = leader.SMPos + SearchmapPoint(x, y);
				if (!bool(area.tileProps.QuerySearchMap(tile) & PathMapFlags::TRAVEL)) continue;

				Point pos = tile.ToNavmapCenter();
				int distance = Distance(leader.Pos, pos);
				if (distance >= result.distance || !area.IsVisible(pos)) continue;
				result.pos = pos;
				result.distance = distance;
				result.verb = Verb::Travel;
			}
		}
		return result;
	}

	Target Targets::Describe(Scriptable& object, Actor& leader) const
	{
		const Map* area = leader.GetCurrentArea();
		Target result;
		result.pos = object.Pos;
		Point closest = object.Pos; // where the leader would go
		if (Door* door = Scriptable::As<Door>(&object)) {
			unsigned int distance = 0;
			closest = *door->GetClosestApproach(&leader, distance);
			// The middle of a door can be up in a dark wall, so see whether we could walk up to it.
			if (!area->IsVisible(door->toOpen[0]) && !area->IsVisible(door->toOpen[1])) return {};
			if (!area->IsVisible(result.pos)) result.pos = closest;
		} else if (object.Type == ST_TRAVEL) {
			closest = Nearest(object.BBox, leader.Pos);
			if (!area->IsVisible(result.pos)) result.pos = closest;
		} else if (object.Type == ST_CONTAINER && !object.BBox.size.IsInvalid()) {
			closest = result.pos = object.BBox.Center();
		}
		if (!area->IsVisible(result.pos)) return {};
		result.id = object.GetGlobalID();

		if (Actor* actor = Scriptable::As<Actor>(&object)) {
			auto ea = actor->GetStat(IE_EA);
			result.enemy = ea >= EA_EVILCUTOFF || ea == EA_GOODBUTRED;
			result.verb = ActorVerb(*actor, leader, aim, result.enemy);
			result.companion = aim.mode == TargetMode::None && IsCompanion(*actor, leader);
			result.inParty = actor->InParty;
			result.name = actor->GetDefaultName();
		} else if (Door* door = Scriptable::As<Door>(&object)) {
			if (!door->Visible()) return {};
			result.verb = LockVerb(*door, door->LockDifficulty, leader, aim, door->IsOpen() ? Verb::Close : Verb::Open);
			result.name = PlaceName(*area, door->Pos);
			if (result.name.empty()) result.name = u"Door";
		} else if (Container* container = Scriptable::As<Container>(&object)) {
			if (container->Flags & CONT_DISABLED) return {};
			bool pile = container->containerType == IE_CONTAINER_PILE;
			if (pile && !container->inventory.GetSlotCount()) return {};
			if (BehindDoor(*area, container->BBox.Center())) return {};
			result.verb = LockVerb(*container, container->LockDifficulty, leader, aim, pile ? Verb::Take : Verb::Search);
			result.name = pile ? u"Loot" : u"Container";
		} else if (InfoPoint* info = Scriptable::As<InfoPoint>(&object)) {
			if ((info->Flags & (INFO_DOOR | TRAP_DEACTIVATED)) || !(info->GetInternalFlag() & IF_ACTIVE)) return {};
			if (info->Type == ST_PROXIMITY) {
				if (!info->VisibleTrap(0)) return {};
				if (aim.mode == TargetMode::Pick || (aim.mode == TargetMode::None && CanDisarm(*info, leader))) result.verb = Verb::Disarm;
				result.name = u"Trap";
			} else if (aim.mode == TargetMode::None && info->Type == ST_TRAVEL) {
				if (BehindDoor(*area, *info) || SecretPortal(*info)) return {};
				result.verb = Verb::Exit;
				WorldMap* map = core->GetWorldMap();
				auto* entry = map && !info->Destination.IsEmpty() ? map->GetArea(info->Destination) : nullptr;
				if (InTorment()) result.name = AreaName(info->Destination);
				if (result.name.empty() && entry && entry->LocCaptionName != ieStrRef::INVALID) result.name = entry->GetCaption();
				// Some places on the world map are only called "E".
				if (result.name.length() < 2) result.name = PlaceName(*area, info->Pos);
				bool building = (area->AreaType & AT_OUTDOOR) && info->Cursor != IE_CURSOR_TRAVEL;
				if (result.name.empty() && info->Cursor == IE_CURSOR_STAIR) result.name = u"Stairs";
				if (result.name.empty()) result.name = building ? u"Inside" : u"Exit";
			} else if (aim.mode == TargetMode::None && info->Cursor != IE_CURSOR_WALK && info->Cursor != IE_CURSOR_NORMAL) {
				result.verb = Verb::Look;
				result.name = u"Examine";
			}
		}
		Point delta = closest - leader.Pos;
		result.distance = int(std::hypot(delta.x, delta.y / 0.75f));
		return result;
	}

	Target Targets::UnderPointer(Actor& leader) const
	{
		const GameControl* gc = core->GetGameControl();
		const Map* area = leader.GetCurrentArea();
		Point pos = gc->Viewport().origin + gc->ConvertPointFromScreen(Pointer::Position());
		Target ground;
		ground.pos = pos;
		if (!area->IsVisible(pos)) return ground;
		if (auto* actor = area->GetActor(pos, gc->targetTypes | GA_NO_UNSCHEDULED, &leader)) {
			auto target = Describe(*actor, leader);
			// A friend who walks under a waiting pointer isn't a victim yet.
			bool chosen = moved || target.enemy || !(aim.mode == TargetMode::Attack || aim.hostile);
			if (target.verb != Verb::None && chosen) return target;
		}

		Scriptable* object = area->TMap->GetDoor(pos);
		if (!object) object = area->TMap->GetContainer(pos);
		if (!object) object = area->TMap->GetInfoPoint(pos, false);
		if (object) {
			auto target = Describe(*object, leader);
			if (target.verb != Verb::None) return target;
		}

		if (aim.mode == TargetMode::Cast && (gc->targetTypes & GA_POINT) && !aim.locks) {
			if (bool(area->GetBlocked(pos) & (PathMapFlags::PASSABLE | PathMapFlags::ACTOR))) {
				ground.verb = gc->spellOrItem < 0 ? Verb::Use : Verb::Cast;
			}
		} else if (aim.mode == TargetMode::None) {
			int cursor = area->GetCursor(pos);
			if (cursor == IE_CURSOR_WALK) ground.verb = Verb::Walk;
			if (cursor == IE_CURSOR_TRAVEL) ground.verb = Verb::Travel;
		}
		return ground;
	}

	void Targets::Scan(Actor& leader)
	{
		nearby.clear();
		const Map* area = leader.GetCurrentArea();
		Region view = core->GetGameControl()->Viewport();
		enemyVisible = false;
		auto add = [&](Scriptable& object) {
			if (!view.PointInside(object.Pos) && object.Type != ST_ACTOR) return;
			Target target = Describe(object, leader);
			if (target.verb == Verb::None || target.verb == Verb::Select) return;

			if (target.enemy) enemyVisible = true;
			if (!view.PointInside(target.pos)) return;
			nearby.push_back(std::move(target));
		};

		for (int i = area->GetActorCount(true); i--;) add(*area->GetActor(i, true));
		for (const auto& door : area->TMap->GetDoors()) add(*door);
		for (const auto& container : area->TMap->GetContainers()) add(*container);
		for (const auto& info : area->TMap->GetInfoPoints()) add(*info);

		if (aim.mode == TargetMode::None) {
			Target edge = MapEdge(*area, leader);
			if (edge.verb != Verb::None) nearby.push_back(std::move(edge));
		}

		const bool helping = aim.mode == TargetMode::Defend || (aim.mode == TargetMode::Cast && !aim.hostile);
		std::stable_sort(nearby.begin(), nearby.end(), [&](const Target& a, const Target& b) {
			if (a.enemy != b.enemy) return aim.mode == TargetMode::Cast && !aim.hostile ? b.enemy : a.enemy;
			if (InTorment() && !helping && Rank(a) != Rank(b)) return Rank(a) < Rank(b);
			return a.distance < b.distance;
		});
	}

	void Targets::Choose(Actor& leader, int cycle)
	{
		auto previous = std::find_if(nearby.begin(), nearby.end(), [&](const Target& t) { return t.id == current.id; });

		if (cycle && !nearby.empty()) {
			int count = int(nearby.size());
			int index = previous == nearby.end() ? (cycle > 0 ? -1 : 0) : int(previous - nearby.begin());
			// Things to look at come last, so whoever starts from one hasn't seen the rest.
			if (InTorment() && !locked && cycle > 0 && current.verb == Verb::Look) index = -1;
			current = nearby[(index + count + cycle) % count];
			locked = true;
			return;
		}
		// Companions come along, so walking away has to be enough to leave them alone.
		if (current.companion && leader.InMove()) locked = false;
		if (locked && previous != nearby.end() && (previous->verb == current.verb || (current.verb == Verb::None && previous->enemy))) {
			current = *previous;
			return;
		}

		// Nobody picked one, so take what the player most likely means: close
		// by, in front of the leader, and the same as before when in doubt.
		// Costs are in pixels, so these numbers trade off against distance.
		locked = false;
		bool friendly = aim.mode == TargetMode::Cast && !aim.hostile;
		Target best;
		int score = INT_MAX;
		for (const auto& target : nearby) {
			if (aim.mode == TargetMode::None && target.distance > 165 && !target.enemy) continue;
			// One press too many would shut the door we just opened.
			if (target.verb == Verb::Close || target.companion) continue;
			if (aim.mode == TargetMode::Cast && !aim.locks && aim.hostile && !target.enemy) continue;
			if (aim.mode == TargetMode::Attack && !target.enemy) continue;

			int turn = std::abs(leader.GetOrientation() - GetOrient(leader.Pos, target.pos));
			int cost = target.distance + 9 * std::min(turn, 16 - turn);
			if (target.id == current.id && target.verb == current.verb) cost -= 32;
			if (target.verb == Verb::Look) cost += 80; // a sign by a door
			if (target.enemy) cost += friendly ? 1000 : -1000;

			// Healing and blessings go to the party first, and the worst hurt.
			if (friendly && !target.enemy) {
				const Actor* actor = leader.GetCurrentArea()->GetActorByGlobalID(target.id);
				if (actor && actor->InParty) {
					int hp = actor->GetStat(IE_HITPOINTS);
					int maxHP = actor->GetStat(IE_MAXHITPOINTS);
					cost -= 500 + (maxHP > 0 ? 400 * (maxHP - hp) / maxHP : 0);
				}
			}

			if (cost < score) {
				best = target;
				score = cost;
			}
		}
		current = best;
		locked = best.enemy || (best.id && aim.mode != TargetMode::None);
	}

	bool Targets::Matches(const Actor& leader) const
	{
		return aim.mode == core->GetGameControl()->GetTargetMode() && source == leader.GetGlobalID();
	}

	void Targets::Update(Actor& leader, int cycle)
	{
		const GameControl* gc = core->GetGameControl();
		if (!Matches(leader)) {
			// Keep the same opponent when switching fighters or aiming
			// an offensive spell. Choose still checks visibility and validity.
			ieDword opponent = locked && current.enemy ? current.id : 0;
			Clear();
			source = leader.GetGlobalID();
			aim.Begin(*gc, leader);
			if (opponent && (aim.mode == TargetMode::None || aim.mode == TargetMode::Attack || aim.hostile)) {
				current.id = opponent;
				locked = true;
			}
			if (aim.mode != TargetMode::None) Pointer::Hide();
		}

		tick_t now = GetMilliseconds();
		bool refresh = now >= nextScan || cycle;
		if (refresh) {
			Scan(leader);
			nextScan = now + 125;
		}

		bool picked = cycle && !nearby.empty();
		if (picked || (locked && aim.mode == TargetMode::None)) Pointer::Hide();
		if (Pointer::Shown() && !locked) {
			current = UnderPointer(leader);
			return;
		}
		if (refresh) Choose(leader, cycle);

		// While aiming, the pointer sits on the target.
		if (aim.mode != TargetMode::None) {
			if (!Pointer::Shown() || (locked && refresh)) {
				Point start = leader.Pos;
				// Never suggest the caster as the default for an offensive spell.
				if (aim.hostile) start += OrientedOffset(leader.GetOrientation(), 64);
				Pointer::MoveTo(ScreenPoint(current.id ? current.pos : start));
				Pointer::Show();
			}
			if (!locked) current = UnderPointer(leader);
		}
	}

	void Targets::FreeAim()
	{
		locked = false;
		moved = true;
	}

	void Targets::Clear()
	{
		locked = false;
		moved = false;
		enemyVisible = false;
		current = {};
		source = 0;
		aim = {};
		nextScan = 0;
		nearby.clear();
	}

	Scriptable* Targets::Resolve(Actor& leader) const
	{
		auto* object = leader.GetCurrentArea()->GetScriptableByGlobalID(current.id);
		if (!object || Describe(*object, leader).verb != current.verb) return nullptr;
		return object;
	}

}
}
