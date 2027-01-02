// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ie_stats.h"

#include "Dialog.h"
#include "DialogHandler.h"
#include "DialogMgr.h"
#include "GameData.h"
#include "Interface.h"
#include "Map.h"
#include "PluginMgr.h"
#include "Projectile.h"
#include "ProjectileServer.h"
#include "ScriptEngine.h"
#include "TileMap.h"

#include "Flip/Place.h"
#include "GUI/GameControl.h"
#include "GUI/TextArea.h"
#include "GameScript/GameScript.h"
#include "Scriptable/Container.h"
#include "Scriptable/Door.h"
#include "Scriptable/InfoPoint.h"

#include <fstream>

namespace GemRB {
namespace Flip {

	static bool restoringDialogue = false;
	static std::vector<int> replies;
	static unsigned int continueButton = 0; // or the one that ends the conversation

	bool RestoringDialogue()
	{
		return restoringDialogue;
	}

	void RememberReplies(const std::vector<SelectOption>& options)
	{
		replies.clear();
		for (const auto& option : options) replies.push_back(option.value);
		continueButton = core->GetGameControl()->GetDialogueFlags() & (DF_OPENCONTINUEWINDOW | DF_OPENENDWINDOW);
	}

	int RestoreReplies(const DialogState& state, std::vector<SelectOption>& options)
	{
		for (int choice : replies) {
			options.emplace_back(choice, core->GetString(state.transitions.at(choice)->textStrRef));
		}
		return options.size() + (continueButton ? 1 : 0);
	}

	// Saved games keep the results of actions, not the work still to do. A script
	// can already have set a quest flag, for example, but not yet have started the
	// conversation that follows. This adds that work, in the order GemRB loads
	// things, before any script runs.
	//
	// The same code reads and writes, so the two can't disagree about the layout.
	class Continuation {
		std::fstream file;
		const bool reading;
		Game& game = *core->GetGame();
		GameControl& gc = *core->GetGameControl();

		void Bytes(void* data, size_t count)
		{
			if (reading)
				file.read(static_cast<char*>(data), count);
			else
				file.write(static_cast<char*>(data), count);
		}

		template<class T>
		void Field(T& value)
		{
			static_assert(std::is_trivially_copyable<T>::value, "write the individual fields instead");
			Bytes(&value, sizeof(value));
		}

		template<class T>
		void Check(T expected)
		{
			T value = expected;
			Field(value);
			if (value != expected) throw std::runtime_error("different game objects");
		}

		unsigned int Count(size_t count)
		{
			unsigned int n = count;
			Field(n);
			if (n > 65535) throw std::runtime_error("invalid list size");
			return n;
		}

		void Fields() {}

		template<class T, class... Rest>
		void Fields(T& first, Rest&... rest)
		{
			Field(first);
			Fields(rest...);
		}

		// Casting already spent the slot. Keep undelivered effects with their
		// caster and the rolls the engine has already made.
		void Payload(Effect& fx)
		{
			Fields(fx.Opcode, fx.Target, fx.Power, fx.Parameter1, fx.Parameter2);
			Fields(fx.TimingMode, fx.unknown2, fx.Resistance, fx.Duration);
			Fields(fx.ProbabilityRangeMax, fx.ProbabilityRangeMin, fx.resources);
			Fields(fx.DiceThrown, fx.DiceSides, fx.SavingThrowType, fx.SavingThrowBonus);
			Fields(fx.IsVariable, fx.IsSaveForHalfDamage, fx.PrimaryType, fx.JeremyIsAnIdiot);
			Fields(fx.MinAffectedLevel, fx.MaxAffectedLevel, fx.Parameter3, fx.Parameter4, fx.Parameter5, fx.Parameter6);
			Fields(fx.Source, fx.Pos, fx.SourceType, fx.SourceRef, fx.SourceFlags, fx.Projectile, fx.InventorySlot);
			Fields(fx.CasterLevel, fx.FirstApply, fx.SecondaryType, fx.SecondaryDelay, fx.CasterID, fx.RandomValue, fx.SpellLevel);
		}

		void Timers(std::map<ieDword, ieDword>& timers)
		{
			auto count = Count(timers.size());
			if (reading) {
				timers.clear();
				for (unsigned int i = 0; i < count; ++i) {
					ieDword id = 0;
					Field(id);
					Field(timers[id]);
				}
			} else {
				for (auto entry : timers) {
					auto id = entry.first;
					Fields(id, entry.second);
				}
			}
		}

		void Missile(std::unique_ptr<Projectile>& missile, Map* area)
		{
			ieWord type = reading ? 0 : missile->GetType();
			Field(type);
			if (reading) missile = core->GetProjectileServer()->GetProjectileByIndex(type);
			if (!missile) throw std::runtime_error("missing projectile");
			auto& pro = *missile;
			Check(pro.GetName());
			Check(bool(pro.Extension));
			Fields(pro.Caster, pro.Level, pro.ExtFlags, pro.Speed, pro.Range, pro.state);
			Fields(pro.Origin, pro.Pos, pro.Destination, pro.Target, pro.FakeTarget);
			Fields(pro.bend, pro.pathcounter, pro.successSpell, pro.failureSpell);
			Timers(pro.lineTargets);

			auto count = Count(pro.effects.GetEffectsCount());
			auto it = pro.effects.GetFirstEffect();
			for (unsigned int i = 0; i < count; ++i) {
				if (reading) {
					auto fx = std::make_unique<Effect>();
					Payload(*fx);
					pro.effects.AddEffect(std::move(fx));
				} else {
					Payload(*pro.effects.GetNextEffect(it));
				}
			}

			// A lightning bolt spares everybody in front of its target. The way
			// that's left starts here, so only keep how much of it is harmless.
			size_t harmless = 0;
			if (!reading && pro.firstHit > pro.path.currentStep) harmless = pro.firstHit - pro.path.currentStep;
			Field(harmless);

			if (reading && area) {
				pro.area = area;
				if (pro.state != ProjectileState::NEW) {
					// Recreate graphics, not the other missiles in a volley.
					auto flags = pro.ExtFlags;
					pro.ExtFlags &= ~(PEF_ITERATION | PEF_TEXT);
					pro.Setup();
					pro.ExtFlags = flags;
				}
				if (pro.state == ProjectileState::NEW || pro.state == ProjectileState::TRAVELLING) {
					pro.NextTarget(pro.Destination);
					pro.firstHit = harmless;
				}
			}

			Fields(pro.extensionDelay, pro.extensionExplosionCount, pro.extensionTargetCount, pro.duration);
		}

		void Missiles(Map& map)
		{
			// The saved area already has the waiting traps, and a missile that hit
			// has already done its work.
			if (reading) {
				auto count = Count(0);
				for (unsigned int i = 0; i < count; ++i) {
					std::unique_ptr<Projectile> missile;
					Missile(missile, &map);
					map.AddProjectile(std::move(missile));
				}
			} else {
				auto pending = [](const std::unique_ptr<Projectile>& pro) {
					return pro->state == ProjectileState::NEW || pro->state == ProjectileState::TRAVELLING ||
						pro->state == ProjectileState::EXPLODING || pro->state == ProjectileState::EXPLODING_AGAIN;
				};
				Count(std::count_if(map.projectiles.begin(), map.projectiles.end(), pending));
				for (auto& pro : map.projectiles) {
					if (pending(pro)) Missile(pro, &map);
				}
			}
		}

		void Command(Holder<Action>& command)
		{
			if (reading) command = Action::MakeAction();
			Action& action = *command;
			Field(action.actionID);
			if (action.actionID >= MAX_ACTIONS) throw std::runtime_error("invalid action");
			Fields(action.flags, action.int0Parameter, action.int1Parameter, action.int2Parameter);
			Fields(action.pointParameter, action.string0Parameter, action.string1Parameter);

			for (auto& obj : action.objects) {
				bool present = bool(obj);
				Field(present);
				if (!present) continue;
				if (reading) obj = MakeHolder<Object>();
				Fields(obj->objectFields, obj->objectFilters, obj->objectRect.origin, obj->objectRect.size, obj->objectName);
			}
		}

		void Script(Scriptable& s)
		{
			Check(s.Type);
			Fields(s.globalID, s.InternalFlags, s.objects);
			Fields(s.Ticks, s.AdjustedTicks, s.ScriptTicks, s.IdleTicks, s.TriggerCountdown, s.WaitCounter);
			Fields(s.AuraCooldown, s.SpellHeader, s.SpellResRef, s.InterruptCasting);
			Fields(s.UnselectableTimer, s.UnselectableType);

			for (auto& script : s.Scripts) {
				size_t block = script ? script->lastResponseBlock : size_t(-1);
				Field(block);
				if (reading && script) script->lastResponseBlock = block;
			}

			// The saved area keeps its own variables, but not those of its doors,
			// containers and triggers, which can be the only record of a quest step.
			if (s.Type != ST_ACTOR && s.Type != ST_AREA && s.Type != ST_GLOBAL) {
				auto count = Count(s.locals.size());
				if (reading) {
					for (unsigned int i = 0; i < count; ++i) {
						ieVariable key;
						Field(key);
						Field(s.locals[key]);
					}
				} else {
					for (auto key : s.locals.keys()) Fields(key, s.locals[key]);
				}
			}

			Timers(s.scriptTimers);
			s.triggers.resize(Count(s.triggers.size()), TriggerEntry(0));
			for (auto& trigger : s.triggers) Field(trigger);

			Fields(s.CurrentActionState, s.CurrentActionTarget, s.CurrentActionInterruptible, s.CurrentActionTicks);
			bool running = bool(s.CurrentAction);
			Field(running);
			if (reading) s.CurrentAction.reset();
			if (running) Command(s.CurrentAction);

			// AddAction would execute instant actions again, out of order.
			s.actionQueue.resize(Count(s.actionQueue.size()));
			for (auto& action : s.actionQueue) Command(action);
		}

		void Creature(Actor& actor)
		{
			Check(actor.GetScriptName());
			Script(actor);

			// Loading can cut hit points down to the maximum without bonuses, for
			// example for a dead companion.
			Fields(actor.BaseStats[IE_HITPOINTS], actor.Modified[IE_HITPOINTS], actor.Modified[IE_MAXHITPOINTS]);
			Field(actor.Timers);
			Fields(actor.LastDamageType, actor.LastDamage, actor.attackcount, actor.attacksperround);

			// Everybody loads standing, which for an ankheg means in its tunnel,
			// where nobody can aim at it. It only leaves that by emerging.
			if (actor.IsAnkheg()) {
				unsigned int stance = actor.GetStance();
				Field(stance);
				if (reading && stance != IE_ANI_AWAKE && stance != IE_ANI_HEAD_TURN) {
					actor.SetStanceDirect(IE_ANI_EMERGE);
					actor.SetStanceDirect(stance);
				}
			}

			bool attacking = bool(actor.attackProjectile);
			Field(attacking);
			if (attacking) {
				Missile(actor.attackProjectile, nullptr);
				if (reading) actor.SetStance(actor.AttackStance);
			}
			Fields(actor.TalkCount, actor.InteractCount);

			bool moving = actor.HasMovementInProgress();
			Field(moving);
			if (moving) {
				Point destination = actor.Destination;
				Field(destination);
				if (reading && actor.GetCurrentArea()) actor.WalkTo(destination, actor.InternalFlags & IF_RUNFLAGS);
			}
		}

		void Area(Map& map)
		{
			Script(map);
			Check(map.VisibleBitmap.Bytes());
			Bytes(map.VisibleBitmap.data(), map.VisibleBitmap.Bytes());
			map.sight.Disturb();
			Field(map.hostilesVisible);

			Check(map.GetActorCount(false));
			for (Actor* actor : map.GetAllActors()) {
				if (!actor->Persistent()) Creature(*actor);
			}

			const auto& tiles = *map.GetTileMap();
			Check(tiles.GetDoorCount());
			for (auto& door : tiles.GetDoors()) Script(*door);
			Check(tiles.GetContainerCount());
			for (auto& container : tiles.GetContainers()) Script(*container);
			Check(tiles.GetInfoPointCount());
			for (auto& point : tiles.GetInfoPoints()) Script(*point);
		}

		void Party()
		{
			Field(game.SelectedSingle);
			auto count = Count(game.selected.size());
			if (reading) game.SelectActor(nullptr, false, SELECT_QUIET);
			for (unsigned int i = 0; i < count; ++i) {
				ScriptID id = reading ? 0 : game.selected[i]->GetGlobalID();
				Field(id);
				if (!reading) continue;
				Actor* actor = game.GetActorByGlobalID(id);
				if (actor) game.SelectActor(actor, true, SELECT_QUIET);
			}
			if (reading) core->SetEventFlag(EF_SELECTION);

			// Dragging has already removed the item. Keep it out of the live
			// inventories in case spruce cancels, then stow it exactly once.
			const auto* drag = core->GetDraggedItem();
			bool carrying = drag != nullptr;
			Field(carrying);
			if (!carrying) return;

			CREItem item;
			if (!reading) item = *drag->item;
			Field(item);
			if (reading) {
				Actor* actor = game.GetSelectedPCSingle(true);
				if (!actor) actor = game.GetPC(0, true);
				auto* copy = new CREItem(item);
				if (actor->inventory.AddSlotItem(copy, SLOT_ONLYINVENTORY) != ASI_SUCCESS) {
					game.GetCurrentArea()->AddItemToLocation(actor->Pos, copy);
				}
			}
		}

		void Dialogue()
		{
			auto& handler = *gc.dialoghandler;
			Fields(handler.speakerID, handler.targetID, handler.originalTargetID, handler.prevViewPortLoc);
			ResRef name;
			int state = -1;
			if (!reading && handler.dlg && handler.ds) {
				name = handler.dlg->resRef;
				const auto& states = handler.dlg->initialStates;
				auto it = std::find(states.begin(), states.end(), handler.ds);
				if (it != states.end()) state = it - states.begin();
			}
			Fields(name, state);
			if (state < 0) throw std::runtime_error("no dialogue state");

			Field(continueButton);
			auto option = core->GetDictionary().Get("DialogOption", 0);
			Field(option);
			replies.resize(Count(replies.size()));
			for (int& reply : replies) Field(reply);
			ieStrRef line = reading ? ieStrRef::INVALID : handler.ds->StrRef;
			Field(line);
			if (!reading) return;

			// InitDialog would search for the *first* valid state again, taking
			// the new talk count and globals into account. Open this page directly.
			auto* speaker = handler.GetSpeaker();
			auto* target = handler.GetTarget();
			auto dm = GetImporter<DialogMgr>(IE_DLG_CLASS_ID);
			if (!speaker || !target || !dm || !dm->Open(gamedata->GetResourceStream(name, IE_DLG_CLASS_ID))) {
				throw std::runtime_error("missing dialogue or participants");
			}

			handler.dlg = dm->GetDialog();
			auto page = handler.dlg ? handler.dlg->GetState(state) : nullptr;
			if (!page || page->StrRef != line || (continueButton && unsigned(option) >= page->transitionsCount)) {
				throw std::runtime_error("dialogue changed");
			}
			for (int reply : replies) {
				if (unsigned(reply) >= page->transitionsCount) throw std::runtime_error("reply missing");
			}

			handler.dlg->resRef = name;
			handler.initialState = state;
			handler.SetSpeaker(speaker);
			handler.SetTarget(target);

			core->ToggleViewsEnabled(false, "NOT_DLG");
			core->GetDictionary().Set("DialogChoose", -3);
			core->GetDictionary().Set("DialogOption", option);
			gc.SetDialogueFlags(DF_IN_DIALOG | DF_FREEZE_SCRIPTS | continueButton, BitOp::SET);
			auto gui = core->GetGUIScriptEngine();
			gui->RunFunction("GUIWORLD", "DialogStarted");
			restoringDialogue = true;
			bool opened = handler.DialogChoose(-1);
			restoringDialogue = false;

			if (!opened) throw std::runtime_error("cannot reopen dialogue");
			if (!continueButton) gui->RunFunction("GUIWORLD", "NextDialogState");
		}

	public:
		Continuation(const path_t& path, bool read)
			: reading(read)
		{
			file.exceptions(std::ios::badbit | std::ios::failbit);
			file.open(path, std::ios::binary | (reading ? std::ios::in : std::ios::out));

			Check(game.CurrentArea);
			ieDword time = game.GameTime;
			Field(time);
			if (reading) game.GameTime = time;
			Fields(game.CombatCounter, game.BanterBlockTime, game.StateOverrideTime);
			int stopped = game.RemainingTimestop();
			Field(stopped);
			ScriptID stopper = game.GetTimestopOwner() ? game.GetTimestopOwner()->GetGlobalID() : 0;
			Field(stopper);

			// Scripts, orders and effects point at creatures by ID, so everyone keeps
			// theirs, and new creatures get later ones.
			auto last = Scriptable::globalActorCounter;
			Field(last);
			Scriptable::globalActorCounter = std::max(last, Scriptable::globalActorCounter);
			Script(game);

			auto maps = Count(game.GetLoadedMapCount());
			std::vector<Map*> areas;
			for (unsigned int i = 0; i < maps; ++i) {
				ResRef name;
				if (!reading) name = game.GetMap(i)->GetScriptRef();
				Field(name);
				Map* map = reading ? game.GetMap(name, false) : game.GetMap(i);
				if (!map) throw std::runtime_error("missing area");
				areas.push_back(map);
				Area(*map);
			}

			Check(game.GetPartySize(false));
			for (int i = 0; i < game.GetPartySize(false); ++i) Creature(*game.GetPC(i, false));
			Check(game.GetNPCCount());
			for (int i = 0; i < game.GetNPCCount(); ++i) Creature(*game.GetNPC(i));

			// A missile can be aimed at anyone, so everyone needs their ID first.
			for (Map* area : areas) Missiles(*area);
			if (reading && stopped > 0) game.TimeStop(game.GetActorByGlobalID(stopper), time + stopped);
			Party();

			// A scene that was playing carries on.
			auto* map = game.GetCurrentArea();
			bool scene = core->InCutSceneMode(false);
			Field(scene);
			if (scene) {
				auto* runner = core->GetCutSceneRunner();
				ScriptID id = runner ? runner->GetGlobalID() : 0;
				Field(id);
				if (reading) {
					core->SetCutSceneMode(true);
					core->SetCutSceneRunner(map->GetScriptableByGlobalID(id));
				}
			}

			bool dialogue = gc.InDialog();
			Field(dialogue);
			if (dialogue)
				Dialogue();
			else if (reading)
				core->SetPause(scene ? PauseState::Off : PauseState::On, PF_FORCED);

			if (reading) PrepareDrawing();
			file.close();
		}

		static void PrepareDrawing()
		{
			auto* map = core->GetGame()->GetCurrentArea();
			map->GenerateQueues();
			map->SortQueues();
		}
	};

	void PrepareDrawing()
	{
		Continuation::PrepareDrawing();
	}

	bool TransferContinuation(const std::string& path, bool reading)
	{
		try {
			Continuation state(path, reading);
			return true;
		} catch (const std::exception& error) {
			restoringDialogue = false;
			fprintf(stdout, "Flip: cannot %s continuation: %s\n", reading ? "read" : "write", error.what());
			return false;
		}
	}

}
}
