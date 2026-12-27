// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/World.h"

#include "ie_stats.h"

#include "Game.h"
#include "Interface.h"
#include "Map.h"
#include "ScriptEngine.h"

#include "Flip/Clock.h"
#include "Flip/Hud.h"
#include "Flip/Panels.h"
#include "Flip/Pointer.h"
#include "Flip/Tips.h"
#include "GUI/Window.h"
#include "GUI/WindowManager.h"
#include "Scriptable/Actor.h"
#include "Video/Video.h"

namespace GemRB {
namespace Flip {

	bool hurrying = false;
	tick_t frameTime = 0;

	Layer& WorldLayer()
	{
		static World world;
		return world;
	}

	Actor* World::Leader()
	{
		Actor* actor = core->GetFirstSelectedPC(false);
		if (!actor) actor = core->GetFirstSelectedActor();
		if (!actor || actor->GetCurrentArea() != core->GetGame()->GetCurrentArea()) return nullptr;
		return actor;
	}

	// Without a mouse, there's no reason to have nobody selected. It happens
	// when a character who was selected alone dies.
	static void SelectSomebody()
	{
		Game* game = core->GetGame();
		if (!game->selected.empty()) return;

		for (int i = 1; i <= game->GetPartySize(false); ++i) {
			const Actor* actor = game->FindPC(i);
			if (actor && actor->GetCurrentArea() == game->GetCurrentArea() && actor->ValidTarget(GA_SELECT | GA_NO_DEAD)) {
				game->SelectActor(nullptr, true, SELECT_NORMAL);
				return;
			}
		}
	}

	static bool Paused()
	{
		return core->GetGameControl()->GetDialogueFlags() & DF_FREEZE_SCRIPTS;
	}

	static void TogglePause()
	{
		// The sign on the screen says it, so the log doesn't have to.
		core->SetPause(Paused() ? PauseState::Off : PauseState::On, PF_QUIET);
	}

	bool World::Fighting() const
	{
		return core->GetGame()->CombatCounter || targets.EnemyVisible();
	}

	bool World::Active() const
	{
		GameControl* gc = core->GetGameControl();
		if (!gc || !gc->IsVisible() || gc->IsDisabled() || (gc->Flags() & View::IgnoreEvents)) return false;
		// Nothing moves until the picture is back.
		if (core->timer.IsFading() || core->GetWindowManager()->FadeColor.a) return false;
		// Torment's loading picture stays for half a second when the game is ready.
		if (InTorment() && GetWindow(0, "LOADWIN")) return false;
		const Window* window = gc->GetWindow();
		return window && !window->IsDisabled() && core->HasCurrentArea() && !core->InCutSceneMode();
	}

	void World::Stop()
	{
		walking.Stop();
		waitForCenter = true;
	}

	void World::Leave()
	{
		Stop();
		entering = true;
		looking = false;
		gathering = opening = 0;
		hurrying = Walking::running = highlight = fine = shortcuts = chord = false;
		targets.Clear();
		prompt.clear();
		hintsActive = false;
		Hud::SetHints({});
	}

	void World::Cancel()
	{
		GameControl* gc = core->GetGameControl();
		gc->ResetTargetMode();
		gc->spellCount = 0;
		targets.Clear();
		gc->ClearMouseState();
		core->ResetActionBar();
		Pointer::Hide();
		Stop();
	}

	// Everyone selected drops what they're doing.
	void World::Halt()
	{
		Stop();
		gathering = searcher = opening = 0;
		looking = false;
		Pointer::Hide();
		targets.Clear();
		StopGuarding();

		for (Actor* actor : core->GetGame()->selected) {
			if (actor->GetInternalFlag() & IF_NOINT) continue;
			if (actor->GetInternalFlag() & IF_USEEXIT) actor->UseExit(0);
			actor->Stop();
			actor->SetModal(Modal::None);
		}
	}

	void World::Select(int step)
	{
		Game* game = core->GetGame();
		if (core->GetGameControl()->GetTargetMode() != TargetMode::None) Cancel();
		walking.Stop();
		looking = false;
		gathering = 0;
		Pointer::Hide();

		if (!step) {
			game->SelectActor(nullptr, true, SELECT_NORMAL);
			return;
		}

		int count = game->GetPartySize(false);
		Actor* first = core->GetFirstSelectedPC(false);
		bool alone = first && game->selected.size() == 1;
		// From everyone, going forward starts with the first character.
		int index = alone ? first->InParty - 1 : (step > 0 ? count - 1 : 0);

		for (int i = 0; i < count; ++i) {
			index = (index + step + count) % count;
			Actor* actor = game->FindPC(index + 1);
			if (actor && actor->GetCurrentArea() == game->GetCurrentArea() && game->SelectActor(actor, true, SELECT_REPLACE)) break;
		}
	}

	void World::Press(Button button)
	{
		if (button == Button::Select) {
			shortcuts = true;
			chord = false;
			return;
		}

		if (shortcuts && (button == Button::L1 || button == Button::L2 || button == Button::R2)) {
			chord = true;
			Stop();

			auto scripts = core->GetGUIScriptEngine();
			if (button == Button::L1) scripts->ExecString("__import__('GUIMA').OpenMapWindow()");
			if (button == Button::L2) scripts->RunFunction("FlipWindows", "OpenLoad");
			if (button == Button::R2) scripts->RunFunction("FlipWindows", "OpenSave");
			return;
		}

		switch (button) {
			case Button::A:
				// Someone tapping through a conversation shouldn't start it again.
				if (GetMilliseconds() < enteredAt + 400) break;
				Stop();
				if (Actor* leader = Leader()) Act(*leader);
				break;
			case Button::B:
				if (core->GetGameControl()->GetTargetMode() != TargetMode::None) {
					Cancel();
				} else {
					Halt();
				}
				break;
			case Button::Y:
				// Pause at once in a fight. Elsewhere, wait to see whether
				// this is a tap or a hold, which hurries. Torment's people
				// can also run from a fight.
				pauseOnTap = !Paused() && (!Fighting() || (InTorment() && Walking::Steering()));
				if (!pauseOnTap) TogglePause();
				break;
			case Button::X:
				Stop();
				core->GetGUIScriptEngine()->RunFunction("FlipQuick", "OpenInventory");
				break;
			case Button::Start:
				Stop();
				core->GetGUIScriptEngine()->ExecString("__import__('GUIOPT').OpenOptionsWindow()");
				break;
			case Button::L3:
				Zoom(-1);
				break;
			case Button::R3:
				Zoom(1);
				break;
			default:
				Repeat(button);
		}
	}

	void World::Repeat(Button button)
	{
		bool aiming = core->GetGameControl()->GetTargetMode() != TargetMode::None;
		bool sideways = button == Button::Left || button == Button::Right;
		if ((Paused() || aiming) && sideways && Leader()) {
			targets.Update(*Leader(), button == Button::Left ? -1 : 1);
		}

		if (Paused()) {
			if (button == Button::Up) Select(-1);
			if (button == Button::Down) Select(1);
		}
	}

	void World::Tap(Button button)
	{
		if (!Active()) return;
		if (button == Button::Select) {
			shortcuts = false;
			if (!chord) Panels::Open(Panels::Kind::Quick);
			chord = false;
			return;
		}
		if (chord) return;

		switch (button) {
			case Button::Y:
				if (pauseOnTap && !Paused()) TogglePause();
				break;
			case Button::L1:
				if (Leader()) targets.Update(*Leader(), 1);
				ShowTip(Tip::Names);
				break;
			case Button::L2:
				Select(-1);
				ShowTip(Tip::Everyone);
				break;
			case Button::R2:
				Select(1);
				ShowTip(Tip::Everyone);
				break;
			case Button::R1:
				Panels::Open(Panels::Kind::Actions);
				break;
			default:
				break;
		}
	}

	void World::Hold(Button button)
	{
		if (chord) return;

		switch (button) {
			case Button::Y:
				// Nobody can run in Baldur's Gate, so time goes faster there.
				if (InTorment()) {
					// Who stopped in the meantime wants to pause.
					if (pauseOnTap && !Paused() && Fighting() && !Walking::Steering()) TogglePause();
					Walking::running = !Paused();
				} else {
					hurrying = !Paused() && !Fighting();
				}
				break;
			case Button::L1:
				highlight = true;
				break;
			case Button::R1:
				fine = true;
				break;
			case Button::L2:
			case Button::R2:
				Select(0);
				break;
			case Button::Select:
				Panels::Open(Panels::Kind::Guide);
				break;
			default:
				break;
		}
	}

	void World::Release(Button button)
	{
		if (button == Button::Y) hurrying = Walking::running = false;
		if (button == Button::L1) highlight = false;
		if (button == Button::R1) fine = false;
		if (button == Button::Select) shortcuts = chord = false;
	}

	static StickPosition Direction(const Pad& pad)
	{
		StickPosition dpad;
		dpad.x = int(pad.Down(Button::Right)) - int(pad.Down(Button::Left));
		dpad.y = int(pad.Down(Button::Down)) - int(pad.Down(Button::Up));
		return dpad.Centered() ? pad.left : dpad;
	}

	void World::Hints()
	{
		bool aiming = core->GetGameControl()->GetTargetMode() != TargetMode::None;
		String action = targets.Current().Prompt();
		if (aiming && action.empty()) action = u"Choose a target";
		if (gathering) action = u"Gathering party";

		if (prompt == action && hintsActive && hintAiming == aiming) return;
		hintsActive = true;
		hintAiming = aiming;
		prompt = action;

		std::vector<Hud::Hint> hints { { Button::A, action } };
		if (aiming) hints.push_back({ Button::B, u"Cancel" });
		hints.push_back({ Button::L1, u"Target" });
		if (!aiming) hints.push_back({ Button::R1, u"Actions" });
		Hud::SetHints(std::move(hints));
	}

	void World::Tips(float walked)
	{
		constexpr float longWalk = 15; // seconds
		ShowTip(Tip::Guide);
		if (targets.EnemyVisible()) ShowTip(Paused() ? Tip::Orders : Tip::Fight);

		walkedFor += walked;
		if (walkedFor > longWalk) ShowTip(Tip::Hurry);
	}

	// The game goes on with the next quiver by itself. After the last one it
	// puts the bow away without a word. Whoever moves arrows does it in a
	// window, and we start over after those.
	void World::NoticeEmptyQuivers()
	{
		const Game* game = core->GetGame();
		for (int i = 1; i <= game->GetPartySize(false); ++i) {
			const Actor* actor = game->FindPC(i);
			if (!actor) continue;

			auto last = quivers.find(actor->GetGlobalID());
			bool ranOut = last != quivers.end() && actor->inventory.IsSlotEmpty(last->second);
			if (last != quivers.end()) quivers.erase(last);

			int slot = actor->inventory.GetEquippedSlot();
			if (core->QuerySlotEffects(slot) == SLOT_EFFECT_MISSILE) quivers[actor->GetGlobalID()] = slot;

			// The dead drop everything, and some go on with throwing axes.
			bool shooting = actor->weaponInfo[0].wflags & WEAPON_RANGED;
			if (ranOut && !shooting && actor->ValidTarget(GA_NO_DEAD)) {
				Hud::Toast(actor->GetName() + u" is out of ammunition");
			}
		}
	}

	void World::Tick(const Pad& pad, float seconds)
	{
		SelectSomebody();
		Actor* leader = Leader();
		if (entering) {
			quivers.clear();
			entering = false;
			enteredAt = GetMilliseconds();
			Pointer::Hide();
		}

		StickPosition direction = Direction(pad);
		if (direction.Centered()) {
			waitForCenter = false;
		} else if (Paused()) {
			// Walking would replace the orders given in the meantime.
			waitForCenter = true;
		}

		bool aiming = core->GetGameControl()->GetTargetMode() != TargetMode::None;
		// Either stick aims.
		StickPosition pointing = aiming && pad.right.Centered() ? pad.left : pad.right;
		bool canWalk = leader && leader->GetSpeed() && leader->ValidTarget(GA_SELECT | GA_NO_DEAD);
		bool moving = canWalk && !direction.Centered() && !waitForCenter && !Paused() && !aiming && !Opening(*leader, direction);

		if (moving) {
			if (Pointer::Shown()) targets.Clear();
			// Every frame, because cutscene scripts can bring it back.
			Pointer::Hide();
			gathering = 0;
			looking = false;
			StopGuarding();
			walking.Move(*leader, direction);
			Push(*leader, direction, seconds);
		} else {
			walking.Stop();
			pushed = 0;
			if (!pointing.Centered()) {
				targets.FreeAim();
				if (!Pointer::Shown()) Pointer::MoveTo(VideoDriver->GetScreenSize().Center());
			}
			Pointer::Move(pointing, seconds, fine);
		}

		StickPosition pan = Paused() && !aiming ? pad.left : StickPosition {};
		Camera(leader, pan, !moving && !pointing.Centered(), seconds);

		if (leader) {
			if (gathering && !Paused()) CheckExit(*leader);
			targets.Update(*leader);
		} else {
			targets.Clear();
		}

		if (searcher && !Paused()) KeepSearching();
		if (!Paused()) KeepGuarding();
		if (hurrying && (Paused() || Fighting())) hurrying = false;
		Hints();
		Tips(moving ? seconds : 0);
		NoticeEmptyQuivers();
	}

	void World::Draw()
	{
		if (WindowLayer().Active()) return;
		// The strip clears what's under it, even where it's see-through.
		Hud::Draw();
		targets.Draw(highlight);
	}

}
}
