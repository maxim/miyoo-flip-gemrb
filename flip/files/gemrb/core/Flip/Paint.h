// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// What the HUD and the panels are drawn with: large type, stone, gold, and
// pictures of the Flip's buttons.

#ifndef FLIP_PAINT_H
#define FLIP_PAINT_H

#include "RGBAColor.h"

#include "Flip/Flip.h"
#include "Strings/String.h"
#include "Video/Video.h"

#include <functional>
#include <vector>

namespace GemRB {
namespace Flip {
	namespace Paint {

		namespace Colors {
			constexpr Color Text { 238, 228, 204, 255 };
			constexpr Color Muted { 172, 157, 128, 255 };
			constexpr Color Gold { 226, 184, 94, 255 };
			constexpr Color Ink { 36, 24, 12, 255 }; // on gold
			constexpr Color Shade { 18, 14, 10, 205 }; // behind text over the world
			constexpr Color Clear { 0, 0, 0, 0 };
			constexpr Color Good { 112, 200, 92, 255 };
			constexpr Color Fair { 238, 190, 62, 255 };
			constexpr Color Poor { 230, 74, 52, 255 };
		}

		enum class Type {
			Label, // 17 px, bold
			Read, // 21 px, for anything longer than a few words
			Title, // 23 px, bold
			Count
		};

		int LineHeight(Type type);
		int Width(Type type, const String& text);
		std::vector<String> Wrap(Type type, const String& text, int width);
		// Shortens what doesn't fit, with an ellipsis.
		String Fit(Type type, const String& text, int width);
		// One line. Returns its width.
		int Text(Type type, const Point& pos, const String& text, const Color& color = Colors::Text);

		// The slab every panel is made of. Returns the dark part to draw in.
		Region Slab(const Region& frame);
		void Plate(const Region& frame, int radius, const Color& fill, const Color& border = Colors::Clear);
		void Rule(const Point& pos, int width);
		// Where a longer list is, along its right edge. Nothing if it all fits.
		void Scroll(const Region& track, int first, int shown, int total);

		// The video driver only copies pictures at their own size, and the game's are
		// too small here. Smooth, but slow: do it once and keep the result.
		Holder<Sprite2D> Scaled(const Holder<Sprite2D>& picture, const Region& part, const Size& size);
		Holder<Sprite2D> Scaled(const Holder<Sprite2D>& picture, float scale);
		void Picture(const Holder<Sprite2D>& picture, const Point& pos, const Color& tint = ColorWhite);

		constexpr int keyHeight = 24;
		int KeyWidth(Button button);
		// A button as it looks on the Flip. Returns its width.
		int Key(const Point& pos, Button button);
		// Any other label, like "Stick", in the same style.
		int Key(const Point& pos, const String& label);
		// What the buttons do, in one row.
		void Hints(Point pen, const std::vector<std::pair<Button, String>>& hints);

		// A picture that keeps what was painted on it, so text and stone are only
		// drawn when they change. Showing it costs one blit.
		class Canvas {
		public:
			void Paint(const Region& frame, const std::function<void()>& paint);
			void Show(uint8_t alpha = 255) const;
			void ShowOver() const; // on a layer that has something there already
			void MoveTo(const Point& pos) { origin = pos; }
			void Drop() { buffer = nullptr; }

		private:
			VideoBufferPtr buffer;
			Point origin;
		};

	}
}
}

#endif
