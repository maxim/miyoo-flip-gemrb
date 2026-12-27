// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Rescue.h"

#include "Interface.h"
#include "SaveGame.h"
#include "ScriptEngine.h"

#include "Flip/Flip.h"
#include "Flip/Hud.h"
#include "GUI/GameControl.h"
#include "Logging/Logging.h"
#include "Streams/DataStream.h"

#include <memory>

namespace GemRB {
namespace Flip {

	static int failures = 0;
	static int settled = 0; // how many of them the world has recovered from
	static int told = 0;
	static tick_t toldAt = 0;
	static bool paused = false; // the world, before the window opened

	void ScriptFailed()
	{
		++failures;
	}

	namespace Rescue {

		constexpr tick_t messageTime = 5000;

		int Failures()
		{
			return failures;
		}

		void Tell(const String& text)
		{
			Hud::Toast(text);
			toldAt = GetMilliseconds();
		}

		bool Telling()
		{
			return toldAt && GetMilliseconds() - toldAt < messageTime;
		}

		void Tick(bool inWorld)
		{
			// The same error can come back every frame. Once is enough.
			if (told != failures && !Telling()) {
				Tell(u"Something went wrong. If you get stuck, press B or Start.");
			}
			told = failures;
			if (!inWorld) return;

			const GameControl* gc = core->GetGameControl();
			if (settled == failures) {
				paused = gc && gc->GetDialogueFlags() & DF_FREEZE_SCRIPTS;
				return;
			}
			Log(WARNING, "Flip", "Going on after an error in a script.");
			core->GetGUIScriptEngine()->RunFunction("FlipRescue", "GoOn", { ScriptEngine::Parameter(int(paused)) });
			settled = failures; // with any new ones, or it would never end
		}

		using File = std::unique_ptr<DataStream>;

		static bool StartsWith(DataStream& file, const char* signature)
		{
			char start[8] = {};
			file.Rewind();
			return file.Read(start, 8) == 8 && memcmp(start, signature, strlen(signature)) == 0;
		}

		static ieDword NumberAt(DataStream& file, strpos_t position)
		{
			ieDword number = 0;
			file.Seek(position, GEM_STREAM_START);
			file.ReadDword(number);
			return number;
		}

		// The header tells where each list starts and how long it is.
		static bool WholeGame(DataStream& file)
		{
			if (file.Size() < 0x80 || !StartsWith(file, "GAMEV")) return false;

			struct List {
				strpos_t offset, count, size;
			};
			// characters in the party and outside, variables, journal
			for (const List& list : { List { 0x20, 0x24, 8 }, List { 0x30, 0x34, 8 }, List { 0x38, 0x3c, 84 }, List { 0x50, 0x4c, 12 } }) {
				uint64_t end = NumberAt(file, list.offset) + uint64_t(NumberAt(file, list.count)) * list.size;
				if (end > file.Size()) return false;
			}
			return true;
		}

		static bool WholeWorldMap(DataStream& file)
		{
			if (file.Size() < 16 || !StartsWith(file, "WMAP")) return false;

			const uint64_t count = NumberAt(file, 8);
			const uint64_t offset = NumberAt(file, 12);
			if (!count || offset + count * 184 > file.Size()) return false;
			for (uint64_t map = offset; map < offset + count * 184; map += 184) {
				uint64_t areas = NumberAt(file, map + 0x24) + uint64_t(NumberAt(file, map + 0x20)) * 240;
				uint64_t links = NumberAt(file, map + 0x28) + uint64_t(NumberAt(file, map + 0x2c)) * 216;
				if (areas > file.Size() || links > file.Size()) return false;
			}
			return true;
		}

		// The areas and stores, one packed file after another.
		static bool WholeArchive(DataStream& file)
		{
			if (file.Size() <= 8 || !StartsWith(file, "SAV V1.0")) return false;

			uint64_t position = 8;
			while (position < file.Size()) {
				const uint64_t name = NumberAt(file, position);
				const uint64_t packed = position + 4 + name + 4; // after the size it unpacks to
				if (!name || packed + 4 > file.Size()) return false;
				position = packed + 4 + NumberAt(file, packed);
			}
			return position == file.Size();
		}

		bool Damaged(const SaveGame& save)
		{
			if (!Enabled()) return false;

			File game { save.GetGame() };
			File archive { save.GetSave() };
			File map { save.GetWmap(0) };
			if (!game || !archive || !map) return true;
			return !WholeGame(*game) || !WholeArchive(*archive) || !WholeWorldMap(*map);
		}

	}

}
}
