// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef FLIP_WORLD_H
#define FLIP_WORLD_H

#include "Flip/Targets.h"
#include "Flip/Walking.h"
#include "GUI/GameControl.h"

#include <map>

namespace GemRB {
namespace Flip {

	// Walking around and fighting. Orders.cpp, Camera.cpp and World.cpp each
	// hold a part of it.
	class World : public Layer {
	public:
		bool Active() const override;
		void Press(Button) override;
		void Tap(Button) override;
		void Hold(Button) override;
		void Release(Button) override;
		void Repeat(Button) override;
		void Tick(const Pad&, float seconds) override;
		void Draw() override;
		void Leave() override;

		// Sends whoever is selected to a place in this area.
		static void WalkTo(Point place);

	private:
		// Whoever the camera follows, and who acts when the player presses A.
		static Actor* Leader();
		// The previous or next party member, or everyone for 0.
		void Select(int step);
		void Zoom(int step);
		void Camera(Actor* leader, StickPosition pan, bool pushing, float seconds);
		void Act(Actor& leader);
		void Gather(Actor& leader, InfoPoint& exit);
		void CheckExit(Actor& leader);
		// Walking on into a closed door opens it, and into a doorway goes in.
		void Push(Actor& leader, StickPosition direction, float seconds);
		bool Opening(const Actor& leader, StickPosition direction);
		void Open(Actor& leader, Door& door); // or close it
		void KeepSearching();
		void KeepGuarding();
		void Cancel();
		void Hints();
		void Tips(float walked);
		void NoticeEmptyQuivers();
		bool Fighting() const;
		void Stop(); // stop walking
		void Halt(); // stop everything

		Walking walking;
		Targets targets;
		ieDword gathering = 0; // the exit everyone is heading for
		ieDword searcher = 0; // looks for traps again after doing something else
		ieDword pushed = 0; // the door or exit the leader walks into
		float pushedFor = 0; // seconds
		ieDword opening = 0; // the door the leader waits for
		ResRef arrivedIn; // the area
		bool arriving = false; // still where they came in
		tick_t nextGuarding = 0;

		// What the hints on screen were made from.
		String prompt;
		bool hintsActive = false;
		bool hintAiming = false;

		std::map<ieDword, int> quivers; // the slot each archer shoots from

		float walkedFor = 0; // since the game started
		bool entering = true; // the layer just became active
		tick_t enteredAt = 0;
		bool waitForCenter = false; // ignore the stick until it's let go
		bool looking = false; // the camera is away from the party
		bool highlight = false;
		bool fine = false;

		bool pauseOnTap = false; // decided when Y goes down
		bool shortcuts = false; // Select is down
		bool chord = false; // and another button used it

		// The view stays a little behind the leader while he walks.
		struct Trail {
			int pixels = 0; // as last shown
			float remainder = 0;

			int Follow(double leader, int center, float keep);
		};
		Trail trailX;
		Trail trailY;
	};

}
}

#endif
