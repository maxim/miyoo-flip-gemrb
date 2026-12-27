// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// Base class for individual panels. Use Panels.h to open or close them.

#ifndef FLIP_PANEL_H
#define FLIP_PANEL_H

#include "Flip/Layer.h"
#include "Flip/Paint.h"

#include <memory>

namespace GemRB {
namespace Flip {

	class Panel {
	public:
		virtual ~Panel() = default;

		virtual void Press(Button button) = 0;
		virtual void Draw() = 0;
		// What it was about is gone, like a conversation that ended.
		virtual bool Over() const { return false; }
		virtual void Closed() {}
	};

	// Freezes the world while someone is choosing, then leaves it as it was.
	class Breather {
	public:
		void Start();
		void End();

	private:
		bool active = false;
	};

	// Descriptions of spells and items, and anything else that's long.
	class LongText {
	public:
		LongText() = default;
		LongText(const String& title, const String& text, std::vector<std::pair<Button, String>> hints);

		bool Empty() const { return lines.empty(); }
		// Up and down go a few lines, left and right a page.
		void Scroll(Button direction);
		bool AtEnd() const;
		void Draw();

	private:
		void Paint() const;

		String title;
		std::vector<String> lines;
		std::vector<std::pair<Button, String>> hints;
		int first = 0; // line on screen
		Paint::Canvas canvas;
		bool painted = false;
	};

	namespace Panels {

		// On top of any panel that's open. B usually goes back to that one.
		void Show(std::unique_ptr<Panel> panel);
		Panel* Top();

	}

	std::unique_ptr<Panel> MakeGuide();
	std::unique_ptr<Panel> MakeKeyboard(); // nullptr without a text field to type in
	std::unique_ptr<Panel> MakeTextPage(const String& title, const String& text);

	// Darkens everything behind a panel.
	void DimScreen();

}
}

#endif
