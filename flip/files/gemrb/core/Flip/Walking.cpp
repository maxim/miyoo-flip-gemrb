// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Walking.h"

#include "Game.h"
#include "GameData.h"
#include "Interface.h"
#include "Map.h"

#include "GUI/GameControl.h"
#include "GameScript/GameScript.h"
#include "Scriptable/Actor.h"

namespace GemRB {
namespace Flip {

	bool Walking::running = false;
	ieDword Walking::leaderID = 0;

	Point Offset(float angle, int length)
	{
		return { int(std::round(length * std::cos(angle))), int(std::round(length * std::sin(angle) * 0.75f)) };
	}

	Point Walking::Steer(Actor& actor, StickPosition direction)
	{
		const Map* area = actor.GetCurrentArea();
		const float angle = std::atan2(direction.y, direction.x);
		// Look beyond the next step. On diagonal walls a single free tile
		// can be a pocket: prefer a clear stretch along the wall to walking
		// straight into it. Keep the same slide direction on a tie.
		const int step = std::max(16, 2 * gamedata->GetStepTime() / std::max(1, actor.GetSpeed()) + 2);
		Point best;
		int bestScore = 0;
		int side = slideSide;
		for (int turn : { 0, 1, -1, 2, -2, 3, -3, 4, -4 }) {
			float heading = angle + slideSide * turn * float(M_PI / 8);
			for (int depth = 4; depth > 0; --depth) {
				int score = depth * (6 - std::abs(turn));
				if (score <= bestScore) break;
				Point test = actor.Pos + Offset(heading, step * depth);
				if (SearchmapPoint(test) == actor.SMPos || !area->IsWalkableTo(actor.Pos, test, false, &actor)) continue;

				best = Offset(heading, 64);
				bestScore = score;
				side = turn < 0 ? -slideSide : slideSide;
				break;
			}
		}
		slideSide = side;
		return best;
	}

	// Torment's people run without Y too, if its options say so.
	ieDword Walking::Pace(const Actor& actor) const
	{
		bool runs = !gently && core->GetGameControl()->ShouldRun(&actor, false);
		return IF_NORETICLE | (runs ? IF_RUNNING : 0);
	}

	// We don't set IF_RUNNING for this. It would stay after Y is let go, get
	// into saves, and mix with the runs scripts ask for.
	bool Walking::Hastens(const Actor& actor)
	{
		if (!running || !actor.IsSelected()) return false;

		const GameControl* gc = core->GetGameControl();
		if (gc->ShouldRun(&actor, false)) return false; // Y adds nothing

		// Nobody runs ahead of a leader who can't.
		const Actor* leader = core->GetFirstSelectedPC(false);
		return gc->CanRun(&actor, false) && (!leader || gc->CanRun(leader, false));
	}

	void Walking::Direct(Actor& actor, Point goal)
	{
		// Replace only the heading, not the stance or fractional part of
		// the current step. DoStep still owns movement, bumps and animation.
		if (actor.GetMovementState() != MovementState::Moving || actor.path.Size() != 1) {
			actor.ClearPath();
			actor.path.AppendStep({});
			actor.SetMovementState(MovementState::Moving);
			actor.requestedGoalDistance = 0;
			actor.ResetPathTries();
			actor.ResetCommentTime();
		}
		actor.SetRunFlags(Pace(actor));
		actor.ImpedeBumping();
		// The same as in WalkTo: what was in the way of the last order doesn't count.
		if (actor.Destination != goal) {
			actor.wallTries = 0;
			actor.blockedTicks = 0;
		}
		actor.Destination = goal;
		actor.path.nodes[0] = { goal, GetOrient(actor.Pos, goal) };
	}

	void Walking::Follow(Actor& leader, const Point& heading)
	{
		// Refresh about once every tile and a half.
		if (leader.Pos.IsWithinRadius(22, lastFormation)) return;
		lastFormation = leader.Pos;

		Game* game = core->GetGame();
		GameControl* gc = core->GetGameControl();
		const Map* area = leader.GetCurrentArea();
		float angle = std::atan2(heading.y / 0.75f, float(heading.x)) + M_PI_2;
		Point origin = gc->GetFormationOffset(game->GetFormation(), 0);
		int slot = 0;

		for (Actor* actor : game->selected) {
			if (actor == &leader || actor->GetCurrentArea() != area || !actor->GetSpeed() || !actor->ValidTarget(GA_SELECT | GA_NO_DEAD)) continue;

			Point offset = RotatePoint(gc->GetFormationOffset(game->GetFormation(), ++slot) - origin, angle);
			offset.y = offset.y * 3 / 4;
			Point goal = leader.Pos + offset;
			// Collapse the formation at a choke point rather than sending
			// followers around the building to a slot on the other side.
			if (!area->IsWalkableTo(leader.Pos, goal, false, actor)) goal = leader.Pos;

			if (actor->Pos.IsWithinRadius(16, goal)) {
				// A quick reversal can bring us to a slot we were walking away from.
				if (actor->HasMovementInProgress()) actor->ClearPath();
				continue;
			}

			if (area->IsWalkableTo(actor->Pos, goal, false, actor)) {
				Direct(*actor, goal);
			} else if (actor->GetMovementState() != MovementState::FindPathScheduled) {
				// Only a broken line needs a search. WalkTo keeps walking
				// the previous path until the worker returns a route.
				actor->WalkTo(goal, Pace(*actor), 16);
			}
		}
	}

	void Walking::Move(Actor& leader, StickPosition direction)
	{
		Game* game = core->GetGame();
		if (leader.GetGlobalID() != leaderID) {
			Stop();
			leaderID = leader.GetGlobalID();

			for (Actor* actor : game->selected) {
				if (actor->GetCurrentArea() != leader.GetCurrentArea()) continue;
				if (actor->GetInternalFlag() & IF_USEEXIT) actor->UseExit(0);
				actor->Stop();
			}

			lastStep = game->Ticks - 1;
			lastFormation.Invalidate();
		}

		if (lastStep == game->Ticks) return;
		lastStep = game->Ticks;
		gently = std::hypot(direction.x, direction.y) < 0.75f;

		Point heading = Steer(leader, direction);
		if (heading.IsZero()) {
			if (leader.HasMovementInProgress()) leader.ClearPath();
			return;
		}

		// Whoever holds the stick decides when to stop pushing, not the game.
		leader.randomBackoff = 0;
		leader.blockedTicks = 0;
		destination = leader.Pos + heading;
		Direct(leader, destination);

		Follow(leader, heading);
	}

	bool Walking::Busy(const Scriptable& scriptable)
	{
		const Actor* actor = Scriptable::As<Actor>(&scriptable);
		if (!Enabled() || !actor || !actor->InParty) return false;
		// Followers stand still for a moment whenever they're in the right place.
		return actor->InMove() || (leaderID && actor->IsSelected());
	}

	bool Walking::Ordered(const Scriptable& scriptable)
	{
		Holder<Action> action = scriptable.GetCurrentAction();
		if (!action) action = scriptable.GetNextAction();
		if (!action) return Busy(scriptable);

		bool fromScript = action->flags & ACF_PRECOMPILED;
		return !fromScript;
	}

	// Check at collision time: followers can move into the leader's way
	// between reading the stick and DoStep, particularly on a quick reversal.
	// This has to work in a fight too, when nobody else can be pushed aside,
	// or the two would wait for each other for as long as the stick is held.
	bool Walking::YieldsToLeader(const Actor& leader, Actor& blocker)
	{
		if (!leaderID || leader.GetGlobalID() != leaderID) return false;
		if (!blocker.IsSelected() || blocker.GetCurrentAction()) return false;
		blocker.ClearPath();
		return true;
	}

	void Walking::Stop()
	{
		if (!leaderID) return;

		Game* game = core->GetGame();
		Actor* actor = game ? game->GetActorByGlobalID(leaderID) : nullptr;
		if (actor && actor->Destination == destination) actor->ClearPath();
		leaderID = 0;
	}

}
}
