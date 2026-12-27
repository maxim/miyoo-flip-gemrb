# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""The player's own notes in the journal, to choose one to change or remove."""

import GemRB
import GUIJRNL
from FlipMenu import Menu

class Notes (Menu):
	title = "Your notes"
	hints = (("A", "Change"), ("X", "Read"), ("B", "Close"))

	def Sections (self):
		entries = []
		for note in reversed (GUIJRNL.GetEntries ()):
			text = GemRB.GetString (note["Text"]).strip ()
			entries.append ({
				"name": text.split ("\n")[0], "about": text,
				"do": lambda note = note: GUIJRNL.OpenUserEntry (note)
			})
		return [("", entries)]

	def Idle (self, entry):
		return ()

def CanChange (win):
	return win == GemRB.GetView ("WIN_JRNL") and GUIJRNL.Section == 0 and bool (GUIJRNL.GetEntries ())
