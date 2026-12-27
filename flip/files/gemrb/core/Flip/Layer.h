// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_LAYER_H
#define FLIP_LAYER_H

#include "Flip/Flip.h"

#include <array>

namespace GemRB {
namespace Flip {

	struct StickPosition {
		float x = 0;
		float y = 0;

		bool Centered() const { return x == 0 && y == 0; }
	};

	struct Pad {
		std::array<bool, size_t(Button::Count)> down {};
		StickPosition left;
		StickPosition right;

		bool Down(Button button) const { return down[size_t(button)]; }
	};

	inline bool IsDirection(Button button)
	{
		return button >= Button::Up && button <= Button::Right;
	}

	// Moves the view over the area.
	void LookAround(StickPosition direction, float seconds);

	// One kind of screen, and what the buttons do there. The first active layer
	// gets every button; the rest wait until it's done.
	class Layer {
	public:
		virtual ~Layer() = default;

		virtual bool Active() const = 0;

		// A button either does its job right away in Press, or tells a quick Tap
		// from a longer Hold. Every Hold ends with a Release.
		virtual void Press(Button) {}
		virtual void Tap(Button) {}
		virtual void Hold(Button) {}
		virtual void Release(Button) {}
		// A D-pad direction that stays down, several times a second.
		virtual void Repeat(Button) {}

		virtual void Tick(const Pad&, float /*seconds*/) {}
		virtual void Draw() {}
		// Another layer took over. Buttons still down won't report back here.
		virtual void Leave() {}
	};

	// In order of priority.
	Layer& PanelLayer(); // actions, spells, loot and dialogue
	Layer& WindowLayer(); // the game's own windows: inventory, shops, menus
	Layer& WorldLayer(); // walking around and fighting
	Layer& SceneLayer(); // the game plays a scene by itself

}
}

#endif
