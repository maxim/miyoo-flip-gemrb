// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Tips.h"

#include "Interface.h"

#include "Flip/Hud.h"

namespace GemRB {
namespace Flip {

	static constexpr char shownTips[] = "Flip Tips"; // also in defaults.ini

	static bool Show(Tip tip)
	{
		switch (tip) {
			case Tip::Guide:
				return Hud::Tip({ Button::Select }, u"Hold to see what every button does");
			case Tip::Fight:
				return Hud::Tip({ Button::Y }, u"Pause the fight to give orders");
			case Tip::Orders:
				return Hud::Tip({ Button::Up, Button::Left }, u"Up and down pick a fighter, left and right a target");
			case Tip::Hurry:
				return Hud::Tip({ Button::Y }, InTorment() ? u"Hold to run" : u"Hold to make time run faster");
			case Tip::Everyone:
				return Hud::Tip({ Button::L2, Button::R2 }, u"Hold either to lead everyone again");
			case Tip::Names:
				return Hud::Tip({ Button::L1 }, u"Hold to see the names of everything nearby");
			case Tip::LevelUp:
				return Hud::Tip({ Button::Select }, u"Someone can level up, under Character");
		}
		return false;
	}

	void ShowTip(Tip tip)
	{
		int shown = core->GetDictionary().Get(shownTips, 0);
		int bit = 1 << int(tip);
		if (shown & bit || !Show(tip)) return;

		core->GetDictionary().Set(shownTips, shown | bit);
		core->SaveConfig();
	}

}
}
