// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GameData.h"
#include "Interface.h"
#include "Item.h"
#include "Projectile.h"
#include "ProjectileServer.h"
#include "Spell.h"

#include "Flip/Flip.h"
#include "Flip/Targets.h"
#include "GUI/GameControl.h"
#include "Scriptable/Actor.h"
#include "Video/Video.h"

namespace GemRB {
namespace Flip {

	static bool Harms(const Spell& spell, const SPLExtHeader& header)
	{
		if (InTorment()) return !(header.Hostile & 4); // there it means friendly
		return header.Hostile || (spell.Flags & SF_HOSTILE) || spell.ContainsDamageOpcode();
	}

	// Torment's items say nothing about it, but most of them cast a spell.
	static bool TormentItemHarms(const ITMExtHeader& header)
	{
		static EffectRef casts[] = { { "Spell:Cast", -1 }, { "Spell:CastPoint", -1 } };
		static EffectRef harms[] = { { "Damage", -1 }, { "HostileImage", -1 }, { "State:Confused", -1 }, { "State:HoldNoIcon", -1 } };
		auto among = [](const Effect& fx, auto& refs) {
			return std::any_of(std::begin(refs), std::end(refs), [&](EffectRef& ref) {
				return fx.Opcode == EffectQueue::ResolveEffect(ref);
			});
		};

		for (const auto& fx : header.features) {
			if (among(*fx, harms)) return true;
			if (!among(*fx, casts)) continue;
			const Spell* spell = gamedata->GetSpell(fx->Resource);
			if (!spell) continue;
			bool harmful = !spell->ext_headers.empty() && Harms(*spell, spell->ext_headers[0]);
			gamedata->FreeSpell(spell, fx->Resource);
			return harmful;
		}
		return false;
	}

	static bool Harms(const Item& item, const ITMExtHeader& header)
	{
		if (InTorment()) return TormentItemHarms(header);
		return (item.Flags & IE_ITEM_HOSTILE) || header.DamageType || !item.GetDamageOpcodesDetails(&header).empty();
	}

	void Aim::Begin(const GameControl& gc, Actor& actor)
	{
		*this = {};
		mode = gc.GetTargetMode();
		if (mode != TargetMode::Cast) return;

		unsigned int projectile = 0;
		if (gc.spellOrItem < 0) {
			if (gc.spellSlot < 0 || gc.spellSlot >= actor.inventory.GetSlotCount()) return;
			const CREItem* slot = actor.inventory.GetSlotItem(gc.spellSlot);
			if (!slot) return;
			const Item* item = gamedata->GetItem(slot->ItemResRef);
			if (!item) return;
			const ITMExtHeader* header = item->GetExtHeader(gc.spellIndex);
			if (header) {
				reach = header->Range;
				projectile = header->ProjectileAnimation;
				hostile = Harms(*item, *header);
			}
			gamedata->FreeItem(item, slot->ItemResRef);
		} else {
			const Spell* spell = gamedata->GetSpell(gc.spellName);
			if (!spell) return;
			locks = gamedata->GetSpecialSpell(gc.spellName) & SpecialSpell::AreaTarget;
			reach = spell->GetCastingDistance(&actor);
			int level = actor.GetCasterLevel(spell->SpellType);
			const SPLExtHeader* header = spell->GetExtHeader(spell->GetHeaderIndexFromLevel(level));
			if (header) {
				hostile = Harms(*spell, *header);
				projectile = header->ProjectileAnimation;
			}
			gamedata->FreeSpell(spell, gc.spellName);
		}

		// Read the projectile definition, not Spell::GetProjectile: creating
		// the actual spell also applies effects and can spend charges.
		if (!projectile) return;
		auto pro = core->GetProjectileServer()->GetProjectileByIndex(projectile);
		if (!pro || !pro->Extension || (pro->ExtFlags & PEF_WALL) || (pro->Extension->AFlags & PAF_CONE)) return;
		radius = pro->Extension->ExplosionRadius / 16; // same rounding as SecondaryTarget

		int affects = pro->Extension->AFlags & PAF_TARGET;
		bool inverted = pro->Extension->APFlags & APF_INVERT_TARGET;
		careless = hostile && (!affects || (affects != PAF_ENEMY) != inverted);
	}

	bool Aim::Endangers(const Actor& friendly, Point target) const
	{
		return careless && radius && friendly.ValidTarget(GA_NO_DEAD) && WithinRange(&friendly, target, radius);
	}

	static void Ring(Point center, unsigned int feet, int scale, Color color)
	{
		if (!feet || feet > 100) return; // infinite range, e.g. raise dead
		int x = feet * 16 * 100 / scale;
		int y = feet * 12 * 100 / scale;
		// PlotEllipse reserves width * height points, and overflows its
		// error term at spell ranges. Bound the work even at 2x zoom.
		static const auto unit = [] {
			std::array<StickPosition, 129> points;
			for (size_t i = 0; i < points.size(); ++i) {
				float angle = 2 * M_PI * i / (points.size() - 1);
				points[i] = { std::cos(angle), std::sin(angle) };
			}
			return points;
		}();
		std::vector<Point> ring;
		ring.reserve(unit.size());
		for (auto p : unit) {
			ring.emplace_back(center.x + int(std::round(p.x * x)), center.y + int(std::round(p.y * y)));
		}
		VideoDriver->DrawLines(ring, ColorBlack);
		for (auto& p : ring) --p.y;
		VideoDriver->DrawLines(ring, color);
	}

	void Aim::Draw(Point caster, Point target, int scale, bool danger) const
	{
		constexpr Color blue { 119, 205, 236, 255 };
		constexpr Color orange { 255, 185, 83, 255 };
		Ring(caster, reach, scale, blue);
		Ring(target, radius, scale, danger ? dangerColor : orange);
	}

}
}
