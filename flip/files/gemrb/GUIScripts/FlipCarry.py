# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""Items in the inventory window: carrying them around, and what each can do."""
import GameCheck
import GemRB
from GUIDefines import IE_INV_ITEM_CONVERSABLE, IE_INV_ITEM_IDENTIFIED, ITM_F_CONTAINER, ITM_F_DRINK, ITM_F_READ
from ie_slots import SLOT_ALL, SLOT_ANY, SLOT_BAG, SLOT_INVENTORY, SLOT_ITEM, SLOT_POTION, SLOT_SCROLL

# The buttons for what lies on the ground.
GROUND = range(47, 57) if GameCheck.IsPST() else range(68, 73)


# Remember the owner too: switching PCs while carrying must not change
# where B returns an item. A swap leaves the original hole open.
origin = None


def Owner(win, fallback):
	return origin[0] if origin else fallback


def Remember(win, cid):
	global origin
	btn = win.GetControl(cid)
	pc = GemRB.GameGetSelectedPCSingle()
	slot = btn.Value if btn.VarName.lower() == "itembutton" else -2
	origin = pc, slot


def ReturnItem():
	pc, slot = origin or (GemRB.GameGetSelectedPCSingle(), -3)
	GemRB.DropDraggedItem(pc, slot)
	if GemRB.IsDraggingItem():
		GemRB.DropDraggedItem(pc, -3)


def Split(win, cid):
	"""How many to take out of a stack. False if there's only one."""
	import InventoryCommon as inv
	btn = win.GetControl(cid)
	Remember(win, cid)
	pc, slot = origin
	if slot != -2 and GemRB.GetSlotItem(pc, slot):
		inv.OpenItemAmountWindow(btn)
	elif cid in GROUND and btn.Value is not None and GemRB.GetContainerItem(pc, btn.Value):
		inv.OpenGroundItemAmountWindow(btn)
	else:
		return False
	return inv.ItemAmountWindow is not None


# Where things are worn or wielded. Gems and keys go in none of these.
WORN = SLOT_ANY & ~(SLOT_ITEM | SLOT_SCROLL | SLOT_BAG | SLOT_POTION)


def InventoryHint(btn, cid):
	pc = GemRB.GameGetSelectedPCSingle()
	carry = GemRB.IsDraggingItem()
	onGround = cid in GROUND
	entry = None
	if carry:
		entry = GemRB.GetSlotItem(0, 0)
	elif btn.VarName.lower() == "itembutton":
		entry = GemRB.GetSlotItem(pc, btn.Value)
	elif onGround and btn.Value is not None:  # or nothing lies there
		entry = GemRB.GetContainerItem(pc, btn.Value)
	if not entry:
		return "", []
	return ItemHint(btn, entry, carry, onGround)


def ItemHint(btn, entry, carry=False, onGround=False):
	pc = GemRB.GameGetSelectedPCSingle()
	item = GemRB.GetItem(entry["ItemResRef"])
	identified = entry["Flags"] & IE_INV_ITEM_IDENTIFIED
	ref = item["ItemNameIdentified"] if identified else item["ItemName"]
	name = GemRB.GetString(ref if ref != -1 else item["ItemName"])
	if carry:
		return name, [("A", "Put"), ("Y", "Give"), ("B", "Return")]

	hints = [("X", "Explain")]
	if onGround:
		hints = [("A", "Pick up")] + hints
	elif not GemRB.CanUseItemType(SLOT_ALL, entry["ItemResRef"], pc, False):
		name += " (can't use)"
	elif Talks(entry, item):
		hints = [("Y", Talks(entry, item))] + hints
	elif item["Function"] & ITM_F_CONTAINER:
		hints = [("Y", "Open")] + hints
	elif item["Function"] & (ITM_F_DRINK | ITM_F_READ):
		if identified and (item["Function"] & ITM_F_DRINK or CanLearn(pc)):
			hints = [("Y", "Use")] + hints
	elif not GemRB.CanUseItemType(WORN, entry["ItemResRef"], pc, False):
		hints = [("A", "Move")] + hints
	elif GemRB.GetSlotType(btn.Value, pc)["Type"] & SLOT_INVENTORY:
		hints = [("Y", "Equip")] + hints
	else:
		hints = [("Y", "Unequip")] + hints
	if item["MaxStackAmount"] > 1 and entry["Usages0"] > 1:
		hints[-1] = ("X", "Explain, hold to split")
	return name, hints


def Talks(entry, item):
	"""What Y does with a thing from Torment that can be used or talked to, or None."""
	if not GameCheck.IsPST():
		return None
	# Its flag for talking means that it can be used. A doll that only talks lacks it.
	if entry["Flags"] & IE_INV_ITEM_CONVERSABLE:
		return "Use"
	return "Talk" if item["Dialog"] not in ("", "*") else None


def CanLearn(pc):
	"""Whether they copy scrolls into a book of spells."""
	import GUICommon
	role = GUICommon.GetClassRowName(pc)
	return "MAGE" in role or "BARD" in role


def InventoryAction(btn):
	import InventoryCommon as inv
	pc = GemRB.GameGetSelectedPCSingle()
	if GemRB.IsDraggingItem():
		inv.OnDropItemToPC(pc)
		return

	if btn.VarName.lower() != "itembutton":
		return
	slot = btn.Value
	entry = GemRB.GetSlotItem(pc, slot)
	if not entry:
		return
	res = entry["ItemResRef"]
	item = GemRB.GetItem(res)
	use = item["Function"]
	equipped = not GemRB.GetSlotType(slot, pc)["Type"] & SLOT_INVENTORY
	if use & ITM_F_CONTAINER:
		inv.OpenItemWindow(entry)
	elif Talks(entry, item) and GemRB.CanUseItemType(SLOT_ALL, res, pc, False):
		(inv.ConsumeItem if item["Dialog"] in ("", "*") else inv.DialogItemWindow)(entry, pc)
	elif not equipped and not GemRB.CanUseItemType(SLOT_ALL, res, pc, False):
		inv.OpenItemInfoWindow(entry, pc)
	elif use & (ITM_F_DRINK | ITM_F_READ):
		if not entry["Flags"] & IE_INV_ITEM_IDENTIFIED or item["Dialog"] not in ("", "*"):
			inv.OpenItemInfoWindow(entry, pc)
		elif use & ITM_F_DRINK:
			inv.ConsumeItem(entry, pc)
		else:
			if CanLearn(pc):
				inv.ReadItemWindow(entry, pc)
			else:
				inv.OpenItemInfoWindow(entry, pc)
	else:
		Remember(btn.Window, btn.ControlID)
		inv.OnDragItem(btn)
		if GemRB.IsDraggingItem():
			GemRB.DropDraggedItem(pc, -3 if equipped else -1)
			if GemRB.IsDraggingItem():
				ReturnItem()
