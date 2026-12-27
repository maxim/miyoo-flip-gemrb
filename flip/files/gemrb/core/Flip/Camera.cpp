// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Interface.h"

#include "Flip/Pointer.h"
#include "Flip/World.h"
#include "Scriptable/Actor.h"
#include "Video/Video.h"

namespace GemRB {
namespace Flip {

	void World::Zoom(int step)
	{
		GameControl* gc = core->GetGameControl();
		// GemRB scales the viewport, not the image: 50 shows twice the detail.
		const unsigned int scales[] = { 155, 125, 100, 80, 65, 50 };
		unsigned int scale = gc->GetScalePercent();
		for (unsigned int stop : scales) {
			if ((step > 0 && stop < scale) || (step < 0 && stop > gc->GetScalePercent())) {
				scale = stop;
				if (step > 0) break;
			}
		}
		if (scale == gc->GetScalePercent()) return;

		Point center = gc->Viewport().Center();
		gc->SetScalePercent(scale, true);
		gc->MoveViewportTo(center, true);
	}

	static int Step(float distance, float& remainder)
	{
		distance += remainder;
		int pixels = int(std::round(distance));
		remainder = distance - pixels;
		return pixels;
	}

	void LookAround(StickPosition direction, float seconds)
	{
		// Fractions of a pixel the view still owes.
		static float remainderX = 0;
		static float remainderY = 0;

		GameControl* gc = core->GetGameControl();
		if (direction.Centered() || core->timer.ViewportIsMoving()) return;

		const float distance = gc->Viewport().w * 0.65f * seconds;
		Point move(Step(direction.x * distance, remainderX), Step(direction.y * distance, remainderY));
		if (!move.IsZero()) gc->MoveViewportTo(gc->Viewport().origin + move, false);
	}

	// How far to move the view on one axis to get closer to the leader.
	int World::Trail::Follow(double leader, int center, float keep)
	{
		float distance = (float(leader - center) + remainder) * keep;
		// While he walks, the distance on the screen has to stay the same to the
		// pixel, or he'd shimmer. So small differences don't count.
		if (std::abs(distance - pixels) > 0.75F) pixels = int(std::round(distance));

		int next = int(std::floor(leader)) - pixels;
		remainder = distance - float(leader - next);
		return next - center;
	}

	void World::Camera(Actor* leader, StickPosition pan, bool pushing, float seconds)
	{
		GameControl* gc = core->GetGameControl();
		// Desktop edge scrolling would double the pan speed and keep
		// moving the camera after the pointer disappears.
		gc->vpVector.reset();
		if (core->timer.ViewportIsMoving()) return;

		if (pushing && pan.Centered()) {
			const Point p = Pointer::Position();
			const Size screen = VideoDriver->GetScreenSize();
			pan.x = int(p.x >= screen.w - 1) - int(p.x <= 0);
			pan.y = int(p.y >= screen.h - 1) - int(p.y <= 0);
		}
		if (!pan.Centered()) {
			looking = true;
			LookAround(pan, seconds);
		} else if (!looking && leader) {
			const Region view = gc->Viewport();
			const Point center = view.Center();
			const Glide::Place place = leader->DrawnPlace();
			float keep = std::exp(-9 * seconds);
			Point move(trailX.Follow(place.x, center.x, keep), trailY.Follow(place.y, center.y, keep));
			if (!move.IsZero()) gc->MoveViewportTo(view.origin + move, false);
		}
	}

}
}
