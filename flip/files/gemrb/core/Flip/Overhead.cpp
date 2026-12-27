// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// What people say over their heads, in cutscenes and in passing. The game draws
// it too small, and shrinks it further when the camera is zoomed out.

#include "Interface.h"

#include "Flip/Flip.h"
#include "Flip/Hud.h"
#include "Flip/Paint.h"
#include "Flip/Rest.h"
#include "Flip/Targets.h"
#include "GUI/GameControl.h"
#include "GUI/WindowManager.h"

#include <list>

namespace GemRB {
namespace Flip {

	using Paint::Type;

	struct FloatingText {
		const void* source = nullptr;
		String text;
		Paint::Canvas canvas;
		Size size;
		Point head; // on the screen
		uint8_t strength = 0;
		bool current = false; // the game still shows it
	};

	// Never destroyed, because the video driver goes away before it would be.
	static auto& texts = *new std::list<FloatingText>;

	static void PaintText(FloatingText& floating, Type type, Color color)
	{
		constexpr int widest = 330;
		const int sides = type == Type::Read ? 9 : 6;
		std::vector<String> lines = Paint::Wrap(type, floating.text, widest);
		int width = 0;
		for (const String& line : lines) width = std::max(width, Paint::Width(type, line));

		color.a = 255;
		floating.size = Size(width + 2 * sides, int(lines.size()) * Paint::LineHeight(type) + 4);
		floating.canvas.Paint(Region(Point(), floating.size), [&] {
			Paint::Plate(Region(Point(), floating.size), 8, Paint::Colors::Shade);
			int top = 2;
			for (const String& line : lines) {
				int left = (floating.size.w - Paint::Width(type, line)) / 2;
				Paint::Text(type, Point(left, top), line, color);
				top += Paint::LineHeight(type);
			}
		});
	}

	static void Float(const void* source, const String& text, Type type, const Point& feet, int height, const Color& color)
	{
		auto known = std::find_if(texts.begin(), texts.end(), [source](const FloatingText& other) { return other.source == source; });
		if (known == texts.end()) {
			known = texts.emplace(texts.end());
			known->source = source;
		}
		if (known->text != text) {
			known->text = text;
			PaintText(*known, type, color);
		}

		known->head = ScreenPoint(feet - Point(0, height));
		known->strength = color.a;
		known->current = true;
	}

	void FloatText(const void* source, const String& text, const Point& feet, int height, const Color& color)
	{
		Float(source, text, Type::Read, feet, height, color);
	}

	void FloatName(const void* source, const String& name, const Point& feet, int height, const Color& color)
	{
		Float(source, name, Type::Label, feet, height, color);
	}

	// Over the head, but always whole, and never over what somebody else says.
	static Region Place(const FloatingText& floating, const std::vector<Region>& taken)
	{
		constexpr int margin = 6;
		Size screen = VideoDriver->GetScreenSize();
		int right = screen.w - margin - (WorldLayer().Active() ? Hud::partyWidth : 0);

		Region place(floating.head - Point(floating.size.w / 2, floating.size.h), floating.size);
		place.x = Clamp(place.x, margin, std::max(margin, right - place.w));
		place.y = Clamp(place.y, margin, std::max(margin, screen.h - margin - place.h));

		auto blocker = [&] {
			return std::find_if(taken.begin(), taken.end(), [&](const Region& other) { return other.IntersectsRegion(place); });
		};
		int start = place.y;
		for (auto other = blocker(); other != taken.end(); other = blocker()) place.y = other->y - place.h - 2;
		if (place.y >= margin) return place;

		place.y = start;
		for (auto other = blocker(); other != taken.end(); other = blocker()) place.y = other->y + other->h + 2;
		return place;
	}

	void DrawFloatingTexts()
	{
		texts.remove_if([](const FloatingText& floating) { return !floating.current; });
		if (texts.empty() || Hud::IsBehindWindow()) return;

		Region screen(Point(), VideoDriver->GetScreenSize());
		int light = 255 - core->GetWindowManager()->FadeColor.a;
		std::vector<Region> taken = Hud::Taken();
		for (FloatingText& floating : texts) {
			floating.current = false;
			if (!screen.PointInside(floating.head + Point(0, 40))) continue;

			Region place = Place(floating, taken);
			taken.push_back(place);
			floating.canvas.MoveTo(place.origin);
			floating.canvas.Show(floating.strength * light / 255);
			if (floating.strength < 255) Stir();
		}
	}

}
}
