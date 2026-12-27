// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/FightLog.h"

#include "ie_stats.h"

#include "Game.h"
#include "Interface.h"
#include "Map.h"

#include "Flip/Paint.h"
#include "Flip/Rest.h"
#include "Scriptable/Actor.h"

#include <cwctype>
#include <deque>

namespace GemRB {
namespace Flip {
	namespace FightLog {

		using Paint::Type;
		namespace Colors = Paint::Colors;

		struct Line {
			String name;
			Color color; // of the name
			String deed;
		};

		struct State {
			std::deque<Line> lines;
			bool changed = false;
			Paint::Canvas canvas;
			Region area;
			int width = 0; // only grows during a fight, or the edge would jump about
			tick_t age = 0; // since the last line, without pauses
			tick_t drawn = 0; // when
		};

		// Never destroyed, because the video driver goes away before it would be.
		static State& state = *new State;

		static constexpr int margin = 8;
		static constexpr int padding = 10;
		static constexpr int widest = 420;

		// Whose side they're on.
		static Color SideColor(const String& name)
		{
			const Map* map = core->GetGame()->GetCurrentArea();
			for (int i = 0; map && i < map->GetActorCount(true); ++i) {
				const Actor* actor = map->GetActor(i, true);
				if (!actor || (actor->GetName() != name && actor->GetDefaultName() != name)) continue;
				if (actor->InParty) return Colors::Good;
				if (actor->GetStat(IE_EA) > EA_EVILCUTOFF) return Colors::Poor;
			}
			return Colors::Gold;
		}

		void Add(const String& name, const String& deed)
		{
			// "Ogre did 12 damage to Minsc", but "Ogre: Critical Hit"
			String start = name + (std::iswlower(deed[0]) ? u" " : u": ");
			constexpr size_t most = 4;
			state.lines.push_back({ std::move(start), SideColor(name), deed });
			if (state.lines.size() > most) state.lines.pop_front();
			state.changed = true;
			state.age = 0;
			Stir();
		}

		static void Repaint(int bottom)
		{
			state.changed = false;
			for (Line& line : state.lines) {
				int start = Paint::Width(Type::Label, line.name);
				line.deed = Paint::Fit(Type::Label, line.deed, widest - start);
				state.width = std::max(state.width, start + Paint::Width(Type::Label, line.deed) + 2 * padding);
			}

			const int pitch = Paint::LineHeight(Type::Label);
			const int height = state.lines.size() * pitch + 8;
			state.area = Region(margin, bottom - height, state.width, height);
			state.canvas.Paint(state.area, [&] {
				Paint::Plate(Region(Point(), state.area.size), 8, Color(18, 14, 10, 165));
				Point pen(padding, 4);
				for (const Line& line : state.lines) {
					int start = Paint::Text(Type::Label, pen, line.name, line.color);
					Paint::Text(Type::Label, pen + Point(start, 0), line.deed);
					pen.y += pitch;
				}
			});
		}

		void Draw(int bottom, bool paused)
		{
			tick_t now = GetMilliseconds();
			tick_t elapsed = std::min<tick_t>(now - state.drawn, 100);
			state.drawn = now;
			if (state.lines.empty()) return;

			constexpr tick_t readingTime = 8000;
			constexpr tick_t fade = 400;
			if (!paused) state.age += elapsed;
			if (state.age >= readingTime + fade) {
				state.lines.clear();
				state.area = Region();
				state.width = 0;
				return;
			}

			if (state.changed) Repaint(bottom);
			uint8_t strength = 255;
			if (state.age > readingTime) {
				strength = 255 * (readingTime + fade - state.age) / fade;
				Stir();
			}
			state.canvas.Show(strength);
		}

		const Region& Area()
		{
			return state.area;
		}

		String Text()
		{
			String all;
			for (const Line& line : state.lines) all += line.name + line.deed + u"\n";
			return all;
		}

	}
}
}
