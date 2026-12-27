// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Pointer.h"

#include "Interface.h"

#include "GUI/GameControl.h"
#include "GUI/WindowManager.h"
#include "Video/Video.h"

#include <cmath>

namespace GemRB {
namespace Flip {
	namespace Pointer {

		// Pixels per second.
		static constexpr float startSpeed = 170;
		static constexpr float topSpeed = 520;
		static constexpr float fineSpeed = 70;
		static constexpr float speedUpTime = 0.6F;

		static bool shown = false;
		static float x = 0;
		static float y = 0;
		static float pushedFor = 0;

		static void ApplyVisibility()
		{
			// The game's small tooltips would cover objects already named by the HUD.
			auto feedback = shown ? WindowManager::MOUSE_NO_TOOLTIPS : WindowManager::MOUSE_NONE;
			core->GetWindowManager()->SetCursorFeedback(feedback);
			// Cutscenes end by going back to what the config says.
			core->config.MouseFeedback = feedback;
		}

		bool Shown()
		{
			return shown;
		}

		void Show()
		{
			if (shown) return;
			shown = true;
			ApplyVisibility();
		}

		void Hide()
		{
			// Or the circle of whoever it was on would keep pulsing.
			GameControl* gc = core->GetGameControl();
			if (shown && gc) gc->SetLastActor(nullptr);

			shown = false;
			pushedFor = 0;
			ApplyVisibility();
		}

		Point Position()
		{
			return Point(int(x), int(y));
		}

		static void Send(Event&& event)
		{
			core->GetWindowManager()->SendEvent(std::move(event));
		}

		void MoveTo(const Point& pos)
		{
			Size screen = VideoDriver->GetScreenSize();
			x = Clamp<float>(pos.x, 0, screen.w - 1);
			y = Clamp<float>(pos.y, 0, screen.h - 1);
			Send(EventMgr::CreateMouseMotionEvent(Position()));
		}

		void Move(const StickPosition& stick, float seconds, bool fine)
		{
			if (stick.Centered()) {
				pushedFor = 0;
				return;
			}
			Show();
			pushedFor += seconds;

			float speed = fineSpeed;
			if (!fine) {
				float progress = std::min(pushedFor / speedUpTime, 1.0F);
				speed = startSpeed + (topSpeed - startSpeed) * progress;
			}

			// Squaring the push makes small nudges gentler.
			float push = std::hypot(stick.x, stick.y);
			Size screen = VideoDriver->GetScreenSize();
			x = Clamp<float>(x + stick.x * push * speed * seconds, 0, screen.w - 1);
			y = Clamp<float>(y + stick.y * push * speed * seconds, 0, screen.h - 1);
			Send(EventMgr::CreateMouseMotionEvent(Position()));
		}

		void Press(EventButton button, bool down)
		{
			Send(EventMgr::CreateMouseBtnEvent(Position(), button, down));
		}

		void Click(EventButton button)
		{
			Press(button, true);
			Press(button, false);
		}

	}
}
}
