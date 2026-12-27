// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Interface.h"

#include "Flip/Layer.h"
#include "GUI/GameControl.h"

namespace GemRB {
namespace Flip {

	// Nobody takes orders during a scene, but the player can still look around.
	// When the scene moves the view itself, that goes first.
	class Scene : public Layer {
	public:
		bool Active() const override
		{
			const GameControl* gc = core->GetGameControl();
			return gc && gc->IsVisible() && core->HasCurrentArea() && core->InCutSceneMode(false) && !gc->InDialog();
		}

		void Tick(const Pad& pad, float seconds) override
		{
			LookAround(pad.right, seconds);
		}
	};

	Layer& SceneLayer()
	{
		static Scene scene;
		return scene;
	}

}
}
