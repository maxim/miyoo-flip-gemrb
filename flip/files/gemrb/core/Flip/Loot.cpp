// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Interface.h"
#include "Map.h"
#include "TileMap.h"

#include "Flip/Panels.h"
#include "Scriptable/Actor.h"
#include "Scriptable/Container.h"

namespace GemRB {
namespace Flip {
	namespace Panels {

		void GatherLoot()
		{
			constexpr unsigned int reach = 350;
			Container* open = core->GetCurrentContainer();
			const Actor* looter = core->GetFirstSelectedPC(false);
			if (!open || !looter || open->containerType != IE_CONTAINER_PILE) return;

			const Map* map = open->GetCurrentArea();
			std::vector<Container*> piles;
			for (const auto& container : map->TMap->GetContainers()) {
				Container* pile = container.get();
				if (pile == open || pile->containerType != IE_CONTAINER_PILE) continue;
				if (Distance(pile->Pos, open->Pos) > reach) continue;
				if (map->IsVisible(pile->Pos) && map->IsVisibleLOS(looter->SMPos, pile->SMPos)) piles.push_back(pile);
			}

			for (Container* pile : piles) {
				while (pile->inventory.GetSlotCount()) open->AddItem(pile->RemoveItem(0, 0));
				map->TMap->CleanupContainer(pile);
			}
		}

	}
}
}
