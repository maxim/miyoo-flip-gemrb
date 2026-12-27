// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// The handheld layer: the Miyoo Flip's buttons, camera, prompts and panels.
// Keep the interface small to limit conflicts with upstream changes.
// Handheld=1 in GemRB.cfg turns it on.

#ifndef FLIP_H
#define FLIP_H

#include "exports.h"

#include "GUI/EventMgr.h"
#include "Strings/String.h"
#include "System/VFS.h"

#include <vector>

namespace GemRB {

class Map;
class Scriptable;
struct SelectOption;

namespace Flip {

	// Named by the labels printed on the Flip.
	enum class Button : uint8_t {
		A,
		B,
		X,
		Y,
		L1,
		R1,
		L2,
		R2,
		L3,
		R3,
		Select,
		Start,
		Up,
		Down,
		Left,
		Right,
		Count
	};

	enum class Stick : uint8_t { Left,
				     Right };

	GEM_EXPORT bool Enabled();
	// Planescape: Torment is a game to read, with its own rules and look.
	bool InTorment();

	// From the video driver. Sticks go from -1 to 1.
	GEM_EXPORT void SetButton(Button button, bool down);
	GEM_EXPORT void SetStick(Stick stick, float x, float y);

	// Everything the game writes in its message log.
	void Message(const String& markup);

	// The last hundred lines or so, newest first.
	GEM_EXPORT String Messages();

	// The next thing someone says in a conversation, and what we can answer.
	void Speech(const Scriptable& speaker, ieStrRef text, const std::vector<SelectOption>& replies);

	// The current page and reply. Zero pages means the dialogue panel isn't open.
	struct Reading {
		int page = 0; // from 1, over everything said so far
		int pages = 0;
		int focus = 0; // on a reply
		int replies = 0;
	};
	GEM_EXPORT Reading Conversation();

	// A GUI script raised an error, which is in the log.
	GEM_EXPORT void ScriptFailed();

	// Whether someone who joins comes along at once, because the whole party does.
	// Torment's first companion does so a minute into the game.
	bool Together();

	// Whoever is selected no longer follows the one they guard.
	GEM_EXPORT void StopGuarding();

	// What someone says over their head, every frame that it shows. The source
	// tells apart two people who say the same thing.
	void FloatText(const void* source, const String& text, const Point& feet, int height, const Color& color);

	// Blacks out what nobody has explored yet, on a map of the area drawn at this
	// size. Covers the given part of the screen.
	void DrawMapFog(const Map& map, const Region& frame, const Size& size);

	// What someone says in a movie, at the bottom of a strip this high.
	constexpr int subtitleHeight = 128;
	GEM_EXPORT void DrawSubtitle(const Size& strip, const String& text);

	// Once per frame: Tick before the game updates, BeforeDraw after it, and Draw
	// on top of everything.
	void Tick(tick_t now);
	void BeforeDraw();
	void Draw();

}
}

#endif
