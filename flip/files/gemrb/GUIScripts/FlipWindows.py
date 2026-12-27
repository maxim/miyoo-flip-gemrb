# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""Window-specific shortcuts. Use the same actions as the mouse UI."""
import Flip
import GemRB
import GameCheck
from FlipCarry import InventoryAction, InventoryHint, ReturnItem, Split
from FlipCarry import Owner, Remember  # for the engine
from FlipStore import (
	BuyService, ChangePage, Dead, FirstCure, FirstItem, FollowHighlight, Leave, OneMore, ServiceHint, ServiceKind,
	ShopHint, Trade)
from GUIClasses import GButton, GTextArea
from GUIDefines import IE_GUI_BUTTON_ENABLED, IE_GUI_VIEW_DISABLED, IE_SPELL_TYPE_PRIEST, IE_SPELL_TYPE_WIZARD
from ie_stats import IE_MC_FLAGS, MC_EXPORTABLE
from ie_slots import SLOT_INVENTORY


def Page(win):
	return win.SCRIPT_GROUP.upper(), win.ID


def PointRows(win):
	"""What A or right adds to and Y or left takes from, as (plus, minus, label, name button)."""
	def Rows(count, plus, label, name):
		return [(plus + 2 * i, plus + 2 * i + 1, 0x10000000 + label + i, name + i if name else -1) for i in range(count)]

	# Most of these can't be clicked in BG1.
	bg1 = GameCheck.IsBG1()
	return {
		("GUICG", 4): Rows(6, 16, 9, 30),  # abilities
		("GUICG", 6): Rows(4, 11, 6, 21),  # skills
		("GUICG", 9): Rows(8, 11, 1, 69),  # proficiencies
		("GUIREC", 3): Rows(8 if bg1 else 7, 1, 24, None if bg1 else 112) + Rows(4, 17, 32, None if bg1 else 120),  # level up
		("GUIREC", 7): Rows(4, 14, 0, 5),  # skills for a second class
		("GUIINV", 4): [(3, 4, 6, -1)],  # how many
		("GUISTORE", 16): [(3, 4, 6, -1)],
		("GUIREC", 15): Rows(8, 50, 41, None if bg1 else 66),  # its proficiencies
		("GUICG", 11): [(3, 2, -1, 1)],  # portraits
		("GUIREC", 18): [(2, 1, -1, 0)],
	}.get(Page(win), [])


def PointsLeft(win, plus):
	"""How many points this row can still get, and how many the whole window has."""
	pack, number = Page(win)
	if (pack, number) == ("GUICG", 4):
		left = GemRB.GetVar("Ability -1")
		return left, left
	skills, proficiencies = GemRB.GetVar("SkillPointsLeft"), GemRB.GetVar("ProfsPointsLeft")
	if number == 3:  # level up has both
		return skills if plus >= 17 else proficiencies, skills + proficiencies
	left = skills if number in (6, 7) else proficiencies
	return left, left


def PointsHint(win, row):
	plus, minus, label, name = row
	named = win.GetControl(label) or win.GetControl(name)
	left, anyLeft = PointsLeft(win, plus)
	hints = [("A", "Add")] if left else []
	hints.append(("Y", "Take back"))
	if not anyLeft:
		hints.append(("START", "Done"))
	return f"{named.QueryText()}, {left} left", hints


def AmountHint(win):
	import InventoryCommon as inv
	import GUISTORE as store
	most = inv.StackAmount if Page(win)[0] == "GUIINV" else store.MaxAmount
	return f"{win.GetControl(6).QueryInteger()} of {most}", [("A", "Done"), ("B", "Cancel")]


def PutOut(win):
	"""A new page lights up its last choice, though nobody made it yet."""
	for cid in range(1, 20):
		btn = win.GetControl(cid)
		if isinstance(btn, GButton) and btn.VarName and not btn.Flags & IE_GUI_VIEW_DISABLED and btn.Value == GemRB.GetVar(btn.VarName):
			btn.SetState(IE_GUI_BUTTON_ENABLED)
	if win.ID == 2:  # and takes it for a class
		win.GetControl(13).SetText(17242)
		win.GetControl(0).SetDisabled(True)


# Options that have no use on the Flip: the screen's size and colors, ways of
# drawing that GemRB doesn't have, and keys for a keyboard.
USELESS = {("GUIOPT", 6): (9, 38, 5, 6, 7, 37, 40, 44, 41, 46, 42, 48), ("GUIOPT", 8): (51,)}


def Opened(win, remembered, place=""):
	pack, number = Page(win)
	for cid in USELESS.get((pack, number), ()):
		if win.GetControl(cid):
			win.GetControl(cid).SetVisible(False)
	if pack == "GUISTORE" and win == GemRB.GetView("WIN_TOP") and not HasSamePage(win, GemRB.GameGetSelectedPCSingle()):
		able = [pc for pc in range(1, GemRB.GetPartySize() + 1) if HasSamePage(win, pc)]
		if able:
			GemRB.GameSelectPCSingle(able[0])
	Flip.PointRows(PointRows(win))
	if pack == "GUICG" and number in (1, 2, 3, 8, 10, 15):
		PutOut(win)
	if pack == "GUISAVE":
		import GUISAVE as save
		if number == 0:
			return save.ctrl_offset[0] + len(save.Games) - GemRB.GetVar("TopIndex")
		if number == 1:
			field = win.GetControl(save.ctrl_offset[7])
			if not field.QueryText():
				day = GemRB.GetGameTime() // 7200 + 1
				name = place or GemRB.GetCurrentArea()
				for char in '/\\:*?"<>|\n\r':
					name = name.replace(char, " ")
				field.SetText(f"{name.strip()} - Day {day}")
				save.EditChange(field)
			return save.ctrl_offset[10]

	# The overview is rebuilt after each step. Follow the new step, not
	# the old position of the import/back buttons.
	if pack == "GUICG" and number == 0:
		for i in range(9):
			if not win.GetControl(i).Flags & IE_GUI_VIEW_DISABLED:
				return i

	if (pack, number) == ("GUIREC", 5):
		return NextDualStep(win)

	if win == GemRB.GetView("WIN_REFORM", 0):
		for btn in Companions(win):
			if CanLeave(btn.Value):
				return btn.ControlID
	if pack == "GUICHAP":
		return 0
	if pack == "GUIOPT" and number == 2:
		return 6  # Save
	if pack == "GUIINV" and number == 2 and remembered < 0:
		pc = GemRB.GameGetSelectedPCSingle()
		bag = GemRB.GetSlots(pc, SLOT_INVENTORY, 1)
		if bag:
			return GemRB.GetSlotType(bag[0], pc)["ID"]
	if pack == "GUIREC" and number == 2 and not win.GetControl(37).Flags & IE_GUI_VIEW_DISABLED:
		return 37  # Level up
	if (pack, number) in WRITING or (pack, number) == ("GUIMAP", 5):
		return -1  # the text, whichever button closed the last note
	if HasAbilities(win):
		return FirstAbility()
	if (pack, number) in (("GUIREC", 8), ("GUICG", 7)):
		return FirstNewSpell()
	if win == GemRB.GetView("WINHEAL") and (remembered < 0 or win.GetControl(remembered).Flags & IE_GUI_VIEW_DISABLED):
		return FirstCure(win)
	if win == GemRB.GetView("WINSHOP") and remembered < 0:
		return FirstItem(win)
	if remembered >= 0:
		return remembered
	return {
		("START", 0): 0, ("START", 7): 2, ("START", 3): 2,
		("GUICG", 1): 2, ("GUICG", 4): 2,
		("GUIINV", 4): 3, ("GUISTORE", 16): 3,
		("GUIMG", 3): 5, ("GUIPR", 3): 5,
		("GUILOAD", 0): 26, ("GUIMG", 2): 27, ("GUIMG", 8): 27, ("GUIPR", 2): 27,
	}.get((pack, number), -1)


def Back(win, unused):
	pack, number = Page(win)
	if (pack, number) == ("GUIREC", 8) or IsDeathWindow(win):
		# There's no way back from these, and closing one would skip the choice:
		# new spells, high-level abilities, or what to do now that you're dead.
		return True
	if (pack, number) == ("START", 7):
		return True  # Its Escape quits without asking. The Exit button is still there.
	if pack == "GUICG" and GameCheck.IsBG1() and number in (1, 2, 3, 5, 6, 8, 10, 12, 15, 19):
		# Several BG1 pages lack an Escape binding. Merely closing them
		# leaves character generation without a script to run.
		import CharGenCommon
		CharGenCommon.back(win)
		return True
	if pack == "GUICHAP":
		import TextScreen
		TextScreen.EndTextScreen()
		return True
	if win == GemRB.GetView("WIN_STORE") or (pack == "GUISTORE" and win == GemRB.GetView("WIN_TOP")):
		Leave(win)
		return True
	if win == GemRB.GetView("WIN_INV") and GemRB.IsDraggingItem():
		ReturnItem()
		return True
	return False


def IsDeathWindow(win):
	import GUICommon
	return Page(win) == (GUICommon.GetWindowPack().upper(), 17)


# A note in the journal, and the biographies. Button 1 is always Done.
WRITING = ("GUIJRNL", 9), ("GUICG", 23), ("GUIREC", 23)


def Done(win, unused):
	if Page(win) == ("START", 7):
		return Back(win, unused)
	if IsDeathWindow(win):
		import GUIWORLD
		GUIWORLD.LoadPress()
		return True
	if Page(win) in WRITING:
		# It has no key of its own, because Return starts a new line.
		win.GetControl(1).MakeDefault()
		return False
	if Page(win)[0] in ("GUISTORE", "GUICHAP") or win == GemRB.GetView("WIN_INV"):
		return Back(win, unused)
	if Page(win) == ("GUIREC", 5):
		import DualClass as dual
		{3: dual.DCMainClassPress, 4: dual.DCMainSkillsPress, 2: dual.DCMainDonePress}[NextDualStep(win)]()
		return True
	return False


def NextDualStep(win):
	"""Taking a second class: choose it, then its skills, then Done."""
	return next(cid for cid in (3, 4, 2) if not win.GetControl(cid).Flags & IE_GUI_VIEW_DISABLED)


# Saving and loading straight from the game. These windows were made to open
# over the options, which pause the game and hold it still underneath.

def OpenSave():
	import GUIOPT
	if GemRB.CanSave():  # or it shows why not
		Pause("GUISAVE")
		GUIOPT.OpenSaveMsgWindow()


def OpenLoad():
	import GUIOPT
	Pause("GUILOAD")
	GUIOPT.LoadGamePress()


def Pause(pack):
	"""Hold the game until the window that's about to open closes again."""
	paused = GemRB.GamePause(3, 1)
	GemRB.GamePause(1, 3)

	def GoOn():
		if GemRB.GetView("GC"):  # not when another game is loading
			GemRB.GetView("GAMEWIN").SetDisabled(False)
			GemRB.GamePause(paused, 3)

	# The engine opens the load window on the next frame.
	GemRB.SetTimer(lambda: GemRB.GetView(pack, 0).OnClose(GoOn), 0, 0)


BOOKS = {"GUIMG": IE_SPELL_TYPE_WIZARD, "GUIPR": IE_SPELL_TYPE_PRIEST}


def HasPage(pack, pc):
	return pack not in BOOKS or GemRB.GetKnownSpellsCount(pc, BOOKS[pack]) > 0


def HasSamePage(win, pc):
	pack, number = Page(win)
	if pack == "GUISTORE":
		import GUISTORE as store
		return number == store.windowIDs["heal"] or not Dead(pc)
	return HasPage(pack, pc)


def ChangeWindow(win, step):
	if win != GemRB.GetView("WIN_TOP") or GemRB.IsDraggingItem():
		return False
	pack = Page(win)[0]
	if pack == "GUISTORE":
		ChangePage(win, step)
		return True

	import GUIINV, GUIREC, GUIMG, GUIPR, GUIJRNL, GUIMA
	pages = {
		"GUIINV": GUIINV.OpenInventoryWindow,
		"GUIREC": GUIREC.OpenRecordsWindow,
		"GUIMG": lambda: GUIMG.ToggleSpellWindow(None),
		"GUIPR": GUIPR.OpenPriestWindow,
		"GUIJRNL": GUIJRNL.OpenJournalWindow,
		"GUIMAP": GUIMA.OpenMapWindow,
	}
	if pack == "GUIWMAP":
		pack = "GUIMAP"
	if pack not in pages:
		return False

	# Leave out the spellbooks of someone who doesn't cast.
	pc = GemRB.GameGetSelectedPCSingle()
	names = [name for name in pages if name == pack or HasPage(name, pc)]
	pages[names[(names.index(pack) + step) % len(names)]]()
	return True


def ChangeLevel(win, step):
	if win != GemRB.GetView("WIN_TOP"):
		return False
	pack = Page(win)[0]
	if pack == "GUIMG":
		import GUIMG
		(GUIMG.MageNextLevelPress if step > 0 else GUIMG.MagePrevLevelPress)()
	elif pack == "GUIPR":
		import GUIPR
		(GUIPR.PriestNextLevelPress if step > 0 else GUIPR.PriestPrevLevelPress)()
	else:
		return False
	return True


def Amount(win, cid):
	btn = win.GetControl(cid)
	if win == GemRB.GetView("WIN_INV") and not GemRB.IsDraggingItem():
		return Split(win, cid)
	return win == GemRB.GetView("WINSHOP") and OneMore(win, btn)


def Hint(win, cid, text=""):
	"""Tells the engine what the highlight is on, and what the buttons do to it."""
	pack, number = Page(win)
	btn = win.GetControl(cid)
	hints = []
	points = [row for row in PointRows(win) if row[0] == cid]
	if points and pack in ("GUIINV", "GUISTORE"):
		text, hints = AmountHint(win)
	elif points and (pack, number) in (("GUICG", 11), ("GUIREC", 18)):
		hints = [("A", "Done")]
	elif points:
		text, hints = PointsHint(win, points[0])
	elif pack in ("GUISAVE", "GUILOAD") and number == 0 and 26 <= cid < 30:
		text, hints = SavedGameHint(win, cid)
	elif HasAbilities(win):
		text, hints = AbilityHint(cid)
	elif (pack, number) in (("GUIREC", 8), ("GUICG", 7)):
		text, hints = NewSpellHint(cid)
	elif (pack, number) in VOICES and isinstance(btn, GTextArea):
		hints = [("A", "Listen"), ("START", "Done")]
	elif win == GemRB.GetView("WIN_REFORM", 0):
		text, hints = CompanionHint(btn)
	elif win == GemRB.GetView("WIN_INV"):
		text, hints = InventoryHint(btn, cid)
	elif win == GemRB.GetView("WINSHOP"):
		hints = ShopHint(btn)
		if hints and " - " in text:
			name, price = text.rsplit(" - ", 1)
			text = f"{price}, {name}"  # a long name mustn't push the price out
	elif pack == "GUISTORE" and win == GemRB.GetView("WIN_TOP"):
		FollowHighlight(win, btn)
		hints = ServiceHint(win, btn)
		if any(button == "Y" for button, _ in hints):
			text = text.rsplit(" - ", 1)[0]  # the price is on the button
		elif btn.Flags & IE_GUI_VIEW_DISABLED and ServiceKind(win, btn) == "heal":
			text += ", for the living" if Dead(GemRB.GameGetSelectedPCSingle()) else ", for the dead"
		elif hints and btn.Flags & IE_GUI_VIEW_DISABLED and ServiceKind(win, btn) == "steal":
			text += ", can't be stolen"
		if ServiceKind(win, btn) == "rumour":
			text = btn.QueryText().split(" - ")[0]
		if ServiceKind(win, btn) == "rent":
			text = win.GetControl(btn.Value + 4).QueryText()  # the name under the picture
	elif pack in BOOKS and (number == 2 or (pack, number) == ("GUIMG", 8)):
		text, hints = SpellHint(pack, btn, cid)
	elif (pack, number) == ("GUIMG", 6) and 11 <= cid < 25:
		text, hints = StoredSpellHint(cid)
	elif pack == "GUIMAP" and number == 2 and cid == 2:
		label = win.GetControl(0x10000003)
		text = label.QueryText() if label else ""
		hints = [("A", "Walk there"), ("Y", "World map"), ("X", "Note")]
	elif pack == "GUIWMAP":
		text, hints = TravelHint(text)
	elif pack == "GUIJRNL" and number == 2 and CanChangeNotes(win):
		hints = [("Y", "Change a note")]
	elif (pack, number) in WRITING:
		hints = [("A", "Write")] if isinstance(btn, GTextArea) else []
		hints += [("START", "Done"), ("B", "Cancel")]
	Flip.WindowHint(text, hints)


def CanChangeNotes(win):
	if GameCheck.IsBG1():  # its journal is only for reading
		return False
	import FlipNotes
	return FlipNotes.CanChange(win)


def SavedGameHint(win, cid):
	"""Each row has a button to save or load, and four IDs later one to delete it."""
	saving = Page(win)[0] == "GUISAVE"
	there = not win.GetControl(cid + 4).Flags & IE_GUI_VIEW_DISABLED
	if not there:
		return "", [("A", "Save here")]
	name = win.GetControl(0x10000008 + cid - 26).QueryText()
	return name, [("A", "Replace" if saving else "Load"), ("Y", "Delete")]


def SpellHint(pack, btn, cid):
	import GUIMG, GUIPR, Spellbook
	pc = GemRB.GameGetSelectedPCSingle()
	kind = BOOKS[pack]
	level = GUIMG.MageSpellLevel if pack == "GUIMG" else GUIPR.PriestSpellLevel
	memorized = GemRB.GetMemorizedSpellsCount(pc, kind, level, False)
	most = GemRB.GetMemorizableSpellsCount(pc, kind, level, 1)
	if 3 <= cid < 27:
		if btn.Value >= memorized:
			return ("Room for %d more" % (most - memorized) if btn.Value < most else ""), []
		spell = GemRB.GetMemorizedSpell(pc, kind, level, btn.Value)
		hints = [("A", "Forget"), ("X", "Explain")]
	elif 27 <= cid < 51:
		if btn.Value >= GemRB.GetKnownSpellsCount(pc, kind, level):
			return "", []
		spell = GemRB.GetKnownSpell(pc, kind, level, btn.Value)
		hints = [("A", "Memorize")] if memorized < most and not Spellbook.HasSorcererBook(pc) else []
		hints.append(("X", "Explain"))
	elif pack == "GUIMG" and 56 <= cid <= 64:
		return "Level %d" % (cid - 55), []
	elif pack == "GUIPR" and 55 <= cid <= 61:
		return "Level %d" % (cid - 54), []
	elif cid in ((65, 66) if pack == "GUIMG" else (62, 63)):
		return ("Previous page" if cid in (65, 62) else "Next page"), []
	else:
		return "", []
	return GemRB.GetString(GemRB.GetSpell(spell["SpellResRef"])["SpellName"]), hints


def StoredSpellHint(cid):
	"""For a contingency or sequencer: the spells to choose from, and below them the chosen ones."""
	import GUIMG
	if cid < 22:
		spells, action = sorted(GUIMG.SpellList), "Choose"
	else:
		spells, action = [GUIMG.Spell1, GUIMG.Spell2, GUIMG.Spell3], "Take out"
	spell = spells[(cid - 11) % 11] if (cid - 11) % 11 < len(spells) else ""
	return (GemRB.GetString(GemRB.GetSpell(spell)["SpellName"]), [("A", action)]) if spell else ("", [])


def NewSpellHint(cid):
	"""Choosing spells to learn, or a new mage's first ones to memorize."""
	import LUSpellSelection as choice
	index = cid - choice.SpellStart + choice.RowIndex()
	spells = choice.Spells[choice.SpellLevel]
	left = choice.SpellsSelectPointsLeft[choice.SpellLevel]
	done = [] if left else [("START", "Done")]
	if not choice.SpellStart <= cid < choice.SpellStart + choice.ButtonCount + choice.ExtraSpellButtons() or index >= len(spells):
		return "", done

	spell = GemRB.GetSpell(spells[index][0])
	choice.SpellsTextArea.SetText(spell["SpellDesc"])
	name = GemRB.GetString(spell["SpellName"])
	if not spells[index][1]:
		return name + " (can't learn)", done

	chosen = (choice.MemoBook if choice.Memorization else choice.SpellBook)[index]
	hints = []
	if chosen:
		hints.append(("A", "Leave out"))
	elif left:
		hints.append(("A", "Memorize" if choice.Memorization else "Learn"))
	return f"{name}, {left} left", hints + done


# High-level abilities. They borrow the window for a sorcerer's new spells.

def HasAbilities(win):
	title = win.GetControl(0x10000017) if Page(win) == ("GUIREC", 8) else None
	return bool(title) and title.QueryText() == GemRB.GetString(63818)


def FirstAbility():
	import LUHLASelection as choice
	for i, ability in enumerate(choice.HLAAbilities[:25]):
		if ability[1]:
			return i
	return 0


def AbilityHint(cid):
	import LUHLASelection as choice
	left = choice.HLACount
	done = [] if left else [("START", "Done")]
	index = cid + 5 * GemRB.GetVar("HLATopIndex")
	if cid >= 25 or index >= len(choice.HLAAbilities):
		return "", done

	reference, learnable = choice.HLAAbilities[index][:2]
	spell = GemRB.GetSpell(reference[3:])
	choice.HLATextArea.SetText(spell["SpellDesc"])
	name = GemRB.GetString(spell["SpellName"])
	if not learnable:
		return name + " (can't learn)", done

	hints = []
	if choice.HLANewAbilities[index]:
		hints.append(("A", "Leave out"))
	elif left:
		hints.append(("A", "Learn"))
	return f"{name}, {left} left", hints + done


VOICES = ("GUICG", 19), ("GUIREC", 20)


def Listen(win, unused):
	"""Choosing a voice plays it. The same again plays its next line."""
	if Page(win) not in VOICES:
		return
	if Page(win)[0] == "GUICG":
		import GUICG19
		GUICG19.PlayPress()
	else:
		import GUIRECCommon
		GUIRECCommon.PlaySoundPressed()


def FirstNewSpell():
	import LUSpellSelection as choice
	spells = choice.Spells[choice.SpellLevel][choice.RowIndex():]
	for i, spell in enumerate(spells[:choice.ButtonCount]):
		if spell[1]:
			return choice.SpellStart + i
	return choice.SpellStart


# Letting companions go. The party's own characters have to stay.

def CanLeave(pc):
	return 0 < pc <= GemRB.GetPartySize() and not GemRB.GetPlayerStat(pc, IE_MC_FLAGS) & MC_EXPORTABLE


def Companions(win):
	import PortraitWindow
	return PortraitWindow.GetPortraitButtons(win, 1, "horizontal")


def CompanionHint(btn):
	if btn.ControlID not in [other.ControlID for other in Companions(btn.Window)]:
		return "", []
	name = GemRB.GetPlayerName(btn.Value)
	if CanLeave(btn.Value):
		return name, [("Y", "Remove"), ("START", "Done")]
	return name + " has to stay", [("START", "Done")]


def TravelHint(name):
	import GUIMA
	# Looking at the map from the middle of an area doesn't let you leave it.
	place = GUIMA.WorldMapControl.GetDestinationArea()
	if not place or not name:
		return name, []
	hours = place["Distance"]
	if hours > 0:
		name += ", 1 hour away" if hours == 1 else f", {hours} hours away"
	return name, [("A", "Go there")] if hours >= 0 else []


def Quick(win, cid):
	pack, number = Page(win)
	btn = win.GetControl(cid)
	if pack in ("GUISAVE", "GUILOAD") and number == 0:
		import GUISAVE, GUILOAD
		delete = win.GetControl(cid + 4) if 26 <= cid < 30 else None
		if delete and not delete.Flags & IE_GUI_VIEW_DISABLED:
			(GUISAVE if pack == "GUISAVE" else GUILOAD).DeleteGamePress(delete)
	elif win == GemRB.GetView("WIN_REFORM", 0):
		import PartyReform
		if CompanionHint(btn)[0] and CanLeave(btn.Value):
			PartyReform.UpdateReformWindow(win, btn.Value)
			PartyReform.RemovePlayer(btn.Value)
	elif win == GemRB.GetView("WIN_INV"):
		InventoryAction(btn)
	elif win == GemRB.GetView("WINSHOP"):
		return btn.VarName.lower() in ("leftindex", "rightindex") and Trade(btn)
	elif pack == "GUISTORE" and win == GemRB.GetView("WIN_TOP"):
		return BuyService(win, btn)
	elif pack in ("GUIMG", "GUIPR") and number == 2 and 3 <= cid < 27:
		if pack == "GUIMG":
			import GUIMG
			GUIMG.OnMageUnmemorizeSpell(btn)
		else:
			import GUIPR
			GUIPR.OnPriestUnmemorizeSpell(btn)
	elif pack == "GUIMAP" and number == 2:
		import GUIMA
		GUIMA.OpenTravelWindow(None)
	elif pack == "GUIJRNL" and number == 2 and CanChangeNotes(win):
		from FlipNotes import Notes
		Notes().Show()
	else:
		return False
	return True
