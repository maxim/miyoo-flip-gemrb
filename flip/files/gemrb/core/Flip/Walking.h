// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_WALKING_H
#define FLIP_WALKING_H

#include "Flip/Layer.h"

namespace GemRB {
class Actor;
class Scriptable;

namespace Flip {

	// So far from someone, as seen on the screen. North and south look shorter.
	Point Offset(float angle, int length);

	class Walking {
	public:
		void Move(Actor& leader, StickPosition direction);
		void Stop();
		static bool Steering() { return leaderID; }

		static bool running; // Y is held, in Torment
		// Whether it makes someone run who would walk, led or on their way.
		static bool Hastens(const Actor& actor);

		// The stick moves the party without giving anyone an order, so scripts
		// would think they're standing around.
		static bool Busy(const Scriptable& scriptable);
		// Whether the player has them walking or doing something.
		static bool Ordered(const Scriptable& scriptable);
		static bool YieldsToLeader(const Actor& leader, Actor& blocker);

	private:
		Point Steer(Actor& actor, StickPosition direction);
		void Follow(Actor& leader, const Point& heading);
		void Direct(Actor& actor, Point goal);
		ieDword Pace(const Actor& actor) const;

		static ieDword leaderID;
		ieDword lastStep = 0;
		Point lastFormation;
		Point destination;
		int slideSide = 1;
		bool gently = false; // with the stick only part of the way
	};

}
}

#endif
