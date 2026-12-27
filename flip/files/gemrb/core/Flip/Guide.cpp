// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Interface.h"

#include "Flip/Layer.h"
#include "Flip/Panel.h"
#include "Flip/Panels.h"
#include "GUI/GUIScriptInterface.h"
#include "GUI/GameControl.h"

namespace GemRB {
namespace Flip {

	using Paint::Type;
	namespace Colors = Paint::Colors;

	struct GuideLine {
		std::vector<Button> buttons;
		String key; // for what isn't a button
		String tap;
		String hold;
	};

	static const std::vector<GuideLine>& Walking()
	{
		static const std::vector<GuideLine> lines {
			{ {}, u"Left stick", u"Walk, like the D-pad", u"" },
			{ {}, u"Right stick", u"Pointer", u"" },
			{ { Button::A }, u"", u"What the prompt says", u"" },
			{ { Button::B }, u"", u"Stop, or cancel", u"" },
			{ { Button::X }, u"", u"Inventory", u"" },
			{ { Button::Y }, u"", u"Pause", InTorment() ? u"Run" : u"Hurry" },
			{ { Button::L1 }, u"", u"Next target", u"Show names" },
			{ { Button::R1 }, u"", u"Actions", u"Slow pointer" },
			{ { Button::L2, Button::R2 }, u"", u"Switch character", u"Everyone" },
			{ { Button::L3, Button::R3 }, u"", u"Zoom out, zoom in", u"" },
			{ { Button::Select }, u"", u"Quick panels", u"This guide" },
			{ { Button::Start }, u"", u"Options, save, quit", u"" },
			{ { Button::Select, Button::L1 }, u"", u"Map", u"" },
			{ { Button::Select, Button::R2 }, u"", u"Save", u"" },
			{ { Button::Select, Button::L2 }, u"", u"Load", u"" },
		};
		return lines;
	}

	static const std::vector<GuideLine> paused {
		{ { Button::Up }, u"", u"Switch character", u"" },
		{ { Button::Left }, u"", u"Switch target", u"" },
		{ {}, u"Left stick", u"Look around", u"" },
		{ {}, u"Right stick", u"Pointer", u"" },
		{ { Button::A }, u"", u"Give the order", u"" },
		{ { Button::B }, u"", u"Stop, or cancel", u"" },
		{ { Button::Y }, u"", u"Go on", u"" },
		{ { Button::X }, u"", u"Inventory", u"" },
		{ { Button::L1 }, u"", u"Next target", u"Show names" },
		{ { Button::R1 }, u"", u"Actions", u"Slow pointer" },
		{ { Button::L2, Button::R2 }, u"", u"Switch character", u"Everyone" },
		{ { Button::L3, Button::R3 }, u"", u"Zoom out, zoom in", u"" },
		{ { Button::Select }, u"", u"Quick panels", u"This guide" },
		{ { Button::Start }, u"", u"Options, save, quit", u"" },
	};

	static const std::vector<GuideLine> aiming {
		{ {}, u"Sticks", u"Aim anywhere", u"" },
		{ { Button::Left }, u"", u"Switch target", u"" },
		{ { Button::L1 }, u"", u"Next target", u"Show names" },
		{ { Button::A }, u"", u"Do it", u"" },
		{ { Button::B }, u"", u"Cancel", u"" },
		{ { Button::R1 }, u"", u"Actions", u"Aim slowly" },
		{ { Button::Y }, u"", u"Pause, or go on", u"" },
		{ { Button::L3, Button::R3 }, u"", u"Zoom out, zoom in", u"" },
	};

	static const std::vector<GuideLine> inWindow {
		{ { Button::Up }, u"", u"Move, scroll", u"" },
		{ {}, u"Right stick", u"Pointer", u"" },
		{ { Button::A }, u"", u"Press, pick up, put down", u"" },
		{ { Button::B }, u"", u"Back", u"" },
		{ { Button::X }, u"", u"Explain, large text", u"Split a stack" },
		{ { Button::Y }, u"", u"Use, buy, sell, delete", u"" },
		{ { Button::L1, Button::R1 }, u"", u"Switch window", u"" },
		{ { Button::L2, Button::R2 }, u"", u"Switch character", u"" },
		{ { Button::Start }, u"", u"Done", u"" },
		{ { Button::Select }, u"", u"", u"This guide" },
	};

	class Guide : public Panel {
	public:
		void Press(Button) override { Panels::Close(); }

		void Draw() override
		{
			DimScreen();
			if (!painted) canvas.Paint(frame, [this] { PaintLines(); });
			painted = true;
			canvas.Show();
		}

	private:
		static const std::vector<GuideLine>& Lines()
		{
			const GameControl* gc = core->GetGameControl();
			if (!gc || WindowLayer().Active()) return inWindow;
			if (gc->GetTargetMode() != TargetMode::None) return aiming;
			return gc->GetDialogueFlags() & DF_FREEZE_SCRIPTS ? paused : Walking();
		}

		void PaintLines() const
		{
			constexpr int pitch = 27;
			constexpr int tapColumn = 190;
			constexpr int holdColumn = 420;
			Region well = Paint::Slab(Region(Point(), frame.size));
			Point pen = well.origin + Point(14, 5);

			Paint::Text(Type::Label, Point(tapColumn, pen.y), u"Tap", Colors::Gold);
			Paint::Text(Type::Label, Point(holdColumn, pen.y), u"Hold", Colors::Gold);
			pen.y += 25;
			Paint::Rule(Point(pen.x, pen.y - 3), well.w - 28);

			for (const GuideLine& line : Lines()) {
				int left = pen.x;
				for (Button button : line.buttons) left += Paint::Key(Point(left, pen.y), button) + 6;
				if (!line.key.empty()) Paint::Key(pen, line.key);
				Paint::Text(Type::Read, Point(tapColumn, pen.y - 1), line.tap);
				Paint::Text(Type::Read, Point(holdColumn, pen.y - 1), line.hold);
				pen.y += pitch;
			}
		}

		const Region frame { 12, 8, 616, 464 };
		Paint::Canvas canvas;
		bool painted = false;
	};

	std::unique_ptr<Panel> MakeGuide()
	{
		return std::make_unique<Guide>();
	}

}
}
