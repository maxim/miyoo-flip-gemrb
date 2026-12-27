// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// What's drawn over the world: hints for the buttons, short messages, the
// party, and the pause sign. The layers say what to show; this decides how.

#ifndef FLIP_HUD_H
#define FLIP_HUD_H

#include "Flip/Flip.h"
#include "Strings/String.h"

#include <vector>

namespace GemRB {
namespace Flip {
	// Under the hints and panels. FloatText says what.
	void DrawFloatingTexts();
	// The same as FloatText, but smaller, because there can be many.
	void FloatName(const void* source, const String& name, const Point& feet, int height, const Color& color);

	namespace Hud {

		struct Hint {
			Button button;
			String text; // like "Talk: Jaheira"

			bool operator==(const Hint& other) const { return button == other.button && text == other.text; }
		};

		// Stays until replaced. The first one is what A does.
		void SetHints(std::vector<Hint> hints);
		const std::vector<Hint>& Hints();
		// A short message that fades by itself.
		void Toast(const String& text);
		// The same, about buttons and for longer. False while another one shows.
		bool Tip(const std::vector<Button>& buttons, const String& text);

		// Whether a window hides the world.
		bool IsBehindWindow();
		constexpr int partyWidth = 62; // along the right edge

		// The game's own frame around the world is only there for its big windows.
		void HideGameFrame();
		void Draw();
		// On their own, for a conversation, which is no time for tips.
		void DrawToasts(Point pen, bool tips);

		// Where the HUD is right now, for text that should keep out of its way.
		std::vector<Region> Taken();

	}
}
}

#endif
