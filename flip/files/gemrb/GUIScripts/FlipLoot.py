# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""Taking things out of a container or off the ground, and putting them away.

Container.py opens and closes this instead of its own window.
"""

import Flip
import GemRB
from FlipMenu import Menu, Name, SelectNext
from GUIDefines import *
from ie_slots import SLOT_INVENTORY
from ie_stats import *

panel = None # while something is open

def Open ():
	global panel

	if not panel:
		Flip.GatherLoot ()
		panel = Loot ()
		panel.Show ()

def Close ():
	if panel:
		Flip.Close ()

class Loot (Menu):
	person = True
	tabs = ("Take", "Put away")
	taking = (("A", "Take"), ("Y", "Take all"), ("X", "Explain"), ("B", "Close"))
	putting = (("A", "Put away"), ("X", "Explain"), ("B", "Close"))
	stuck = False # something didn't fit in any pack

	def __init__ (self):
		table = GemRB.LoadTable ("containr", False, True)
		self.type = table.GetRowName (GemRB.GetContainer (0)["Type"])
		self.closeSound = table.GetValue (self.type, "CLOSE")
		self.selected = [slot for slot in Party () if GemRB.GameIsPCSelected (slot)]
		PlaySound (table.GetValue (self.type, "SOUND"))

	def Sections (self):
		pc = GemRB.GameGetFirstSelectedPC ()
		weight, most = GemRB.GetPlayerStat (pc, IE_ENCUMBRANCE), GemRB.GetMaxEncumbrance (pc)
		free = len (GemRB.GetSlots (pc, SLOT_INVENTORY, -1))

		self.title = Name (pc)
		self.warn = weight > most or not free
		self.footer = "Carries %d of %d lb" % (weight, most)
		if weight > most:
			self.footer += ", which is too much"
		self.footer += ". " + ("No room for more things." if not free else "Room for %d more." % free)
		if self.stuck:
			self.warn = True
			self.footer = "Nobody has room for this."
			self.stuck = False

		if self.tab == 0:
			self.hints = self.taking
			self.empty = "It's empty."
			count = GemRB.GetContainer (0)["ItemCount"]
			return [("", [ItemEntry (GemRB.GetContainerItem (0, index), index) for index in range (count)])]

		self.hints = self.putting
		self.empty = "Nothing to put away."
		return [("", [ItemEntry (GemRB.GetSlotItem (pc, slot), slot) for slot in GemRB.GetSlots (pc, SLOT_INVENTORY)])]

	def Pick (self, entry):
		if self.tab == 1:
			GemRB.ChangeContainerItem (0, entry["slot"], 0)
		else:
			self.stuck = not self.Take (entry["slot"])
		self.ShowOrClose ()

	def Other (self, entry):
		"""Takes everything."""

		if self.tab == 1:
			return
		index = 0
		while index < GemRB.GetContainer (0)["ItemCount"]:
			if not self.Take (index):
				self.stuck = True
				index += 1
		self.ShowOrClose ()

	def Take (self, index):
		"""Gives an item to the selected one, or else to the next with room."""

		before = GemRB.GetContainer (0)["ItemCount"]
		first = GemRB.GameGetFirstSelectedPC ()
		size = GemRB.GetPartySize ()
		for step in range (size):
			SelectOnly ([(first - 1 + step) % size + 1])
			GemRB.ChangeContainerItem (0, index, 1)
			if GemRB.GetContainer (0)["ItemCount"] < before:
				return True
		SelectOnly ([first])
		return False

	def ShowOrClose (self):
		if self.tab == 0 and not GemRB.GetContainer (0)["ItemCount"]:
			Flip.Close ()
		else:
			self.Show ()

	def Character (self, step):
		SelectNext (step, SELECT_QUIET)
		self.Show ()

	def Closed (self):
		global panel

		panel = None
		PlaySound (self.closeSound)
		GemRB.LeaveContainer ()
		SelectOnly (self.selected)

def ItemEntry (slotItem, slot):
	item = GemRB.GetItem (slotItem["ItemResRef"])
	known = slotItem["Flags"] & IE_INV_ITEM_IDENTIFIED
	return {
		"name": item["ItemNameIdentified" if known else "ItemName"],
		"about": item["ItemDescIdentified" if known else "ItemDesc"],
		"note": "" if known or not slotItem["Flags"] & IE_INV_ITEM_MAGICAL else "Not identified",
		"count": str (slotItem["Usages0"]) if item["MaxStackAmount"] > 1 and slotItem["Usages0"] > 1 else "",
		"icon": ("item", slotItem["ItemResRef"]),
		"slot": slot
	}

def Party ():
	return range (1, GemRB.GetPartySize () + 1)

def SelectOnly (slots):
	# The engine closes a container when it hears that the selection changed.
	how = SELECT_REPLACE
	for slot in slots:
		GemRB.GameSelectPC (slot, True, how | SELECT_QUIET)
		how = SELECT_NORMAL

def PlaySound (name):
	if name != "*":
		GemRB.PlaySound (name)
