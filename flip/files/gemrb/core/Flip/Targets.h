// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_TARGETS_H
#define FLIP_TARGETS_H

#include "Flip/Layer.h"
#include "GUI/GameControlDefs.h"

namespace GemRB {
class Actor;
class Door;
class GameControl;
class InfoPoint;
class Map;
class Scriptable;

namespace Flip {

	// The spell, item or order waiting for a target.
	struct Aim {
		TargetMode mode = TargetMode::None;
		unsigned int reach = 0; // both in feet, 0 if there's nothing to show
		unsigned int radius = 0;
		bool hostile = false;
		bool careless = false; // hurts friends too, if they're within the radius
		bool locks = false; // for doors and chests, like Knock

		void Begin(const GameControl&, Actor&);
		bool Endangers(const Actor& friendly, Point target) const;
		void Draw(Point source, Point target, int scale, bool danger) const;
	};

	enum class Verb {
		None,
		Walk,
		Travel,
		Select,
		Talk,
		Attack,
		Defend,
		Steal,
		Cast,
		Use,
		Open,
		Close,
		Search,
		Take,
		Exit,
		Look,
		Pick,
		Disarm
	};

	struct Target {
		ieDword id = 0;
		Point pos;
		Verb verb = Verb::None;
		String name;
		int distance = 0;
		bool enemy = false;
		bool companion = false; // to talk to
		bool inParty = false;

		String Prompt() const;
	};

	constexpr Color dangerColor { 255, 70, 50, 255 };

	Point ScreenPoint(Point world);
	Actor* BestThief(Actor& leader, unsigned int skill);
	// Torment's files have a door's open and closed shapes the other way around,
	// so this asks for the one it has now.
	const Region& DoorPlace(const Door& door);
	// Whether a closed door is in the way.
	bool BehindDoor(const Map& area, const InfoPoint& exit);
	// Whether it's one of Torment's portals that the story hasn't shown yet.
	bool SecretPortal(const InfoPoint& exit);

	class Targets {
	public:
		void Update(Actor& leader, int cycle = 0);
		bool EnemyVisible() const { return enemyVisible; }
		void FreeAim();
		void Clear();
		void Draw(bool highlight) const;
		const Target& Current() const { return current; }
		bool Matches(const Actor& leader) const;
		Scriptable* Resolve(Actor& leader) const;

	private:
		bool DrawDanger(int scale) const;
		Target Describe(Scriptable& object, Actor& leader) const;
		Target UnderPointer(Actor& leader) const;
		void Scan(Actor& leader);
		void Choose(Actor& leader, int cycle);

		Aim aim;
		ieDword source = 0; // who the targets are for
		tick_t nextScan = 0;
		std::vector<Target> nearby;
		Target current;
		bool locked = false; // stay on it until it's gone
		bool moved = false; // the player moved the pointer
		bool enemyVisible = false;
	};

}
}

#endif
