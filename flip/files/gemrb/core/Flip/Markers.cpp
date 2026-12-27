// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Game.h"
#include "Interface.h"
#include "Map.h"

#include "Flip/Hud.h"
#include "Flip/Paint.h"
#include "Flip/Targets.h"
#include "GUI/GameControl.h"
#include "Scriptable/Actor.h"
#include "Video/Video.h"

namespace GemRB {
namespace Flip {

	String Target::Prompt() const
	{
		switch (verb) {
			case Verb::Walk:
				return u"Walk here";
			case Verb::Travel:
				return u"Travel";
			case Verb::Select:
				return u"Select: " + name;
			case Verb::Talk:
				return u"Talk: " + name;
			case Verb::Attack:
				return u"Attack: " + name;
			case Verb::Defend:
				return u"Guard: " + name;
			case Verb::Steal:
				return u"Pick pocket: " + name;
			case Verb::Cast:
				return name.empty() ? u"Cast here" : u"Cast: " + name;
			case Verb::Use:
				return name.empty() ? u"Use here" : u"Use: " + name;
			case Verb::Open:
				return name == u"Door" ? u"Open door" : u"Open door: " + name;
			case Verb::Close:
				return u"Close door";
			case Verb::Search:
				return u"Search";
			case Verb::Take:
				return u"Take loot";
			case Verb::Exit:
				if (name == u"Stairs") return u"Take the stairs";
				if (name == u"Inside") return u"Go inside";
				return name == u"Exit" ? name : u"Go to " + name;
			case Verb::Look:
				return u"Look";
			case Verb::Pick:
				return u"Pick lock";
			case Verb::Disarm:
				return u"Disarm";
			default:
				return {};
		}
	}

	Point ScreenPoint(Point world)
	{
		const GameControl* gc = core->GetGameControl();
		Point p = world - gc->Viewport().origin;
		int scale = gc->GetScalePercent();
		return { p.x * 100 / scale, p.y * 100 / scale };
	}

	static constexpr Color gold { 255, 221, 137, 255 };

	// Marks friends who'd be caught in the blast.
	bool Targets::DrawDanger(int scale) const
	{
		const GameControl* gc = core->GetGameControl();
		const Game* game = core->GetGame();
		bool anyone = false;
		for (int i = 1; i <= game->GetPartySize(false); ++i) {
			const Actor* actor = game->FindPC(i);
			if (!actor || actor->GetCurrentArea() != game->GetCurrentArea() || !aim.Endangers(*actor, current.pos)) continue;

			anyone = true;
			int size = std::max(5, (actor->CircleSize2Radius() + 2) * 100 / scale);
			gc->DrawTargetReticle(size, ColorBlack, ScreenPoint(actor->DrawnPos()), 1);
			gc->DrawTargetReticle(size, dangerColor, ScreenPoint(actor->DrawnPos()));
		}
		return anyone;
	}

	void Targets::Draw(bool highlight) const
	{
		GameControl* gc = core->GetGameControl();
		Map* map = core->GetGame()->GetCurrentArea();
		int scale = gc->GetScalePercent();
		if (aim.mode == TargetMode::Cast) {
			const Actor* actor = map->GetActorByGlobalID(source);
			bool danger = DrawDanger(scale);
			if (actor) aim.Draw(ScreenPoint(actor->DrawnPos()), ScreenPoint(current.pos), scale, danger);
		}

		if (current.id) {
			auto* target = map->GetScriptableByGlobalID(current.id);
			if (target && map->IsVisible(current.pos)) {
				const Actor* actor = Scriptable::As<Actor>(target);
				int size = actor ? actor->CircleSize2Radius() + 2 : 6;
				if (!actor || actor->ValidTarget(gc->targetTypes)) {
					Point p = ScreenPoint(actor ? actor->DrawnPos() : current.pos);
					size = std::max(5, size * 100 / scale);
					// Something just out of sight is marked at the edge, or beside the party.
					Size screen = VideoDriver->GetScreenSize();
					int margin = 2 * size + 4;
					p.x = Clamp(p.x, margin, screen.w - Hud::partyWidth - size);
					p.y = Clamp(p.y, margin, screen.h - margin);
					gc->DrawTargetReticle(size, ColorBlack, p, 1);
					gc->DrawTargetReticle(size, gold, p);
				}
			}
		}

		if (!highlight) return;
		constexpr int height = 50;
		for (auto target = nearby.begin(); target != nearby.end(); ++target) {
			if (target->name.empty() || !map->IsVisible(target->pos)) continue;
			// A house has both a door and a way in, and needs its name once.
			bool named = std::any_of(nearby.begin(), target, [&](const Target& other) {
				return other.name == target->name && Distance(other.pos, target->pos) < 100;
			});
			if (named) continue;

			auto* object = map->GetScriptableByGlobalID(target->id);
			const Actor* actor = Scriptable::As<Actor>(object);
			Point feet = actor ? actor->DrawnPos() : target->pos;
			FloatName(object, target->name, feet, height, target->enemy ? Paint::Colors::Poor : ColorWhite);
		}
	}

}
}
