// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Panel.h"
#include "Flip/Panels.h"

namespace GemRB {
namespace Flip {

	using Paint::Type;

	static const Region frame { 16, 12, 608, 456 };
	static constexpr int textWidth = 548;
	static constexpr int shown = 14; // lines

	LongText::LongText(const String& title, const String& text, std::vector<std::pair<Button, String>> hints)
		: title(title), lines(Paint::Wrap(Type::Read, text, textWidth)), hints(std::move(hints))
	{
		// Chapter texts start with empty lines, to scroll in from below.
		auto written = [](const String& line) { return !line.empty(); };
		lines.erase(lines.begin(), std::find_if(lines.begin(), lines.end(), written));
	}

	void LongText::Scroll(Button direction)
	{
		int step = 0;
		switch (direction) {
			case Button::Up:
				step = -2;
				break;
			case Button::Down:
				step = 2;
				break;
			case Button::Left:
				step = 1 - shown;
				break;
			case Button::Right:
				step = shown - 1;
				break;
			default:
				break;
		}
		first = Clamp(first + step, 0, std::max(int(lines.size()) - shown, 0));
		painted = false;
	}

	bool LongText::AtEnd() const
	{
		return first + shown >= int(lines.size());
	}

	void LongText::Draw()
	{
		DimScreen();
		if (!painted) canvas.Paint(frame, [this] { Paint(); });
		painted = true;
		canvas.Show();
	}

	void LongText::Paint() const
	{
		Region well = Paint::Slab(Region(Point(), frame.size));
		Point pen = well.origin + Point(12, 6);
		Paint::Hints(Point(pen.x, well.y + well.h - 29), hints);

		if (!title.empty()) {
			Paint::Text(Type::Title, pen, Paint::Fit(Type::Title, title, textWidth), Paint::Colors::Gold);
			pen.y += Paint::LineHeight(Type::Title) + 4;
			Paint::Rule(pen, well.w - 24);
			pen.y += 4;
		}

		Region track(well.x + well.w - 10, pen.y, 5, shown * Paint::LineHeight(Type::Read));
		Paint::Scroll(track, first, shown, lines.size());
		for (int i = first; i < std::min<int>(first + shown, lines.size()); ++i) {
			Paint::Text(Type::Read, pen, lines[i]);
			pen.y += Paint::LineHeight(Type::Read);
		}
	}

	class TextPage : public Panel {
	public:
		TextPage(const String& title, const String& text)
			: page(title, text, { { Button::B, u"Close" } })
		{}

		void Press(Button button) override
		{
			if (IsDirection(button)) {
				page.Scroll(button);
			} else if (button == Button::A || button == Button::B || button == Button::X) {
				Panels::Close();
			}
		}

		void Draw() override { page.Draw(); }

	private:
		LongText page;
	};

	std::unique_ptr<Panel> MakeTextPage(const String& title, const String& text)
	{
		return std::make_unique<TextPage>(title, text);
	}

}
}
