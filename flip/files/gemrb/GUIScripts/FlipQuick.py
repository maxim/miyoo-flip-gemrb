# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""The quick panel, which leads to every other screen, and the formations."""

import Flip
import GameCheck
import GemRB
import GUICommon
import GUIINV
import GUIJRNL
import GUIMA
import GUIMG
import GUIPR
import GUIREC
import LUCommon
import MenuWindow
import Spellbook
from FlipMenu import Menu, Name
from GUIDefines import *

class Quick (Menu):
	person = True
	hints = (("A", "Open"), ("B", "Close"))

	def Sections (self):
		pc = GemRB.GameGetFirstSelectedPC () or 1
		self.title = Name (pc)

		# Leveling up is why they opened this, more often than not.
		levelUp = LUCommon.CanLevelUp (pc)
		self.focus = 1 if levelUp else 0

		sorcerer = Spellbook.HasSorcererBook (pc)
		entries = [
			Screen ("Inventory", Icon ("inventory"), GUIINV.OpenInventoryWindow),
			Screen ("Character", Icon ("character"), GUIREC.OpenRecordsWindow, "Can level up" if levelUp else "")
		]
		if sorcerer or not GUICommon.CantUseSpellbookWindow (pc):
			if GameCheck.IsPST ():
				open = GUIMG.OpenSpellWindow
			else:
				open = GUIMG.OpenSorcererWindow if sorcerer else GUIMG.OpenMageWindow
			entries.append (Screen ("Mage spells", Icon ("mage"), open))
		if not GUICommon.CantUseSpellbookWindow (pc, True):
			entries.append (Screen ("Priest spells", Icon ("priest"), GUIPR.OpenPriestWindow))

		ai = GemRB.GetGUIFlags () & GS_PARTYAI
		entries += [
			Screen ("Journal", Icon ("journal"), GUIJRNL.OpenJournalWindow),
			Screen ("Map", Icon ("map"), GUIMA.OpenMapWindow),
			Screen ("Messages", Icon ("messages"), None),
			Screen ("Rest", Icon ("rest"), MenuWindow.RestPress),
			Screen ("Party AI", Icon ("ai"), None, "On" if ai else "Off"),
			Screen ("Formation", FormationIcon (ChosenFormation ()), None, formations[ChosenFormation ()])
		]
		return [("", entries)]

	def Pick (self, entry):
		# These stay, to show what changed or to come back to.
		if entry["name"] == "Party AI":
			MenuWindow.AIPress ()
			self.Show ()
		elif entry["name"] == "Formation":
			Formations ().Show ()
		elif entry["name"] == "Messages":
			ShowMessages ()
		else:
			ShowLeader ()
			super ().Pick (entry)

def OpenInventory ():
	ShowLeader ()
	GUIINV.OpenInventoryWindow ()

def ShowLeader ():
	"""The game's windows are about whoever they showed last, not who's selected."""

	pc = GemRB.GameGetFirstSelectedPC ()
	if pc:
		GemRB.GameSelectPCSingle (pc)

# Torment has a picture for each, on its bar and its menu wheel.
TormentIcons = {
	"map": "AMMAP", "inventory": "AMINVNT", "journal": "AMJRNL", "character": "AMSTAT",
	"mage": "WMMAGE", "priest": "AMSPLL", "messages": "AMTLK", "rest": "WMREST", "ai": "WMAI"
}
TormentFormations = ("FW", "T", "GT", "42", "32", "PT", "23", "RK", "V", "WD", "S", "LN", "NN")

def Icon (screen):
	if GameCheck.IsPST ():
		return (TormentIcons[screen], 0, 0)
	if screen in ("messages", "ai"):
		return ("GUIBTACT", 0, 4 if screen == "messages" else 46)
	if screen == "rest":
		return ("GUIRSBUT", 0, 0)
	# Both games keep these in GUILSOP, but not the same way.
	if GameCheck.IsBG2OrEE ():
		return ("GUILSOP", ("map", "journal", "inventory", "character", "mage", "priest").index (screen) + 1, 0)
	return ("GUILSOP", 0, ("map", "inventory", "journal", "character", "mage", "priest").index (screen) * 2)

def Screen (name, icon, open, note = ""):
	return { "name": name, "note": note, "icon": ("bam",) + icon, "do": open }

def ShowMessages ():
	"""What the game said lately, newest first."""

	Flip.ShowText ("Messages", Flip.Messages () or "Nothing yet.")

# in the order of formatio.2da
formations = (
	"Follow", "T", "Gather", "Wavy line", "Three by two", "Protect",
	"Two by three", "Rank", "Triangle", "Wedge", "S", "Line"
)

def FormationIcon (index):
	if GameCheck.IsPST ():
		return ("WMFR" + TormentFormations[index], 0, 2)
	return ("FORM%X" % index, 0, 0)

def ChosenFormation ():
	return GemRB.GameGetFormation (GemRB.GameGetFormation ())

class Formations (Menu):
	title = "Formation"

	def Sections (self):
		self.focus = chosen = ChosenFormation ()
		return [("", [{
			"name": name,
			"note": "In use" if index == chosen else "",
			"icon": ("bam",) + FormationIcon (index),
			"do": lambda index = index: ChooseFormation (index)
		} for index, name in enumerate (formations)])]

def ChooseFormation (index):
	# The original has five buttons for these. We change the one in use.
	preset = GemRB.GameGetFormation ()
	GemRB.GameSetFormation (index, preset)
	GemRB.GameSetFormation (preset)
