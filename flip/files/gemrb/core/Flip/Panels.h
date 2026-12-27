// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// Handheld panels, drawn over the world in large type.

#ifndef FLIP_PANELS_H
#define FLIP_PANELS_H

#include "exports.h"

#include "Flip/Flip.h"
#include "GUI/GUIScriptInterface.h"
#include "Strings/String.h"

#include <set>
#include <vector>

namespace GemRB {
namespace Flip {
	// What the highlight in the game's windows is on, and what the buttons do.
	// They go in the middle of the top, or wherever that window has room for them.
	GEM_EXPORT void SetWindowHint(const String& text, std::vector<std::pair<Button, String>> hints, const Region& room = {});

	// An ability, proficiency or skill in a window, with its tiny buttons that
	// add a point or take one back. All are control numbers.
	struct PointRow {
		ieDword plus;
		ieDword minus;
		ieDword label;
		ieDword name; // a button that describes it, though not every window has them
	};
	GEM_EXPORT void SetPointRows(std::vector<PointRow> rows);

	// Controls of the open window that the D-pad has no reason to stop at.
	GEM_EXPORT void SetPassedBy(std::set<ieDword> controls);

	// Like A, for a script that takes another button to mean the same.
	GEM_EXPORT void PressHighlight();

	// The highlighted control and the controls the D-pad can reach from it.
	struct Highlight {
		ScriptingGroup_t pack; // empty without a window
		ScriptingId window = 0;
		bool reading = false; // a long text covers the window
		long control = -1;
		Region place;
		std::vector<ieDword> reachable; // where the D-pad gets to from there
		std::vector<ieDword> unreachable; // what it should get to, but doesn't
	};
	GEM_EXPORT Highlight FindHighlight();

	namespace Panels {

		enum class Kind {
			Actions, // what this character can do now
			Quick, // the way to every other screen
			Guide, // what the buttons do right now
			Loot,
			Dialogue, // opens by itself when someone speaks
			Keyboard
		};

		void Open(Kind kind);
		void OpenText(const String& title, const String& text); // a page to read
		void Close();
		bool IsOpen();
		// Moves everything lying nearby into the pile that's open.
		GEM_EXPORT void GatherLoot();
		// Once per frame. Drops panels that have nothing left to show.
		void Update();

	}
}
}

#endif
