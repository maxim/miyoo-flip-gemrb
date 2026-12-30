# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""The actions panel: everything the leading character can do now.

The rules come from ActionsWindow.py and Spellbook.py, which do the same for
the original's row of buttons. Aiming afterwards is up to the engine.
"""

import ActionsWindow
import CommonTables
import Flip
import GameCheck
import GemRB
import GUICommon
import Spellbook
from FlipMenu import Menu, Name
from GUIDefines import *
from ie_action import *
from ie_modal import *
from ie_restype import RES_2DA
from ie_slots import *
from ie_spells import *
from ie_stats import *

class Actions (Menu):
	grid = True
	person = True
	hints = (("A", "Use"), ("Y", "Favorite"), ("X", "Explain"), ("B", "Close"))
	empty = "Nothing right now."

	def Sections (self):
		self.pc = pc = GemRB.GameGetFirstSelectedPC () or GemRB.GameGetFirstSelectedActor ()
		self.title = Name (pc)

		# A spell can ask for another one, like Limited Wish.
		level = GemRB.GetVar ("ActionLevel")
		if level in (UAW_ALLMAGE, UAW_2DASPELLS):
			self.tabs = ()
			self.person = False
			self.title = "Choose a spell"
			return ByLevel (SpellsToChoose (pc, level))

		spells = MemorizedSpells (pc)
		innates = Innates (pc)
		items = Items (pc)
		skills = Skills (pc)

		usable = [entry for label, entries in spells + innates + items + skills for entry in entries]
		for entry in usable:
			entry["favorite"] = Flip.Recall (pc, "FLIPFAV" + entry["key"])
		favorites = [entry for entry in usable if entry["favorite"]]
		recent = [entry for entry in usable if LastUse (pc, entry) and not entry["favorite"]]
		recent.sort (key = lambda entry: LastUse (pc, entry), reverse = True)
		first = [("Favorites", favorites), ("Recent", recent[:8])] + Weapons (pc) + [("Orders", Orders ())]

		pages = [("Main", first), ("Spells" if spells else "Abilities", spells + innates), ("Items", items), ("Skills", skills)]
		pages = [page for page in pages if page[1]]
		self.tabs = [name for name, sections in pages]
		self.tab = min (self.tab, len (pages) - 1)
		return pages[self.tab][1]

	def Pick (self, entry):
		if entry.get ("key"):
			count = Flip.Recall (self.pc, "FLIPUSES") + 1
			Flip.Remember (self.pc, "FLIPUSES", count)
			Flip.Remember (self.pc, "FLIPUSE" + entry["key"], count)
		super ().Pick (entry)

	def Other (self, entry):
		"""Makes it a favorite, or no longer one."""

		if entry and entry.get ("key"):
			Flip.Remember (self.pc, "FLIPFAV" + entry["key"], 0 if entry["favorite"] else 1)
			self.Show ()

	def Idle (self, entry):
		# Weapons and orders are always first, so they can't be favorites.
		return super ().Idle (entry) + (() if entry.get ("key") else ("Y",))

	def Character (self, step):
		self.tab = 0
		super ().Character (step)

	def Closed (self):
		# Nothing was chosen, so the spell that asked is done.
		GemRB.SetVar ("ActionLevel", UAW_STANDARD)

def LastUse (pc, entry):
	return Flip.Recall (pc, "FLIPUSE" + entry["key"])

def Disabled (pc, action):
	"""Whether a spell or an item took this ability away for now."""

	return GemRB.GetPlayerStat (pc, IE_DISABLEDBUTTON) & (1 << action)

# Weapons and orders

def Weapons (pc):
	stats = GemRB.GetPCStats (pc)
	if not stats:
		return []

	# A weapon made of magic replaces the others until it's gone.
	magic = GemRB.GetInventoryInfo (pc)["MagicSlot"]
	if magic:
		slotItem = GemRB.GetSlotItem (pc, magic, 1)
		weapon = ItemEntry (slotItem, GemRB.GetItem (slotItem["ItemResRef"]))
		return [("Weapon", [dict (weapon, on = True, note = "In hand", do = ActionsWindow.ActionAttackPressed)])]

	weapons = []
	seen = []
	equipped = GemRB.GetEquippedQuickSlot (pc, 1)
	for which, slot in enumerate (stats["QuickWeaponSlots"][:4]):
		slotItem = None if slot == 0xffff else GemRB.GetSlotItem (pc, slot, 1)
		if not slotItem or slot in seen: # empty hands come up more than once
			continue
		seen.append (slot)
		item = GemRB.GetItem (slotItem["ItemResRef"])
		weapon = ItemEntry (slotItem, item)
		weapon["short"] = Numbers (weapon["about"])

		# Some can be used in two ways, like an axe that's also thrown.
		ways = [i for i, location in enumerate (item["Locations"]) if location == ITEM_LOC_WEAPON]
		for way in ways or [0]:
			on = which == equipped and (len (ways) < 2 or stats["QuickWeaponHeaders"][which] == way)
			choice = dict (weapon, on = on, note = "In hand" if on else "")
			if len (ways) > 1 and item["Tooltips"][way] != -1:
				choice["name"] = item["Tooltips"][way]
			choice["do"] = lambda which = which, way = way: GemRB.SetEquippedQuickSlot (pc, which, way)
			weapons.append (choice)

	return [("Weapons", weapons), ("Ammo", Ammunition (pc))]

def Numbers (description):
	"""The damage and so on, from below the story of a weapon."""

	lines = GemRB.GetString (description).split ("\n")
	return ",  ".join ([line.strip () for line in lines if ": " in line and len (line) < 60])

def Ammunition (pc):
	"""What to shoot with the weapon in hand, when there's a choice."""

	used = GemRB.GetEquippedAmmunition (pc)
	if used == -1:
		return []

	kind = GemRB.GetItem (GemRB.GetSlotItem (pc, used)["ItemResRef"])["Type"]
	entries = []
	for slot in GemRB.GetSlots (pc, SLOT_QUIVER):
		slotItem = GemRB.GetSlotItem (pc, slot)
		item = GemRB.GetItem (slotItem["ItemResRef"])
		if item["Type"] == kind:
			entries.append (dict (ItemEntry (slotItem, item), on = slot == used, do = lambda slot = slot: UseQuiver (slot)))
	return entries if len (entries) > 1 else []

def UseQuiver (slot):
	GemRB.SetVar ("Slot", slot)
	ActionsWindow.SelectQuiverSlot ()

def Orders ():
	return [
		Order ("Attack", 14, ActionsWindow.ActionAttackPressed, "Choose someone to attack."),
		Order ("Guard", 0, ActionsWindow.ActionDefendPressed, "Choose someone to follow and protect."),
		Order ("Talk", 4, ActionsWindow.ActionTalkPressed, "Choose someone to talk to."),
		Order ("Stop", 58, Stop, "Drop whatever they're doing.")
	]

def Stop ():
	Flip.StopGuarding ()
	ActionsWindow.ActionStopPressed ()

def Order (name, frame, do, about):
	return { "name": name, "icon": Icon (frame), "do": do, "about": about }

# Torment has no row of buttons, but its menu wheel has pictures for the same things.
WheelIcons = { 0: "AMGUARD", 4: "AMTLK", 14: "AMATTCK", 26: "SP087", 30: "SP086", 34: "SP085", 58: "AMALLSTP" }

def Icon (frame):
	if GameCheck.IsPST ():
		return ("bam", WheelIcons.get (frame, ""), 0, 0)
	return ("bam", "GUIBTACT", 0, frame)

# Spells

def CanCastAtAll (pc):
	# The Nameless One keeps the levels of all his classes, but only uses one.
	if GameCheck.IsPST ():
		return not GUICommon.CantUseSpellbookWindow (pc) or not GUICommon.CantUseSpellbookWindow (pc, True)
	# A summoned nymph has spells without a class for them.
	if not GemRB.GetPCStats (pc):
		return True
	levels = (ISMAGE, ISSORCERER, ISBARD, ISCLERIC, ISDRUID, ISSHAMAN)
	caster = any (GemRB.GetPlayerLevel (pc, level) for level in levels)
	return caster or GemRB.GetPlayerLevel (pc, ISPALADIN) >= 4 or GemRB.GetPlayerLevel (pc, ISRANGER) >= 4

def MemorizedSpells (pc):
	if not CanCastAtAll (pc) or Disabled (pc, ACT_CAST):
		return []

	mage = [SpellEntry (pc, spell) for spell in Spellbook.GetUsableMemorizedSpells (pc, IE_SPELL_TYPE_WIZARD)]
	priest = [SpellEntry (pc, spell) for spell in Spellbook.GetUsableMemorizedSpells (pc, IE_SPELL_TYPE_PRIEST)]
	if mage and priest:
		return ByLevel (mage, "Mage ") + ByLevel (priest, "Priest ")
	return ByLevel (mage or priest)

def Innates (pc):
	if Disabled (pc, ACT_INNATE):
		return []
	spells = Spellbook.GetUsableMemorizedSpells (pc, IE_SPELL_TYPE_INNATE)
	return [("Innate", [SpellEntry (pc, spell) for spell in spells])] if spells else []

def SpellsToChoose (pc, level):
	if level == UAW_2DASPELLS:
		return [SpellEntry (pc, spell) for spell in Spellbook.GetSpellinfoSpells (pc, 0)]

	entries = []
	for index, spell in enumerate (Spellbook.GetKnownSpells (pc, IE_SPELL_TYPE_WIZARD)):
		spell["SpellIndex"] += index
		entry = SpellEntry (pc, spell)
		entry["dim"] = entry["dim"] or GemRB.CheckSpecialSpell (pc, spell["SpellResRef"]) & SP_SURGE
		entry["do"] = lambda index = spell["SpellIndex"]: CastKnown (pc, index)
		entries.append (entry)
	return entries

def ByLevel (entries, label = "Level "):
	levels = sorted ({ entry["level"] for entry in entries })
	return [(label + str (level), [entry for entry in entries if entry["level"] == level]) for level in levels]

def SpellEntry (pc, spell):
	return {
		"name": spell["SpellName"],
		"about": spell["SpellDesc"],
		"count": str (spell["MemoCount"]) if spell["MemoCount"] > 1 else "",
		"icon": ("spell", spell["SpellResRef"]),
		"dim": not CanCast (pc, spell),
		"level": spell["SpellLevel"],
		"key": spell["SpellResRef"].upper (),
		"do": lambda: Cast (pc, spell["SpellIndex"])
	}

def CanCast (pc, spell):
	# as in Spellbook.SetupSpellIcons
	sections = { 1: 4, 2: 2, 4: 8 } # the kinds of spells as IE_CASTING has them
	stopped = GemRB.GetPlayerStat (pc, IE_CASTING)
	if stopped == 16:
		stopped = not spell["HeaderFlags"] & 0x4000
	else:
		stopped &= sections.get (spell["SpellType"], 1)
	return not stopped and not GemRB.CheckSpecialSpell (pc, spell["SpellResRef"]) & SP_IDENTIFY

def CastKnown (pc, index):
	# Without this, SpellCast only looks among the memorized spells.
	GemRB.SetVar ("ActionLevel", UAW_ALLMAGE)
	Cast (pc, index)

def Cast (pc, index):
	GemRB.GameControlSetTargetMode (TARGET_MODE_CAST)
	GemRB.SpellCast (pc, index // 1000, index % 1000)
	GemRB.SpellCast (pc, -1, 0) # forgets the list it looked in
	GemRB.SetVar ("ActionLevel", UAW_STANDARD)

# Items

def Items (pc):
	stats = GemRB.GetPCStats (pc)
	if not stats or Disabled (pc, ACT_USE):
		return []

	groups = { "Quick": [], "Potions": [], "Scrolls": [], "Wands": [], "Worn": [], "Other": [] }
	for slot in GemRB.GetSlots (pc, 0):
		slotItem = GemRB.GetSlotItem (pc, slot)
		item = GemRB.GetItem (slotItem["ItemResRef"])
		if not item:
			continue

		# In Torment even a clue claims to be usable, but only has a charge if it is.
		if GameCheck.IsPST () and not item["MaxCharge"]:
			continue

		place = GemRB.GetSlotType (slot)
		worn = place["Effects"]
		# From the pack, only what would work from a quick slot.
		if not worn and not GemRB.CanUseItemType (SLOT_ITEM, slotItem["ItemResRef"], pc, False):
			continue
		if worn and not GemRB.CanUseItemType (SLOT_ALL, slotItem["ItemResRef"], pc, True):
			continue

		quick = GameCheck.IsPST () and place["Slot"] in stats["QuickItemSlots"]
		group = "Worn" if worn else "Quick" if quick else Group (item)
		ways = [i for i, location in enumerate (item["Locations"]) if location == ITEM_LOC_EQUIPMENT]
		if group == "Scrolls":
			ways = ways[:1] # the second one is for learning it
		for way in ways:
			groups[group].append (UsableEntry (pc, slot, slotItem, item, way, len (ways) > 1))
	return [group for group in groups.items () if group[1]]

def Group (item):
	kinds = { "POTION": "Potions", "SCROLL": "Scrolls", "WAND": "Wands" }
	return kinds.get (CommonTables.ItemType.GetRowName (item["Type"]), "Other")

def UsableEntry (pc, slot, slotItem, item, way, several):
	entry = ItemEntry (slotItem, item)
	entry["key"] = slotItem["ItemResRef"].upper () + (str (way) if way else "")
	entry["do"] = lambda: Use (pc, slot, way)

	tip = item["Tooltips"][way]
	if several and tip != -1:
		entry["name"] = tip
	charges = slotItem["Usages%d" % way] if way < 3 else 0
	if item["MaxStackAmount"] <= 1 and item["MaxCharge"]:
		entry["count"] = str (charges)
		entry["dim"] = not charges
	if not Known (slotItem, item):
		entry["note"] = "Not identified"
		entry["dim"] = item["Function"] & ITM_F_READ
	return entry

def ItemEntry (slotItem, item):
	known = Known (slotItem, item)
	count = slotItem["Usages0"] if item["MaxStackAmount"] > 1 else 0
	return {
		"name": item["ItemNameIdentified" if known else "ItemName"],
		"about": item["ItemDescIdentified" if known else "ItemDesc"],
		"count": str (count) if count > 1 else "",
		"icon": ("item", slotItem["ItemResRef"]),
	}

def Known (slotItem, item):
	return slotItem["Flags"] & IE_INV_ITEM_IDENTIFIED or not item["LoreToID"]

def Use (pc, slot, way):
	GemRB.GameControlSetTargetMode (TARGET_MODE_CAST)
	GemRB.UseItem (pc, slot, way)

# Skills

def Skills (pc):
	thief = CommonTables.ClassSkills.GetValue (GUICommon.GetClassRowName (pc), "THIEFSKILL") != "*"

	def level (*classes):
		if GameCheck.IsPST ():
			return ISTHIEF in classes and thief
		return any (GemRB.GetPlayerLevel (pc, which) > 0 for which in classes)

	def percent (stat):
		return "%d%%" % GemRB.GetPlayerStat (pc, stat)

	skills = []
	if level (ISTHIEF, ISMONK, ISRANGER):
		skills.append (Toggle (pc, "Hide in shadows", ACT_STEALTH, MS_STEALTH, 30,
			"Move unseen, away from enemies and out of the light."))
	if level (ISTHIEF, ISBARD):
		about = "Choose a lock to pick, a trap to disarm, or a pocket to empty."
		note = "Locks %s, pockets %s" % (percent (IE_LOCKPICKING), percent (IE_PICKPOCKET))
		skills.append (Skill (pc, "Thieving", ACT_THIEVING, 26, ActionsWindow.ActionThievingPressed, about, note))
	if level (ISTHIEF, ISMONK, ISSHAMAN):
		skills.append (Toggle (pc, "Find traps", ACT_SEARCH, MS_DETECTTRAPS, 34,
			"Look for traps and hidden doors while walking.", percent (IE_TRAPS)))
	if GemRB.GetPlayerStat (pc, IE_TURNUNDEADLEVEL) >= 1 and not GameCheck.IsPST ():
		skills.append (Toggle (pc, "Turn undead", ACT_TURN, MS_TURNUNDEAD, 8,
			"Scare off or destroy the undead nearby."))
	if level (ISBARD):
		skills.append (Toggle (pc, "Bard song", ACT_BARDSONG, MS_BATTLESONG, 22,
			"Give everyone nearby more courage and luck."))
	return [("Skills", skills)] if skills else []

def Skill (pc, name, action, frame, do, about, note = ""):
	# Bits for the later actions mean something else.
	bits = { ACT_BARDSONG: 10, ACT_SEARCH: 14 }
	return {
		"name": name, "note": note, "about": about, "icon": Icon (frame), "do": do,
		"dim": Disabled (pc, bits.get (action, action)), "key": "SKILL%d" % action
	}

def Toggle (pc, name, action, mode, frame, about, note = ""):
	on = GemRB.GetModalState (pc) == mode
	do = lambda: GemRB.SetModalState (pc, MS_NONE if on else mode)
	return dict (Skill (pc, name, action, frame, do, about, "On" if on else note), on = on)
