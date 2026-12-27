// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Hud.h"

#include "ie_stats.h"

#include "Game.h"
#include "GameData.h"
#include "Interface.h"
#include "ScriptEngine.h"

#include "Flip/Clock.h"
#include "Flip/Faces.h"
#include "Flip/FightLog.h"
#include "Flip/Paint.h"
#include "Flip/Panels.h"
#include "Flip/Rest.h"
#include "Flip/Tips.h"
#include "Flip/Tutorial.h"
#include "Flip/Walking.h"
#include "GUI/GUIScriptInterface.h"
#include "GUI/GameControl.h"
#include "GUI/WindowManager.h"
#include "Scriptable/Actor.h"

#include <cmath>
#include <deque>
#include <dirent.h>
#include <fstream>

namespace GemRB {
namespace Flip {
	namespace Hud {

		using Paint::Type;
		namespace Colors = Paint::Colors;

		static constexpr int margin = 8;
		static constexpr int stripWidth = 142;
		static const Size faceSize(42, 46);

		// What the party strip shows about someone. It's repainted when this changes.
		struct Member {
			ieDword id = 0;
			ResRef portrait;
			int health = 0;
			int maxHealth = 0;
			bool selected = false;
			bool leader = false;
			bool canLevelUp = false;
			bool hurt = false; // just now
			int mood = 0; // see Faces.h
			std::vector<int> ailments;

			bool operator==(const Member& other) const
			{
				return id == other.id && portrait == other.portrait && health == other.health && maxHealth == other.maxHealth && selected == other.selected && leader == other.leader && canLevelUp == other.canLevelUp && hurt == other.hurt && mood == other.mood && ailments == other.ailments;
			}
		};

		// Changes less often than the rest, and takes longer to find out.
		struct Known {
			ResRef portrait;
			int mood = 0;
			Holder<Sprite2D> picture;
			int health = 0;
			tick_t hurtAt = 0;
			int experience = -1;
			int level = -1;
			bool canLevelUp = false;
		};

		struct Note {
			Paint::Canvas canvas;
			std::vector<String> lines;
			int width = 0;
			int height = 0;
			tick_t shownFor = 0;
			tick_t readingTime = 0;
			bool tip = false;
		};

		struct State {
			std::vector<Hint> hints;
			bool hintsChanged = false;
			Paint::Canvas hintLine;

			std::vector<Member> party;
			std::map<ieDword, Known> known;
			std::map<int, Holder<Sprite2D>> icons; // of ailments
			Paint::Canvas strip;
			tick_t stripChanged = 0;
			float stripAlpha = 1;

			std::deque<Note> notes;
			tick_t notesDrawn = 0; // when
			Region notesArea; // and where

			Paint::Canvas sign;
			String signText;
			Region signArea;
			bool signShown = false;
			tick_t promptsDrawn = 0; // the sign and the hints

			Paint::Canvas battery;
			int batteryPercent = -1; // only when it's low
			int batteryShown = -1;
			tick_t batteryChecked = 0;
		};

		// Never destroyed, because the video driver goes away before it would be.
		static State& state = *new State;

		void SetHints(std::vector<Hint> hints)
		{
			if (hints == state.hints) return;
			state.hints = std::move(hints);
			state.hintsChanged = true;
		}

		const std::vector<Hint>& Hints()
		{
			return state.hints;
		}

		void HideGameFrame()
		{
			const Game* game = core->GetGame();
			if (!game || !core->GetGameControl() || core->InCutSceneMode(false)) return;

			bool needed = GetWindow(0, "WIN_TOP") != nullptr;
			bool shown = !(game->ControlStatus & CS_HIDEGUI);
			if (needed != shown) core->ToggleViewsVisible(needed, "HIDE_CUT");
		}

		// --- Hints ---

		static void PaintHints(const Region& line)
		{
			constexpr int gap = 7;
			constexpr int padding = 6;
			int top = (line.h - Paint::keyHeight) / 2;
			int right = line.w - margin;

			auto width = [&](const Hint& hint, Type type) {
				return padding + Paint::KeyWidth(hint.button) + gap + Paint::Width(type, hint.text) + padding + 4;
			};
			auto draw = [&](const Hint& hint, Type type, int left) {
				Region plate(left, 0, width(hint, type), line.h);
				Paint::Plate(plate, line.h / 2, Colors::Shade);
				int pen = left + padding;
				pen += Paint::Key(Point(pen, top), hint.button) + gap;
				Paint::Text(type, Point(pen, (line.h - Paint::LineHeight(type)) / 2), hint.text);
			};

			int used = margin;
			Hint first = state.hints[0];
			if (!first.text.empty()) {
				first.text = Paint::Fit(Type::Title, first.text, line.w * 3 / 5);
				draw(first, Type::Title, margin);
				used += width(first, Type::Title);
			}

			for (size_t i = 1; i < state.hints.size(); ++i) {
				const Hint& hint = state.hints[i];
				int next = right - width(hint, Type::Label);
				if (next < used + margin) break;
				draw(hint, Type::Label, next);
				right = next - gap;
			}
		}

		static constexpr int hintsHeight = 36 + margin / 2;

		static void DrawHints()
		{
			if (state.hints.empty()) return;

			if (state.hintsChanged) {
				state.hintsChanged = false;
				Size screen = VideoDriver->GetScreenSize();
				Region line(0, screen.h - hintsHeight, screen.w, 36);
				state.hintLine.Paint(line, [&] { PaintHints(line); });
			}
			state.hintLine.Show();
		}

		// --- The party ---

		// The rows of statdesc.2da worth a warning, worst first. Everyone in a late
		// fight has a dozen blessings, so those stay on the character screen.
		static const std::vector<int> ailments {
			51, 13, 55, 130, 14, 78, 79, 0, 1, 43, 3, 47, 48, 36, 143, 6, 142, 129, 144, 125,
			8, 34, 7, 126, 41, 100, 45, 44, 35, 53, 59, 91, 86, 97, 101, 102, 105, 106, 83, 113, 112, 4, 39
		};

		// Torment has no such icons. Its portraits show most of it, and the spells
		// that cause the others lend their pictures.
		static const std::vector<std::pair<ieDword, ResRef>> tormentAilments {
			{ STATE_CONFUSED, "SP038" }, { STATE_CHARMED, "SP014" }, { STATE_BLIND, "SP015" }, { STATE_PST_CURSE, "SP068" }
		};

		static Holder<Sprite2D> AilmentIcon(int row)
		{
			auto found = state.icons.find(row);
			if (found != state.icons.end()) return found->second;
			if (InTorment()) {
				return state.icons[row] = Paint::Scaled(gamedata->GetBAMSprite(tormentAilments[row].second, 0, 0, true), 0.8F);
			}
			// The icons are a font, whose first characters aren't states.
			return state.icons[row] = Paint::Scaled(gamedata->GetBAMSprite("STATES2", row + 65, 0, true), 2);
		}

		static Holder<Sprite2D> Face(const Actor& actor, int mood)
		{
			auto portrait = MoodPortrait(actor, mood);
			if (!portrait) portrait = actor.CopyPortrait(1);
			if (!portrait) return nullptr;
			// Portraits are taller than this, with little to see at the bottom.
			Size size = portrait->Frame.size;
			Region part(0, 0, size.w, std::min(size.h, size.w * faceSize.h / faceSize.w));
			part.y = (size.h - part.h) / 4;
			if (size.w > size.h) {
				// Torment's are wide, with the face in the middle.
				part = Region(0, 0, size.h * faceSize.w / faceSize.h, size.h);
				part.x = (size.w - part.w) / 2;
			}
			return Paint::Scaled(portrait, part, faceSize);
		}

		static std::vector<int> Ailments(const Actor& actor)
		{
			constexpr size_t most = 3;
			std::vector<int> found;
			if (InTorment()) {
				for (size_t i = 0; i < tormentAilments.size(); ++i) {
					if (actor.GetStat(IE_STATE_ID) & tormentAilments[i].first) found.push_back(i);
				}
				return found;
			}
			if (!actor.PCStats) return found;

			std::string states = actor.PCStats->GetStateString();
			for (int row : ailments) {
				if (states.find(char(row + 66)) == std::string::npos) continue;
				found.push_back(row);
				if (found.size() == most) break;
			}
			return found;
		}

		static Member Describe(const Actor& actor, const Actor* leader, tick_t now)
		{
			Known& known = state.known[actor.GetGlobalID()];
			Member member;
			member.id = actor.GetGlobalID();
			member.portrait = actor.SmallPortrait;
			member.health = std::max<int>(actor.GetStat(IE_HITPOINTS), 0);
			member.maxHealth = actor.GetStat(IE_MAXHITPOINTS);
			member.selected = actor.Selected;
			member.leader = &actor == leader;
			member.mood = Mood(actor);
			member.ailments = Ailments(actor);
			if (actor.GetStat(IE_STATE_ID) & STATE_DEAD) member.health = 0;

			if (!known.picture || known.portrait != member.portrait || known.mood != member.mood) {
				known.portrait = member.portrait;
				known.mood = member.mood;
				known.picture = Face(actor, member.mood);
			}

			if (member.health < known.health) known.hurtAt = now;
			known.health = member.health;
			member.hurt = known.hurtAt && now < known.hurtAt + 350;

			int experience = actor.GetStat(IE_XP);
			if (InTorment()) {
				// The Nameless One has a count for each of his classes.
				experience += actor.GetStat(IE_XP_MAGE) + actor.GetStat(IE_XP_THIEF);
			}
			int level = actor.GetXPLevel(false);
			if (experience != known.experience || level != known.level) {
				known.experience = experience;
				known.level = level;
				known.canLevelUp = core->GetGUIScriptEngine()->RunFunction("LUCommon", "CanLevelUp", int(actor.InParty)).Value<bool>();
			}
			member.canLevelUp = known.canLevelUp;
			return member;
		}

		static std::vector<Member> Party(tick_t now)
		{
			const Game* game = core->GetGame();
			const Actor* leader = core->GetFirstSelectedPC(false);
			std::vector<Member> party;
			for (int i = 1; i <= game->GetPartySize(false); ++i) {
				const Actor* actor = game->FindPC(i);
				if (!actor) continue;
				party.push_back(Describe(*actor, leader, now));
				if (party.back().canLevelUp) ShowTip(Flip::Tip::LevelUp);
			}
			return party;
		}

		static void PaintMember(const Member& member, int top)
		{
			constexpr int barHeight = 7;
			Region face(Point(stripWidth - faceSize.w - 4, top + 3), faceSize);
			// Everyone is usually selected, so the leader also steps forward.
			if (member.leader) face.x -= 8;

			Color border = member.leader ? Colors::Gold : member.selected ? Colors::Good :
											Color(70, 60, 46, 255);
			Region frame(face.x - 2, face.y - 2, face.w + 4, face.h + barHeight + 4);
			VideoDriver->DrawRect(frame, ColorBlack);

			auto picture = state.known[member.id].picture;
			if (picture) {
				Color tint = !member.health ? Color(80, 80, 88, 255) : member.hurt ? Color(255, 90, 70, 255) :
												     ColorWhite;
				Paint::Picture(picture, face.origin, tint);
			}

			Region bar(face.x, face.y + face.h + 1, face.w, barHeight - 1);
			float ratio = member.maxHealth > 0 ? float(member.health) / member.maxHealth : 0;
			Color color = ratio > 0.66F ? Colors::Good : ratio > 0.33F ? Colors::Fair :
										     Colors::Poor;
			VideoDriver->DrawRect(bar, Color(52, 16, 12, 255));
			bar.w = std::ceil(bar.w * std::min(ratio, 1.0F));
			VideoDriver->DrawRect(bar, color);

			VideoDriver->DrawRect(frame, border, false);
			frame.ExpandAllSides(-1);
			VideoDriver->DrawRect(frame, member.leader || member.selected ? border : ColorBlack, false);

			if (member.canLevelUp) {
				Paint::Plate(Region(face.x - 9, face.y - 1, 19, 19), 9, Colors::Gold, ColorBlack);
				VideoDriver->DrawRect(Region(face.x - 4, face.y + 7, 9, 3), Colors::Ink);
				VideoDriver->DrawRect(Region(face.x - 1, face.y + 4, 3, 9), Colors::Ink);
			}

			constexpr int icon = 26;
			int left = face.x - 5;
			for (int row : member.ailments) {
				left -= icon + 2;
				Paint::Picture(AilmentIcon(row), Point(left, face.y + 20));
			}
		}

		static void DrawParty(tick_t now, bool important)
		{
			constexpr int pitch = 60;
			std::vector<Member> party = Party(now);

			if (!(party == state.party)) {
				state.party = std::move(party);
				state.stripChanged = now;
				Size screen = VideoDriver->GetScreenSize();
				Region strip(screen.w - stripWidth, margin / 2, stripWidth, pitch * std::max<int>(state.party.size(), 1));
				state.strip.Paint(strip, [&] {
					int top = 0;
					for (const Member& member : state.party) {
						PaintMember(member, top);
						top += pitch;
					}
				});
			}

			// Out of the way while nothing is going on.
			bool lively = important || now < state.stripChanged + 4000;
			float target = lively ? 1 : 0.6F;
			if (std::abs(target - state.stripAlpha) > 0.001F) Stir();
			state.stripAlpha += Clamp(target - state.stripAlpha, -0.03F, 0.15F);
			state.strip.Show(state.stripAlpha * 255);
		}

		// --- Messages ---

		// Buttons, if there are any, go before the text.
		static void AddNote(std::vector<String> lines, const std::vector<Button>& buttons, tick_t readingTime)
		{
			constexpr size_t most = 3;
			for (Note& old : state.notes) {
				if (old.lines == lines) {
					old.readingTime = old.shownFor + readingTime;
					return;
				}
			}

			int left = 10;
			for (Button button : buttons) left += Paint::KeyWidth(button) + 6;
			int width = 0;
			for (const String& line : lines) width = std::max(width, Paint::Width(Type::Read, line));
			int height = lines.size() * Paint::LineHeight(Type::Read) + 8;
			Region frame(margin, 0, left + width + 10, height);

			Note note;
			note.canvas.Paint(frame, [&] {
				Color border = buttons.empty() ? Colors::Clear : Color(190, 146, 66, 255);
				Paint::Plate(Region(Point(), frame.size), 8, Colors::Shade, border);
				Point key(10, 5);
				for (Button button : buttons) key.x += Paint::Key(key, button) + 6;

				Point pen(left, 4);
				for (const String& line : lines) {
					Paint::Text(Type::Read, pen, line);
					pen.y += Paint::LineHeight(Type::Read);
				}
			});
			note.lines = std::move(lines);
			note.width = frame.w;
			note.height = height;
			note.readingTime = readingTime;
			note.tip = !buttons.empty();
			state.notes.push_back(std::move(note));
			if (state.notes.size() > most) state.notes.pop_front();
		}

		static size_t Letters(const std::vector<String>& lines)
		{
			size_t letters = 0;
			for (const String& line : lines) letters += line.length();
			return letters;
		}

		void Toast(const String& text)
		{
			const size_t mostLines = Panels::IsOpen() ? 3 : 9; // a conversation leaves less room
			constexpr int widest = 430;

			std::vector<String> lines = Paint::Wrap(Type::Read, text, widest);
			// Some of the game's messages have empty lines around them.
			lines.erase(std::remove(lines.begin(), lines.end(), String()), lines.end());
			if (lines.empty()) return;
			if (lines.size() > mostLines) {
				lines.resize(mostLines);
				lines.back() = Paint::Fit(Type::Read, lines.back() + u" …", widest);
			}
			AddNote(lines, {}, 2500 + 45 * Letters(lines));
		}

		bool Tip(const std::vector<Button>& buttons, const String& text)
		{
			for (const Note& note : state.notes) {
				if (note.tip) return false;
			}
			std::vector<String> lines = Paint::Wrap(Type::Read, text, 360);
			AddNote(lines, buttons, 5000 + 60 * Letters(lines));
			return true;
		}

		void DrawToasts(Point pen, bool tips)
		{
			state.notesArea = Region();
			// Notes wait while a window or a cutscene hides them.
			tick_t now = GetMilliseconds();
			tick_t elapsed = std::min<tick_t>(now - state.notesDrawn, 100);
			state.notesDrawn = now;

			const int lowest = VideoDriver->GetScreenSize().h - 40; // above the button prompts
			constexpr tick_t fade = 300;
			for (auto note = state.notes.begin(); note != state.notes.end();) {
				if (note->tip && !tips) {
					++note;
					continue;
				}
				if (pen.y + note->height > lowest) break; // it waits for room
				note->shownFor += elapsed;
				if (note->shownFor >= note->readingTime) {
					note = state.notes.erase(note);
					continue;
				}
				tick_t strength = std::min({ fade, note->readingTime - note->shownFor, note->shownFor });
				note->canvas.MoveTo(pen);
				state.notesArea.ExpandToRegion(Region(pen, Size(note->width, note->height)));
				note->canvas.Show(255 * strength / fade);
				Stir();
				pen.y += note->height + 4;
				++note;
			}
		}

		// --- Signs ---

		static void DrawSign(const String& text, bool paused)
		{
			state.signShown = !text.empty();
			if (!state.signShown) return;

			Size screen = VideoDriver->GetScreenSize();
			if (state.signText != text) {
				state.signText = text;
				constexpr int symbol = 22;
				int width = 14 + symbol + 6 + Paint::Width(Type::Title, text) + 16;
				Region frame((screen.w - width) / 2, margin, width, 34);
				state.signArea = frame;
				state.sign.Paint(frame, [&] {
					Paint::Plate(Region(Point(), frame.size), 9, Color(18, 14, 10, 230), Color(190, 146, 66, 255));
					if (paused) {
						VideoDriver->DrawRect(Region(16, 10, 5, 14), Colors::Gold);
						VideoDriver->DrawRect(Region(25, 10, 5, 14), Colors::Gold);
					} else {
						for (int row = -7; row <= 7; ++row) {
							int length = 8 - std::abs(row);
							VideoDriver->DrawRect(Region(13, 17 + row, length, 1), Colors::Gold);
							VideoDriver->DrawRect(Region(23, 17 + row, length, 1), Colors::Gold);
						}
					}
					Paint::Text(Type::Title, Point(14 + symbol + 6, 2), text, Colors::Gold);
				});
			}
			state.sign.Show();
		}

		static void DrawPausedBorder()
		{
			Region edge(Point(), VideoDriver->GetScreenSize());
			for (const Color& color : { Colors::Gold, Colors::Gold, Color(20, 12, 4, 255) }) {
				VideoDriver->DrawRect(edge, color, false);
				edge.ExpandAllSides(-1);
			}
		}

		// --- Battery ---

		static std::string FirstWord(const std::string& path)
		{
			std::string word;
			std::ifstream(path) >> word;
			return word;
		}

		// Returns -1 when it's charging, there's enough left, or there's no battery.
		static int LowBattery()
		{
			constexpr int low = 15;
			const std::string folder = "/sys/class/power_supply/";
			DIR* supplies = opendir(folder.c_str());
			if (!supplies) return -1;

			int lowest = -1;
			while (const dirent* entry = readdir(supplies)) {
				std::string supply = folder + entry->d_name;
				if (FirstWord(supply + "/type") != "Battery") continue;

				std::string status = FirstWord(supply + "/status");
				std::string capacity = FirstWord(supply + "/capacity");
				if (status == "Charging" || status == "Full" || capacity.empty()) continue;

				int percent = std::atoi(capacity.c_str());
				if (percent <= low && (lowest < 0 || percent < lowest)) lowest = percent;
			}
			closedir(supplies);
			return lowest;
		}

		static void DrawBattery(tick_t now)
		{
			if (!state.batteryChecked || now > state.batteryChecked + 30000) {
				state.batteryChecked = now;
				state.batteryPercent = LowBattery();
			}
			if (state.batteryPercent < 0) return;

			if (state.batteryPercent != state.batteryShown) {
				state.batteryShown = state.batteryPercent;
				Color color = state.batteryPercent <= 5 ? Colors::Poor : Colors::Fair;
				state.battery.Paint(Region(margin, margin, 92, 30), [&] {
					Paint::Plate(Region(0, 0, 92, 30), 8, Colors::Shade);
					Paint::Plate(Region(9, 8, 26, 14), 3, Colors::Clear, color);
					VideoDriver->DrawRect(Region(35, 12, 3, 6), color);
					VideoDriver->DrawRect(Region(13, 12, 5, 6), color);
					Paint::Text(Type::Label, Point(46, 4), fmt::format(u"{}%", state.batteryPercent), color);
				});
			}
			state.battery.Show();
		}

		bool IsBehindWindow()
		{
			const WindowManager* manager = core->GetWindowManager();
			const Window* front = manager->GetFocusWindow();
			if (!front || front == manager->GetGameWindow()) return false;

			// The scripts also give the focus to parts of the hidden frame.
			for (int i = 0; i < 4; ++i) {
				if (front->GetScriptingRef(i, "HIDE_CUT")) return GetWindow(0, "WIN_TOP");
			}
			return true;
		}

		std::vector<Region> Taken()
		{
			tick_t recently = GetMilliseconds() - 100;
			std::vector<Region> taken;
			if (state.notesDrawn > recently) taken.push_back(state.notesArea);
			if (state.promptsDrawn > recently) {
				Size screen = VideoDriver->GetScreenSize();
				taken.emplace_back(0, screen.h - hintsHeight, screen.w, hintsHeight);
				if (state.signShown) taken.push_back(state.signArea);
				if (!FightLog::Area().size.IsInvalid()) taken.push_back(FightLog::Area());
			}
			return taken;
		}

		void Draw()
		{
			const GameControl* gc = core->GetGameControl();
			if (!gc || !core->GetGame() || core->InCutSceneMode() || IsBehindWindow()) return;

			tick_t now = GetMilliseconds();
			bool paused = gc->GetDialogueFlags() & DF_FREEZE_SCRIPTS;
			bool fighting = core->GetGame()->CombatCounter;

			if (paused) DrawPausedBorder();
			DrawParty(now, paused || fighting);
			DrawToasts({ margin, 44 }, true);
			if (Panels::IsOpen()) return;

			state.promptsDrawn = now;
			DrawHints();
			FightLog::Draw(VideoDriver->GetScreenSize().h - hintsHeight - 4, paused);
			const Actor* leader = core->GetFirstSelectedPC(false);
			String sign;
			if (paused) {
				sign = u"Paused";
			} else if (hurrying) {
				sign = u"Hurrying";
			} else if (leader && Walking::Hastens(*leader)) {
				sign = u"Running";
			}
			DrawSign(sign, paused);
			DrawBattery(now);
		}

	}

	// The log's text comes with [tags] for its colors.
	static String WithoutTags(const String& markup)
	{
		String text;
		bool inTag = false;
		for (char16_t letter : markup) {
			if (letter == u'[') inTag = true;
			if (!inTag) text += letter;
			if (letter == u']') inTag = false;
		}
		return text;
	}

	static bool IsInParty(const String& name)
	{
		const Game* game = core->GetGame();
		for (int i = 1; i <= game->GetPartySize(false); ++i) {
			const Actor* actor = game->FindPC(i);
			if (actor && (actor->GetName() == name || actor->GetDefaultName() == name)) return true;
		}
		return false;
	}

	// "Attacks Minsc". That's most of what the game writes in a fight, and plain to see.
	static bool IsAttack(const String& deed)
	{
		static const String attacks = core->GetString(DisplayMessage::GetStringReference(HCStrings::ActionAttack));
		return !attacks.empty() && deed.compare(0, attacks.length(), attacks) == 0;
	}

	static std::deque<String> messages;

	String Messages()
	{
		String all;
		for (const String& line : messages) all += line + u"\n";
		return all;
	}

	void Message(const String& markup)
	{
		const GameControl* gc = Enabled() ? core->GetGameControl() : nullptr;
		const Game* game = core->GetGame();
		if (!gc || !game) return;

		String text = Tutorial(WithoutTags(markup));
		constexpr size_t mostMessages = 100;
		messages.push_front(text);
		if (messages.size() > mostMessages) messages.pop_back();

		// What starts with a name is a line of a conversation, which has its own
		// panel, or something in a fight, or somebody else's business.
		if (markup.compare(0, 6, u"[color") == 0) {
			if (gc->InDialog()) return;

			size_t dash = text.find(u" - ");
			String name = text.substr(0, dash);
			String deed = dash == String::npos ? u"" : text.substr(dash + 3);
			TrimString(deed);
			if (deed.empty() || IsAttack(deed)) return;

			if (game->CombatCounter) {
				FightLog::Add(name, deed);
				return;
			}
			if (!IsInParty(name)) return;
		}

		// The story between chapters speaks for itself.
		constexpr ieStrRef pausedForChapter = ieStrRef(17556);
		if (text == core->GetString(pausedForChapter)) return;

		// Pausing has its own sign.
		for (HCStrings known : { HCStrings::Paused, HCStrings::Unpaused }) {
			if (text == core->GetString(DisplayMessage::GetStringReference(known, nullptr))) return;
		}
		Hud::Toast(text);
	}

}
}
