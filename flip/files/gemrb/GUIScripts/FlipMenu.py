# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""Menu entries and the actions they trigger.

The engine draws the menu and handles the buttons. It opens one with an Open*
function below, and reports each button to the functions at the end.
"""

import Flip
import GameCheck
import GemRB
from GUIDefines import *

current = None # the menu on the screen

class Menu:
	"""Each entry is a dict for Flip.ShowMenu with three extra keys:

	do: a function that carries it out, once the menu is closed
	about: what it does, as text or a strref
	short: the text to show below a grid, if not the start of about
	"""

	title = ""
	person = False # the title is a party member, and L2 and R2 go to others
	empty = "There's nothing here."
	tabs = ()
	tab = 0
	grid = False
	focus = 0 # the entry to start at
	footer = ""
	warn = False
	hints = (("A", "Choose"), ("B", "Close"))

	entries = ()

	def Sections (self):
		"""A list of (label, entries)."""
		return []

	def Show (self):
		global current

		current = self
		sections = [section for section in self.Sections () if section[1]]
		self.entries = [entry for label, entries in sections for entry in entries]
		for entry in self.entries:
			entry["idle"] = self.Idle (entry)
		Flip.ShowMenu ({
			"title": self.title, "person": self.person, "tabs": self.tabs, "tab": self.tab,
			"grid": self.grid, "focus": self.focus, "sections": sections, "empty": self.empty,
			"footer": self.footer, "warn": self.warn, "hints": self.hints
		})

	def Pick (self, entry):
		# Closing first lets time go on, unless the game was paused before.
		Flip.Close ()
		entry["do"] ()

	def Other (self, entry):
		pass

	def Explain (self, entry):
		if "X" not in entry["idle"]:
			Flip.ShowText (entry["name"], WithoutTitle (entry["about"], entry["name"]))

	def Idle (self, entry):
		"""The buttons that do nothing for this entry."""

		# Only descriptions from the game can be too long to fit below the grid.
		about = entry.get ("about")
		return () if isinstance (about, int) and GemRB.GetString (about) else ("X",)

	def Tab (self, step):
		if self.tabs:
			self.tab = (self.tab + step) % len (self.tabs)
			self.Show ()

	def Character (self, step):
		SelectNext (step)
		self.Show ()

	def Closed (self):
		pass

def SelectNext (step, how = SELECT_NORMAL):
	"""Selects the next party member who can be, so not someone dead."""

	size = GemRB.GetPartySize ()
	slot = GemRB.GameGetFirstSelectedPC () or 1
	for i in range (size):
		slot = (slot - 1 + step) % size + 1
		GemRB.GameSelectPC (slot, True, SELECT_REPLACE | how)
		if GemRB.GameIsPCSelected (slot):
			return

def Name (pc):
	"""The short name of Torment's Morte is Talking Skull."""

	return GemRB.GetPlayerName (pc, 1 if GameCheck.IsPST () else 0)

def Text (words):
	return GemRB.GetString (words) if isinstance (words, int) else words

def WithoutTitle (about, name):
	"""Torment's descriptions begin with the name again, in capitals."""

	if not GameCheck.IsPST ():
		return about
	first, _, rest = Text (about).partition ("\n")
	return rest if first.strip () == Text (name).strip ().upper () else about

def AboutText (about):
	"""The part of a long description worth showing first."""

	lines = Text (about).split ("\n")
	# Spells start with a list of numbers, before the sentences.
	for line in lines:
		if len (line) > 60:
			return line
	return " ".join (lines)

# Called by the engine to open a menu.

def OpenActions ():
	from FlipActions import Actions
	if GemRB.GameGetFirstSelectedActor ():
		Actions ().Show ()

def OpenQuick ():
	from FlipQuick import Quick
	Quick ().Show ()

def OpenLoot ():
	from FlipLoot import Loot
	Loot ().Show ()

# Called by the engine when a button is pressed in a menu.

def Pick (index):
	current.Pick (current.entries[index])

def Other (index):
	current.Other (current.entries[index] if current.entries else None)

def Explain (index):
	current.Explain (current.entries[index])

def About (index):
	entry = current.entries[index]
	return entry.get ("short") or AboutText (WithoutTitle (entry.get ("about", ""), entry["name"]))

def Tab (step):
	current.Tab (step)

def Character (step):
	current.Character (step)

def Closed (unused):
	global current

	menu, current = current, None
	if menu:
		menu.Closed ()
