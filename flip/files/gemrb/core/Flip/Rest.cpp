// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Rest.h"

#include "Interface.h"

#include "Flip/Flip.h"
#include "GUI/GUIAnimation.h"
#include "GUI/GameControl.h"
#include "GUI/MapControl.h"
#include "GUI/Window.h"

namespace GemRB {
namespace Flip {

	static bool stirred = true;
	static tick_t stirredAt = 0;
	static tick_t drawnAt = 0;
	static Region drawnView;
	static bool pulsing = false;
	static uint8_t drawnStep = 0;

	void Stir()
	{
		stirred = true;
	}

	void Animates(const View& view)
	{
		// These two always say so, whether anything changed or not.
		if (dynamic_cast<const GameControl*>(&view) || dynamic_cast<const MapControl*>(&view)) return;
		Stir();
	}

	void Pulse()
	{
		pulsing = true;
	}

	Unseen::Unseen(bool outOfView)
		: outOfView(outOfView), stirredBefore(stirred), pulsingBefore(pulsing)
	{}

	Unseen::~Unseen()
	{
		if (!outOfView) return;
		stirred = stirredBefore;
		pulsing = pulsingBefore;
	}

	bool Resting(tick_t now)
	{
		if (!Enabled()) return false;

		constexpr tick_t patience = 1000;
		constexpr tick_t interval = 200;

		// The main menu has no world.
		const GameControl* gc = core->GetGameControl();
		if (gc) {
			bool frozen = gc->GetDialogueFlags() & DF_FREEZE_SCRIPTS;
			if (!frozen || core->InCutSceneMode() || core->timer.IsFading() || gc->Viewport() != drawnView) Stir();
			drawnView = gc->Viewport();
		}

		if (stirred) stirredAt = now;
		stirred = false;
		bool pulsed = pulsing && GlobalColorCycle.Step() != drawnStep;
		if (now >= stirredAt + patience && now < drawnAt + interval && !pulsed) return true;

		drawnAt = now;
		pulsing = false;
		drawnStep = GlobalColorCycle.Step();
		return false;
	}

	bool HidesWorld(const std::deque<Window*>& windows, const Size& screen)
	{
		bool big = false;
		int covered = 0; // from the left
		for (bool more = true; more;) {
			more = false;
			for (const Window* window : windows) {
				const Region& frame = window->Frame();
				int right = frame.x + frame.w;
				if (!window->IsVisible() || frame.h < screen.h || frame.x > covered || right <= covered) continue;
				covered = right;
				big = big || (window->IsOpaque() && frame.w >= screen.w / 2);
				more = true;
			}
		}
		return big && covered >= screen.w;
	}

}
}
