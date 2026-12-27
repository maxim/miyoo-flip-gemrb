// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Flip/Panels.h"

#include "Interface.h"
#include "ScriptEngine.h"

#include "Flip/Panel.h"
#include "Flip/Tutorial.h"
#include "GUI/GameControl.h"

namespace GemRB {
namespace Flip {

	void Breather::Start()
	{
		const GameControl* gc = core->GetGameControl();
		if (!gc || gc->GetDialogueFlags() & DF_FREEZE_SCRIPTS) return;
		active = core->SetPause(PauseState::On, PF_QUIET);
	}

	void Breather::End()
	{
		if (active) core->SetPause(PauseState::Off, PF_QUIET);
		active = false;
	}

	void DimScreen()
	{
		VideoDriver->DrawRect(Region(Point(), VideoDriver->GetScreenSize()), Color(0, 0, 0, 130), true, BlitFlags::BLENDED);
	}

	namespace Panels {

		// Neither is ever destroyed, because the video driver goes away before that.
		static auto& open = *new std::vector<std::unique_ptr<Panel>>;
		// A panel can close itself while it handles a button, so it stays until later.
		static auto& closed = *new std::vector<std::unique_ptr<Panel>>;

		void Open(Kind kind)
		{
			auto run = [](const char* function) {
				core->GetGUIScriptEngine()->RunFunction("FlipMenu", function);
			};

			switch (kind) {
				case Kind::Actions:
					run("OpenActions");
					break;
				case Kind::Quick:
					run("OpenQuick");
					break;
				case Kind::Loot:
					run("OpenLoot");
					break;
				case Kind::Guide:
					Show(MakeGuide());
					break;
				case Kind::Keyboard:
					Show(MakeKeyboard());
					break;
				case Kind::Dialogue:
					break;
			}
		}

		void OpenText(const String& title, const String& text)
		{
			Show(MakeTextPage(title, Tutorial(text)));
		}

		void Show(std::unique_ptr<Panel> panel)
		{
			if (panel) open.push_back(std::move(panel));
		}

		static void Drop(size_t index)
		{
			closed.push_back(std::move(open[index]));
			open.erase(open.begin() + index);
			closed.back()->Closed();
		}

		void Close()
		{
			if (!open.empty()) Drop(open.size() - 1);
		}

		Panel* Top()
		{
			return open.empty() ? nullptr : open.back().get();
		}

		bool IsOpen()
		{
			return !open.empty();
		}

		void Update()
		{
			closed.clear();
			for (size_t i = open.size(); i > 0; --i) {
				if (open[i - 1]->Over()) Drop(i - 1);
			}

			// Some spells ask for another one, which the game expects from its action bar.
			constexpr int allMageSpells = 5;
			constexpr int listedSpells = 11;
			int asked = core->GetDictionary().Get("ActionLevel", 0);
			if (open.empty() && (asked == allMageSpells || asked == listedSpells)) Open(Kind::Actions);
		}

	}

	class PanelsLayer : public Layer {
	public:
		// A movie can start during a conversation, and the buttons should skip it.
		bool Active() const override { return Panels::IsOpen() && !core->PlayingMovie(); }

		void Press(Button button) override { Panels::Top()->Press(button); }

		void Repeat(Button button) override { Panels::Top()->Press(button); }

		void Draw() override { Panels::Top()->Draw(); }
	};

	Layer& PanelLayer()
	{
		static PanelsLayer panels;
		return panels;
	}

}
}
