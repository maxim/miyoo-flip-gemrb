// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Tutorial.h"

#include "Flip/Flip.h"

#include <vector>

namespace GemRB {
namespace Flip {

	// Replaces everything from one phrase to the end of the other. Both have to
	// be there, so a few words are enough to touch nothing but the lessons.
	struct Edit {
		const char16_t* from;
		const char16_t* to; // empty if the first phrase is all there is
		const char16_t* ours;
	};

	static const std::vector<Edit> edits = {
		// Welcome
		{ u"To select your character, left", u"such as spells.", u"Walk around with the left stick or the D-pad, and press A to talk." },
		{ u" To talk with the monks left", u"with the monk.", u"" },
		{ u"Also, many different messages", u"right of it.", u"Hold Select to see what every button does." },

		// Talking
		{ u"left-click on one of them", u"", u"press A next to one of them" },
		{ u" If you would like to talk to a h", u"on the character.", u"" }, // GemRB never allows it
		{ u"select a weapon icon", u"on the target", u"press R1, choose Attack, and pick the target with left and right" },

		// Doors and stairs
		{ u"left-clicking on the doorway", u"just inside the door", u"walking up to them and pressing A. Press A again to enter the building" },
		{ u"moving the pointer to", u"right spot", u"walking up to them and pressing A" },

		// Inventory
		{ u"right-clicking on your char", u"portrait", u"pressing X. L2 and R2 switch to another character" },
		{ u" The game always unpauses", u"during combat!", u"" },
		{ u"left-clicking on the quick w", u"combat mode", u"pressing R1, for Actions" },

		// Pausing
		{ u"hitting the space bar", u"clock face", u"pressing Y" },
		{ u"hitting the SPACE BAR", u"clock face", u"pressing Y" },
		{ u", although looking at the inv", u"unpause the game", u"" },
		{ u"pressing the space bar", u"", u"pressing Y" },
		{ u"press the SPACE BAR", u"", u"press Y" },
		{ u"do not use the SPACE BAR, you will", u"", u"never pause, you will" },
		{ u"issue your commands", u"When you", u"up and down pick a fighter, left and right pick a target, and A gives the order. When you" },

		// Fighting
		{ u"Left-clicking within", u"will direct", u"Pick one with L1, and pressing A will direct" },
		{ u"using the Quick Weapons", u"current weapon", u"by pressing R1, for Actions" },
		{ u" (empty quick slot)", u"", u"" },
		{ u"left clicking on the spell", u"Left-click on one", u"pressing R1. Choose one" },
		{ u"using their Spell icons", u"", u"from their Actions" },

		// Magic
		{ u" using the Rest button on the Mage", u"on the left", u", and then rest. Press Select to find Mage spells, Priest spells and Rest" },
		{ u"Select their Cast Spell", u"spells to choose", u"Press R1 for their Actions, choose a spell, and pick your target. Press Y on a spell to make it a favorite, which always comes first" },
		{ u" To cast the quick spell", u"your target.", u"" },
		{ u"right click on its icon in her", u"", u"press X on it in her" },
		{ u"place it in Osprey's Quick", u"make use of it", u"use it from her Actions" },

		// Skills
		{ u"using the icons along", u"screen", u"by pressing R1, for Actions" },
		{ u"paladins have the ability", u"Activating this icon", u"paladins have the ability to Turn Undead. Press R1 to find it. It" },
		{ u"press down on the Skull", u"toolbar", u"press R1 and find it in her Actions" },

		{ u"Journal, click the", u"screen.", u"Journal, press Select and choose it." },
	};

	// Torment's lessons are notes below what Morte and Annah say, and in the
	// descriptions of its first items.
	static const std::vector<Edit> tormentEdits = {
		// Morte
		{ u"To speak to a member of your party", u"wish to speak to", u"To speak to a member of your party, press L1 until you see their name, and then A" },
		{ u"To speak to a party member", u"wish to speak to", u"To speak to a party member, press L1 until you see their name, and then A" },
		{ u"select the journal button", u"quick menu", u"press Select and choose it" },
		{ u"go to the inventory screen (", u"arm yourself", u"press X for the inventory, and Y on the weapon to arm yourself" },
		{ u"right click on them in the inventory screen", u"", u"press X on them there" },
		{ u"Although you can select", u"using the menu", u"To attack, press A next to an enemy. For anybody else, press R1, choose Attack, and pick them with left and right" },
		{ u"Move the cursor over the area", u"missed anything", u"Hold L1 to see the names of everything nearby" },
		{ u"hold down the CTRL Key and left", u"want to run to", u"hold Y while you walk" },
		{ u"either toggle run on", u"want to run to", u"hold Y while you walk" },
		{ u"To use the bandages on yourself", u"your target", u"To use the bandages, press R1, choose them under Items, and pick yourself or somebody else" },

		// Annah
		{ u"select the Stealth icon", u"When selected, you", u"press R1 and choose it under Skills. You" },
		{ u"select the thief skills icon", u"pick pocket icon", u"press R1, choose Thieving under Skills, and pick somebody with left and right" },
		{ u"select the thief skills from", u"pick lock icon", u"walk up to a locked door or container and press A" },
		// Stock Torment puts the period inside the quotes, the Fixpack outside.
		{ u"turn the 'Find/Remove'", u"\"on.\"", u"press R1 and turn on Find traps under Skills." },
		{ u"turn the 'Find/Remove'", u"\"on\"", u"press R1 and turn on Find traps under Skills" },
		{ u"which will be highlighted with your cursor", u"", u"which will be outlined" },
		{ u"select the Thief Skills from", u"trapped area and you", u"walk up to a trapped area and press A. You" },

		// What the Nameless One finds and remembers
		{ u"place them in your inventory", u"information panel", u"press X on them in your inventory" },
		{ u"select the 'Special Abilities' button in the Quick Menu", u"", u"press R1 and find it under Abilities" },
		{ u"left click it to pick it up", u"weapon slot", u"press Y on it in your inventory" },
		{ u"either select the 'Use'", u"world screen", u"press R1 and choose them under Items" },
		{ u"simply double click on the item. You will", u"", u"hold X on the item. You will" },
		{ u"select the attack key (", u"door or chest", u"press R1, choose Attack, and pick the door or chest with left and right" },
		{ u"To change which spell is cast from this item", u"you may cast", u"To choose which spell is cast from this item, press R1 and look under Items" },
		{ u"on the quick item menu on the world screen", u"", u"by pressing R1 and choosing it under Items" },
		{ u"right-click (i.e., \"examine\")", u"", u"press X on" },
		{ u"select the USE button below", u"", u"press A and choose USE" },
		{ u"place it in your quick item slot", u"on Morte", u"press R1, choose it under Items, and pick Morte" },
		{ u"This item must be used from", u"menu", u"To use this item, press R1 and choose it under Items" },
		{ u"click the \"Copy\" button on the item interface", u"", u"press A and choose Copy" },
		{ u"is done through a button on the store screen", u"", u"is done in the store" },
	};

	String Tutorial(String text)
	{
		for (const Edit& edit : InTorment() ? tormentEdits : edits) {
			const String from = edit.from;
			const String to = edit.to;

			size_t start = text.find(from);
			if (start == String::npos) continue;
			size_t end = text.find(to, start + from.length());
			if (end == String::npos) continue;

			text.replace(start, end + to.length() - start, edit.ours);
		}
		return text;
	}

}
}
