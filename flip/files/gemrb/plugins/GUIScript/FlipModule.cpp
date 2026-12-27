// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

// The Flip module lets Python scripts display panels and handle button presses.

#include "FlipModule.h"

#include "Game.h"
#include "Interface.h"
#include "SaveGame.h"
#include "PythonConversions.h"
#include "PythonErrors.h"

#include "Flip/FightLog.h"
#include "Flip/Hud.h"
#include "Flip/Menu.h"
#include "Flip/Panels.h"
#include "Flip/Place.h"
#include "Flip/Rescue.h"
#include "Scriptable/Actor.h"

namespace GemRB {

using namespace Flip;

// Text, or a number from the game's string table.
static String TextFrom(PyObject* value)
{
	if (!value || value == Py_None) return {};
	if (PyLong_Check(value)) return core->GetString(StrRefFromPy(value));
	return PyString_AsStringObj(value);
}

static int NumberFrom(PyObject* value)
{
	return value ? int(PyLong_AsLong(value)) : 0;
}

static bool TruthFrom(PyObject* value)
{
	return value && PyObject_IsTrue(value) == 1;
}

static std::vector<PyObject*> ItemsOf(PyObject* sequence)
{
	std::vector<PyObject*> items; // borrowed, like the sequence itself
	if (!sequence || !PySequence_Check(sequence)) return items;
	DecRef fast(PySequence_Fast, sequence, "expected a list");
	for (Py_ssize_t i = 0; i < PySequence_Fast_GET_SIZE(static_cast<PyObject*>(fast)); ++i) {
		items.push_back(PySequence_Fast_GET_ITEM(static_cast<PyObject*>(fast), i));
	}
	return items;
}

// ("item", resref), ("spell", resref) or ("bam", resref, cycle, frame)
static MenuIcon IconFrom(PyObject* value)
{
	MenuIcon icon;
	std::vector<PyObject*> parts = ItemsOf(value);
	if (parts.size() < 2) return icon;

	String from = TextFrom(parts[0]);
	icon.from = from == u"item" ? MenuIcon::From::Item : from == u"spell" ? MenuIcon::From::Spell :
										MenuIcon::From::Bam;
	icon.name = ResRefFromPy(parts[1]);
	if (parts.size() == 4) {
		icon.cycle = NumberFrom(parts[2]);
		icon.frame = NumberFrom(parts[3]);
	}
	return icon;
}

static Button ButtonFrom(PyObject* value)
{
	static const std::map<String, Button> buttons {
		{ u"A", Button::A }, { u"B", Button::B }, { u"X", Button::X }, { u"Y", Button::Y }, { u"L1", Button::L1 }, { u"R1", Button::R1 }, { u"L2", Button::L2 }, { u"R2", Button::R2 }, { u"START", Button::Start }
	};
	auto found = buttons.find(TextFrom(value));
	return found == buttons.end() ? Button::A : found->second;
}

static std::vector<std::pair<Button, String>> HintsFrom(PyObject* list)
{
	std::vector<std::pair<Button, String>> hints;
	for (PyObject* hint : ItemsOf(list)) {
		std::vector<PyObject*> parts = ItemsOf(hint);
		if (parts.size() == 2) hints.emplace_back(ButtonFrom(parts[0]), TextFrom(parts[1]));
	}
	return hints;
}

static MenuEntry EntryFrom(PyObject* dict)
{
	MenuEntry entry;
	entry.name = TextFrom(PyDict_GetItemString(dict, "name"));
	entry.note = TextFrom(PyDict_GetItemString(dict, "note"));
	entry.count = TextFrom(PyDict_GetItemString(dict, "count"));
	entry.icon = IconFrom(PyDict_GetItemString(dict, "icon"));
	entry.dim = TruthFrom(PyDict_GetItemString(dict, "dim"));
	entry.on = TruthFrom(PyDict_GetItemString(dict, "on"));
	entry.favorite = TruthFrom(PyDict_GetItemString(dict, "favorite"));
	for (PyObject* button : ItemsOf(PyDict_GetItemString(dict, "idle"))) {
		entry.idle.push_back(ButtonFrom(button));
	}
	return entry;
}

PyDoc_STRVAR(ShowMenu__doc, "ShowMenu(dict)\n\
\n\
Opens a menu, or changes the one that's open. All keys are optional, and any\n\
text can be a string or a strref:\n\
  title, empty (when there's nothing to pick), footer, warn (footer in red)\n\
  person: the title is a party member, and L2 and R2 go to others\n\
  tabs: list of names, tab: index of the current one\n\
  grid: icons side by side instead of a list of names\n\
  focus: the entry to start at\n\
  hints: list of (button, text)\n\
  sections: list of (label, entries), where an entry is a dict with\n\
    name, note, count, icon, dim (can't be picked), on (in use), favorite\n\
    idle: the buttons that do nothing for it, so they get no hint\n\
    icon: (\"item\", resref), (\"spell\", resref) or (\"bam\", resref, cycle, frame)\n\
\n\
The menu calls these functions in FlipMenu.py. Entries are counted from 0,\n\
through all sections:\n\
  Pick(entry), Other(entry), Explain(entry): the A, Y and X buttons\n\
  About(entry): returns the text to show below a grid\n\
  Tab(step), Character(step): L1/R1 and L2/R2\n\
  Closed(0)");

static PyObject* ShowMenu(PyObject* /*self*/, PyObject* args)
{
	PyObject* dict = nullptr;
	if (!PyArg_ParseTuple(args, "O!", &PyDict_Type, &dict)) return nullptr;

	MenuContent content;
	content.title = TextFrom(PyDict_GetItemString(dict, "title"));
	content.person = TruthFrom(PyDict_GetItemString(dict, "person"));
	content.empty = TextFrom(PyDict_GetItemString(dict, "empty"));
	content.footer = TextFrom(PyDict_GetItemString(dict, "footer"));
	content.warn = TruthFrom(PyDict_GetItemString(dict, "warn"));
	content.tab = NumberFrom(PyDict_GetItemString(dict, "tab"));
	content.focus = NumberFrom(PyDict_GetItemString(dict, "focus"));
	content.grid = TruthFrom(PyDict_GetItemString(dict, "grid"));
	for (PyObject* tab : ItemsOf(PyDict_GetItemString(dict, "tabs"))) {
		content.tabs.push_back(TextFrom(tab));
	}
	content.hints = HintsFrom(PyDict_GetItemString(dict, "hints"));
	for (PyObject* pair : ItemsOf(PyDict_GetItemString(dict, "sections"))) {
		std::vector<PyObject*> parts = ItemsOf(pair);
		if (parts.size() != 2) return RuntimeError("A section is a label and a list of entries.");

		MenuSection section;
		section.label = TextFrom(parts[0]);
		for (PyObject* entry : ItemsOf(parts[1])) {
			if (!PyDict_Check(entry)) return RuntimeError("An entry is a dict.");
			section.entries.push_back(EntryFrom(entry));
		}
		content.sections.push_back(std::move(section));
	}

	Flip::ShowMenu(std::move(content));
	Py_RETURN_NONE;
}

PyDoc_STRVAR(ShowText__doc, "ShowText(title, text)\n\nA page to read, on top of any menu. Both can be strrefs.");

static PyObject* ShowText(PyObject* /*self*/, PyObject* args)
{
	PyObject* title = nullptr;
	PyObject* text = nullptr;
	if (!PyArg_ParseTuple(args, "OO", &title, &text)) return nullptr;

	Panels::OpenText(TextFrom(title), TextFrom(text));
	Py_RETURN_NONE;
}

PyDoc_STRVAR(Enabled__doc, "Enabled()\n\nWhether the handheld controls and panels are enabled.");

static PyObject* IsEnabled(PyObject* /*self*/, PyObject* /*args*/)
{
	return PyBool_FromLong(Enabled());
}

PyDoc_STRVAR(GatherLoot__doc, "GatherLoot()\n\nMoves everything lying nearby into the pile that's open. Leaves chests alone.");

static PyObject* GatherLoot(PyObject* /*self*/, PyObject* /*args*/)
{
	Panels::GatherLoot();
	Py_RETURN_NONE;
}

PyDoc_STRVAR(Close__doc, "Close()\n\nCloses the panel on top, and lets time go on if it stopped it.");

static PyObject* Close(PyObject* /*self*/, PyObject* /*args*/)
{
	Panels::Close();
	Py_RETURN_NONE;
}

PyDoc_STRVAR(Toast__doc, "Toast(text)\n\nA short message over the world, which fades by itself.");

static PyObject* Toast(PyObject* /*self*/, PyObject* args)
{
	PyObject* text = nullptr;
	if (!PyArg_ParseTuple(args, "O", &text)) return nullptr;

	Hud::Toast(TextFrom(text));
	Py_RETURN_NONE;
}

PyDoc_STRVAR(StopGuarding__doc, "StopGuarding()\n\nWhoever is selected no longer follows the one they guard.");

static PyObject* EndGuarding(PyObject* /*self*/, PyObject* /*args*/)
{
	StopGuarding();
	Py_RETURN_NONE;
}

PyDoc_STRVAR(LevelUp__doc, "LevelUp(open)\n\nSay when the level-up window opens and closes, so a power-off returns to before it.");

static PyObject* TellLevelUp(PyObject* /*self*/, PyObject* args)
{
	PyObject* open = nullptr;
	if (!PyArg_ParseTuple(args, "O", &open)) return nullptr;

	if (Enabled()) LevelUp(TruthFrom(open));
	Py_RETURN_NONE;
}

PyDoc_STRVAR(Messages__doc, "Messages()\n\nWhat the game said lately, newest first.");

static PyObject* Messages(PyObject* /*self*/, PyObject* /*args*/)
{
	return PyString_FromStringObj(Flip::Messages());
}

PyDoc_STRVAR(FightLog__doc, "FightLog()\n\nReturn the fight log as text, one event per line.");

static PyObject* ReadFightLog(PyObject* /*self*/, PyObject* /*args*/)
{
	return PyString_FromStringObj(FightLog::Text());
}

PyDoc_STRVAR(Prompt__doc, "Prompt()\n\nReturn the first button hint on the HUD, or an empty string.");

static PyObject* Prompt(PyObject* /*self*/, PyObject* /*args*/)
{
	const auto& hints = Hud::Hints();
	return PyString_FromStringObj(hints.empty() ? u"" : hints.front().text);
}

PyDoc_STRVAR(Conversation__doc, "Conversation()\n\nReturn (page, page count, focused reply, reply count), or four zeros if closed.\nPages start at 1 and replies at 0.");

static PyObject* WhereInConversation(PyObject* /*self*/, PyObject* /*args*/)
{
	Reading reading = Conversation();
	return Py_BuildValue("(iiii)", reading.page, reading.pages, reading.focus, reading.replies);
}

PyDoc_STRVAR(WindowHint__doc, "WindowHint(text, hints, room=(x, y, w, h))\n\nWhat the highlight in a window is on, and a list of (button, text).");

static PyObject* WindowHint(PyObject* /*self*/, PyObject* args)
{
	PyObject* text = nullptr;
	PyObject* hints = nullptr;
	Region room;
	if (!PyArg_ParseTuple(args, "OO|(iiii)", &text, &hints, &room.x, &room.y, &room.w, &room.h)) return nullptr;

	SetWindowHint(TextFrom(text), HintsFrom(hints), room);
	Py_RETURN_NONE;
}

PyDoc_STRVAR(PointRows__doc, "PointRows(rows)\n\nThe rows of the open window where points go, each with the numbers of its\nplus, minus, label and name button, which is -1 if it has none.");

static PyObject* PointRows(PyObject* /*self*/, PyObject* args)
{
	PyObject* list = nullptr;
	if (!PyArg_ParseTuple(args, "O", &list)) return nullptr;

	std::vector<PointRow> rows;
	for (PyObject* row : ItemsOf(list)) {
		std::vector<ieDword> ids;
		for (PyObject* id : ItemsOf(row)) ids.push_back(ieDword(PyLong_AsLong(id)));
		if (ids.size() != 4) return RuntimeError("A row is four numbers.");
		rows.push_back({ ids[0], ids[1], ids[2], ids[3] });
	}
	SetPointRows(std::move(rows));
	Py_RETURN_NONE;
}

PyDoc_STRVAR(PassBy__doc, "PassBy(ids)\n\nControls of the open window that the D-pad doesn't stop at.");

static PyObject* PassBy(PyObject* /*self*/, PyObject* args)
{
	PyObject* list = nullptr;
	if (!PyArg_ParseTuple(args, "O", &list)) return nullptr;

	std::set<ieDword> ids;
	for (PyObject* id : ItemsOf(list)) ids.insert(ieDword(PyLong_AsLong(id)));
	SetPassedBy(std::move(ids));
	Py_RETURN_NONE;
}

PyDoc_STRVAR(PressHighlight__doc, "PressHighlight()\n\nPresses what's in the highlight of a window, like A.");

static PyObject* PressHighlighted(PyObject* /*self*/, PyObject* /*args*/)
{
	PressHighlight();
	Py_RETURN_NONE;
}

PyDoc_STRVAR(Highlight__doc, "Highlight()\n\nReturn (pack, window, reading, control, (x, y, w, h), unreachable, reachable)\nor None without a window. The control is -1 without a highlight. The two lists\ncontain control IDs grouped by whether the D-pad can reach them.");

static PyObject* WhereIsHighlight(PyObject* /*self*/, PyObject* /*args*/)
{
	Highlight here = FindHighlight();
	if (here.pack.empty()) Py_RETURN_NONE;

	auto list = [](const std::vector<ieDword>& ids) {
		PyObject* numbers = PyList_New(0);
		for (ieDword id : ids) PyList_Append(numbers, DecRef(PyLong_FromUnsignedLong, id));
		return numbers;
	};
	const Region& r = here.place;
	return Py_BuildValue("(skOl(iiii)NN)", here.pack.c_str(), (unsigned long) here.window, here.reading ? Py_True : Py_False, here.control, r.x, r.y, r.w, r.h, list(here.unreachable), list(here.reachable));
}

static Actor* ActorFrom(int id)
{
	const Game* game = core->GetGame();
	if (!game) return nullptr;
	return id > 1000 ? game->GetActorByGlobalID(id) : game->FindPC(id);
}

PyDoc_STRVAR(Remember__doc, "Remember(pc, name, number)\n\nKeeps a number with a character, in the saved game too.");

static PyObject* Remember(PyObject* /*self*/, PyObject* args)
{
	int id = 0;
	const char* name = nullptr;
	int value = 0;
	if (!PyArg_ParseTuple(args, "isi", &id, &name, &value)) return nullptr;

	Actor* actor = ActorFrom(id);
	if (!actor) return RuntimeError("There's no such character.");
	actor->locals[ieVariable(name)] = value;
	Py_RETURN_NONE;
}

PyDoc_STRVAR(Recall__doc, "Recall(pc, name)\n\nThe number from Remember, or 0.");

static PyObject* Recall(PyObject* /*self*/, PyObject* args)
{
	int id = 0;
	const char* name = nullptr;
	if (!PyArg_ParseTuple(args, "is", &id, &name)) return nullptr;

	const Actor* actor = ActorFrom(id);
	if (!actor) return RuntimeError("There's no such character.");
	auto found = actor->locals.find(ieVariable(name));
	return PyLong_FromLong(found == actor->locals.end() ? 0 : found->second);
}

PyDoc_STRVAR(Warn__doc, "Warn(text)\n\nLike Toast, but it's seen over a window, too.");

static PyObject* Warn(PyObject* /*self*/, PyObject* args)
{
	PyObject* text = nullptr;
	if (!PyArg_ParseTuple(args, "O", &text)) return nullptr;
	Rescue::Tell(TextFrom(text));
	Py_RETURN_NONE;
}

PyDoc_STRVAR(Damaged__doc, "Damaged(savedGame)\n\nWhether its files are missing or cut short.");

static PyObject* IsDamaged(PyObject* /*self*/, PyObject* args)
{
	PyObject* value = nullptr;
	if (!PyArg_ParseTuple(args, "O", &value)) return nullptr;

	Holder<SaveGame> save = CObject<SaveGame>(value);
	if (!save) return RuntimeError("That's not a saved game.");
	return PyBool_FromLong(Rescue::Damaged(*save));
}

static PyMethodDef methods[] = {
	{ "Enabled", IsEnabled, METH_NOARGS, Enabled__doc },
	{ "GatherLoot", GatherLoot, METH_NOARGS, GatherLoot__doc },
	{ "ShowMenu", ShowMenu, METH_VARARGS, ShowMenu__doc },
	{ "ShowText", ShowText, METH_VARARGS, ShowText__doc },
	{ "Close", Close, METH_NOARGS, Close__doc },
	{ "Messages", Messages, METH_NOARGS, Messages__doc },
	{ "FightLog", ReadFightLog, METH_NOARGS, FightLog__doc },
	{ "Prompt", Prompt, METH_NOARGS, Prompt__doc },
	{ "Conversation", WhereInConversation, METH_NOARGS, Conversation__doc },
	{ "WindowHint", WindowHint, METH_VARARGS, WindowHint__doc },
	{ "PointRows", PointRows, METH_VARARGS, PointRows__doc },
	{ "PassBy", PassBy, METH_VARARGS, PassBy__doc },
	{ "PressHighlight", PressHighlighted, METH_NOARGS, PressHighlight__doc },
	{ "Toast", Toast, METH_VARARGS, Toast__doc },
	{ "LevelUp", TellLevelUp, METH_VARARGS, LevelUp__doc },
	{ "StopGuarding", EndGuarding, METH_NOARGS, StopGuarding__doc },
	{ "Highlight", WhereIsHighlight, METH_NOARGS, Highlight__doc },
	{ "Warn", Warn, METH_VARARGS, Warn__doc },
	{ "Damaged", IsDamaged, METH_VARARGS, Damaged__doc },
	{ "Remember", Remember, METH_VARARGS, Remember__doc },
	{ "Recall", Recall, METH_VARARGS, Recall__doc },
	{ nullptr, nullptr, 0, nullptr }
};

}

PyMODINIT_FUNC PyInit_Flip()
{
	static PyModuleDef definition = {
		PyModuleDef_HEAD_INIT, "Flip", "Controls and panels for the Miyoo Flip.", -1, GemRB::methods, nullptr, nullptr, nullptr, nullptr
	};
	return PyModule_Create(&definition);
}
