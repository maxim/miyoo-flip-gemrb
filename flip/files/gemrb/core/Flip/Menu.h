// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// A panel of things to pick from. FlipMenu.py fills it in and hears what was
// picked; the drawing and the buttons are here.

#ifndef FLIP_MENU_H
#define FLIP_MENU_H

#include "exports.h"

#include "Resource.h"

#include "Flip/Flip.h"

namespace GemRB {
namespace Flip {

	struct MenuIcon {
		enum class From { None,
				  Item,
				  Spell,
				  Bam } from = From::None;
		ResRef name;
		int cycle = 0;
		int frame = 0;

		bool operator<(const MenuIcon& other) const
		{
			return std::tie(from, name, cycle, frame) < std::tie(other.from, other.name, other.cycle, other.frame);
		}
	};

	struct MenuEntry {
		String name;
		String note; // a few words more
		String count;
		MenuIcon icon;
		bool dim = false; // can't be picked now
		bool on = false; // already in use
		bool favorite = false;
		std::vector<Button> idle; // these do nothing for it
	};

	struct MenuSection {
		String label;
		std::vector<MenuEntry> entries;
	};

	struct MenuContent {
		String title;
		bool person = false; // the title is a party member, and L2 and R2 go to others
		std::vector<String> tabs;
		int tab = 0;
		bool grid = false; // icons side by side, instead of a list of names
		std::vector<MenuSection> sections;
		int focus = 0; // the entry to start at
		String empty; // instead of the entries when there are none
		String footer;
		bool warn = false; // the footer is bad news
		std::vector<std::pair<Button, String>> hints;
	};

	// Opens a menu, or changes the one that's open.
	GEM_EXPORT void ShowMenu(MenuContent content);

}
}

#endif
