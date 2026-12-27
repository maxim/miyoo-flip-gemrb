// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ie_stats.h"

#include "DisplayMessage.h"
#include "Game.h"
#include "Interface.h"
#include "Map.h"
#include "TileMap.h"

#include "Flip/Pointer.h"
#include "Flip/World.h"
#include "GameScript/GameScript.h"
#include "Scriptable/Actor.h"
#include "Scriptable/Container.h"
#include "Scriptable/Door.h"
#include "Scriptable/InfoPoint.h"

namespace GemRB {
namespace Flip {

	void World::WalkTo(Point place)
	{
		StopGuarding();
		GameControl* gc = core->GetGameControl();
		// Notes on the map are often on a building, where the leader can't stand.
		core->GetGame()->GetCurrentArea()->AdjustPositionNavmap(place);
		gc->InitFormation(place, false);
		gc->CommandSelectedMovement(place);
		// Their spot in the formation can be behind a wall, which nobody can reach.
		if (Actor* leader = Leader()) gc->CreateMovement(leader, place, false);
		gc->ClearMouseState();
	}

	void World::Gather(Actor& leader, InfoPoint& exit)
	{
		Game* game = core->GetGame();
		GameControl* gc = core->GetGameControl();
		bool whole = exit.Flags & TRAVEL_PARTY;
		if (whole) game->SelectActor(nullptr, true, SELECT_NORMAL);
		gc->HandleActiveRegion(&exit, &leader, exit.Pos);
		gathering = exit.GetGlobalID();

		// Only the leader needs to hit the trigger. Others approach in
		// formation instead of competing for the same square at a stair.
		gc->InitFormation(exit.Pos, false);
		gc->CommandSelectedMovement(exit.Pos);
		// The leader's own place in the formation can be too far off.
		gc->CreateMovement(&leader, exit.Pos, false);
		CheckExit(leader);
	}

	void World::CheckExit(Actor& leader)
	{
		auto* exit = leader.GetCurrentArea()->GetInfoPointByGlobalID(gathering);
		if (!exit || (exit->Flags & (TRAP_DEACTIVATED | INFO_DOOR))) {
			gathering = 0;
			return;
		}
		// Do not arm the entrance until everyone is in range. The map will
		// then run the normal travel scripts, including any ambushes.
		int travel = exit->CheckTravel(&leader);
		if (travel == CT_GO_CLOSER || travel == CT_SELECTED) {
			auto busy = [](const Actor* actor) {
				return actor->InMove() || actor->GetCurrentAction() || actor->GetNextAction();
			};
			const auto& selected = core->GetGame()->selected;
			if (std::any_of(selected.begin(), selected.end(), busy)) return;

			displaymsg->DisplayMsgCentered(HCStrings::WholeParty, FT_ANY, GUIColors::WHITE);
			gathering = 0;
			return;
		}
		leader.UseExit(gathering);
		gathering = 0;
	}

	void World::KeepSearching()
	{
		Actor* thief = core->GetGame()->GetCurrentArea()->GetActorByGlobalID(searcher);
		if (thief && (thief->GetCurrentAction() || thief->GetNextAction() || thief->InMove())) return;

		if (thief && thief->Modal.State == Modal::None) thief->SetModal(Modal::DetectTraps);
		searcher = 0;
	}

	bool Together()
	{
		if (!Enabled() || !InTorment()) return false;

		const Game* game = core->GetGame();
		for (int i = 1; i <= game->GetPartySize(false); ++i) {
			const Actor* actor = game->FindPC(i);
			bool here = actor && actor->GetCurrentArea() == game->GetCurrentArea() && actor->ValidTarget(GA_NO_DEAD);
			if (here && !actor->IsSelected()) return false;
		}
		return true;
	}

	void StopGuarding()
	{
		for (Actor* actor : core->GetGame()->selected) actor->objects.LastProtectee = 0;
	}

	static const Actor* AttackerOf(const Actor& friendly, const Map& area)
	{
		constexpr int enemy = GA_NO_DEAD | GA_NO_HIDDEN | GA_NO_ALLY | GA_NO_NEUTRAL;
		for (int i = area.GetActorCount(true); i--;) {
			const Actor* actor = area.GetActor(i, true);
			if (actor->objects.LastTarget != friendly.GetGlobalID()) continue;
			if (actor->ValidTarget(enemy, &friendly) && area.IsVisible(actor->Pos)) return actor;
		}
		return nullptr;
	}

	// The engine sends a guard over only once, but remembers whom they protect.
	void World::KeepGuarding()
	{
		tick_t now = GetMilliseconds();
		if (now < nextGuarding) return;
		nextGuarding = now + 300;

		const Game* game = core->GetGame();
		const Map* area = game->GetCurrentArea();
		for (int i = 1; i <= game->GetPartySize(false); ++i) {
			Actor* guard = game->FindPC(i);
			if (!guard || !guard->objects.LastProtectee || guard->GetCurrentArea() != area) continue;
			if (guard->GetCurrentAction() || guard->GetNextAction()) continue;

			const Actor* friendly = area->GetActorByGlobalID(guard->objects.LastProtectee);
			if (!friendly || !friendly->ValidTarget(GA_NO_DEAD)) continue;

			if (const Actor* attacker = AttackerOf(*friendly, *area)) {
				core->GetGameControl()->TryToAttack(guard, attacker);
			} else if (!guard->Pos.IsWithinRadius(2 * MAX_OPERATING_DISTANCE, friendly->Pos)) {
				guard->WalkTo(friendly->Pos, IF_NORETICLE, MAX_OPERATING_DISTANCE);
			}
		}
	}

	void World::Act(Actor& leader)
	{
		GameControl* gc = core->GetGameControl();
		const Target& t = targets.Current();
		if (!targets.Matches(leader)) return;
		Scriptable* object = targets.Resolve(leader);
		if (t.id && !object) return;
		if (t.verb == Verb::None) return;

		gathering = 0;
		if (t.verb != Verb::Select && t.verb != Verb::Defend) StopGuarding();
		if (t.verb == Verb::Walk || t.verb == Verb::Travel) {
			if (t.verb == Verb::Travel) gc->SelectActor(-1);
			gc->InitFormation(t.pos, false);
			gc->CommandSelectedMovement(t.pos, t.verb != Verb::Travel);
			gc->ClearMouseState();
			return;
		}

		if (Actor* actor = Scriptable::As<Actor>(object)) {
			// The desktop uses the last character sheet's PC for a group.
			// Use the same caster as the range and validity previews.
			if (t.verb == Verb::Cast || t.verb == Verb::Use) {
				gc->TryToCast(&leader, actor);
			} else {
				// Without this, it would only select them.
				if (t.companion) gc->SetTargetMode(TargetMode::Talk);
				// Includes group attacks and protagonist-only conversations.
				gc->PerformActionOn(actor);
			}
		} else if (!object && (t.verb == Verb::Cast || t.verb == Verb::Use)) {
			gc->TryToCast(&leader, t.pos);
		} else if (t.verb == Verb::Pick || t.verb == Verb::Disarm) {
			// The thieving skill in the actions panel is for whoever used it.
			bool asked = gc->GetTargetMode() == TargetMode::Pick;
			Actor* thief = asked ? &leader : BestThief(leader, t.verb == Verb::Pick ? IE_LOCKPICKING : IE_TRAPS);
			if (!thief) thief = &leader;

			// Either of these would make them stop looking for traps.
			if (thief->Modal.State == Modal::DetectTraps) searcher = thief->GetGlobalID();
			if (auto* trap = Scriptable::As<InfoPoint>(object)) {
				gc->TryToDisarm(thief, trap);
			} else {
				gc->TryToPick(thief, object);
			}
			gc->ResetTargetMode();
		} else if (auto* door = Scriptable::As<Door>(object)) {
			Open(leader, *door);
		} else if (auto* container = Scriptable::As<Container>(object)) {
			gc->HandleContainer(container, &leader);
		} else if (auto* info = Scriptable::As<InfoPoint>(object)) {
			// Deionarra's bier lies over its own plaque, and one click does both.
			auto* clicked = InTorment() ? leader.GetCurrentArea()->TMap->GetInfoPoint(t.pos, false) : nullptr;
			bool bier = clicked && clicked->Type == ST_TRIGGER && clicked->Flags & TRAP_SILENT;
			if (bier && t.verb == Verb::Look) info = clicked;
			if (t.verb == Verb::Exit) {
				Gather(leader, *info);
			} else if (gc->HandleActiveRegion(info, &leader, t.pos)) {
				core->SetEventFlag(EF_RESETTARGET);
			}
		}

		// One order is one try at a lock. The other games keep on aiming if it fails.
		if (InTorment() && gc->GetTargetMode() == TargetMode::Attack) gc->ResetTargetMode();
		if (gc->GetTargetMode() == TargetMode::None) Pointer::Hide();
		gc->ClearMouseState();
	}

}
}
