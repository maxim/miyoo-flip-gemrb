// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "DialogHandler.h"
#include "DisplayMessage.h"
#include "GameData.h"
#include "Interface.h"
#include "Item.h"

#include "Flip/Faces.h"
#include "Flip/Hud.h"
#include "Flip/Panel.h"
#include "Flip/Panels.h"
#include "Flip/Tutorial.h"
#include "GUI/GameControl.h"
#include "GUI/TextArea.h"
#include "Scriptable/Actor.h"

namespace GemRB {
namespace Flip {

	using Paint::Type;
	namespace Colors = Paint::Colors;

	// The panel stands on the bottom edge and only grows as tall as it has to. In
	// Torment, reading comes first, so its long speeches get nearly the whole screen.
	static int Tallest()
	{
		static const int tallest = InTorment() ? 440 : 344;
		return tallest;
	}

	static constexpr int edge = 11; // of the slab
	static constexpr int inset = 14; // from there to the text
	static constexpr int headerHeight = 34;
	static constexpr int hintHeight = 30;
	static constexpr int replyGap = 5;
	static constexpr int numberWidth = 26;
	static constexpr size_t longestReply = 9; // lines, below three of the speech
	static constexpr Color narration { 163, 189, 198, 255 };

	struct Page {
		String name;
		std::vector<String> lines;
		size_t repeated = 0; // how many of them were on the page before
		bool quoted = false; // it starts in the middle of what someone says
		std::vector<String> answer; // what we said to that, once it's in the past
	};

	struct Reply {
		int value = 0;
		std::vector<String> lines;
		String whole; // if it's too long to show. X does that.
		bool used = false; // before

		int Height() const { return lines.size() * Paint::LineHeight(Type::Read) + replyGap; }
	};

	class Dialogue : public Panel {
	public:
		void Hear(const Scriptable& speaker, const String& text, const std::vector<SelectOption>& options);

		void Press(Button button) override;
		void Draw() override;
		Reading Where() const { return { int(page) + 1, int(pages.size()), focus, int(replies.size()) }; }

		bool Over() const override
		{
			const GameControl* gc = core->GetGameControl();
			return !gc || !gc->InDialog();
		}

	private:
		static int TextWidth() { return VideoDriver->GetScreenSize().w - 2 * (edge + inset); }

		bool OnLastPage() const { return page + 1 == pages.size(); }
		void SplitIntoPages(const String& name, const std::vector<String>& lines);
		void Turn(int step);
		void Focus(int step);
		void Say();

		int RepliesHeight() const;
		int Height() const;
		void Paint(const Region& frame);
		void PaintReplies(Point pen, int bottom, int width) const;
		void PaintPortrait(int top);

		std::vector<Page> pages; // everything said so far, and now
		size_t firstNew = 0; // where the current speech starts
		size_t page = 0;
		std::vector<Reply> replies; // none means there's only one way on
		int focus = 0;
		int firstReply = 0; // on screen
		tick_t heardAt = 0;
		bool answered = false;

		Holder<Sprite2D> portrait;
		Holder<Sprite2D> face; // the portrait, as big as there's room for
		Paint::Canvas panel;
		Paint::Canvas portraitCanvas;
		bool painted = false;
	};

	static Holder<Sprite2D> Portrait(const Scriptable& speaker)
	{
		const Actor* actor = Scriptable::As<Actor>(&speaker);
		if (!actor) return nullptr;
		if (auto painting = Painting(*actor, Size(128, 150))) return painting;

		auto picture = actor->CopyPortrait(0);
		if (!picture) picture = actor->CopyPortrait(1);
		return picture ? Paint::Scaled(picture, 128.0F / picture->Frame.h) : nullptr;
	}

	struct Voice {
		String name;
		Holder<Sprite2D> portrait;
	};

	// Some of Torment's items talk, through whoever carries them.
	static Voice VoiceOf(const Scriptable& speaker)
	{
		const Actor* actor = Scriptable::As<Actor>(&speaker);
		const ResRef dialog = core->GetGameControl()->dialoghandler->GetDialogName();
		for (int i = 0; InTorment() && actor && i < actor->inventory.GetSlotCount(); ++i) {
			const CREItem* slot = actor->inventory.GetSlotItem(i);
			const Item* item = slot ? gamedata->GetItem(slot->ItemResRef) : nullptr;
			if (!item) continue;

			Voice voice;
			bool talks = !dialog.IsEmpty() && item->Dialog == dialog;
			if (talks) {
				voice.name = core->GetString(item->GetItemName(slot->Flags & IE_INV_ITEM_IDENTIFIED));
				auto picture = gamedata->GetBAMSprite(item->ItemIcon, 0, 0, true);
				if (picture) voice.portrait = Paint::Scaled(picture, 2);
			}
			gamedata->FreeItem(item, slot->ItemResRef);
			if (talks) return voice;
		}
		return { speaker.GetName(), Portrait(speaker) };
	}

	static int NumberWidth(size_t replies)
	{
		return replies < 10 ? numberWidth : numberWidth + 10;
	}

	void Dialogue::Hear(const Scriptable& speaker, const String& text, const std::vector<SelectOption>& options)
	{
		replies.clear();
		const int width = TextWidth() - NumberWidth(options.size());
		for (const SelectOption& option : options) {
			Reply reply;
			reply.value = option.value;
			reply.lines = Paint::Wrap(Type::Read, option.text, width);
			if (reply.lines.size() > longestReply) {
				reply.whole = option.text;
				reply.lines.resize(longestReply);
				reply.lines.back() = Paint::Fit(Type::Read, reply.lines.back() + u" …", width - 40);
			}
			reply.used = option.tint != ColorWhite;
			replies.push_back(std::move(reply));
		}

		firstNew = page = pages.size();
		const Voice voice = VoiceOf(speaker);
		SplitIntoPages(voice.name, Paint::Wrap(Type::Read, text, TextWidth()));
		portrait = voice.portrait;
		focus = firstReply = 0;
		answered = painted = false;
		heardAt = GetMilliseconds();

		// Have the speaker stand above the panel.
		Point corner = speaker.Pos - Point(VideoDriver->GetScreenSize().w / 2, 110);
		core->timer.SetMoveViewPort(corner, 75, false);
	}

	int Dialogue::RepliesHeight() const
	{
		if (replies.empty()) return hintHeight;
		int height = 0;
		for (const Reply& reply : replies) height += reply.Height();
		return height;
	}

	// Whether it goes from telling to talking, or back.
	static bool SwitchesSpeaker(const String& line)
	{
		return std::count(line.begin(), line.end(), u'"') % 2 == 1;
	}

	// The replies come with the last page, so that one holds less of the speech.
	// When they need a page of their own, it repeats the end of the speech.
	void Dialogue::SplitIntoPages(const String& name, const std::vector<String>& lines)
	{
		const int lineHeight = Paint::LineHeight(Type::Read);
		int room = Tallest() - 2 * edge - headerHeight;
		size_t most = (room - hintHeight) / lineHeight;
		size_t mostWithReplies = std::max((room - RepliesHeight()) / lineHeight, 3);

		// Between an odd and an even quotation mark, someone is talking.
		auto quoted = [&](size_t start) {
			bool open = false;
			for (size_t i = 0; i < start; ++i) open ^= SwitchesSpeaker(lines[i]);
			return open;
		};

		size_t read = 0;
		while (lines.size() - read > mostWithReplies) {
			size_t count = std::min(most, lines.size() - read);
			pages.push_back({ name, { lines.begin() + read, lines.begin() + read + count }, 0, quoted(read), {} });
			read += count;
		}
		size_t start = lines.size() - std::min(lines.size(), mostWithReplies);
		pages.push_back({ name, { lines.begin() + start, lines.end() }, read - std::min(read, start), quoted(start), {} });
	}

	void Dialogue::Turn(int step)
	{
		size_t next = page + step;
		if (next >= pages.size()) return; // also before the first
		page = next;
		painted = false;
	}

	void Dialogue::Focus(int step)
	{
		if (!OnLastPage() || replies.empty()) return;
		focus = (focus + step + replies.size()) % replies.size();
		painted = false;
	}

	void Dialogue::Say()
	{
		// The game answers on its next turn, by calling Hear or ending it.
		answered = true;
		int value = core->GetDictionary().Get("DialogOption", 0);
		if (!replies.empty()) {
			value = replies[focus].value;
			pages.back().answer = replies[focus].lines;
		}
		core->GetDictionary().Set("DialogChoose", value);
	}

	void Dialogue::Press(Button button)
	{
		switch (button) {
			case Button::Up:
				Focus(-1);
				break;
			case Button::Down:
				Focus(1);
				break;
			case Button::B:
			case Button::Left:
				Turn(-1);
				break;
			case Button::Right:
				Turn(1);
				break;
			case Button::A:
				// Someone tapping through a speech shouldn't answer by accident.
				if (answered || GetMilliseconds() < heardAt + 250) break;
				if (OnLastPage()) {
					Say();
				} else {
					Turn(1);
				}
				break;
			case Button::X:
				if (OnLastPage() && !replies.empty() && !replies[focus].whole.empty()) Panels::OpenText(u"Your reply", replies[focus].whole);
				break;
			default:
				break;
		}
	}

	int Dialogue::Height() const
	{
		const Page& shown = pages[page];
		int height = 2 * edge + headerHeight + shown.lines.size() * Paint::LineHeight(Type::Read);
		if (OnLastPage()) {
			height += RepliesHeight() + 4;
		} else {
			height += hintHeight;
			if (!shown.answer.empty()) height += (shown.answer.size()) * Paint::LineHeight(Type::Read) + 6;
		}
		return std::min(height, InTorment() ? Tallest() : Tallest() + 60);
	}

	// Torment tells what happens between what people say, so that gets a color of
	// its own. Baldur's Gate leaves out the quotation marks.
	static void PaintSpeech(Point pen, const String& line, bool& quoted)
	{
		if (!InTorment()) {
			Paint::Text(Type::Read, pen, line);
			return;
		}

		String part;
		auto paint = [&] {
			if (!part.empty()) pen.x += Paint::Text(Type::Read, pen, part, quoted ? Colors::Text : narration);
			part.clear();
		};
		for (auto letter : line) {
			if (letter != u'"') {
				part += letter;
				continue;
			}
			// Both marks belong to the words between them.
			if (quoted) part += letter;
			paint();
			if (!quoted) part += letter;
			quoted = !quoted;
		}
		paint();
	}

	void Dialogue::PaintReplies(Point pen, int bottom, int width) const
	{
		const int lineHeight = Paint::LineHeight(Type::Read);
		const int top = pen.y;
		int last = firstReply;
		for (int i = firstReply; i < int(replies.size()); ++i) {
			const Reply& reply = replies[i];
			if (pen.y + reply.Height() > bottom + replyGap) break;

			bool focused = i == focus;
			Color color = focused ? Colors::Ink : reply.used ? Colors::Muted :
									   Colors::Text;
			if (focused) {
				Region bar(pen.x - 8, pen.y - 1, width + 16, reply.Height() - 1);
				Paint::Plate(bar, 5, Colors::Gold);
			}
			Paint::Text(Type::Read, pen, fmt::format(u"{}.", i + 1), focused ? Colors::Ink : Colors::Gold);
			for (const String& line : reply.lines) {
				Paint::Text(Type::Read, pen + Point(NumberWidth(replies.size()), 0), line, color);
				pen.y += lineHeight;
			}
			if (!reply.whole.empty()) Paint::Key(Point(pen.x + width - Paint::KeyWidth(Button::X), pen.y - lineHeight + 1), Button::X);
			pen.y += replyGap;
			last = i + 1;
		}

		Region track(pen.x + width + 7, pen.y, 5, 0);
		track.y = InTorment() ? top : bottom - (Tallest() - 2 * edge - headerHeight) / 2;
		track.h = bottom - track.y;
		Paint::Scroll(track, firstReply, last - firstReply, replies.size());
	}

	void Dialogue::Paint(const Region& frame)
	{
		const Page& shown = pages[page];
		bool past = page < firstNew;
		Region well = Paint::Slab(Region(Point(), frame.size));
		Point pen(edge + inset, edge + 2);
		int width = TextWidth();

		// The portrait stands on the left corner, so the name moves over.
		Point namePos = pen;
		if (portrait && !past) namePos.x += face->Frame.w + 10;
		Paint::Text(Type::Title, namePos, shown.name, past ? Colors::Muted : Colors::Gold);

		size_t start = past ? 0 : firstNew;
		size_t end = past ? firstNew : pages.size();
		if (end - start > 1) {
			String count = past ? String(u"Earlier") : fmt::format(u"{} / {}", page - start + 1, end - start);
			int left = pen.x + width - Paint::Width(Type::Label, count);
			Paint::Text(Type::Label, Point(left, pen.y + 4), count, Colors::Muted);
		}

		pen.y += headerHeight - 2;
		bool quoted = shown.quoted;
		for (size_t i = 0; i < shown.lines.size(); ++i) {
			const String& line = shown.lines[i];
			if (past || i < shown.repeated) {
				Paint::Text(Type::Read, pen, line, Colors::Muted);
				quoted ^= SwitchesSpeaker(line);
			} else {
				PaintSpeech(pen, line, quoted);
			}
			pen.y += Paint::LineHeight(Type::Read);
		}

		int bottom = well.y + well.h;
		if (OnLastPage() && !replies.empty()) {
			PaintReplies(pen + Point(0, 6), bottom, width);
			return;
		}

		pen.y += 4;
		for (const String& line : shown.answer) {
			Paint::Text(Type::Read, pen + Point(numberWidth, 0), line, Colors::Gold);
			pen.y += Paint::LineHeight(Type::Read);
		}
		String label = OnLastPage() ? u"Continue" : u"More";
		pen.x += width - Paint::Width(Type::Label, label);
		Paint::Text(Type::Label, Point(pen.x, bottom - 26), label, Colors::Text);
		Paint::Key(Point(pen.x - Paint::keyHeight - 7, bottom - 27), Button::A);
	}

	void Dialogue::PaintPortrait(int top)
	{
		Size size = face->Frame.size;
		Region frame(edge + inset - 6, top + 40 - size.h - 6, size.w + 6, size.h + 6);
		portraitCanvas.Paint(frame, [&] {
			VideoDriver->DrawRect(Region(Point(), frame.size), Color(190, 146, 66, 255));
			VideoDriver->DrawRect(Region(2, 2, frame.w - 4, frame.h - 4), ColorBlack);
			Paint::Picture(face, Point(3, 3));
		});
	}

	void Dialogue::Draw()
	{
		const int margin = 8;
		// A tall panel leaves no room above it for what we were given or learned.
		if (!InTorment()) Hud::DrawToasts({ margin, margin }, false);
		if (!painted) {
			painted = true;
			Size screen = VideoDriver->GetScreenSize();
			int height = Height();

			// Keep the focused reply in view.
			int room = height - 2 * edge - headerHeight - pages[page].lines.size() * Paint::LineHeight(Type::Read);
			firstReply = std::min(firstReply, focus);
			auto shownHeight = [this] {
				int sum = 0;
				for (int i = firstReply; i <= focus; ++i) sum += replies[i].Height();
				return sum;
			};
			while (OnLastPage() && firstReply < focus && shownHeight() > room) ++firstReply;

			Region frame(0, screen.h - height, screen.w, height);
			int above = frame.y + 34;
			face = portrait;
			if (portrait && portrait->Frame.h > above) face = Paint::Scaled(portrait, float(above) / portrait->Frame.h);
			panel.Paint(frame, [&] { Paint(frame); });
			if (portrait) PaintPortrait(frame.y);
		}

		panel.Show();
		if (portrait && page >= firstNew) portraitCanvas.Show();
		if (InTorment()) Hud::DrawToasts({ 162, margin }, false);
	}

	Reading Conversation()
	{
		auto dialogue = dynamic_cast<Dialogue*>(Panels::Top());
		return dialogue ? dialogue->Where() : Reading();
	}

	void Speech(const Scriptable& speaker, ieStrRef text, const std::vector<SelectOption>& replies)
	{
		if (!Enabled()) return;

		auto dialogue = dynamic_cast<Dialogue*>(Panels::Top());
		if (!dialogue) {
			while (Panels::IsOpen()) Panels::Close();
			auto fresh = std::make_unique<Dialogue>();
			dialogue = fresh.get();
			Panels::Show(std::move(fresh));
		}
		dialogue->Hear(speaker, Tutorial(core->GetString(text)), replies);
	}

}
}
