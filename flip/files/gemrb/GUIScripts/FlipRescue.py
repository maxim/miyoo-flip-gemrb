# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""Back to the world after an error in the script of a window.

The engine calls this once no window is left. A window that didn't finish
opening or closing never put these back.
"""

import traceback

import FlipLoot
import FlipWindows
import GemRB
import GUICommonWindows
import TextScreen

def GoOn (paused):
	def LetGo ():
		if GemRB.IsDraggingItem ():
			FlipWindows.ReturnItem ()

	def LeaveContainer ():
		FlipLoot.panel = None
		GemRB.LeaveContainer ()

	def Unmute ():
		# A chapter's text turns this down while it's there.
		if not GemRB.GetVar ("Volume Ambients") and TextScreen.AmbientVolume:
			TextScreen.ToggleAmbients (1)

	for step in (
		lambda: GemRB.GetView ("GAMEWIN").SetDisabled (False),
		LetGo,
		lambda: GUICommonWindows.SetSelectionChangeHandler (None),
		GemRB.LeaveStore,
		LeaveContainer,
		Unmute,
		lambda: GemRB.GamePause (paused, 3),
	):
		try:
			step ()
		except Exception:
			traceback.print_exc ()
