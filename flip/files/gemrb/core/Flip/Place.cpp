// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Place.h"

#ifdef __linux__
	#include "DialogHandler.h"
	#include "Game.h"
	#include "Interface.h"
	#include "Map.h"
	#include "SaveGameIterator.h"
	#include "ScriptEngine.h"

	#include "Flip/Hud.h"
	#include "GUI/GameControl.h"
	#include "GUI/WindowManager.h"
	#include "System/VFS.h"

	#include <cerrno>
	#include <csignal>
	#include <cstdio>
	#include <elf.h>
	#include <fcntl.h>
	#include <link.h>
	#include <unistd.h>
	#include <zlib.h>
#endif

namespace GemRB {
namespace Flip {

	static bool reopening = false;
	static bool writing = false;

	bool Reopening()
	{
		return reopening;
	}

	bool WritingPlace()
	{
		return writing;
	}

#ifdef __linux__

	// spruceOS makes this directory before it powers off.
	static constexpr char shuttingDown[] = "/tmp/save_poweroff.lock";
	static constexpr char shutdownOwner[] = "/tmp/save_poweroff.lock/pid";

	static constexpr char throneWorldMap[] = "worldm25";
	static constexpr char throneScript[] = "baldur25";

	// Two private slots, away from the player's saves. GemRB keeps reading areas
	// from the save it loaded, so we never overwrite that one.
	static bool useSecondSlot = false;

	static constexpr char16_t couldNotReturn[] = u"Couldn't return to your place. Load a saved game.";
	static constexpr char16_t withoutContinuation[] = u"You're back, but what everyone was doing has stopped. "
							  u"If something is missing, load an earlier save.";

	// The linker's fingerprint of this engine, different for each build.
	static uint32_t EngineID()
	{
		auto look = [](dl_phdr_info* program, size_t, void* result) {
			for (int i = 0; i < program->dlpi_phnum; ++i) {
				const auto& part = program->dlpi_phdr[i];
				if (part.p_type != PT_NOTE) continue;

				const auto* at = reinterpret_cast<const char*>(program->dlpi_addr + part.p_vaddr);
				const auto* end = at + part.p_memsz;
				while (at + sizeof(ElfW(Nhdr)) <= end) {
					const auto& header = *reinterpret_cast<const ElfW(Nhdr)*>(at);
					const auto* id = at + sizeof(header) + ((header.n_namesz + 3) & ~3);
					if (header.n_type == NT_GNU_BUILD_ID) {
						*static_cast<uint32_t*>(result) = crc32(0, reinterpret_cast<const Bytef*>(id), header.n_descsz);
					}
					at = id + ((header.n_descsz + 3) & ~3);
				}
			}
			return 1; // the engine comes first, so skip the libraries
		};

		uint32_t id = 0;
		dl_iterate_phdr(look, &id);
		return id;
	}

	// Write the slot number last, after flushing the save to the card.
	// Keep the layout stable so later builds can load the save even when
	// they can't use the continuation.
	struct Note {
		// The continuation holds the engine's own structures, so only the same
		// build can read it.
		uint32_t engine = EngineID();
		uint32_t playMode = 0;
		uint32_t secondSlot = 0;
		uint32_t throne = 0; // Throne of Bhaal
		uint32_t levelUp = 0; // saved just before a level-up
		uint32_t checksum = 0;
	};

	// Rename the note before loading so the retry count survives a crash
	// or power-off. Stop retrying rather than blocking startup.
	static constexpr int mostTries = 2;

	static path_t NotePath(int tries = 0)
	{
		static const char* names[mostTries + 1] = { "resume", "resume-2", "resume-3" };
		return PathJoin(core->config.SavePath, names[tries]);
	}

	static bool WriteNote(const Note& note)
	{
		int file = open(NotePath().c_str(), O_CREAT | O_TRUNC | O_WRONLY | O_SYNC, 0600);
		if (file < 0) return false;

		bool written = write(file, &note, sizeof(note)) == sizeof(note);
		return close(file) == 0 && written;
	}

	bool PoweringOff()
	{
		if (!Enabled() || access(shuttingDown, F_OK) != 0) return false;

		// A crashed spruce script can leave the directory behind.
		int pid = 0;
		if (FILE* file = fopen(shutdownOwner, "r")) {
			if (fscanf(file, "%d", &pid) != 1) pid = 0;
			fclose(file);
		}
		return pid > 0 && (kill(pid, 0) == 0 || errno != ESRCH);
	}

	// Temporarily redirect saves and loads to one of the two resume slots.
	class PrivateFolder {
		String previous = core->GetToken("SaveDir", u"save");

	public:
		explicit PrivateFolder(bool second)
		{
			core->GetTokenDictionary()["SaveDir"] = second ? u"place-b" : u"place-a";
		}
		PrivateFolder(const PrivateFolder&) = delete;
		PrivateFolder& operator=(const PrivateFolder&) = delete;
		~PrivateFolder()
		{
			core->GetTokenDictionary()["SaveDir"] = previous;
		}
	};

	// Check the note and save files for incomplete writes. Use a fixed
	// order because the card can return the files in any order.
	static bool Checksum(const path_t& folder, Note& note)
	{
		note.checksum = 0;
		uint32_t sum = crc32(0, reinterpret_cast<const Bytef*>(&note), sizeof(note));
		std::vector<path_t> files {
			PathJoinExt(folder, core->GameNameResRef, "gam"),
			PathJoinExt(folder, core->GameNameResRef, "sav"),
			PathJoinExt(folder, core->WorldMapName[0], "wmp"),
			PathJoin(folder, "continuation")
		};
		if (core->WorldMapName[1]) files.push_back(PathJoinExt(folder, core->WorldMapName[1], "wmp"));

		for (const auto& name : files) {
			FILE* file = fopen(name.c_str(), "rb");
			if (!file) return false;

			unsigned char buffer[32768];
			while (size_t n = fread(buffer, 1, sizeof(buffer), file)) {
				sum = crc32(sum, buffer, n);
			}

			bool complete = !ferror(file) && ftell(file) > 0;
			fclose(file);
			if (!complete) return false;
		}

		note.checksum = sum;
		return true;
	}

	static bool FlushToCard(const path_t& folder)
	{
		int file = open(folder.c_str(), O_RDONLY | O_DIRECTORY);
		if (file < 0) return false;
		bool flushed = syncfs(file) == 0;
		close(file);
		return flushed;
	}

	static bool KeepPlace(Note& note)
	{
		const auto* game = core->GetGame();
		if (!core->GetGameControl() || core->QuitFlag || !game->GetCurrentArea() || !game->GetPC(0, true)) return false;
		auto preview = core->GetWindowManager()->GetScreenshotPreview();
		if (!preview) return false;

		PrivateFolder folder(useSecondSlot);
		SaveGameIterator saves;

		// Given a save to replace, CreateSaveGame goes by its number, which one of
		// the player's saves can share.
		saves.DeleteSaveGame(saves.GetSaveGame(u"Flip"));

		writing = true;
		int result = saves.CreateSaveGame(nullptr, String(u"Flip"), std::move(preview), true);
		writing = false;
		if (result != GEM_OK) return false;

		auto slot = saves.GetSaveGame(u"Flip");
		if (!slot) return false;

		const auto& path = slot->GetPath();
		note.playMode = core->GetDictionary().Get("PlayMode", 0);
		note.secondSlot = useSecondSlot;
		note.throne = core->WorldMapName[0] == throneWorldMap;
		return TransferContinuation(PathJoin(path, "continuation"), false) && Checksum(path, note) && FlushToCard(path);
	}

	// Level-up applies hit points and saving throws before the player
	// finishes choosing. To avoid applying them twice, try to save as the
	// window opens and resume before the choices.
	static ScriptID leveling = 0;
	static Note beforeLevel;

	void LevelUp(bool active)
	{
		leveling = active ? core->GetGame()->GetGlobalID() : 0;
		if (active) {
			beforeLevel.levelUp = 1;
			if (!KeepPlace(beforeLevel)) beforeLevel.levelUp = 0;
		}
	}

	// The place we're going back to.
	static Note place;
	static int tries = 0;
	static std::string continuation; // empty when it doesn't fit

	// Starts loading the save. FinishReopening adds the continuation once it's there.
	static bool LoadPlace(Note note, bool withContinuation)
	{
		if (!note.engine || note.throne > 1 || note.secondSlot > 1) return false;

		PrivateFolder folder(note.secondSlot);
		const auto originalMap = core->WorldMapName[0];
		if (note.throne) core->WorldMapName[0] = throneWorldMap;

		auto slot = SaveGameIterator().GetSaveGame(u"Flip");
		const uint32_t expected = note.checksum;
		if (!slot || !Checksum(slot->GetPath(), note) || expected != note.checksum) {
			core->WorldMapName[0] = originalMap;
			return false;
		}

		place = note;
		useSecondSlot = !note.secondSlot;
		if (note.throne) core->GlobalScript = throneScript;

		// Without PlayMode, GameExpansion treats a resumed SoA party as a new
		// ToB import, giving them items and changing quest globals.
		core->GetDictionary().Set("PlayMode", note.playMode);
		core->GetDictionary().Set("oldgame", !note.throne);
		continuation = withContinuation ? PathJoin(slot->GetPath(), "continuation") : "";
		reopening = true;

		auto save = MakeHolder<SaveGame>(slot->GetPath(), "Flip", core->GameNameResRef, slot->GetSlotName(), 0, -1);
		core->SetupLoadGame(save, GAMVersion::GemRB);
		core->QuitFlag |= QF_ENTERGAME;
		return true;
	}

	static void Reopen()
	{
		FILE* file = nullptr;
		for (tries = 0; tries <= mostTries; ++tries) {
			file = fopen(NotePath(tries).c_str(), "rb");
			if (file) break;
		}
		if (!file) return;

		Note note;
		bool complete = fread(&note, sizeof(note), 1, file) == 1 && fgetc(file) == EOF;
		fclose(file);

		if (complete && tries < mostTries && rename(NotePath(tries).c_str(), NotePath(tries + 1).c_str()) == 0) {
			++tries;
			if (LoadPlace(note, note.engine == EngineID())) return;
		}
		unlink(NotePath(tries).c_str());
		Hud::Toast(couldNotReturn);
	}

	static void FinishReopening()
	{
		bool loaded = core->GetGameControl() && core->GetGame()->GetCurrentArea();
		if (loaded && !continuation.empty() && !TransferContinuation(continuation, true)) {
			// It may have changed half the game before it failed. Throw that away,
			// and load the save again without it.
			core->GetGameControl()->dialoghandler->EndDialog();
			core->QuitFlag = QF_QUITGAME;
			if (LoadPlace(place, false)) return;
			loaded = false;
		}

		reopening = false;
		unlink(NotePath(tries).c_str());

		if (!loaded) {
			core->SetPause(PauseState::On, PF_FORCED | PF_QUIET);
			core->QuitFlag = QF_QUITGAME;
			core->SetNextScript("Start");
			Hud::Toast(couldNotReturn);
			return;
		}

		if (continuation.empty()) {
			core->SetPause(PauseState::On, PF_FORCED);
			core->GetGame()->GetCurrentArea()->UpdateFog(); // people out of sight aren't drawn
			PrepareDrawing();
			Hud::Toast(withoutContinuation);
		} else if (place.levelUp) {
			Hud::Toast(u"Back before level-up. Choose your upgrades again.");
		}
		fprintf(stdout, "Flip: restored %s\n", continuation.empty() ? "the save alone" : "place");
		fflush(stdout);
	}

	// Stops the world until the power goes or spruce calls it off.
	static void WaitForPower()
	{
		fflush(stdout);
		while (PoweringOff()) usleep(50000);
	}

	void WatchPower(tick_t now)
	{
		static bool started = false;
		static tick_t lastLook = 0;
		static ScriptID runningScene = 0;
		if (!started) {
			started = true;
			Reopen();
			return;
		}

		if (reopening) {
			if (PoweringOff()) {
				// The place is still whole on the card, so this try doesn't count.
				rename(NotePath(tries).c_str(), NotePath(tries - 1).c_str());
				fprintf(stdout, "Flip: place not reopened yet\n");
				WaitForPower();
				rename(NotePath(tries - 1).c_str(), NotePath(tries).c_str());
				return;
			}

			// The loading window unpauses as it closes.
			if (ScriptEngine::GetScriptingRef("LOADWIN", 0)) return;

			FinishReopening();
			if (reopening) return;
			if (core->InCutSceneMode(false)) runningScene = core->GetGame()->GetGlobalID();
		}

		// No pause button is available in a scene. Let its script finish, then
		// stop before returning control to the player.
		if (runningScene && !core->InCutSceneMode()) {
			if (core->GetGameControl() && core->GetGame()->GetGlobalID() == runningScene) core->SetPause(PauseState::On);
			runningScene = 0;
		}

		if (now - lastLook < 100) return;
		lastLook = now;
		if (!PoweringOff()) return;

		// If saving fails, try to leave an empty note for a warning at startup.
		Note note;
		bool duringLevel = leveling && core->GetGame() && leveling == core->GetGame()->GetGlobalID();
		bool kept = duringLevel ? beforeLevel.levelUp && WriteNote(beforeLevel) : KeepPlace(note) && WriteNote(note);
		if (!kept && core->GetGameControl()) WriteNote(Note { 0 });
		fprintf(stdout, "Flip: %s in %llu ms\n", kept ? "saved place" : "cannot save here", (unsigned long long) (GetMilliseconds() - now));
		WaitForPower();
		unlink(NotePath().c_str());
	}

#else

	bool PoweringOff()
	{
		return false;
	}
	void WatchPower(tick_t) {}
	void LevelUp(bool) {}

#endif

}
}
