// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Flip.h"

#include "Interface.h"

#include "Flip/Clock.h"
#include "Flip/Hud.h"
#include "Flip/Layer.h"
#include "Flip/Panels.h"
#include "Flip/Place.h"
#include "Flip/Rest.h"
#include "Flip/Rescue.h"
#include "GUI/GameControl.h"
#include "GUI/WindowManager.h"

namespace GemRB {
namespace Flip {

	// Past this, a press counts as a hold.
	static constexpr tick_t holdDelay = 240;
	static constexpr tick_t repeatDelay = 320;
	static constexpr tick_t repeatInterval = 90;

	struct Held {
		Layer* layer = nullptr; // got the press, so gets the rest
		tick_t heldFor = 0;
		tick_t repeatAt = 0; // in the same terms as heldFor
		bool reportedHold = false;
	};

	static Pad pad;
	static std::array<Held, size_t(Button::Count)> held;
	static Layer* current = nullptr;
	static tick_t lastTick = 0;

	bool Enabled()
	{
		return core->config.Handheld;
	}

	bool InTorment()
	{
		return core->HasFeature(GFFlags::PST_STATE_FLAGS);
	}

	static Layer* ActiveLayer()
	{
		for (Layer* layer : { &PanelLayer(), &WindowLayer(), &WorldLayer(), &SceneLayer() }) {
			if (layer->Active()) return layer;
		}
		return nullptr;
	}

	static void SwitchLayer()
	{
		Layer* next = ActiveLayer();
		if (next == current) return;

		if (current) current->Leave();
		current = next;
		// A button that opened something shouldn't also act on what it opened.
		for (auto& button : held) button.layer = nullptr;
	}

	void SetButton(Button button, bool down)
	{
		Stir();
		pad.down[size_t(button)] = down;
		Held& state = held[size_t(button)];

		if (down) {
			SwitchLayer();
			state = { current, 0, repeatDelay, false };
			if (current) current->Press(button);
			return;
		}

		Layer* layer = state.layer;
		state.layer = nullptr;
		if (!layer) return;
		if (state.reportedHold) {
			layer->Release(button);
		} else {
			layer->Tap(button);
		}
	}

	void SetStick(Stick stick, float x, float y)
	{
		(stick == Stick::Left ? pad.left : pad.right) = { x, y };
	}

	static void UpdateHeld(tick_t elapsed)
	{
		for (size_t i = 0; i < held.size(); ++i) {
			Held& state = held[i];
			Button button = Button(i);
			state.heldFor += elapsed;

			if (state.layer && !state.reportedHold && state.heldFor >= holdDelay) {
				state.reportedHold = true;
				state.layer->Hold(button);
			}
			// Hold can switch layers, so look again.
			if (state.layer && IsDirection(button) && state.heldFor >= state.repeatAt) {
				state.repeatAt = state.heldFor + repeatInterval;
				state.layer->Repeat(button);
			}
		}
	}

	unsigned int TickInterval(unsigned int ticksPerSec)
	{
		// A tick takes two frames. When those are over a millisecond early, the
		// tick would wait for a third, and everybody would stop for a moment.
		unsigned int length = TickLength(ticksPerSec);
		return Enabled() ? length - length / 10 : length;
	}

	void Tick(tick_t now)
	{
		if (!Enabled()) return;

		frameTime = now;

		WatchPower(now);

		// A slow frame, like a loading screen, shouldn't turn into a leap. A quick
		// tap that happened during one shouldn't turn into a hold either: we only
		// hear that the button is up after this frame.
		tick_t elapsed = std::min<tick_t>(now - lastTick, 100);
		lastTick = now;

		Panels::Update();
		SwitchLayer();
		// A window that closed badly can leave the world without its layer, too.
		Rescue::Tick(!PanelLayer().Active() && !WindowLayer().Active());
		UpdateHeld(elapsed);
		SwitchLayer();
		if (current) current->Tick(pad, elapsed / 1000.0F);

		bool anyDown = std::find(pad.down.begin(), pad.down.end(), true) != pad.down.end();
		if (anyDown || !pad.left.Centered() || !pad.right.Centered()) Stir();
	}

	void BeforeDraw()
	{
		// The game update can show the original bars, like when a talk begins.
		if (Enabled()) Hud::HideGameFrame();
	}

	void Draw()
	{
		if (!Enabled()) return;

		// While one game replaces another, its windows are gone, and nobody else
		// has said where to draw.
		auto lock = core->GetWindowManager()->DrawHUD();

		// The world's prompts stay in view behind a panel.
		if (WorldLayer().Active()) WorldLayer().Draw();
		DrawFloatingTexts();
		for (Layer* layer : { &WindowLayer(), &PanelLayer() }) {
			if (layer->Active()) layer->Draw();
		}
		// The main menu has no world to show them over.
		const GameControl* gc = core->GetGameControl();
		if (!gc || (Rescue::Telling() && !WorldLayer().Active() && !gc->InDialog())) Hud::DrawToasts({ 8, gc ? 44 : 8 }, false);
	}

}
}
