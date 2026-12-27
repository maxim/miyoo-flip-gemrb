# SPDX-FileCopyrightText: 2026 Max Chernyak
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""Shortcuts in Torment's windows. Baldur's Gate has its own file by this name.

The engine calls Opened, Hint, Quick, Back, Done and so on for whatever window
is in front. Windows are known by their file and number, like ("GUIINV", 3).
"""
import Flip
import FlipCarry
import GemRB
from FlipCarry import InventoryAction, ItemHint, ReturnItem, Split
from FlipCarry import Owner, Remember  # for the engine
from FlipStore import (
	BuyService, ChangePage, FirstCure, FirstItem, FollowHighlight, Leave, OneMore, ServiceHint, ServiceKind, ShopHint, Trade)
from GUIClasses import GButton, GTextArea
from GUIDefines import (
	GTV_INT, IE_GUI_BUTTON_CHECKBOX, IE_GUI_VIEW_DISABLED, IE_SPELL_TYPE_PRIEST, IE_SPELL_TYPE_WIZARD)
from ie_slots import SLOT_INVENTORY
from ie_stats import IE_SPECIFIC

BOOKS = {"GUIMG": IE_SPELL_TYPE_WIZARD, "GUIPR": IE_SPELL_TYPE_PRIEST}

# Where the bar goes in windows whose top is taken: x, y, width, height.
ROOMS = {
	("GUICG", 0): (6, 3, 300, 34),
	("GUIREC", 4): (8, 3, 430, 34),
	("GUIJRNL", 2): (20, 3, 278, 34),
	("GUIWORLD", 24): (70, 370, 500, 34),
}

# These ask a question. Start gives the highlighted answer, and no other.
QUESTIONS = {
	("START", 3): 2, ("GUICG", 1): 2,  # and the harmless answer, where they begin
	("GUILOAD", 1): 2, ("GUISAVE", 3): 2, ("GUIMG", 6): 1, ("GUIPR", 6): 1,
	("GUIOPT", 2): 0, ("GUIOPT", 3): 1, ("GUIOPT", 4): 2,
	("GUISTORE", 11): 0, ("GUISTORE", 12): 0,
	("GUIINV", 8): 0, ("GUIINV", 9): 0, ("GUIWORLD", 26): 2,
	("GUIWORLD", 17): 1, ("GUIWORLD", 25): 1,
}


def Page(win):
	return win.SCRIPT_GROUP.upper(), win.ID


def Off(win, cid):
	btn = win.GetControl(cid)
	return not btn or bool(btn.Flags & IE_GUI_VIEW_DISABLED)


# Points for abilities and a thief's skills.

def PointRows(win):
	"""What A or right adds to and Y or left takes from, as (plus, minus, label, name button)."""
	return {
		("GUICG", 0): [(11 + 2 * i, 12 + 2 * i, 0x10000018 + i, 2 + i) for i in range(6)],
		("GUIREC", 4): [(17 + 2 * i, 16 + 2 * i, 0x10000008 + 2 * i, -1) for i in range(4)],
		("GUIINV", 4): [(3, 4, 6, -1)],  # how many
	}.get(Page(win), [])


def PointsHint(win):
	import NewLife
	birth = win.ID == 0 and not NewLife.LevelUp
	left = NewLife.TotPoints if win.ID == 0 else GemRB.GetVar("SkillPointsLeft")
	return f"{left} left", [("A", "Add") if left else ("START", "Begin" if birth else "Done"), ("Y", "Take back")]


def SkillName(row):
	import LUSkillsSelection as skills
	table = skills.SkillsTable
	return GemRB.GetString(table.GetValue(table.GetRowName(skills.SkillsIndices[row]), "CAP_REF", GTV_INT))


def ShortenLevelUp(win):
	"""Shorten skill names to fit the larger type. The bar shows the full name."""
	names = {
		0: "Done", 0x10000005: "" if Off(win, 17) else "Left:", 0x10000018: "Death:", 0x1000001a: "Wands:", 0x1000001c: "Polymorph:",
		0x1000001e: "Breath:", 0x10000020: "Spells:", 0x10000022: "Armor:", 0x10000024: "Health:", 0x10000026: "Highest:",
	}
	for row in range(4):
		label = 0x10000007 + 2 * row
		words = win.GetControl(label).QueryText().split()
		if words:
			names[label] = words[-1]  # Traps, Pockets, Doors
	for label, name in names.items():
		win.GetControl(label).SetText(name)


def ChangedAbilities():
	import NewLife
	return any(GemRB.GetPlayerStat(1, stat, 1) != 9 for stat in NewLife.StatIDs)


# What to skip or hide, and where to start.

# Options without a use on the Flip: ways of drawing that GemRB doesn't have,
# effects of old sound cards, speeds of a keyboard, and keys for it.
USELESS = {
	("GUIOPT", 0): (7,),
	("GUIOPT", 1): (4, 5, 6, 13, 14, 15),
	("GUIOPT", 5): (6, 15, 16, 17, 18, 19),
	("GUIOPT", 6): (1, 13, 3, 15, 5, 17),
}


def Skipped(win):
	"""Controls that need no stop, because a button does the same or their neighbour explains them."""
	pack, number = page = Page(win)
	if page == ("GUICG", 0):
		return (0, 1, 8, 9, 10, 35)  # Start and B do Accept and Cancel
	if page == ("GUIREC", 4):
		return () if Off(win, 17) else (0,)  # the button is for those without skills
	if page == ("GUIINV", 3):
		return (46,)
	if page == ("GUIINV", 5):
		return (13, 14)  # the items before and after it are in the window below
	if page == ("GUIMA", 3):
		return (0, 1, 4, 5)
	if page == ("GUIWORLD", 24):
		return (0, 15)  # the Nameless One stays, and Y removes the others
	if pack in BOOKS and number == 3:
		return (0, 1)  # left and right go to the next level by themselves
	if pack == "GUIJRNL":
		return {0: (3,), 1: (0, 5), 2: (4, 7, 8), 3: (0, 1)}[number]
	if pack == "GUIOPT" and number in (1, 5, 6, 8, 9):
		return OptionNames(win)
	return ()


def OptionNames(win):
	"""The name beside each option explains it, but the option itself does too."""
	other = {1: (7, 8), 5: (7, 8), 6: (10, 11, 8, 9), 8: (7, 8), 9: (16, 17)}[win.ID]  # Done, Cancel and more options
	return [btn.ControlID for btn in Buttons(win) if btn.QueryText() and btn.ControlID not in other]


def Buttons(win, most=60):
	return [btn for btn in map(win.GetControl, range(most)) if isinstance(btn, GButton)]


def Opened(win, remembered, place=""):
	pack, number = page = Page(win)
	for cid in USELESS.get(page, ()):
		if win.GetControl(cid):
			win.GetControl(cid).SetVisible(False)
	if page == ("GUIMA", 3):
		Lower(win.GetControl(0x10000005), 12)  # the name of the area, out from under the bar
	Flip.PointRows(PointRows(win))
	Flip.PassBy(list(Skipped(win)))

	if page == ("GUIWORLD", 26):
		for cid, answer in (1, 23787), (2, 23789):
			win.GetControl(cid).SetText(answer)  # Yes and No, because Remove doesn't fit
	if page in QUESTIONS:
		return QUESTIONS[page]
	if page == ("START", 0):
		return 2 if GemRB.GetSaveGames() else 0
	if page == ("GUIOPT", 0):
		import GUIOPT as options
		if options.JustOpened:
			options.JustOpened = False
			return 3  # Save
	if page == ("GUISAVE", 0):
		import GUISAVE as save
		return 14 + len(save.Games) - GemRB.GetVar("TopIndex")
	if page == ("GUILOAD", 0):
		import GUILOAD as load
		return 14 + max(0, min(3, len(load.Games) - 1))  # the newest one is last
	if page == ("GUISAVE", 1):
		return NameSave(win, place)
	if page == ("GUIINV", 3) and remembered < 0:
		return FirstInPack()
	if page == ("GUIINV", 5):  # use or talk, identify, or done
		return next(cid for cid in (9, 8, 4) if win.GetControl(cid).QueryText())
	if page == ("GUIREC", 3) and not Off(win, 9):
		return 9  # Level up
	if win == GemRB.GetView("WINHEAL") and (remembered < 0 or Off(win, remembered)):
		return FirstCure(win)
	if win == GemRB.GetView("WINSHOP") and remembered < 0:
		return FirstItem(win)
	if remembered >= 0:
		return remembered
	return {
		("GUICG", 0): 11, ("GUIINV", 4): 3, ("GUIREC", 3): 7, ("GUIJRNL", 0): 0, ("GUIWORLD", 24): 1, ("GUIMG", 3): 14, ("GUIPR", 3): 14,
	}.get(page, -1)


def Lower(label, y):
	"""Moves it down, once."""
	if label and label.GetFrame()["y"] < y:
		label.SetPos(label.GetFrame()["x"], y)


def NameSave(win, place):
	import GUISAVE as save
	field = win.GetControl(1)
	if not field.QueryText():
		names = GemRB.LoadTable("MAPNAME")
		if names.GetRowIndex(GemRB.GetCurrentArea()) is not None:  # the world map only knows the district
			place = GemRB.GetString(names.GetValue(GemRB.GetCurrentArea(), "STRING", GTV_INT))
		for char in '/\\:*?"<>|\n\r':
			place = place.replace(char, " ")
		field.SetText(f"{place.strip()} - Day {GemRB.GetGameTime() // 7200 + 1}")
		save.CheckSaveName()
	return 4


# The buttons.

def Back(win, unused):
	pack, number = page = Page(win)
	if page == ("START", 0):
		return True  # it would leave the game
	if page == ("GUICG", 0):
		import NewLife
		if not NewLife.LevelUp:
			(NewLife.CancelPress if ChangedAbilities() else NewLife.NewLifeWindow.Close)()
		return True
	if page == ("GUIREC", 4):
		return True  # a new level can't be put off once it's open
	if page == ("GUIWORLD", 17):
		return True  # not even the Nameless One gets up from this death
	if page == ("GUIWORLD", 25):
		Flip.PressHighlight()  # a message with a single button
		return True
	if win == GemRB.GetView("WIN_STORE") or (pack == "GUISTORE" and win == GemRB.GetView("WIN_TOP")):
		Leave(win)
		return True
	if win == GemRB.GetView("WIN_INV") and GemRB.IsDraggingItem():
		ReturnItem()
		return True
	return CloseWithoutKey(win)


def CloseWithoutKey(win):
	"""Some windows never got a key to close them."""
	page = Page(win)
	cid = {("GUIWMAP", 0): 0, ("GUIMOVIE", 0): 4, ("GUIOPT", 0): 0, ("GUIOPT", 2): 0, ("GUIOPT", 3): 1,
		("GUIMG", 4): 4, ("GUIPR", 4): 4, ("GUIINV", 7): 0}.get(page)
	if cid is None:
		return False
	win.Close()
	return True


def Done(win, cid):
	pack, number = page = Page(win)
	if page in QUESTIONS or page == ("START", 0):
		Flip.PressHighlight()
		return True
	if page == ("GUICG", 0):
		import NewLife
		NewLife.AcceptPress()
		return True
	if page == ("GUIREC", 4):
		if not Off(win, 0):
			import GUIREC
			GUIREC.AcceptLevelUp()
		return True
	if pack == "GUIJRNL":
		if number:
			win.Close()
		import GUICommonWindows
		GUICommonWindows.CloseTopWindow()
		return True
	if pack == "GUISTORE" or win == GemRB.GetView("WIN_INV"):
		return Back(win, cid)
	return CloseWithoutKey(win)


def Listen(win, unused):
	"""A in a list. The rest of it was chosen by moving there."""
	if Page(win) != ("GUIMOVIE", 0):
		return False
	import GUIOPT
	GUIOPT.OnPlayMoviePress()
	return True


def HasPage(pack, pc):
	return pack not in BOOKS or GemRB.GetKnownSpellsCount(pc, BOOKS[pack]) > 0


def HasSamePage(win, pc):
	return HasPage(Page(win)[0], pc)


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
		"GUIMG": GUIMG.OpenSpellWindow,
		"GUIPR": GUIPR.OpenPriestWindow,
		"GUIJRNL": GUIJRNL.OpenJournalWindow,
		"GUIMA": GUIMA.OpenMapWindow,
	}
	if pack not in pages:
		return False

	# Leave out the spellbooks of someone who doesn't cast.
	pc = GemRB.GameGetSelectedPCSingle()
	names = [name for name in pages if name == pack or HasPage(name, pc)]
	pages[names[(names.index(pack) + step) % len(names)]]()
	return True


def ChangeLevel(win, step):
	pack = Page(win)[0]
	if win != GemRB.GetView("WIN_TOP") or pack not in BOOKS:
		return False
	import GUIMG, GUIPR
	if pack == "GUIMG":
		(GUIMG.MageNextLevelPress if step > 0 else GUIMG.MagePrevLevelPress)()
	else:
		(GUIPR.PriestNextLevelPress if step > 0 else GUIPR.PriestPrevLevelPress)()
	return True


def Amount(win, cid):
	if win == GemRB.GetView("WIN_INV") and not GemRB.IsDraggingItem():
		return Split(win, cid)
	return win == GemRB.GetView("WINSHOP") and OneMore(win, win.GetControl(cid))


def Quick(win, cid):
	pack, number = page = Page(win)
	btn = win.GetControl(cid)
	if page in (("GUISAVE", 0), ("GUILOAD", 0)):
		import GUISAVE, GUILOAD
		if 14 <= cid < 18 and not Off(win, cid + 4):
			module = GUISAVE if pack == "GUISAVE" else GUILOAD
			GemRB.SetVar("SaveIdx" if pack == "GUISAVE" else "LoadIdx", cid - 14)
			module.DeleteGamePress()
	elif win == GemRB.GetView("WIN_INV"):
		InventoryAction(btn)
	elif win == GemRB.GetView("WINSHOP"):
		return btn.VarName.lower() in ("leftindex", "rightindex") and Trade(btn)
	elif pack == "GUISTORE" and win == GemRB.GetView("WIN_TOP"):
		return BuyService(win, btn)
	elif pack in BOOKS and number == 3 and 2 <= cid < 14:
		import GUIMG, GUIPR
		(GUIMG.OnMageUnmemorizeSpell if pack == "GUIMG" else GUIPR.OnPriestUnmemorizeSpell)(btn)
	elif page == ("GUIWORLD", 24) and 1 <= cid < 6:
		import PartyReform
		PartyReform.UpdateReformWindow(win, cid + 1)
		PartyReform.RemovePlayer(cid + 1)
	elif pack == "GUIMA":
		import GUIMA
		GUIMA.OpenTravelWindow(None)
	elif page in (("START", 0), ("GUICG", 0), ("GUIREC", 4)):
		return True  # it takes back points, where there are any, and nothing else
	else:
		return False
	return True


# The bar on top.

def Hint(win, cid, text=""):
	"""Tells the engine what the highlight is on, and what the buttons do to it."""
	pack, number = page = Page(win)
	btn = win.GetControl(cid)
	hints = []
	points = [row for row in PointRows(win) if row[0] == cid]
	if points and pack == "GUIINV":
		text, hints = AmountHint(win)
	elif points:
		text, hints = PointsHint(win)
		if page == ("GUIREC", 4):
			text = f"{SkillName((cid - 17) // 2)}, {text}"
	elif page in (("GUISAVE", 0), ("GUILOAD", 0)):
		text, hints = SavedGameHint(win, cid)
	elif win == GemRB.GetView("WIN_INV"):
		text, hints = InventoryHint(btn, cid, text)
	elif page == ("GUIREC", 3):
		text = ""  # the big text explains what's in the highlight
	elif page == ("GUIWORLD", 24) and 1 <= cid < 6:
		text, hints = GemRB.GetPlayerName(cid + 1, 1), [("Y", "Remove"), ("B", "Done")]
	elif page == ("GUIREC", 4):
		hints = [("X", "Read"), ("START", "Accept")]
	elif win == GemRB.GetView("WINSHOP"):
		hints = ShopHint(btn)
	elif pack == "GUISTORE" and win == GemRB.GetView("WIN_TOP"):
		FollowHighlight(win, btn)
		hints = ServiceHint(win, btn)
		if ServiceKind(win, btn) == "rent":
			text = win.GetControl(btn.Value + 4).QueryText()  # the name under the picture
	elif pack in BOOKS and number == 3:
		text, hints = SpellHint(pack, btn, cid)
	elif page == ("GUIMA", 3) and cid == 3:
		text, hints = MapHint(win)
	elif pack == "GUIWMAP":
		text, hints = TravelHint(text)
	elif pack == "GUIOPT" and isinstance(btn, GButton) and btn.Flags & IE_GUI_BUTTON_CHECKBOX:
		on = (GemRB.GetVar(btn.VarName) or 0) & btn.Value
		text, hints = "On" if on else "Off", [("A", "Turn off" if on else "Turn on")]
	elif page == ("GUIMOVIE", 0) and isinstance(btn, GTextArea):
		text, hints = "", [("A", "Play"), ("B", "Back")]
	elif pack == "GUIJRNL":
		text, hints = JournalHint(win, btn)
	wide = (8, 3, 624, 34) if pack == "GUISTORE" else (0, 0, 0, 0)
	Flip.WindowHint(text, hints, ROOMS.get(page, wide))


def AmountHint(win):
	import InventoryCommon as inv
	return f"{win.GetControl(6).QueryInteger()} of {inv.StackAmount}", [("A", "Done"), ("B", "Cancel")]


def SavedGameHint(win, cid):
	"""Each row has a button to save or load, and four numbers later one to delete it."""
	if not 14 <= cid < 18:
		return "", []
	saving = Page(win)[0] == "GUISAVE"
	if Off(win, cid + 4):
		return "", [("A", "Save here")] if saving else []
	name = win.GetControl(0x10000004 + cid - 14).QueryText()
	return name, [("A", "Replace" if saving else "Load"), ("Y", "Delete")]


def InventoryHint(btn, cid, slotName):
	pc = GemRB.GameGetSelectedPCSingle()
	if GemRB.IsDraggingItem():
		entry = GemRB.GetSlotItem(0, 0)
		name, hints = ItemHint(btn, entry, carry=True)
		return name, hints if Fits(btn, cid, entry["ItemResRef"], pc) else hints[1:]
	name, hints = FlipCarry.InventoryHint(btn, cid)
	if name:
		return name, hints
	if cid == 10 and GemRB.GetEquippedQuickSlot(pc) == 10:
		fists = GemRB.GetSlotItem(pc, 0)
		if fists:
			return ItemHint(btn, fists, onGround=True)[0], [("X", "Explain")]
	return slotName, []


def Fits(btn, cid, item, pc):
	if cid in FlipCarry.GROUND or cid == 44:
		return True
	kind = GemRB.GetSlotType(btn.Value, pc)["Type"]
	return bool(kind & SLOT_INVENTORY) or GemRB.CanUseItemType(kind, item, pc, False)


def FirstInPack():
	pc = GemRB.GameGetSelectedPCSingle()
	pack = GemRB.GetSlots(pc, SLOT_INVENTORY, 1)
	return GemRB.GetSlotType(pack[0], pc)["ID"] if pack else 24


def SpellHint(pack, btn, cid):
	import GUIMG, GUIPR
	pc = GemRB.GameGetSelectedPCSingle()
	kind = BOOKS[pack]
	level = GUIMG.MageSpellLevel if pack == "GUIMG" else GUIPR.PriestSpellLevel
	memorized = GemRB.GetMemorizedSpellsCount(pc, kind, level, False)
	most = GemRB.GetMemorizableSpellsCount(pc, kind, level)
	room = most - memorized
	if 2 <= cid < 14:
		slot = cid - 2
		if slot >= memorized:
			return f"Room for {room} more" if slot < most else "", []
		spell = GemRB.GetMemorizedSpell(pc, kind, level, slot)
		name = SpellName(spell)
		return name if spell["Flags"] else name + ", after a rest", [("A", "Forget"), ("X", "Explain")]
	if 14 <= cid < 34 and cid - 14 < GemRB.GetKnownSpellsCount(pc, kind, level):
		name = SpellName(GemRB.GetKnownSpell(pc, kind, level, cid - 14))
		return f"{name}, room for {room}" if room else f"{name}, no room", ([("A", "Memorize")] if room else []) + [("X", "Explain")]
	return "", []


def SpellName(spell):
	return GemRB.GetString(GemRB.GetSpell(spell["SpellResRef"])["SpellName"])


def MapHint(win):
	note = win.GetControl(4)
	return note.QueryText() if note else "", [("A", "Walk there"), ("Y", "World map"), ("X", "Note")]


def TravelHint(name):
	import GUIMA
	# Looking at the map from the middle of an area doesn't let you leave it.
	place = GUIMA.WorldMapControl.GetDestinationArea()
	if not place or not name or not GUIMA.Traveling:
		return name, []
	hours = place["Distance"]
	if hours > 0:
		name += ", 1 hour away" if hours == 1 else f", {hours} hours away"
	return name, [("A", "Go there")] if hours >= 0 else []


def JournalHint(win, btn):
	if win.ID == 0:
		return "", []
	if isinstance(btn, GTextArea):
		return "", [("A", "Read"), ("B", "Back")]
	return "", [("B", "Back")]


# Saving and loading straight from the game.

def OpenSave():
	import GUISAVE
	if GemRB.CanSave():  # or it shows why not
		Pause("GUISAVE")
		GemRB.SetVar("QuitAfterSave", 0)
		GUISAVE.OpenSaveWindow()


def OpenLoad():
	Pause("GUILOAD")
	GemRB.SetNextScript("GUILOAD")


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
