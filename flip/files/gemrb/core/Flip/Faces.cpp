// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Faces.h"

#include "ie_stats.h"

#include "DataFileMgr.h"
#include "GameData.h"
#include "ImageMgr.h"
#include "Interface.h"

#include "Flip/Paint.h"
#include "Scriptable/Actor.h"

namespace GemRB {
namespace Flip {

	struct Beast {
		String name;
		ResRef picture;
	};

	// Everyone the journal can describe, by their number there.
	static const std::vector<Beast>& Bestiary()
	{
		static const std::vector<Beast> bestiary = [] {
			std::vector<Beast> beasts;
			const DataFileMgr* ini = core->GetBeastsINI();
			int count = ini ? ini->GetKeyAsInt("init", "beastcount", 0) : 0;
			for (int i = 0; i < count; ++i) {
				const std::string section = std::to_string(i);
				ieStrRef name = ieStrRef(ini->GetKeyAsInt(section, "name", -1));
				beasts.push_back({ core->GetString(name), ResRef(ini->GetKeyAsString(section, "imageKnown")) });
			}
			return beasts;
		}();
		return bestiary;
	}

	static ResRef PaintingOf(const Actor& actor)
	{
		const std::vector<Beast>& bestiary = Bestiary();
		const String name = actor.GetName();
		for (const Beast& beast : bestiary) {
			if (beast.name == name) return beast.picture;
		}

		// Otherwise somebody who looks the same. Things that only talk, like a door
		// or a book, look like the very first one, so that doesn't count.
		const DataFileMgr* looks = core->GetResDataINI();
		if (!looks) return {};
		const std::string section = std::to_string(actor.GetStat(IE_ANIMATION_ID) & 0xfff);
		size_t beast = looks->GetKeyAsInt(section, "bestiary", 0);
		return beast && beast < bestiary.size() ? bestiary[beast].picture : ResRef();
	}

	Holder<Sprite2D> Painting(const Actor& actor, const Size& size)
	{
		ResRef name = PaintingOf(actor);
		if (name.IsEmpty()) return nullptr;
		auto image = gamedata->GetResourceHolder<ImageMgr>(name, true);
		auto painting = image ? image->GetSprite2D() : nullptr;
		if (!painting) return nullptr;

		// Nearly all of them have their head up here.
		Region part(45, 10, 192, 192 * size.h / size.w);
		if (!Region(Point(), painting->Frame.size).RectInside(part)) return nullptr;
		return Paint::Scaled(painting, part, size);
	}

	// As in Torment's PortraitWindow.py, where these are the cycles of the picture.
	int Mood(const Actor& actor)
	{
		ieDword state = actor.GetStat(IE_STATE_ID);
		if (state & STATE_DEAD) return 9;
		if (state & (STATE_HELPLESS | STATE_SLEEP | STATE_STUNNED)) return 8;
		if (state & (STATE_PETRIFIED | STATE_FROZEN)) return 7;
		if (state & STATE_PANIC) return 6;
		if (state & STATE_POISONED) return 2;
		if (actor.GetStat(IE_HITPOINTS) < actor.GetStat(IE_MAXHITPOINTS) / 2) return 4;
		return 0;
	}

	Holder<Sprite2D> MoodPortrait(const Actor& actor, int mood)
	{
		return InTorment() ? gamedata->GetBAMSprite(actor.LargePortrait, mood, 0, true) : nullptr;
	}

}
}
