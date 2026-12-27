// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Menu.h"

#include "GameData.h"
#include "Interface.h"
#include "Item.h"
#include "ScriptEngine.h"
#include "Spell.h"

#include "Flip/Panel.h"
#include "Flip/Panels.h"
#include "GUI/GameControl.h"

#include <algorithm>
#include <map>

namespace GemRB {
namespace Flip {

	using Paint::Type;
	namespace Colors = Paint::Colors;

	static constexpr int columns = 8;
	static constexpr int cellWidth = 62;
	static constexpr int cellHeight = 58;
	static constexpr int labelWidth = 82;
	static constexpr int listRow = 40;
	static constexpr int aboutLines = 3;
	static constexpr int aboutHeight = 113; // a name and those lines
	static constexpr int footerHeight = 28;

	// The whole menu as rows, the way it's on the screen and the D-pad moves.
	struct Row {
		String label;
		int first = 0; // index of its first entry
		int count = 0;
	};

	class Menu : public Panel {
	public:
		Menu() { breather.Start(); }

		void Fill(MenuContent content);
		void Press(Button button) override;
		void Draw() override;
		void Closed() override;

		bool Over() const override { return !core->GetGameControl(); }

	private:
		void ArrangeRows();
		int RowOf(int entry) const;
		void MoveDown(int step);
		void MoveRight(int step);
		void Tell(const char* what, int value) const;
		Holder<Sprite2D> Icon(const MenuIcon& icon);

		void Paint(const Region& frame);
		int TitleWidth() const;
		void PaintTitle(Point pen, int right) const;
		int PaintHead(const Region& well) const;
		void PaintGridRow(const Row& row, Point pen);
		void PaintListRow(const Row& row, Point pen, int width);
		void PaintAbout(Point pen, int width) const;
		void PaintHints(Point pen) const;

		MenuContent content;
		std::vector<MenuEntry> entries;
		std::vector<Row> rows;
		int focus = 0;
		int firstRow = 0; // on screen
		std::map<MenuIcon, Holder<Sprite2D>> icons;
		Breather breather;
		Paint::Canvas canvas;
		bool painted = false;
	};

	void Menu::Fill(MenuContent newContent)
	{
		bool same = content.title == newContent.title && content.tab == newContent.tab;
		content = std::move(newContent);
		entries.clear();
		for (const MenuSection& section : content.sections) {
			entries.insert(entries.end(), section.entries.begin(), section.entries.end());
		}
		ArrangeRows();

		if (!same) {
			focus = content.focus;
			firstRow = 0;
		}
		focus = Clamp(focus, 0, std::max(int(entries.size()) - 1, 0));
		painted = false;
	}

	void Menu::ArrangeRows()
	{
		rows.clear();
		int perRow = content.grid ? columns : 1;
		int index = 0;
		for (const MenuSection& section : content.sections) {
			int left = section.entries.size();
			String label = section.label;
			while (left > 0) {
				rows.push_back({ label, index, std::min(left, perRow) });
				index += rows.back().count;
				left -= rows.back().count;
				label.clear();
			}
		}
	}

	int Menu::RowOf(int entry) const
	{
		for (size_t i = 0; i < rows.size(); ++i) {
			if (entry < rows[i].first + rows[i].count) return i;
		}
		return 0;
	}

	void Menu::MoveDown(int step)
	{
		if (rows.empty()) return;
		int row = RowOf(focus);
		int column = focus - rows[row].first;
		const Row& next = rows[(row + step + rows.size()) % rows.size()];
		focus = next.first + std::min(column, next.count - 1);
	}

	void Menu::MoveRight(int step)
	{
		if (entries.empty()) return;
		// On from the end of a row to the next one, so that nothing is far away.
		if (content.grid) focus = (focus + step + entries.size()) % entries.size();
	}

	void Menu::Tell(const char* what, int value) const
	{
		core->GetGUIScriptEngine()->RunFunction("FlipMenu", what, value);
	}

	void Menu::Press(Button button)
	{
		painted = false;
		switch (button) {
			case Button::Up:
				MoveDown(-1);
				break;
			case Button::Down:
				MoveDown(1);
				break;
			case Button::Left:
				MoveRight(-1);
				break;
			case Button::Right:
				MoveRight(1);
				break;
			case Button::L1:
				Tell("Tab", -1);
				break;
			case Button::R1:
				Tell("Tab", 1);
				break;
			case Button::L2:
				if (content.person) Tell("Character", -1);
				break;
			case Button::R2:
				if (content.person) Tell("Character", 1);
				break;
			case Button::Y:
				Tell("Other", focus);
				break;
			case Button::A:
				if (!entries.empty() && !entries[focus].dim) Tell("Pick", focus);
				break;
			case Button::X:
				if (!entries.empty()) Tell("Explain", focus);
				break;
			case Button::B:
			case Button::Select:
				Panels::Close();
				break;
			default:
				break;
		}
	}

	void Menu::Closed()
	{
		breather.End();
		Tell("Closed", 0);
	}

	Holder<Sprite2D> Menu::Icon(const MenuIcon& icon)
	{
		auto known = icons.find(icon);
		if (known != icons.end()) return known->second;

		Holder<Sprite2D> picture;
		if (icon.from == MenuIcon::From::Item) {
			const Item* item = gamedata->GetItem(icon.name, true);
			if (item) picture = gamedata->GetAnySprite(item->ItemIcon, -1, 1);
			if (item && !picture) picture = gamedata->GetAnySprite(item->ItemIcon, -1, 0);
			// Fists are never in a pack, so they only have the action bar's icon.
			if (item && !picture && !item->extHeaders.empty()) picture = gamedata->GetBAMSprite(item->extHeaders[0].UseIcon, -1, 0, true);
			if (item) gamedata->FreeItem(item, icon.name, false);
		} else if (icon.from == MenuIcon::From::Spell) {
			const Spell* spell = gamedata->GetSpell(icon.name, true);
			if (spell && !spell->ext_headers.empty()) picture = gamedata->GetBAMSprite(spell->ext_headers[0].memorisedIcon, -1, 0, true);
			if (spell) gamedata->FreeSpell(spell, icon.name, false);
		} else if (icon.from == MenuIcon::From::Bam) {
			picture = gamedata->GetBAMSprite(icon.name, icon.cycle, icon.frame, true);
		}

		if (picture) {
			float room = content.grid ? 48 : 36;
			Size size = picture->Frame.size;
			picture = Paint::Scaled(picture, std::min(room / std::max(size.w, size.h), 1.5F));
		}
		return icons[icon] = picture;
	}

	static bool Contains(const std::vector<Button>& buttons, Button button)
	{
		return std::find(buttons.begin(), buttons.end(), button) != buttons.end();
	}

	static constexpr int titleGap = 7;

	int Menu::TitleWidth() const
	{
		int width = Paint::Width(Type::Title, content.title);
		if (content.person) width += Paint::KeyWidth(Button::L2) + Paint::KeyWidth(Button::R2) + 2 * titleGap;
		return width;
	}

	void Menu::PaintTitle(Point pen, int right) const
	{
		if (content.person) {
			pen.x += Paint::Key(pen, Button::L2) + titleGap;
			right -= Paint::KeyWidth(Button::R2) + titleGap;
		}
		String title = Paint::Fit(Type::Title, content.title, right - pen.x);
		Paint::Text(Type::Title, pen + Point(0, -3), title, content.tabs.size() < 2 ? Colors::Gold : Colors::Text);
		if (content.person) Paint::Key(pen + Point(Paint::Width(Type::Title, title) + titleGap, 0), Button::R2);
	}

	// Returns where the rows can start.
	int Menu::PaintHead(const Region& well) const
	{
		Point pen = well.origin + Point(14, 8);
		int right = well.x + well.w - 14;

		if (content.tabs.size() < 2) {
			PaintTitle(pen, right);
		} else {
			pen.x += Paint::Key(pen, Button::L1) + 6;
			for (size_t i = 0; i < content.tabs.size(); ++i) {
				const String& tab = content.tabs[i];
				int width = Paint::Width(Type::Title, tab);
				bool chosen = int(i) == content.tab;
				if (chosen) Paint::Plate(Region(pen.x, pen.y - 3, width + 18, 30), 6, Colors::Gold);
				Paint::Text(Type::Title, pen + Point(9, -3), tab, chosen ? Colors::Ink : Colors::Muted);
				pen.x += width + 18;
			}
			Paint::Key(pen + Point(6, 0), Button::R1);
			pen.x += 40;
			PaintTitle(Point(std::max(pen.x, right - TitleWidth()), pen.y), right);
		}
		Paint::Rule(Point(well.x + 14, pen.y + 31), well.w - 28);
		return pen.y + 37;
	}

	void Menu::PaintGridRow(const Row& row, Point pen)
	{
		Paint::Text(Type::Label, pen + Point(0, 16), Paint::Fit(Type::Label, row.label, labelWidth - 4), Colors::Gold);
		pen.x += labelWidth;

		for (int i = row.first; i < row.first + row.count; ++i) {
			const MenuEntry& entry = entries[i];
			Region cell(pen, Size(cellWidth - 6, cellHeight - 4));
			bool focused = i == focus;
			Color border = focused ? Colors::Gold : entry.on ? Colors::Good :
									   Color(84, 66, 42, 255);
			Paint::Plate(cell, 5, focused ? Color(150, 112, 44, 255) : Color(40, 31, 22, 255), border);

			auto icon = Icon(entry.icon);
			if (icon) {
				Point corner = cell.Center() - Point(icon->Frame.w / 2, icon->Frame.h / 2);
				Paint::Picture(icon, corner, entry.dim ? Color(90, 90, 96, 255) : ColorWhite);
			}
			if (!entry.count.empty()) {
				int width = Paint::Width(Type::Label, entry.count);
				Region tag(cell.x + cell.w - width - 11, cell.y + cell.h - 21, width + 9, 19);
				Paint::Plate(tag, 5, Color(12, 9, 6, 235));
				Paint::Text(Type::Label, tag.origin + Point(4, -1), entry.count);
			}
			if (entry.favorite) Paint::Plate(Region(cell.x + 4, cell.y + 4, 10, 10), 5, Colors::Gold, ColorBlack);
			pen.x += cellWidth;
		}
	}

	void Menu::PaintListRow(const Row& row, Point pen, int width)
	{
		const MenuEntry& entry = entries[row.first];
		bool focused = row.first == focus;
		if (focused) Paint::Plate(Region(pen.x - 6, pen.y, width + 12, listRow - 2), 6, Colors::Gold);
		Color color = focused ? Colors::Ink : entry.dim ? Colors::Muted :
								  Colors::Text;

		int left = pen.x + 2;
		auto icon = Icon(entry.icon);
		if (icon) Paint::Picture(icon, Point(left + (36 - icon->Frame.w) / 2, pen.y + (listRow - 2 - icon->Frame.h) / 2));
		if (entry.icon.from != MenuIcon::From::None) left += 46;

		int noteWidth = Paint::Width(Type::Label, entry.note);
		int right = pen.x + width - 4;
		Paint::Text(Type::Label, Point(right - noteWidth, pen.y + 9), entry.note, focused ? Colors::Ink : Colors::Muted);

		String name = entry.count.empty() ? entry.name : fmt::format(u"{} × {}", entry.count, entry.name);
		Paint::Text(Type::Read, Point(left, pen.y + 6), Paint::Fit(Type::Read, name, right - noteWidth - 10 - left), color);
	}

	void Menu::PaintAbout(Point pen, int width) const
	{
		const MenuEntry& entry = entries[focus];
		Paint::Rule(pen, width);
		pen.y += 3;
		int noteWidth = Paint::Width(Type::Label, entry.note);
		String name = Paint::Fit(Type::Title, entry.name, width - noteWidth - 16);
		Paint::Text(Type::Title, pen, name, Colors::Gold);
		Paint::Text(Type::Label, pen + Point(width - noteWidth, 5), entry.note, Colors::Muted);
		pen.y += Paint::LineHeight(Type::Title);

		String about = core->GetGUIScriptEngine()->RunFunction("FlipMenu", "About", focus).Value<String>();
		std::vector<String> lines = Paint::Wrap(Type::Read, about, width);
		if (lines.size() > aboutLines) {
			lines.resize(aboutLines);
			lines.back() = Paint::Fit(Type::Read, lines.back() + u" …", width);
		}
		for (const String& line : lines) {
			Paint::Text(Type::Read, pen, line);
			pen.y += Paint::LineHeight(Type::Read);
		}
	}

	void Menu::PaintHints(Point pen) const
	{
		// Only what works for the entry in focus. Without any, that's closing.
		std::vector<std::pair<Button, String>> hints;
		for (const auto& hint : content.hints) {
			bool works = entries.empty() ? hint.first == Button::B : !Contains(entries[focus].idle, hint.first);
			if (works) hints.push_back(hint);
		}
		Paint::Hints(pen, hints);
	}

	void Menu::Paint(const Region& frame)
	{
		Region well = Paint::Slab(Region(Point(), frame.size));
		int width = well.w - 28;
		int top = PaintHead(well);
		int bottom = well.y + well.h - 32;
		PaintHints(Point(well.x + 14, bottom + 3));

		if (!content.footer.empty()) {
			bottom -= footerHeight;
			Paint::Rule(Point(well.x + 14, bottom), width);
			String footer = Paint::Fit(Type::Label, content.footer, width);
			Paint::Text(Type::Label, Point(well.x + 14, bottom + 4), footer, content.warn ? Colors::Poor : Colors::Text);
		}
		if (entries.empty()) {
			Paint::Text(Type::Read, Point(well.x + 14, top + 10), content.empty, Colors::Muted);
			return;
		}
		if (content.grid) {
			bottom -= aboutHeight;
			PaintAbout(Point(well.x + 14, bottom), width);
		}

		int pitch = content.grid ? cellHeight : listRow;
		int shown = std::max((bottom - top) / pitch, 1);
		int row = RowOf(focus);
		firstRow = Clamp(firstRow, row - shown + 1, row);
		firstRow = Clamp(firstRow, 0, std::max(int(rows.size()) - shown, 0));

		Point pen(well.x + 14, top);
		for (int i = firstRow; i < std::min<int>(firstRow + shown, rows.size()); ++i) {
			if (content.grid) {
				PaintGridRow(rows[i], pen);
			} else {
				PaintListRow(rows[i], pen + Point(6, 0), width - 18);
			}
			pen.y += pitch;
		}
		Paint::Scroll(Region(well.x + well.w - 8, top, 5, shown * pitch - 4), firstRow, shown, rows.size());
	}

	void Menu::Draw()
	{
		DimScreen();
		if (!painted) {
			painted = true;
			Size screen = VideoDriver->GetScreenSize();
			int side = content.grid ? 8 : 60;
			int height = 100 + std::max<int>(rows.size(), 1) * (content.grid ? cellHeight : listRow);
			if (content.grid) height += aboutHeight;
			if (!content.footer.empty()) height += footerHeight;

			// Tabs shouldn't jump around while going through them.
			int tallest = screen.h - 12;
			if (!content.tabs.empty() || height > tallest) height = tallest;
			Region frame(side, (screen.h - height) / 2, screen.w - 2 * side, height);
			canvas.Paint(frame, [&] { Paint(frame); });
		}
		canvas.Show();
	}

	void ShowMenu(MenuContent content)
	{
		auto menu = dynamic_cast<Menu*>(Panels::Top());
		if (!menu) {
			auto fresh = std::make_unique<Menu>();
			menu = fresh.get();
			Panels::Show(std::move(fresh));
		}
		menu->Fill(std::move(content));
	}

}
}
