# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""The pages of a store: buying and selling, healing, identifying, stealing, rooms and drinks."""
import Flip
import GameCheck
import GemRB
from FlipMenu import Name
from GUIDefines import IE_GUI_VIEW_DISABLED, SHOP_ID, SHOP_SELECT, SHOP_SELL
from ie_slots import SLOT_INVENTORY
from ie_stats import IE_PICKPOCKET, IE_STATE_ID, STATE_DEAD


def OneMore(win, btn):
	"""Buys several of something: opens the window for it, or adds one where there's none."""
	import GUISTORE as store
	if btn.VarName.lower() != "leftindex":
		return False
	index = btn.Value + GemRB.GetVar("LeftTopIndex")
	item = GemRB.GetStoreItem(index)
	if not item:
		return False
	if GameCheck.IsBG1() or GameCheck.IsPST():
		# They have no quantity dialog. Each hold adds one more.
		store.MaxAmount = 999 if item["Amount"] == -1 else item["Amount"]
		store.ConfirmItemAmount(item["Purchased"] + 1, store.STORE_MAIN, index)
		store.UpdateStoreShoppingWindow(win)
	else:
		GemRB.SetVar("LeftIndex", btn.Value)
		store.OpenItemAmountWindow(win)
	return True


def ChangePage(win, step):
	import GUISTORE as store
	pages = ("shop", "ident", "steal", "heal", "donate", "rumour", "rent")
	here = [store.windowIDs[page] for page in pages].index(win.ID)
	# Only the pages with a button. Stores can list more.
	tabs = [action for action in store.Store["StoreButtons"][:store.StoreButtonCount] if action is not None]
	tab = tabs[(tabs.index(here) + step) % len(tabs)]
	index = store.Store["StoreButtons"].index(tab)
	store.Buttons[index].SetVarAssoc("Action", index)  # lights it up
	store.store_funcs[tab]()


def Leave(win):
	"""One step back: out of a bag, or out of the store."""
	import GUISTORE as store
	if win == GemRB.GetView("WINSHOP") and store.Bag:
		store.CloseBag(win)  # opened inside a shop, to sell from it
	else:
		store.CloseStoreWindow()


def Dead(pc):
	return bool(GemRB.GetPlayerStat(pc, IE_STATE_ID) & STATE_DEAD)


def ShopHint(btn):
	import GUISTORE as store
	pc = GemRB.GameGetSelectedPCSingle()
	kind = btn.VarName.lower()
	if kind == "leftindex":
		index = btn.Value + GemRB.GetVar("LeftTopIndex")
		there = index < store.Store["StoreItemCount"]
		flags = GemRB.IsValidStoreItem(pc, index, store.ITEM_STORE) if there else 0
		action, total = "Take" if store.Inventory else "Buy", store.BuySum
	elif kind == "rightindex":
		index = btn.Value + GemRB.GetVar("RightTopIndex")
		there = index < (store.Bag["StoreItemCount"] if store.Bag else len(store.inventory_slots))
		if there and not store.Bag:
			index = store.inventory_slots[index]
		flags = GemRB.IsValidStoreItem(pc, index, store.ITEM_BAG if store.Bag else store.ITEM_PC) if there else 0
		action, total = "Put in" if store.Inventory else "Sell", store.SellSum
		if there and (not flags & SHOP_SELL or Worthless(pc, index)):
			return [] if btn.Flags & IE_GUI_VIEW_DISABLED else [("X", "Explain")]
	else:
		return []
	if not there:
		return []

	hints = [("A", "Leave out" if flags & SHOP_SELECT else "Choose")]
	hints.append(("Y", f"{action} for {total}" if total and not store.Inventory else action))
	if not total:
		hints.append(("X", "Explain"))
	return hints


def Worthless(pc, slot):
	"""Torment's stores take the kind of thing they trade in, but pay nothing for some of it."""
	import GUISTORE as store
	if not GameCheck.IsPST() or store.Bag or store.Inventory:
		return False
	item = GemRB.GetSlotItem(pc, slot)
	return store.GetRealPrice(pc, "buy", GemRB.GetItem(item["ItemResRef"]), item) <= 0


def Trade(btn):
	"""Buys, sells or moves what's chosen, or else what's in the highlight."""
	import GUISTORE as store
	if not any(button == "Y" for button, _ in ShopHint(btn)):
		return True
	left = btn.VarName.lower() == "leftindex"
	alone = not (store.BuySum if left else store.SellSum)
	select = store.SelectBuy if left else store.SelectSell
	if alone:
		select(btn)
	button = store.LeftButton if left else store.RightButton
	if button.Flags & IE_GUI_VIEW_DISABLED:
		if alone:
			select(btn)  # leave it as it was
	elif left:
		(store.ToBackpackPressed if store.Inventory else store.BuyPressed)()
	else:
		(store.ToBagPressed if store.Inventory else store.SellPressed)()
	return True


def FirstItem(win):
	"""What's for sale, or the first thing that can go into an empty bag."""
	import GUISTORE as store
	pc = GemRB.GameGetSelectedPCSingle()
	if store.Store["StoreItemCount"]:
		return win.GetControlAlias("LBTN0").ControlID

	count = len(store.inventory_slots)
	for index, slot in enumerate(store.inventory_slots):
		if GemRB.IsValidStoreItem(pc, slot, store.ITEM_PC) & SHOP_SELL:
			top = max(0, min(index, count - store.ItemButtonCount))
			GemRB.SetVar("RightTopIndex", top)
			store.UpdateStoreShoppingWindow(win)
			return win.GetControlAlias(f"RBTN{index - top}").ControlID
	return win.GetControlAlias("RBTN0").ControlID


# The other pages of a store: healing, identifying, stealing, rooms and drinks.

def ServiceHint(win, btn):
	import GUISTORE as store
	kind = ServiceKind(win, btn)
	if not kind:
		return []

	pc = GemRB.GameGetSelectedPCSingle()
	index = btn.Value + (0 if kind == "rent" else GemRB.GetVar("LeftTopIndex" if kind == "steal" else "TopIndex"))
	choose = ("A", "Choose")
	if kind == "heal":
		cure = GemRB.GetStoreCure(index)
		if cure and Suits(pc, cure):
			return [("Y", f"Pay {store.GetRealCurePrice(cure)}"), ("X", "Explain")]
	elif kind == "ident" and index < len(store.inventory_slots):
		chosen = [slot for slot in store.inventory_slots if IsChosen(pc, slot)]
		here = store.inventory_slots[index]
		if not GemRB.IsValidStoreItem(pc, here, store.ITEM_PC) & SHOP_ID:
			return []
		count = len(set(chosen + [here]))
		return [("A", "Leave out") if here in chosen else choose, ("Y", f"Identify for {count * store.Store['IDPrice']}")]
	elif kind == "steal" and btn.Flags & IE_GUI_VIEW_DISABLED:
		return [("X", "Explain")] if GemRB.GetStoreItem(index) else []
	elif kind == "steal":
		if not GemRB.GetSlots(pc, SLOT_INVENTORY, -1):
			return [("Y", "No room")]
		chance = GemRB.GetPlayerStat(pc, IE_PICKPOCKET) - store.Store["StealFailure"] - 1
		return [("Y", f"Steal, {max(0, min(chance, 100))}% chance"), ("X", "Explain")]
	elif kind == "rent":
		return [("Y", f"Rent for {store.Store['StoreRoomPrices'][btn.Value]}")]
	elif kind == "rumour":
		drink = GemRB.GetStoreDrink(index)
		return [("A", f"Drink for {drink['Price']}")] if drink else []
	return []


def FollowHighlight(win, btn):
	"""Chooses the cure or the room in the highlight, to show what it does."""
	import GUISTORE as store
	kind = ServiceKind(win, btn)
	if btn.Flags & IE_GUI_VIEW_DISABLED:
		return
	if kind == "heal" and GemRB.GetStoreCure(btn.Value + GemRB.GetVar("TopIndex")):
		btn.SetVarAssoc("Index", btn.Value)  # lights it up, unlike SetVar
		store.UpdateStoreHealWindow(win)
	elif kind == "rent":
		btn.SetVarAssoc("RentIndex", btn.Value)
		store.UpdateStoreRentWindow(win)


def ServiceKind(win, btn):
	import GUISTORE as store
	variable = {"heal": "index", "ident": "index", "steal": "leftindex", "rent": "rentindex", "rumour": "index"}
	for kind, name in variable.items():
		if win.ID == store.windowIDs[kind] and btn.VarName.lower() == name:
			return kind
	return None


def Suits(pc, cure):
	"""Whether it's for the living or the dead, like this character."""
	if GameCheck.IsPST():
		return True  # its cures don't say
	return Dead(pc) == (GemRB.GetSpell(cure["CureResRef"])["SpellTargetType"] == 3)


def FirstCure(win):
	"""Scrolls to the first cure that suits the character, and chooses it."""
	import GUISTORE as store
	pc = GemRB.GameGetSelectedPCSingle()
	count = store.Store["StoreCureCount"]
	for index in range(count):
		if not Suits(pc, GemRB.GetStoreCure(index)):
			continue
		top = max(0, min(index, count - store.ItemButtonCount))
		GemRB.SetVar("TopIndex", top)
		store.UpdateStoreHealWindow(win)
		return win.GetControlAlias(f"HWLBTN{index - top}").ControlID  # chosen when it's highlighted
	return -1


def IsChosen(pc, slot):
	import GUISTORE as store
	flags = GemRB.IsValidStoreItem(pc, slot, store.ITEM_PC)
	return flags & SHOP_ID and flags & SHOP_SELECT


def BuyService(win, btn):
	"""Chooses it if it isn't yet, and pays, all in one press."""
	import GUISTORE as store
	kind = ServiceKind(win, btn)
	if kind and btn.Flags & IE_GUI_VIEW_DISABLED:
		return True
	FollowHighlight(win, btn)  # the pointer may be on another
	if kind == "heal":
		store.BuyHeal()
	elif kind == "ident":
		slot = store.inventory_slots[btn.Value + GemRB.GetVar("TopIndex")]
		if not IsChosen(GemRB.GameGetSelectedPCSingle(), slot):
			store.SelectID(btn)
		store.IdentifyPressed(win)
	elif kind == "steal":
		pc = GemRB.GameGetSelectedPCSingle()
		if GemRB.GetSlots(pc, SLOT_INVENTORY, -1):  # there's room
			GemRB.SetVar("LeftIndex", btn.Value + GemRB.GetVar("LeftTopIndex"))
			store.StealPressed(btn)
			if not GemRB.GetView("WIN_STORE"):
				Flip.Toast(f"{Name(pc)} got caught")
	elif kind == "rent":
		store.RentRoom()
	else:
		return False
	return True
