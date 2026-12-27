// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Paint.h"

#include "FontManager.h"
#include "GameData.h"
#include "ImageMgr.h"
#include "Interface.h"

#include "Flip/Layer.h"

#include <cmath>

namespace GemRB {
namespace Flip {
	void DrawSubtitle(const Size& strip, const String& text)
	{
		std::vector<String> lines = Paint::Wrap(Paint::Type::Read, text, strip.w - 40);
		if (lines.empty()) return;

		int width = 0;
		for (const String& line : lines) width = std::max(width, Paint::Width(Paint::Type::Read, line));
		int lineHeight = Paint::LineHeight(Paint::Type::Read);
		int height = lines.size() * lineHeight + 8;
		Region plate((strip.w - width) / 2 - 10, strip.h - height - 6, width + 20, height);
		Paint::Plate(plate, 8, Paint::Colors::Shade);

		int y = plate.y + 4;
		for (const String& line : lines) {
			Paint::Text(Paint::Type::Read, Point((strip.w - Paint::Width(Paint::Type::Read, line)) / 2, y), line);
			y += lineHeight;
		}
	}

	namespace Paint {

		static constexpr Color goldLine { 190, 146, 66, 255 };
		static constexpr Color darkLine { 20, 12, 4, 255 };
		static constexpr Color keyFace { 232, 222, 196, 255 };

		struct Kit {
			std::array<Holder<Font>, size_t(Type::Count)> fonts;
			Holder<Sprite2D> stone; // from the game, so it's missing in some mods
			Color stoneTint;
			int stoneLight = 100; // percent, for a darker picture
		};

		static Holder<Font> LoadFont(const ResRef& name, int size)
		{
			// Fonts from one manager share its size, so each gets its own.
			auto manager = gamedata->GetResourceHolder<FontManager>(name, true, IE_TTF_CLASS_ID);
			return manager ? manager->GetFont(size, NORMAL, false) : core->GetTextFont();
		}

		static const Kit& GetKit()
		{
			// Never destroyed, because the video driver goes away before it would be.
			static const Kit* kit = [] {
				auto loaded = new Kit;
				loaded->fonts[size_t(Type::Label)] = LoadFont("flipbold", 17);
				loaded->fonts[size_t(Type::Read)] = LoadFont("flipread", 21);
				loaded->fonts[size_t(Type::Title)] = LoadFont("flipbold", 23);

				// Torment has no stone. The sheet of old metal behind its own texts is on this one.
				const ResRef picture(InTorment() ? "STMOS" : "STONETEX");
				auto stone = gamedata->GetResourceHolder<ImageMgr>(picture, true);
				if (stone) {
					auto texture = stone->GetSprite2D();
					Region part = InTorment() ? Region(450, 24, 172, 276) : Region(Point(), texture->Frame.size);
					loaded->stone = Scaled(texture, part, VideoDriver->GetScreenSize());
				}
				// Baldur's Gate 1 has grey frames, and the second game brown ones.
				bool grey = core->config.GameType == "bg1";
				loaded->stoneTint = grey ? Color(236, 226, 214, 255) : Color(255, 208, 156, 255);
				if (InTorment()) {
					loaded->stoneTint = ColorWhite;
					loaded->stoneLight = 160;
				}
				return loaded;
			}();
			return *kit;
		}

		static const Font& GetFont(Type type)
		{
			return *GetKit().fonts[size_t(type)];
		}

		int LineHeight(Type type)
		{
			switch (type) {
				case Type::Label:
					return 21;
				case Type::Read:
					return 26;
				default:
					return 29;
			}
		}

		int Width(Type type, const String& text)
		{
			return int(GetFont(type).StringSizeWidth(text, 0));
		}

		std::vector<String> Wrap(Type type, const String& text, int width)
		{
			std::vector<String> lines;
			String line;

			auto finish = [&] {
				lines.push_back(line);
				line.clear();
			};

			size_t pos = 0;
			while (pos < text.length()) {
				size_t end = std::min(text.find_first_of(u" \r\n", pos), text.length());
				String word = text.substr(pos, end - pos);

				if (!word.empty()) {
					String longer = line.empty() ? word : line + u' ' + word;
					if (!line.empty() && Width(type, longer) > width) {
						finish();
						longer = word;
					}
					line = longer;
				}
				if (end < text.length() && text[end] == u'\n') finish();
				pos = end + 1;
			}
			if (!line.empty()) finish();
			return lines;
		}

		String Fit(Type type, const String& text, int width)
		{
			if (Width(type, text) <= width) return text;

			size_t fits = 0;
			GetFont(type).StringSizeWidth(text, width - Width(type, u"…"), &fits);
			return text.substr(0, fits) + u"…";
		}

		int Text(Type type, const Point& pos, const String& text, const Color& color)
		{
			const Font& font = GetFont(type);
			int width = Width(type, text);
			// The font leaves a lot of room above and below its letters.
			int top = pos.y + (LineHeight(type) - font.LineHeight) / 2;
			font.Print(Region(pos.x, top, width + 2, font.LineHeight), text, IE_FONT_SINGLE_LINE, { color, ColorBlack });
			return width;
		}

		static void Stone(const Region& frame, int brightness)
		{
			const Kit& kit = GetKit();
			Color tint = kit.stoneTint;
			brightness = brightness * kit.stoneLight / 100;
			if (!kit.stone) {
				VideoDriver->DrawRect(frame, Color(tint.r * brightness / 400, tint.g * brightness / 400, tint.b * brightness / 400, 255));
				return;
			}

			Region piece(Point(), frame.size);
			for (int left = brightness; left > 0; left -= 100) {
				int part = std::min(left, 100);
				Color light(tint.r * part / 100, tint.g * part / 100, tint.b * part / 100, 255);
				BlitFlags add = left == brightness ? BlitFlags::NONE : BlitFlags::ADD;
				VideoDriver->BlitSprite(kit.stone, piece, frame, BlitFlags::COLOR_MOD | add, light);
			}
		}

		Region Slab(const Region& frame)
		{
			constexpr int edge = 8;
			Region well = frame;
			well.ExpandAllSides(-edge);

			Stone(frame, 130);
			VideoDriver->DrawRect(Region(frame.x, frame.y, frame.w, 1), Color(255, 240, 200, 120), true, BlitFlags::BLENDED);
			VideoDriver->DrawRect(Region(frame.x, frame.y, 1, frame.h), Color(255, 240, 200, 120), true, BlitFlags::BLENDED);
			VideoDriver->DrawRect(Region(frame.x, frame.y + frame.h - 1, frame.w, 1), darkLine);
			VideoDriver->DrawRect(Region(frame.x + frame.w - 1, frame.y, 1, frame.h), darkLine);

			Stone(well, 24);
			VideoDriver->DrawRect(well, goldLine, false);
			well.ExpandAllSides(1);
			VideoDriver->DrawRect(well, darkLine, false);
			well.ExpandAllSides(-2);
			return well;
		}

		// How much of a pixel is inside a rounded box, from 0 to 1.
		static float Coverage(float x, float y, const Region& box, float radius)
		{
			float dx = std::max({ box.x + radius - x, x - (box.x + box.w - radius), 0.0F });
			float dy = std::max({ box.y + radius - y, y - (box.y + box.h - radius), 0.0F });
			return Clamp(radius - std::hypot(dx, dy) + 0.5F, 0.0F, 1.0F);
		}

		void Plate(const Region& frame, int radius, const Color& fill, const Color& border)
		{
			constexpr int thickness = 2;
			Region outer(Point(), frame.size);
			Region inner = outer;
			if (border.a) inner.ExpandAllSides(-thickness);

			auto pixels = static_cast<uint32_t*>(malloc(sizeof(uint32_t) * frame.w * frame.h));
			for (int y = 0; y < frame.h; ++y) {
				for (int x = 0; x < frame.w; ++x) {
					float whole = Coverage(x + 0.5F, y + 0.5F, outer, radius);
					float middle = border.a ? Coverage(x + 0.5F, y + 0.5F, inner, std::max(radius - thickness, 0)) : 1;

					auto mix = [middle](int in, int out) { return uint32_t(in * middle + out * (1 - middle)); };
					uint32_t alpha = mix(fill.a, border.a) * whole;
					pixels[y * frame.w + x] = alpha << 24 | mix(fill.r, border.r) << 16 | mix(fill.g, border.g) << 8 | mix(fill.b, border.b);
				}
			}
			auto plate = VideoDriver->CreateSprite(outer, pixels, PixelFormat::ARGB32Bit());
			VideoDriver->BlitSprite(plate, frame.origin);
		}

		void Rule(const Point& pos, int width)
		{
			VideoDriver->DrawRect(Region(pos, Size(width, 1)), Color(190, 146, 66, 140), true, BlitFlags::BLENDED);
		}

		void Scroll(const Region& track, int first, int shown, int total)
		{
			if (shown >= total) return;

			Region mark = track;
			mark.h = std::max(track.h * shown / total, 16);
			mark.y += (track.h - mark.h) * first / (total - shown);
			VideoDriver->DrawRect(track, Color(0, 0, 0, 110), true, BlitFlags::BLENDED);
			VideoDriver->DrawRect(mark, goldLine);
		}

		Holder<Sprite2D> Scaled(const Holder<Sprite2D>& picture, const Region& part, const Size& size)
		{
			Size full = picture->Frame.size;
			std::vector<Color> source(full.w * full.h);
			auto pixel = picture->GetIterator();
			for (Color& color : source) {
				color = pixel.ReadRGBA();
				++pixel;
			}

			auto target = static_cast<uint32_t*>(malloc(sizeof(uint32_t) * size.w * size.h));
			for (int y = 0; y < size.h; ++y) {
				for (int x = 0; x < size.w; ++x) {
					// Blend the four pixels around this spot.
					float left = Clamp((x + 0.5F) * part.w / size.w - 0.5F, 0.0F, part.w - 1.0F);
					float top = Clamp((y + 0.5F) * part.h / size.h - 0.5F, 0.0F, part.h - 1.0F);
					float red = 0, green = 0, blue = 0, alpha = 0;
					for (int corner = 0; corner < 4; ++corner) {
						int column = std::min(int(left) + corner % 2, part.w - 1);
						int row = std::min(int(top) + corner / 2, part.h - 1);
						float share = (1 - std::fabs(left - column)) * (1 - std::fabs(top - row));
						if (share <= 0) continue;

						const Color& color = source[(part.y + row) * full.w + part.x + column];
						share *= color.a;
						red += color.r * share;
						green += color.g * share;
						blue += color.b * share;
						alpha += share;
					}
					auto channel = [alpha](float sum) { return alpha > 0 ? uint32_t(sum / alpha) : 0; };
					target[y * size.w + x] = uint32_t(std::min(alpha, 255.0F)) << 24 | channel(red) << 16 | channel(green) << 8 | channel(blue);
				}
			}
			return VideoDriver->CreateSprite(Region(Point(), size), target, PixelFormat::ARGB32Bit());
		}

		Holder<Sprite2D> Scaled(const Holder<Sprite2D>& picture, float scale)
		{
			if (!picture) return nullptr;
			Size size = picture->Frame.size;
			return Scaled(picture, Region(Point(), size), Size(std::lround(size.w * scale), std::lround(size.h * scale)));
		}

		void Picture(const Holder<Sprite2D>& picture, const Point& pos, const Color& tint)
		{
			if (!picture) return;
			Region part(Point(), picture->Frame.size);
			// The driver takes the sprite's own offset off again.
			Region target(pos + picture->Frame.origin, part.size);
			VideoDriver->BlitSprite(picture, part, target, BlitFlags::BLENDED | BlitFlags::COLOR_MOD, tint);
		}

		static const char16_t* Name(Button button)
		{
			switch (button) {
				case Button::A:
					return u"A";
				case Button::B:
					return u"B";
				case Button::X:
					return u"X";
				case Button::Y:
					return u"Y";
				case Button::L1:
					return u"L1";
				case Button::R1:
					return u"R1";
				case Button::L2:
					return u"L2";
				case Button::R2:
					return u"R2";
				case Button::L3:
					return u"L3";
				case Button::R3:
					return u"R3";
				case Button::Select:
					return u"Select";
				case Button::Start:
					return u"Start";
				default:
					return u"";
			}
		}

		static int LabelWidth(const String& label)
		{
			return std::max(Width(Type::Label, label) + 14, keyHeight);
		}

		int KeyWidth(Button button)
		{
			return IsDirection(button) ? keyHeight : LabelWidth(Name(button));
		}

		int Key(const Point& pos, const String& label)
		{
			int width = LabelWidth(label);
			bool round = label.length() == 1;
			Plate(Region(pos, Size(width, keyHeight)), round ? keyHeight / 2 : 7, keyFace);
			int left = pos.x + (width - Width(Type::Label, label) + 1) / 2;
			Text(Type::Label, Point(left, pos.y + 1), label, Colors::Ink);
			return width;
		}

		void Hints(Point pen, const std::vector<std::pair<Button, String>>& hints)
		{
			for (const auto& hint : hints) {
				pen.x += Key(pen, hint.first) + 6;
				pen.x += Text(Type::Label, pen + Point(0, 2), hint.second) + 18;
			}
		}

		int Key(const Point& pos, Button button)
		{
			if (!IsDirection(button)) return Key(pos, Name(button));

			// The D-pad, with the arms that matter lit up.
			constexpr int arm = 8;
			bool vertical = button == Button::Up || button == Button::Down;
			Region upright(pos.x + arm, pos.y, arm, 3 * arm);
			Region across(pos.x, pos.y + arm, 3 * arm, arm);
			Plate(vertical ? across : upright, 2, Color(122, 112, 94, 255));
			Plate(vertical ? upright : across, 2, keyFace);
			return 3 * arm;
		}

		void Canvas::Paint(const Region& frame, const std::function<void()>& paint)
		{
			if (buffer && buffer->Size() == frame.size) {
				buffer->Clear();
			} else {
				buffer = VideoDriver->CreateBuffer(Region(Point(), frame.size), Video::BufferFormat::DISPLAY_ALPHA);
			}
			origin = frame.origin;

			VideoDriver->SetScreenClip(nullptr);
			VideoDriver->PushDrawingBuffer(buffer);
			paint();
			VideoDriver->PopDrawingBuffer();
		}

		void Canvas::Show(uint8_t alpha) const
		{
			// The layer we draw on is blended over the world later, so this only
			// copies. Blending twice would darken the edges.
			if (buffer) VideoDriver->BlitVideoBuffer(buffer, origin, BlitFlags::ALPHA_MOD, Color(255, 255, 255, alpha));
		}

		void Canvas::ShowOver() const
		{
			if (buffer) VideoDriver->BlitVideoBuffer(buffer, origin, BlitFlags::BLENDED);
		}

	}
}
}
