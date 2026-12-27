// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Game.h"
#include "GameData.h"
#include "Interface.h"
#include "Map.h"
#include "MoviePlayer.h"
#include "WorldMap.h"

#include "Flip/Layer.h"
#include "Flip/Panel.h"
#include "Flip/Panels.h"
#include "Flip/Pointer.h"
#include "Flip/Rescue.h"
#include "Flip/Tutorial.h"
#include "Flip/World.h"
#include "GUI/Button.h"
#include "GUI/GUIScriptInterface.h"
#include "GUI/GameControl.h"
#include "GUI/MapControl.h"
#include "GUI/ScrollBar.h"
#include "GUI/Slider.h"
#include "GUI/TextArea.h"
#include "GUI/TextEdit.h"
#include "GUI/WindowManager.h"
#include "GUI/WorldMapControl.h"
#include "Scriptable/Actor.h"

#include <climits>
#include <cmath>
#include <set>

namespace GemRB {
namespace Flip {

	// The same windows and controls have other numbers in Torment.
	struct Numbers {
		int inventory = 2;
		int firstOnGround = 68;
		int lastOnGround = 72;
		int spellbook = 2;
		int firstSpell = 3; // memorized
		int firstKnown = 27;
		int lastSpell = 50;
		int spellInfo = 3;
		std::set<int> shopInfo { 12, 14 };
		int firstDelete = 30; // of the four buttons that delete a saved game
		int cancelSaves = 34;
		bool explainsOnHover = false; // the mouse only has to be over something to explain it
	};

	static const Numbers& Known()
	{
		static const Numbers baldur;
		static const Numbers torment { 3, 47, 56, 3, 2, 14, 33, 4, { 13 }, 18, 46, true };
		return core->config.GameType == "pst" ? torment : baldur;
	}

	static Region Bounds(View* view)
	{
		return view->ConvertRegionToScreen(Region(Point(), view->Dimensions()));
	}

	static Point Direction(Button b)
	{
		switch (b) {
			case Button::Up:
				return { 0, -1 };
			case Button::Down:
				return { 0, 1 };
			case Button::Left:
				return { -1, 0 };
			default:
				return { 1, 0 };
		}
	}

	// Favour the same row/column, even if the buttons are different sizes.
	// A small centre penalty breaks ties (e.g. a wide Done under a row of icons).
	static int Score(const Region& from, const Region& to, Point dir, bool wrap)
	{
		Point delta = to.Center() - from.Center();
		int ahead = delta.x * dir.x + delta.y * dir.y;
		int across = std::abs(dir.x ? delta.y : delta.x);
		int overlap = dir.x ? from.h + to.h : from.w + to.w;
		int gap = std::max(0, across - overlap / 2);

		// Rows and columns are uneven by a pixel or two, which isn't a direction.
		if ((wrap ? -ahead : ahead) <= 2) return INT_MAX;
		// Sideways mustn't end up on a button far below, like Cancel.
		if (!wrap && across > (dir.x ? ahead : 2 * ahead) && gap > 0) return INT_MAX;
		// Something further along the same row beats what's nearer in the next one.
		return ahead + across + (gap ? 80 + gap * 3 : 0);
	}

	static Window* Front()
	{
		auto wm = core->GetWindowManager();
		Window* win = wm->GetFocusWindow();
		// HIDE_CUT groups the original message, action, menu and portrait bars.
		if (!win || win == wm->GetGameWindow() || win->GetScriptingRef(0, "LOADWIN")) return nullptr;
		for (int i = 0; i < 4; ++i) {
			if (win->GetScriptingRef(i, "HIDE_CUT")) return GetWindow(0, "WIN_TOP");
		}
		return win;
	}

	static bool InDialogue()
	{
		auto gc = core->GetGameControl();
		return gc && gc->InDialog();
	}

	static bool Movie(Window* win)
	{
		return dynamic_cast<MoviePlayerControls*>(win->FocusedView()) != nullptr;
	}

	static ScriptEngine::Parameter Call(Window* win, const char* action, int value, const String& text = {})
	{
		if (!win->GetScriptingRef()) return {};
		using Arg = ScriptEngine::Parameter;
		ScriptEngine::FunctionParameters args { Arg(static_cast<View*>(win)), Arg(value) };
		if (win->GetScriptingRef(1, "GUISAVE") && !strcmp(action, "Opened")) {
			auto place = core->GetWorldMap()->FindNearestEntry(core->GetGame()->CurrentArea);
			if (place && place->LocCaptionName != ieStrRef::INVALID) args.emplace_back(core->GetString(place->LocCaptionName));
		}
		if (!text.empty()) args.emplace_back(text);
		return core->GetGUIScriptEngine()->RunFunction("FlipWindows", action, args);
	}

	// What the highlight is on, in large type, and what the buttons do to it.
	// It goes over the window's title, which nobody needs to read twice.
	struct WindowHint {
		String text;
		std::vector<std::pair<Button, String>> hints;
		Region room;
		Paint::Canvas canvas;
		bool changed = false;
	};
	const Region usualRoom(70, 3, 500, 34);

	// Never destroyed, because the video driver goes away before it would be.
	static auto& hint = *new WindowHint;

	void SetWindowHint(const String& text, std::vector<std::pair<Button, String>> hints, const Region& room)
	{
		hint.room = room.w ? room : usualRoom;
		hint.text = text;
		// BG1 writes races and rooms in small letters.
		if (!text.empty()) hint.text[0] = std::towupper(text[0]);
		hint.hints = std::move(hints);
		hint.changed = true;
	}

	static void DrawHint()
	{
		if (hint.text.empty() && hint.hints.empty()) return;

		if (hint.changed) {
			hint.changed = false;
			const int widest = hint.room.w;
			constexpr int gap = 16;
			auto hintsWidth = [] {
				int width = 0;
				for (const auto& one : hint.hints) {
					width += gap + Paint::KeyWidth(one.first) + 6 + Paint::Width(Paint::Type::Label, one.second);
				}
				return width;
			};

			// A long name matters more than the last hint, which is the least useful.
			int room = widest - 24 - Paint::Width(Paint::Type::Read, hint.text);
			while (hint.hints.size() > 1 && hintsWidth() > room) hint.hints.pop_back();

			String text = Paint::Fit(Paint::Type::Read, hint.text, widest - 24 - hintsWidth());
			int textWidth = Paint::Width(Paint::Type::Read, text);
			int width = 24 + textWidth + hintsWidth() - (text.empty() ? gap : 0);

			Region frame(hint.room.x + (widest - width) / 2, hint.room.y, width, hint.room.h);
			hint.canvas.Paint(frame, [&] {
				Paint::Plate(Region(Point(), frame.size), 9, Color(18, 14, 10, 250), Color(190, 146, 66, 255));
				Paint::Text(Paint::Type::Read, Point(12, 4), text);
				Paint::Hints(Point(12 + textWidth + (text.empty() ? 0 : gap), 5), hint.hints);
			});
		}
		auto lock = core->GetWindowManager()->DrawHUD();
		hint.canvas.ShowOver();
	}

	static std::vector<PointRow> pointRows;

	void SetPointRows(std::vector<PointRow> rows)
	{
		pointRows = std::move(rows);
	}

	static std::set<ieDword> passedBy;

	void SetPassedBy(std::set<ieDword> controls)
	{
		passedBy = std::move(controls);
	}

	static bool Script(Window* win, const char* action, int value = -1)
	{
		return Call(win, action, value).Value<bool>();
	}

	static void Outline(Region r)
	{
		const Color gold { 255, 202, 58, 255 };
		const Color ivory { 255, 252, 192, 255 };
		r.ExpandAllSides(2);
		r = r.Intersect(Region(Point(), VideoDriver->GetScreenSize()));
		if (r.w < 9 || r.h < 9) return;

		auto lock = core->GetWindowManager()->DrawHUD();
		for (auto color : { ColorBlack, gold, ivory, ColorBlack }) {
			VideoDriver->DrawRect(r, color, false);
			r.ExpandAllSides(-1);
		}
	}

	// Keyboard focus belongs to the game (notably TextEdit). Keep the pad's
	// focus separately. Scripts can replace the whole window on any click.
	class Windows : public Layer {
		// The window we're in, and which one it is: GUIINV 2 is the inventory.
		Window* window = nullptr;
		ScriptingGroup_t pack;
		ScriptingId number = 0;

		Control* focus = nullptr;
		Region highlight; // what the frame is around, on the screen
		Control* picked = nullptr; // among the choices in character creation
		int row = 0; // in a list of options
		bool updateHint = false;

		LongText reader; // over the window, which still does the work
		bool readerIsWindow = false; // so leaving one leaves both
		Paint::Canvas message; // a dialog's text, in large type over the small one
		bool messageFits = false;
		Paint::Canvas readKey; // on a text, to say that X enlarges it
		bool readKeyPainted = false;
		Window* keyboard = nullptr; // the window the keyboard was opened for
		Region noteWritten; // where on the map it left the marker

		// Errors in scripts before this window, and until the last frame.
		int failuresBefore = 0;
		int failuresSeen = 0;
		int stuck = 0; // how often a button should have closed it since one
		float nothingFor = 0; // seconds without a window or a game

		// The left stick, moving like a D-pad.
		Button axis = Button::Count;
		float repeat = 0;
		float heldFor = 0; // the button that changes points
		bool waitForMap = false; // it finds its place when it's first drawn
		// Fractions of a pixel the map's marker still owes.
		float mapX = 0;
		float mapY = 0;

		// Where the player left off in each window.
		using WindowKey = std::pair<ScriptingGroup_t, ScriptingId>;
		std::map<WindowKey, ieDword> memory;

		bool Inventory() const { return pack == "GUIINV" && int(number) == Known().inventory; }

		bool Spellbook() const
		{
			bool book = int(number) == Known().spellbook && (pack == "GUIMG" || pack == "GUIPR");
			return book || (pack == "GUIMG" && number == 8);
		}

		static bool OnGround(const Control* c)
		{
			return int(c->ControlID) >= Known().firstOnGround && int(c->ControlID) <= Known().lastOnGround;
		}

		// The story between chapters.
		bool Chapter() const { return pack == "GUICHAP"; }

		bool SavedGames() const { return (pack == "GUISAVE" || pack == "GUILOAD") && number == 0; }

		// How many to take out of a stack, or to buy.
		bool Amount() const { return (pack == "GUIINV" && number == 4) || (pack == "GUISTORE" && number == 16); }

		// Left and right look through the portraits.
		bool Portraits() const { return ((pack == "GUICG" && number == 11) || (pack == "GUIREC" && number == 18)) && Points(focus); }

		// The focus is always on the plus in a row of points.
		static const PointRow* Points(const Control* plus)
		{
			for (const PointRow& points : pointRows) {
				if (plus && plus->ControlID == points.plus) return &points;
			}
			return nullptr;
		}

		// What to highlight for a control: the whole row, instead of a tiny plus.
		Region Place(Control* control) const
		{
			Region place = Bounds(control);
			const PointRow* points = Points(control);
			if (!points) return place;

			for (auto c : window->Controls) {
				if (!c->IsVisible()) continue;
				for (ieDword id : { points->minus, points->label, points->name }) {
					if (c->ControlID == id) place.ExpandToRegion(Bounds(c));
				}
			}
			return place;
		}

		void ChangePoints(const PointRow& points, bool add)
		{
			for (auto c : window->Controls) {
				if (c->ControlID == (add ? points.plus : points.minus)) {
					ClickAt(Bounds(c).Center(), GEM_MB_ACTION);
					return;
				}
			}
		}

		// A cure this character can't have, or something the store won't take.
		// Lists scroll past these like the rest.
		bool GreyedOut(const Control* c) const
		{
			if (pack != "GUISTORE" || c->ControlType != IE_GUI_BUTTON || !(c->Flags() & IE_GUI_BUTTON_PICTURE)) return false;
			return c->DictVariable() == "Index" || c->DictVariable() == "LeftIndex" || c->DictVariable() == "RightIndex";
		}

		// Something to type in: a name, or a longer note.
		static bool Writable(const Control* c)
		{
			return c->ControlType == IE_GUI_EDIT || (c->ControlType == IE_GUI_TEXTAREA && c->Flags() & TextArea::Editable);
		}

		bool CanFocus(Control* c) const
		{
			for (const PointRow& points : pointRows) {
				if (c->ControlID == points.minus || c->ControlID == points.name) return false;
			}
			// Deleting a game is on Y, out of the way.
			int firstDelete = Known().firstDelete;
			if (SavedGames() && int(c->ControlID) >= firstDelete && int(c->ControlID) < firstDelete + 4) return false;
			if (passedBy.count(c->ControlID)) return false;
			// It closes a bag, like B, and often has no text.
			if (pack == "GUISTORE" && c->ControlID == 50) return false;
			// The names of rooms, which have a picture to go to.
			if (c->DictVariable() == "RentIndex" && c->ControlID >= 4) return false;
			if (!c->IsVisible() || (!c->IsReceivingEvents() && !GreyedOut(c))) return false;
			if (!window->Frame().PointInside(Bounds(c).Center())) return false;

			// The map scrolls by itself, so its arrows would only be in the way.
			if (pack == "GUIWMAP") return c->ControlType == IE_GUI_WORLDMAP;

			switch (c->ControlType) {
				case IE_GUI_BUTTON:
				case IE_GUI_LABEL:
					// Torment's empty slots without a picture don't exist for this character.
					if (Inventory() && Known().explainsOnHover && c->Flags() & IE_GUI_BUTTON_NO_IMAGE && !(c->Flags() & IE_GUI_BUTTON_PICTURE)) return false;
					if (Inventory() && c->SupportsAction(Control::DragDropDest)) {
						// Do not skip holes in the backpack grid, or the very
						// first empty ground slot. Both are legal destinations.
						if (core->GetDraggedItem() || int(c->ControlID) == Known().firstOnGround) return true;
						if (c->DictVariable() == "ItemButton") return true;
					}
					if (Known().explainsOnHover && c->ControlType == IE_GUI_BUTTON && c->SupportsAction(Control::ControlActionKey(Control::HoverBegin))) return true;
					return c->SupportsAction(Control::ControlActionKey(Control::Click, 0, GEM_MB_ACTION, 1)) || c->SupportsAction(Control::ControlActionKey(Control::Click, 0, GEM_MB_MENU, 1)) || (core->GetDraggedItem() && c->SupportsAction(Control::DragDropDest)) || (c->ControlType == IE_GUI_BUTTON && c->IsDictBound() && (c->Flags() & (IE_GUI_BUTTON_RADIOBUTTON | IE_GUI_BUTTON_CHECKBOX)));
				case IE_GUI_TEXTAREA:
					{
						// There's no need to go to a text, because X always opens it.
						return static_cast<TextArea*>(c)->selectOptions || Writable(c);
					}
				case IE_GUI_EDIT:
				case IE_GUI_SLIDER:
				case IE_GUI_MAP:
				case IE_GUI_WORLDMAP:
					return true;
				default:
					return false;
			}
		}

		static Region RowBounds(TextArea* ta, int index)
		{
			auto span = ta->selectOptions->TextAtIndex(index);
			if (!span) return Bounds(ta);

			// Bring the row into view first.
			auto r = Bounds(span);
			auto clip = Bounds(ta);
			if (r.y < clip.y)
				ta->ScrollDelta({ 0, clip.y - r.y });
			else if (r.y + r.h > clip.y + clip.h)
				ta->ScrollDelta({ 0, clip.y + clip.h - r.y - r.h });
			return Bounds(span).Intersect(clip);
		}

		void Aim(const Region& rect)
		{
			highlight = rect;
			Pointer::Hide();
			Pointer::MoveTo(rect.Center());
		}

		void Select(Control* next)
		{
			if (Known().explainsOnHover && focus && focus != next && window->Controls.count(focus)) Hover(false);
			focus = next;
			if (picked != focus) picked = nullptr;
			updateHint = true;
			if (!next) return;
			memory[{ pack, number }] = next->ControlID;

			if (auto ta = dynamic_cast<TextArea*>(next)) {
				if (auto options = ta->selectOptions) {
					row = std::max(0, int(options->SelectionIdx()));
					if (Known().explainsOnHover && options->NumOpts()) ta->SelectAvailableOption(row);
					Aim(RowBounds(ta, row));
					return;
				}
			}
			auto area = dynamic_cast<MapControl*>(next);
			const Actor* leader = area ? core->GetFirstSelectedActor() : nullptr;
			waitForMap = area && !area->mosRgn.w;
			if (area && !waitForMap && noteWritten.w) {
				Aim(noteWritten);
				noteWritten = {};
				return;
			}
			if (area && !waitForMap && area->MyMap && leader && leader->GetCurrentArea() == area->MyMap) {
				Aim(Marker(OnScreen(area, leader->Pos)));
				return;
			}
			if (auto world = dynamic_cast<WorldMapControl*>(next)) {
				// Its places can be seen from where the party is.
				auto map = core->GetWorldMap();
				auto here = map->FindNearestEntry(core->GetGame()->CurrentArea);
				// The map itself only finds the party after ordinary travel.
				if (here) world->ScrollTo(here->pos - Point(world->Frame().w / 2, world->Frame().h / 2));
				Aim(here ? Spot(world, here) : Marker(Bounds(world).Center()));
				return;
			}
			if (area) {
				Aim(Marker(Bounds(next).Center()));
				return;
			}
			Aim(Place(next));
			ExplainPoints();
		}

		// Say what gets the points without being asked.
		void ExplainPoints()
		{
			const PointRow* points = Points(focus);
			Control* name = points ? GetControl(points->name, window) : nullptr;
			if (name) name->PerformAction(Control::ControlActionKey(Control::Click, 0, GEM_MB_ACTION, 1));
			if (Known().explainsOnHover) Hover(true);
		}

		// Carried items use it for colors, and are already in the highlight.
		void Hover(bool begin)
		{
			if (!Inventory()) focus->PerformAction(Control::ControlActionKey(begin ? Control::HoverBegin : Control::HoverEnd));
		}

		Control* Find(ieDword id) const
		{
			for (auto c : window->Controls) {
				if (c->ControlID == id && CanFocus(c)) return c;
			}
			return nullptr;
		}

		// Where the player left off, or where the window's script says to start.
		Control* Initial(bool opened = false)
		{
			auto it = memory.find({ pack, number });
			int last = it == memory.end() ? -1 : int(it->second);

			if (!opened) {
				if (Control* c = Find(last)) return c;
				last = -1;
			}
			if (Control* c = Find(Call(window, "Opened", last).Value<long>())) return c;

			// Otherwise a field to fill in or a map, then whatever is nearest the
			// top left.
			Control* best = nullptr;
			int score = INT_MAX;
			for (auto c : window->Controls) {
				if (!CanFocus(c)) continue;

				Region r = Bounds(c);
				int rank = r.y * 640 + r.x;
				if (Writable(c) || c->ControlType == IE_GUI_MAP || c->ControlType == IE_GUI_WORLDMAP) rank = -1;
				if (rank < score) {
					best = c;
					score = rank;
				}
			}
			return best;
		}

		void OpenDescription()
		{
			bool item = pack == "GUIINV" && number == 5;
			bool spell = (pack == "GUIMG" || pack == "GUIPR") && int(number) == Known().spellInfo;
			bool shop = pack == "GUISTORE" && Known().shopInfo.count(number);
			bool log = Known().explainsOnHover && pack == "GUIJRNL" && number == 3; // one long text and nothing else
			if (!item && !spell && !shop && !log && !Chapter()) return;

			auto title = GetControl(0x10000000, window);
			if (!title || title->QueryText().empty()) title = GetControl(0x0fffffff, window);
			for (auto c : window->Controls) {
				if (c->ControlType == IE_GUI_TEXTAREA && c->IsVisible()) {
					String name = title ? title->QueryText() : String(log ? u"Journal" : u"");
					String text = c->QueryText();
					// Torment's descriptions begin with the name again, in capitals.
					size_t end = text.find(u'\n');
					String first = text.substr(0, end);
					String capitals = name;
					TrimString(first);
					StringToUpper(capitals);
					if (Known().explainsOnHover && end != String::npos && first == capitals) text.erase(0, end + 1);
					if (InTorment()) text = Tutorial(text); // its first items explain how to use them
					readerIsWindow = true;
					if (Chapter()) {
						reader = LongText(name, text, { { Button::A, u"Continue" } });
					} else {
						reader = LongText(name.empty() ? u"Description" : name, text, { { Button::A, u"More" }, { Button::B, u"Back" } });
					}
					break;
				}
			}
		}

		// What the window says about the focus: next to a picture, on the map, or
		// in a tooltip.
		String FocusText() const
		{
			if (auto world = dynamic_cast<WorldMapControl*>(focus)) {
				WorldMap* map = core->GetWorldMap();
				for (int i = 0; i < map->GetEntryCount(); ++i) {
					WMPAreaEntry* entry = map->GetEntry(i);
					if (Distance(Spot(world, entry).Center(), highlight.Center()) < 3 && entry->LocCaptionName != ieStrRef::INVALID) return entry->GetCaption();
				}
				return {};
			}
			if (pack != "GUISTORE") {
				// Buttons with words on them speak for themselves.
				if (focus->ControlType == IE_GUI_BUTTON && !focus->QueryText().empty()) return {};
				// The button's own text would begin with a key of the keyboard.
				String tooltip = focus->TooltipText().empty() ? String() : focus->View::TooltipText();
				TrimString(tooltip);
				return tooltip;
			}

			Region from = Bounds(focus);
			String text;
			int nearest = INT_MAX;
			for (auto c : window->Controls) {
				if (c->ControlType != IE_GUI_LABEL || !c->IsVisible()) continue;
				Region r = Bounds(c);
				if (r.Center().y < from.y || r.Center().y >= from.y + from.h || r.x < from.Center().x || r.x >= nearest) continue;
				text = c->QueryText();
				nearest = r.x;
			}
			return text;
		}

		// The text that X shows in large type: the one in focus, or the biggest.
		TextArea* Readable() const
		{
			TextArea* best = nullptr;
			int most = 0;
			for (auto c : window->Controls) {
				auto area = dynamic_cast<TextArea*>(c);
				// One that takes no events is only a label.
				if (!area || !area->IsVisible() || !area->IsReceivingEvents() || area->selectOptions) continue;

				if (!area->ContentHeight()) continue;
				if (c == focus) return area;
				int size = Bounds(area).size.Area();
				if (size > most) {
					best = area;
					most = size;
				}
			}
			return best;
		}

		void Read()
		{
			TextArea* area = Readable();
			if (!area) return;

			readerIsWindow = false;
			reader = LongText(String(), area->QueryText(), { { Button::B, u"Back" } });
		}

		// Items and spells explain themselves, like with the right mouse button.
		bool Explains() const
		{
			return focus && focus->SupportsAction(Control::ControlActionKey(Control::Click, 0, GEM_MB_MENU, 1));
		}

		// Anything to press or to read, apart from the text itself.
		bool Covers(const Region& place, const Control* text) const
		{
			for (auto c : window->Controls) {
				if (c == text || !c->IsVisible() || !Bounds(c).IntersectsRegion(place)) continue;
				if (CanFocus(c) || Points(c) || (c->ControlType == IE_GUI_LABEL && !c->QueryText().empty())) return true;
			}
			return false;
		}

		// Most dialogs only ask a short question, which has room to be large.
		void PaintMessage()
		{
			messageFits = false;
			TextArea* area = window == core->GetWindowManager()->ModalWindow() ? Readable() : nullptr;
			if (!area) return;

			// There's some space around the text, but the buttons are below.
			constexpr int aside = 20;
			constexpr int above = 60;
			Region place = Bounds(area);
			auto lines = Paint::Wrap(Paint::Type::Read, area->QueryText(), place.w - 8);
			int pitch = Paint::LineHeight(Paint::Type::Read);
			if (int(lines.size()) * pitch > place.h) {
				place.x -= aside;
				place.w += 2 * aside;
				lines = Paint::Wrap(Paint::Type::Read, area->QueryText(), place.w - 8);
			}
			int height = int(lines.size()) * pitch;
			if (height > place.h + above) return;
			place.y -= std::max(0, height - place.h);
			place.h = std::max(height, area->ContentHeight());
			if (Covers(place, area)) return;

			messageFits = true;
			message.Paint(place, [&] {
				Paint::Plate(Region(Point(), place.size), 6, Color(18, 14, 10, 255));
				Point pen(4, 0);
				for (const String& line : lines) {
					Paint::Text(Paint::Type::Read, pen, line);
					pen.y += pitch;
				}
			});
		}

		void DrawReadKey()
		{
			if (messageFits) {
				auto lock = core->GetWindowManager()->DrawHUD();
				message.ShowOver();
				return;
			}
			TextArea* area = Explains() ? nullptr : Readable();
			if (!area) return;

			Size size(Paint::KeyWidth(Button::X), Paint::keyHeight);
			if (!readKeyPainted) readKey.Paint(Region(Point(), size), [] { Paint::Key(Point(), Button::X); });
			readKeyPainted = true;

			// On its top right corner, or beside it if there's room, clear of the words.
			Region text = Bounds(area);
			int edge = window->Frame().x + window->Frame().w - size.w;
			Point corner(std::min(text.x + text.w - size.w / 2, edge), std::max(text.y - size.h / 2, 0));
			Region beside(text.x + text.w + 1, text.y, size.w, size.h);
			bool room = beside.x + beside.w <= window->Frame().x + window->Frame().w && !Covers(beside, area);
			readKey.MoveTo(room ? beside.origin : corner);
			auto lock = core->GetWindowManager()->DrawHUD();
			readKey.ShowOver();
		}

		void Refresh(Window* win)
		{
			// The allocator often recycles both Window and Control addresses
			// when one character-creation step replaces the previous one.
			auto ref = win ? win->GetScriptingRef() : nullptr;
			if (win == window && (!ref || (pack == ref->ScriptingGroup() && number == ref->Id))) {
				if (win && focus && (!win->Controls.count(focus) || !CanFocus(focus))) Select(Initial());
				return;
			}

			reader = LongText();
			SetWindowHint({}, {});
			SetPointRows({});
			SetPassedBy({});
			if (keyboard != win) keyboard = nullptr;
			window = win;
			failuresBefore = failuresSeen;
			stuck = 0;
			focus = picked = nullptr;
			messageFits = false;
			if (!win || !ref) return;

			pack = ref->ScriptingGroup();
			number = ref->Id;
			Select(Initial(true));
			OpenDescription();

			// An empty field is what the window is for, so start typing at once.
			if (focus && win != keyboard && Writable(focus) && focus->QueryText().empty()) Keyboard();
		}

		void Keyboard()
		{
			keyboard = window;
			window->SetFocused(focus);
			Panels::Open(Panels::Kind::Keyboard);
		}

		bool MoveRow(TextArea* ta, int dy)
		{
			int next = row + dy;
			if (!ta->selectOptions || next < 0 || next >= int(ta->selectOptions->NumOpts())) return false;

			row = next;
			if (Known().explainsOnHover) ta->SelectAvailableOption(row);
			Aim(RowBounds(ta, row));
			return true;
		}

		// In the first game, this button is beside the scroll bar, right below
		// the saves, but isn't one of them.
		bool CancelsSaves(const Control* c) const
		{
			return int(c->ControlID) == Known().cancelSaves && (pack == "GUILOAD" || pack == "GUISAVE");
		}

		bool ScrollList(int dy, Control* next)
		{
			if (CancelsSaves(focus)) return false;

			// Standalone scroll bars page rows of controls (saves, shops,
			// proficiencies). Only scroll at the edge of their own column.
			auto r = Bounds(focus);
			ScrollBar* bar = nullptr;
			int best = INT_MAX;
			for (auto c : window->Controls) {
				auto sb = dynamic_cast<ScrollBar*>(c);
				if (!sb || !sb->IsDictBound() || !sb->IsVisible() || !sb->IsReceivingEvents()) continue;
				if (Inventory() && !OnGround(focus)) continue;
				if (focus->DictVariable() == "LeftIndex" && sb->DictVariable() != "LeftTopIndex") continue;
				if (focus->DictVariable() == "RightIndex" && sb->DictVariable() != "RightTopIndex") continue;

				Region s = Bounds(sb);
				if (r.Center().y < s.y || r.Center().y >= s.y + s.h) continue;
				int distance = std::abs(s.Center().x - r.Center().x);
				if (distance < best) {
					best = distance;
					bar = sb;
				}
			}
			if (!bar) return false;

			// There's still a visible row to go to.
			if (next && !CancelsSaves(next)) {
				Region n = Bounds(next);
				Region s = Bounds(bar);
				if (n.Center().y >= s.y && n.Center().y < s.y + s.h && std::abs(n.Center().x - r.Center().x) < r.w / 2) return false;
			}

			auto old = bar->GetValue();
			bar->ScrollBySteps(dy);
			if (old == bar->GetValue()) return false;
			ExplainPoints(); // the same button now stands for another row
			return true;
		}

		static bool IsSpell(const Control* c)
		{
			return int(c->ControlID) >= Known().firstSpell && int(c->ControlID) <= Known().lastSpell;
		}

		bool ChoosesLevel(const Control* c) const
		{
			return int(c->ControlID) > Known().lastSpell && c->ControlID < (pack == "GUIMG" ? 65 : 62);
		}

		// Torment's notes are written right on the map.
		bool WriteOnMap()
		{
			auto area = dynamic_cast<MapControl*>(focus);
			Control* field = area ? area->LinkedLabel : nullptr;
			if (!field || field->ControlType != IE_GUI_EDIT || area->GetValue() != MapControl::VIEW_NOTES) return false;

			Point place = area->ConvertPointFromScreen(highlight.Center());
			const MapNote* note = area->MapNoteAtPoint(place);
			if (note && note->readonly) return true;

			area->notePos = note ? note->Pos : area->ConvertPointToGame(place);
			area->ClickHandle({}); // tells the script where it goes
			area->SetValue(MapControl::EDIT_NOTE);
			field->SetFlags(View::IgnoreEvents, BitOp::NAND);
			field->SetText(note ? note->text : String());
			window->SetFocused(field);
			noteWritten = highlight;
			Panels::Open(Panels::Kind::Keyboard);
			return true;
		}

		static Region Marker(Point p)
		{
			return Region(p - Point(9, 9), Size(18, 18));
		}

		// Where to go for a place on the world map. In Torment it's far from
		// its picture, so frame that instead.
		static Region Spot(const WorldMapControl* world, const WMPAreaEntry* entry)
		{
			Point place = world->ConvertPointToScreen(entry->pos - world->Pos);
			auto icon = entry->GetMapIcon(core->GetWorldMap()->bam.get());
			if (!Known().explainsOnHover || !icon) return Marker(place);
			return Region(place - icon->Frame.origin, icon->Frame.size);
		}

		Point OnScreen(const MapControl* area, const Point& place) const
		{
			return window->ConvertPointToScreen(area->ConvertPointFromGame(place));
		}

		// Moves the marker anywhere on the map of the area. False at its edge.
		bool Nudge(const MapControl* area, const Point& step)
		{
			Region edge(window->ConvertPointToScreen(area->mosRgn.origin), area->mosRgn.size);
			Point old = highlight.Center();
			Point next = old + step;
			next.x = Clamp(next.x, edge.x, edge.x + edge.w - 1);
			next.y = Clamp(next.y, edge.y, edge.y + edge.h - 1);
			if (next == old) return false;

			Aim(Marker(next));
			updateHint = true;
			return true;
		}

		void WalkThere(const MapControl* area)
		{
			Point place = area->ConvertPointToGame(area->ConvertPointFromScreen(highlight.Center()));
			if (!area->MyMap->IsExplored(place)) return;
			Back(false);
			World::WalkTo(place);
		}

		bool MoveMap(Point dir)
		{
			auto world = dynamic_cast<WorldMapControl*>(focus);
			auto area = dynamic_cast<MapControl*>(focus);
			if (!world && !area) return false;

			int best = INT_MAX;
			Region target;
			auto consider = [&](const Region& place) {
				int score = Score(highlight, place, dir, false);
				if (score < best) {
					best = score;
					target = place;
				}
			};

			if (world) {
				auto map = core->GetWorldMap();
				for (int i = 0; i < map->GetEntryCount(); ++i) {
					auto entry = map->GetEntry(i);
					if ((entry->GetAreaStatus() & WMP_ENTRY_VISIBLE) && entry->GetMapIcon(map->bam.get()))
						consider(Spot(world, entry));
				}
			} else if (area->MyMap && area->GetValue() == MapControl::VIEW_NOTES) {
				auto map = area->MyMap;
				for (unsigned i = 0; i < map->GetMapNoteCount(); ++i) {
					auto p = map->GetMapNote(i).Pos;
					if (map->IsExplored(p)) consider(Marker(OnScreen(area, p)));
				}
			}
			if (best == INT_MAX) return area && area->MyMap && Nudge(area, { dir.x * 12, dir.y * 12 });

			if (world) {
				Point old = world->Pos;
				world->ScrollDelta(target.Center() - Bounds(world).Center());
				target.origin += old - world->Pos;
			}
			Aim(target);
			updateHint = true;
			return true;
		}

		Control* Neighbour(Region from, Point dir, bool wrap) const
		{
			Control* best = nullptr;
			int score = INT_MAX;
			for (auto c : window->Controls) {
				if (c == focus || !CanFocus(c)) continue;
				int rank = Score(from, Place(c), dir, wrap);
				if (rank < score) {
					score = rank;
					best = c;
				}
			}
			return best;
		}

		Control* UnderPointer() const
		{
			for (auto c : window->Controls) {
				if (CanFocus(c) && Bounds(c).PointInside(Pointer::Position())) return c;
			}
			return nullptr;
		}

		void Move(Point dir)
		{
			if (!focus) {
				Select(Initial());
				return;
			}
			if (Pointer::Shown()) {
				if (auto c = UnderPointer()) {
					Select(c);
					return;
				}
				focus = nullptr;
				Control* next = Neighbour(Region(Pointer::Position(), Size(1, 1)), dir, false);
				Select(next ? next : Initial());
				return;
			}

			if (dir.y) {
				auto ta = dynamic_cast<TextArea*>(focus);
				if (ta && MoveRow(ta, dir.y)) return;
			}
			if (dir.x) {
				if (auto slider = dynamic_cast<Slider*>(focus)) {
					int pos = int(slider->GetPosition()) + dir.x;
					if (pos >= 0 && pos < slider->KnobStepsCount) {
						slider->SetPosition(pos);
						slider->PerformAction(Control::ValueChange);
						return;
					}
				}
			}
			if (MoveMap(dir)) return;
			if (!pointRows.empty() && (Amount() || (Portraits() && dir.x))) {
				ChangePoints(pointRows[0], dir.x > 0 || dir.y < 0);
				return;
			}

			Control* next = Neighbour(highlight, dir, false);
			// Past the last spell in a row comes the next spell level.
			if (Spellbook() && dir.x && IsSpell(focus) && (!next || int(next->ControlID) < Known().firstSpell || ChoosesLevel(next))) {
				Script(window, "ChangeLevel", dir.x);
				return;
			}
			if (dir.y && ScrollList(dir.y, next)) return;
			if (!next) next = Neighbour(highlight, dir, true);
			if (next) Select(next);
		}

		void Click(EventButton button)
		{
			if (Pointer::Shown()) {
				Control* c = button == GEM_MB_ACTION ? UnderPointer() : nullptr;
				if (c && Writable(c)) {
					Select(c);
					Keyboard();
					return;
				}
				if (c && Inventory() && !core->GetDraggedItem()) Script(window, "Remember", c->ControlID);
				Pointer::Click(button);
				return;
			}
			if (!focus) return;

			if (button == GEM_MB_ACTION) {
				if (Writable(focus)) {
					Keyboard();
					return;
				}
				if (auto ta = dynamic_cast<TextArea*>(focus)) {
					ta->SelectAvailableOption(row);
					if (!Script(window, "Listen") && Known().explainsOnHover) Read();
					return;
				}
				if (auto area = dynamic_cast<MapControl*>(focus)) {
					// Not when a spell asks for a place to look at.
					bool plain = area->GetValue() == MapControl::VIEW_NOTES || area->GetValue() == MapControl::NO_NOTES;
					if (plain && area->MyMap && area->mosRgn.w > 0) {
						WalkThere(area);
						return;
					}
				}
				// Picking a race or a class shows what it's like. The same again means yes.
				bool choice = pack == "GUICG" && (focus->Flags() & IE_GUI_BUTTON_RADIOBUTTON);
				bool secondClass = pack == "GUIREC" && number == 6;
				if (focus->ControlType == IE_GUI_BUTTON && focus->IsDictBound() && (choice || secondClass)) {
					if (picked == focus) {
						Back(true);
						return;
					}
					picked = focus;
				}
				if (Inventory() && !core->GetDraggedItem()) Script(window, "Remember", focus->ControlID);
				if (Spellbook() && IsSpell(focus) && int(focus->ControlID) < Known().firstKnown && Script(window, "Quick", focus->ControlID)) return;
			}
			ClickAt(highlight.Center(), button);
		}

		void ClickAt(const Point& place, EventButton button)
		{
			// A rapid second press means another single click, never a
			// double-click (which would split a stack or open a quantity box).
			for (bool down : { true, false }) {
				auto e = EventMgr::CreateMouseBtnEvent(place, button, down);
				e.mouse.repeats = 1;
				window->DispatchEvent(e);
			}
		}

		void ChangePC(int step)
		{
			if (window != GetWindow(0, "WIN_TOP")) return;
			auto game = core->GetGame();
			int count = game->GetPartySize(false);
			int pc = game->GetSelectedPCSingle();
			if (count < 2 || !pc) return;

			// DropDraggedItem checks the distance from the *selected* PC.
			// Check from the owner before switching, or a transfer would
			// work even from another area.
			const Actor* owner = nullptr;
			if (core->GetDraggedItem()) {
				int source = Call(window, "Owner", pc).Value<long>();
				owner = game->FindPC(source);
			}

			for (int i = 1; i < count; ++i) {
				pc = 1 + (pc - 1 + step + count) % count;
				auto to = game->FindPC(pc);
				if (!to || !Script(window, "HasSamePage", pc)) continue;

				if (owner) {
					unsigned reach = gamedata->GetMiscRule("MAX_DRAGGING_DISTANCE");
					if (to->GetCurrentArea() != owner->GetCurrentArea() || SquaredPersonalDistance(owner, to) > reach * reach) continue;
				}
				game->SelectPCSingle(pc);
				focus = nullptr; // the page can be disabled until the selection event
				// Start over where this one may level up, or needs another cure.
				if (pack == "GUIREC" || window == GetWindow(0, "WINHEAL")) memory.erase({ pack, number });
				return;
			}
		}

		// Whether the same window moved on to its next step.
		bool Back(bool done)
		{
			if (Script(window, done ? "Done" : "Back", focus ? int(focus->ControlID) : -1)) return false;
			if (done && pack == "GUICG" && number == 0) {
				Click(GEM_MB_ACTION);
				return false;
			}
			// New spells come one level after another in the same window.
			bool spells = (pack == "GUICG" && number == 7) || (pack == "GUIREC" && number == 8);
			Control* button = done && spells ? GetControl(pack == "GUICG" ? 0 : 28, window) : nullptr;
			bool nextLevel = button && !button->IsDisabled();

			KeyboardKey key = done && window->HotKeys.count(GEM_RETURN) ? GEM_RETURN : GEM_ESCAPE;
			window->DispatchEvent(EventMgr::CreateKeyEvent(key, true));
			if (!nextLevel || window != Front()) return false;
			Select(Initial(true));
			return true;
		}

		// Closing one of these loses a choice, or the new character.
		bool Precious() const
		{
			bool death = number == 17 && pack.BeginsWith("GUIW");
			return death || pack == "GUICG" || (pack == "GUIREC" && number == 8);
		}

		// After an error in its script, a window may not know how to close.
		void GetOut(bool done)
		{
			Window* before = window;
			int failures = Rescue::Failures();
			bool movedOn = Back(done);
			if (Rescue::Failures() == failuresBefore || Front() != before) return;

			bool failed = Rescue::Failures() != failures;
			if (movedOn && !failed) {
				stuck = 0;
				return;
			}
			int presses = Precious() ? 4 : failed ? 1 : 2;
			if (++stuck < presses) return;

			Log(WARNING, "Flip", "Closing {} {}, which had an error in its script.", pack, number);
			before->Close();
		}

		// Cancelling Load after a death leaves neither a window nor a game, and so
		// can a window that fails to open.
		void LeaveNothing(float seconds)
		{
			nothingFor = window || core->GetGameControl() || core->QuitFlag ? 0 : nothingFor + seconds;
			if (nothingFor < 0.5F) return;
			nothingFor = 0;
			core->SetNextScript("Start");
		}

	public:
		bool Active() const override
		{
			return !core->GetGameControl() || Front() || InDialogue();
		}

		void Press(Button b) override
		{
			auto win = Front();
			if (win && Movie(win)) {
				if (b == Button::A || b == Button::B || b == Button::Start || b == Button::X)
					win->DispatchEvent(EventMgr::CreateKeyEvent(b == Button::X ? 's' : GEM_RETURN, true));
				return;
			}
			Refresh(win);
			if (!window) {
				if (b == Button::A && InDialogue()) Pointer::Click();
				return;
			}
			updateHint = true;

			if (!reader.Empty()) {
				if (IsDirection(b)) reader.Scroll(b);
				if (b == Button::A && Chapter()) {
					if (reader.AtEnd()) {
						Back(true);
					} else {
						reader.Scroll(Button::Right);
					}
				} else if (b == Button::A) {
					reader = LongText();
				}
				if (b == Button::B || b == Button::Start) {
					if (readerIsWindow) {
						GetOut(false);
					} else {
						reader = LongText();
					}
				}
				return;
			}
			if (IsDirection(b)) {
				Move(Direction(b));
				return;
			}
			const PointRow* points = Pointer::Shown() ? nullptr : Points(focus);
			if ((Amount() || Portraits()) && b == Button::A && !Pointer::Shown()) {
				Back(true);
				return;
			}
			if (points && (b == Button::A || b == Button::Y)) {
				ChangePoints(*points, b == Button::A);
				heldFor = 0;
				return;
			}

			switch (b) {
				case Button::A:
					Click(GEM_MB_ACTION);
					break;
				case Button::B:
					GetOut(false);
					break;
				case Button::Start:
					GetOut(true);
					break;
				case Button::Y:
					{
						auto c = Pointer::Shown() ? UnderPointer() : focus;
						if (!c || !Script(window, "Quick", c->ControlID)) Click(GEM_MB_ACTION);
						break;
					}
				case Button::L1:
				case Button::R1:
					Script(window, "ChangeWindow", b == Button::R1 ? 1 : -1);
					break;
				case Button::L2:
				case Button::R2:
					ChangePC(b == Button::R2 ? 1 : -1);
					break;
				default:
					break;
			}
		}

		void Tap(Button b) override
		{
			if (b != Button::X || !window || window != Front()) return;
			Refresh(window);
			if (!reader.Empty() || core->GetDraggedItem()) return;

			if (!Pointer::Shown() && WriteOnMap()) return;
			if (Pointer::Shown() || Explains()) {
				Click(GEM_MB_MENU);
			} else {
				Read();
			}
		}

		void Hold(Button b) override
		{
			if (b == Button::Select) Panels::Open(Panels::Kind::Guide);
			if (b != Button::X || !window || window != Front() || core->GetDraggedItem()) return;
			Refresh(window);
			auto c = Pointer::Shown() ? UnderPointer() : focus;
			if (c && reader.Empty() && !Script(window, "Amount", c->ControlID)) Click(GEM_MB_MENU);
		}

		void Repeat(Button b) override { Press(b); }

		void Tick(const Pad& pad, float seconds) override
		{
			Refresh(Front());
			failuresSeen = Rescue::Failures();
			Pointer::Move(pad.right, seconds, false);
			LeaveNothing(seconds);
			if (!window) return;

			if (window->HasFocus() && !focus && !window->IsDisabled() && updateHint) Select(Initial());
			if (Pointer::Shown()) reader = LongText();

			const PointRow* points = Pointer::Shown() || !reader.Empty() ? nullptr : Points(focus);
			auto area = dynamic_cast<MapControl*>(focus);
			if (waitForMap && area && area->mosRgn.w) Select(area);
			// Leaving the keyboard without a note.
			if (area && area->GetValue() == MapControl::EDIT_NOTE && !Panels::IsOpen()) area->SetValue(MapControl::VIEW_NOTES);
			if (updateHint && !focus) SetWindowHint({}, {});
			if (updateHint && focus && !Pointer::Shown()) Call(window, "Hint", focus->ControlID, FocusText());
			if (updateHint && picked && picked == focus) SetWindowHint(focus->QueryText(), { { Button::A, u"Done" } });
			if (updateHint) PaintMessage();
			updateHint = false;

			// Holding on spends the many points of a thief's skills.
			if (points && (pad.Down(Button::A) || pad.Down(Button::Y))) {
				constexpr float wait = 0.4F;
				// Torment has only a few points for abilities, and each one matters.
				const float pace = Known().explainsOnHover && pack == "GUICG" ? 0.14F : 0.05F;
				heldFor += seconds;
				if (heldFor > wait + pace) {
					heldFor = wait;
					ChangePoints(*points, pad.Down(Button::A));
					updateHint = true;
				}
			}

			auto stick = pad.left;
			if (area && area->MyMap && reader.Empty() && !Pointer::Shown()) {
				constexpr float speed = 190; // pixels a second
				mapX += stick.x * speed * seconds;
				mapY += stick.y * speed * seconds;
				Point step = Point(int(mapX), int(mapY));
				mapX -= step.x;
				mapY -= step.y;
				if (!step.IsZero()) Nudge(area, step);
				stick = {};
			}
			Button dir = Button::Count;
			if (std::max(std::abs(stick.x), std::abs(stick.y)) > 0.45f) {
				if (std::abs(stick.x) > std::abs(stick.y))
					dir = stick.x > 0 ? Button::Right : Button::Left;
				else
					dir = stick.y > 0 ? Button::Down : Button::Up;
			}

			repeat -= seconds;
			if (dir != Button::Count && (dir != axis || repeat <= 0)) {
				Press(dir);
				repeat = dir == axis ? 0.10f : 0.32f;
			}
			axis = dir;
		}

		void Draw() override
		{
			if (Pointer::Shown() || !window || window != Front()) return;
			if (!reader.Empty()) {
				auto lock = core->GetWindowManager()->DrawHUD();
				reader.Draw();
				return;
			}
			if (focus) {
				if (auto drag = core->GetDraggedItem()) {
					auto lock = core->GetWindowManager()->DrawHUD();
					if (drag->cursor) VideoDriver->BlitSprite(drag->cursor, highlight.Center());
				}
				Outline(highlight);
			}
			DrawReadKey();
			DrawHint();
		}

		void Leave() override
		{
			reader = LongText();
			window = nullptr;
			focus = nullptr;
			axis = Button::Count;
			nothingFor = 0;
			Pointer::Hide();
		}

		Highlight Where()
		{
			Highlight here;
			if (window) Refresh(Front()); // a script may have replaced it since the last frame
			if (!window) return here;
			here.pack = pack;
			here.window = number;
			here.reading = !reader.Empty();
			if (!focus) return here;
			here.control = focus->ControlID;
			here.place = highlight;

			// Go everywhere the D-pad does.
			std::set<const Control*> reached { focus };
			std::vector<Control*> next { focus };
			Control* start = focus;
			while (!next.empty()) {
				focus = next.back();
				next.pop_back();
				for (Point dir : { Point(0, -1), Point(0, 1), Point(-1, 0), Point(1, 0) }) {
					Control* c = Neighbour(Place(focus), dir, false);
					if (!c) c = Neighbour(Place(focus), dir, true);
					if (c && reached.insert(c).second) next.push_back(c);
				}
			}
			focus = start;
			for (Control* c : window->Controls) {
				if (CanFocus(c)) (reached.count(c) ? here.reachable : here.unreachable).push_back(c->ControlID);
			}
			return here;
		}
	};

	static Windows& TheWindows()
	{
		// Never destroyed, because the video driver goes away before it would be.
		static auto& windows = *new Windows;
		return windows;
	}

	Layer& WindowLayer()
	{
		return TheWindows();
	}

	void PressHighlight()
	{
		TheWindows().Press(Button::A);
	}

	Highlight FindHighlight()
	{
		return TheWindows().Where();
	}

}
}
