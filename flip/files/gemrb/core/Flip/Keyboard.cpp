// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Interface.h"

#include "Flip/Panel.h"
#include "Flip/Panels.h"
#include "GUI/TextArea.h"
#include "GUI/TextEdit.h"
#include "GUI/Window.h"
#include "GUI/WindowManager.h"

namespace GemRB {
namespace Flip {

	using Paint::Type;
	namespace Colors = Paint::Colors;

	// An on-screen keyboard for names and multiline notes.
	class Keyboard : public Panel {
	public:
		Keyboard(Window* window, Control* field)
			: window(window), field(field), note(field->ControlType == IE_GUI_TEXTAREA), original(field->QueryText())
		{}

		void Press(Button button) override;
		void Draw() override;

		bool Over() const override
		{
			// Only compares, because neither may exist anymore.
			return core->GetWindowManager()->GetFocusWindow() != window || window->FocusedView() != field;
		}

	private:
		static constexpr int rows = 4;
		static constexpr int columns = 10;
		static constexpr int noteLines = 3; // to see while typing

		char16_t Letter(int row, int column) const;
		void Move(int right, int down);
		void Type(char16_t letter);
		void Press(KeyboardKey key) { window->DispatchEvent(EventMgr::CreateKeyEvent(key, true)); }
		int PaintNote(const Region& well) const;
		int PaintName(const Region& well) const;
		void PaintBoard(const Region& frame) const;

		Window* window;
		Control* field;
		bool note; // with as many lines as it takes, unlike a name
		String original;
		int row = 2; // G, the middle of the board
		int column = 4;
		bool otherCase = false; // for the next letter
		Paint::Canvas canvas;
		bool painted = false;
	};

	// Each word of a name starts with a capital, and each sentence of a note.
	char16_t Keyboard::Letter(int row, int column) const
	{
		static const std::array<String, rows> letters { u"1234567890", u"qwertyuiop", u"asdfghjkl'", u"zxcvbnm,.-" };
		char16_t letter = letters[row][column];
		String text = field->QueryText();
		size_t last = text.find_last_not_of(u' ');
		bool start = text.empty() || (text.back() == u' ' && (!note || last == String::npos || text[last] == u'.'));
		bool capital = (start || text.back() == u'\n') != otherCase;
		return capital && letter >= u'a' && letter <= u'z' ? letter - u'a' + u'A' : letter;
	}

	void Keyboard::Move(int right, int down)
	{
		column = (column + right + columns) % columns;
		row = (row + down + rows) % rows;
	}

	void Keyboard::Type(char16_t letter)
	{
		window->DispatchEvent(EventMgr::CreateTextEvent(String(1, letter)));
		otherCase = false;
	}

	void Keyboard::Press(Button button)
	{
		painted = false;
		switch (button) {
			case Button::Up:
				Move(0, -1);
				break;
			case Button::Down:
				Move(0, 1);
				break;
			case Button::Left:
				Move(-1, 0);
				break;
			case Button::Right:
				Move(1, 0);
				break;
			case Button::A:
				Type(Letter(row, column));
				break;
			case Button::X:
				Type(u' ');
				break;
			case Button::L1:
				otherCase = !otherCase;
				break;
			case Button::R1:
				if (note) Press(GEM_RETURN);
				break;
			case Button::B:
				Press(GEM_BACKSP);
				break;
			case Button::Y:
				Panels::Close();
				// Return would spend the gold, which has a button for that.
				if (!note && field->Flags() & TextEdit::Alpha) Press(GEM_RETURN);
				break;
			case Button::Start:
				// A whole note is too much to lose. Its window can still cancel it.
				if (!note) {
					field->SetText(original);
					field->PerformAction(TextEdit::Action::Change);
				}
				Panels::Close();
				break;
			default:
				break;
		}
	}

	static void PaintHints(const std::vector<std::pair<Button, String>>& hints, int middle, int top)
	{
		constexpr int gap = 22;
		int width = -gap;
		for (const auto& hint : hints) width += Paint::KeyWidth(hint.first) + 7 + Paint::Width(Type::Read, hint.second) + gap;

		Point pen(middle - width / 2, top);
		for (const auto& hint : hints) {
			pen.x += Paint::Key(pen, hint.first) + 7;
			pen.x += Paint::Text(Type::Read, pen + Point(0, -1), hint.second) + gap;
		}
	}

	static void PaintField(const Region& place)
	{
		Paint::Plate(place, 6, Color(0, 0, 0, 150), Color(120, 94, 48, 255));
	}

	// Its end, if it's too long. Returns where it stops.
	int Keyboard::PaintName(const Region& well) const
	{
		Region line(well.x + 14, well.y + 10, well.w - 28, 36);
		PaintField(line);
		String text = field->QueryText();
		while (Paint::Width(Type::Title, text) > line.w - 28) text.erase(0, 1);
		int left = line.x + 12;
		left += Paint::Text(Type::Title, Point(left, line.y + 3), text);
		VideoDriver->DrawRect(Region(left + 2, line.y + 7, 2, 22), Colors::Gold);
		return line.y + line.h;
	}

	int Keyboard::PaintNote(const Region& well) const
	{
		int pitch = Paint::LineHeight(Type::Read);
		Region place(well.x + 14, well.y + 10, well.w - 28, noteLines * pitch + 10);
		PaintField(place);

		String text = field->QueryText();
		auto lines = Paint::Wrap(Type::Read, text, place.w - 36);
		// Wrapping leaves out what the text ends with, but that's where we type.
		if (lines.empty() || text.back() == u'\n') lines.emplace_back();
		size_t end = text.find_last_not_of(u' ');
		size_t spaces = text.length() - (end == String::npos ? 0 : end + 1);
		lines.back() += String(spaces, u' ');

		Point pen(place.x + 12, place.y + 5);
		int width = 0;
		for (size_t i = lines.size() - std::min<size_t>(lines.size(), noteLines); i < lines.size(); ++i) {
			width = Paint::Text(Type::Read, pen, lines[i]);
			pen.y += pitch;
		}
		VideoDriver->DrawRect(Region(pen.x + width + 2, pen.y - pitch + 3, 2, pitch - 6), Colors::Gold);
		return place.y + place.h;
	}

	void Keyboard::PaintBoard(const Region& frame) const
	{
		constexpr int pitchX = 60;
		constexpr int pitchY = 47;
		Region well = Paint::Slab(Region(Point(), frame.size));

		int boardLeft = (frame.w - columns * pitchX) / 2;
		int boardTop = (note ? PaintNote(well) : PaintName(well)) + 10;
		for (int r = 0; r < rows; ++r) {
			for (int c = 0; c < columns; ++c) {
				bool focused = r == row && c == column;
				Region key(boardLeft + c * pitchX + 3, boardTop + r * pitchY, pitchX - 6, pitchY - 6);
				Paint::Plate(key, 6, focused ? Colors::Gold : Color(66, 52, 36, 255));

				String label(1, Letter(r, c));
				Point pos(key.x + (key.w - Paint::Width(Type::Title, label)) / 2, key.y + 5);
				Paint::Text(Type::Title, pos, label, focused ? Colors::Ink : Colors::Text);
			}
		}

		int hintTop = boardTop + rows * pitchY + 5;
		PaintHints({ { Button::A, u"Type" }, { Button::B, u"Delete" }, { Button::X, u"Space" }, { Button::L1, u"Shift" } }, frame.w / 2, hintTop);
		std::vector<std::pair<Button, String>> hints { { Button::Y, u"Done" }, { Button::Start, u"Cancel" } };
		if (note) hints = { { Button::R1, u"New line" }, { Button::Y, u"Done" } };
		PaintHints(hints, frame.w / 2, hintTop + 32);
	}

	void Keyboard::Draw()
	{
		if (!painted) {
			Size screen = VideoDriver->GetScreenSize();
			int height = note ? 304 + noteLines * Paint::LineHeight(Type::Read) + 10 : 340;
			Region frame(0, screen.h - height, screen.w, height);
			canvas.Paint(frame, [&] { PaintBoard(frame); });
		}
		painted = true;
		canvas.Show();
	}

	std::unique_ptr<Panel> MakeKeyboard()
	{
		Window* window = core->GetWindowManager()->GetFocusWindow();
		auto field = window ? dynamic_cast<Control*>(window->FocusedView()) : nullptr;
		bool editable = field && (field->ControlType == IE_GUI_EDIT || (field->ControlType == IE_GUI_TEXTAREA && field->Flags() & TextArea::Editable));
		return editable ? std::make_unique<Keyboard>(window, field) : nullptr;
	}

}
}
