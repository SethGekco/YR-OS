// Wave 21b (middle range): the lobby's player list. A list box's
// selection remembered in a set of wide names (NetShare::
// Remember_Selection, the set growing through the executable's copy of
// Dictionary<WideWstring, bool>::Expand) and put back (Restore_Selection,
// its single selection shrinking the set through the out-of-line copy of
// Shrink), and the player list refreshed (Refresh_Player_List).
//
// Expected values by hand from the disassembly. The list box is a
// stand-in: its items (a wide or a narrow text, 0x4CF telling which; a
// selection flag), its style (GetWindowLongA GWL_STYLE), LB_GETCOUNT,
// LB_GETSEL, LB_GETCURSEL, LB_SETSEL, LB_SETCURSEL, LB_RESETCONTENT, the
// owner-drawn list's 0x4CC (an item added), 0x4CA (an item found by its
// text) and 0x4A8 (a cell set: its kind, text, colour and picture copied
// out). The cell's constructor is the real 0x600630 (closed in wave
// 21b); the OwnerDraw dialog value is the real OwnerDraw::GetDialogID
// (0x60D320, wave 22a): the lobby below is an entry of OwnerDraw::Dialogs.
// The string table holds TXT_GDI and TXT_NOD.
// VERIFIES 0x5EF010
// VERIFIES 0x5EEF60
// VERIFIES 0x5E5F10
// VERIFIES 0x5E6230
// VERIFIES 0x5DAFE0
#include "game/globals.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/netshare.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::u16string Wide(WideChar const * text)
{
	std::u16string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char16_t>(*text);
	}
	return out;
}

std::string Narrow(std::u16string const & text)
{
	std::string out;
	for (char16_t c : text) {
		out += static_cast<char>(c);
	}
	return out;
}

// --- the list box --------------------------------------------------------------

struct Cell
{
	int Column;
	int Row;
	int Kind;
	std::string Text;
	int Color;
	void * Image;
};

struct Item
{
	std::u16string Text;
	bool IsWide = true;
	bool Selected = false;
};

struct ListBox
{
	std::vector<Item> Items;
	std::intptr_t Style = 0;
	std::intptr_t Current = -1;
	std::vector<std::string> Log; // the other messages: "message wParam lParam"
	std::vector<Cell> Cells;
};

ListBox box;
char listWindow = 0;
char dialogWindow = 0;
void * const List = &listWindow;
void * const Dialog = &dialogWindow;

void Install()
{
	Platform::DialogItemHandler = [](void *, int id) -> void * { return id == 0x53E ? List : nullptr; };
	Platform::WindowLongHandler = [](void *, int index) -> std::intptr_t { return index == -16 ? box.Style : 0; };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		if (window != List) {
			return 0; // the lobby's controls (none here)
		}
		std::size_t const index = wParam;
		switch (message) {
		case 0x18B: // LB_GETCOUNT
			return static_cast<std::intptr_t>(box.Items.size());
		case 0x187: // LB_GETSEL
			return index < box.Items.size() && box.Items[index].Selected ? 1 : 0;
		case 0x188: // LB_GETCURSEL
			return box.Current;
		case 0x4CF: // a wide text?
			return index < box.Items.size() && box.Items[index].IsWide ? 1 : 0;
		case 0x4B6: { // the wide text
			WideChar * const out = reinterpret_cast<WideChar *>(lParam);
			std::u16string const & text = box.Items[index].Text;
			for (std::size_t i = 0; i <= text.size(); ++i) {
				out[i] = i < text.size() ? text[i] : 0;
			}
			return static_cast<std::intptr_t>(text.size());
		}
		case 0x4B7: { // the narrow text
			char * const out = reinterpret_cast<char *>(lParam);
			std::string const text = Narrow(box.Items[index].Text);
			std::strcpy(out, text.c_str());
			return static_cast<std::intptr_t>(text.size());
		}
		case 0x185: // LB_SETSEL
			box.Log.push_back("setsel " + std::to_string(wParam) + " " + std::to_string(lParam));
			if (static_cast<std::size_t>(lParam) < box.Items.size()) {
				box.Items[static_cast<std::size_t>(lParam)].Selected = wParam != 0;
			}
			return 0;
		case 0x186: // LB_SETCURSEL
			box.Log.push_back("cursel " + std::to_string(static_cast<std::intptr_t>(wParam)));
			box.Current = static_cast<std::intptr_t>(wParam);
			return 0;
		case 0x4CA: { // find the item of that text
			std::u16string const text = Wide(reinterpret_cast<WideChar const *>(lParam));
			box.Log.push_back("find " + Narrow(text));
			for (std::size_t i = 0; i < box.Items.size(); ++i) {
				if (box.Items[i].Text == text) {
					return static_cast<std::intptr_t>(i);
				}
			}
			return -1;
		}
		case 0x184: // LB_RESETCONTENT
			box.Log.push_back("reset");
			box.Items.clear();
			box.Current = -1;
			return 0;
		case 0x4CC: // an item added
			box.Log.push_back("add " + std::to_string(static_cast<std::intptr_t>(wParam)) + " "
				+ Narrow(Wide(reinterpret_cast<WideChar const *>(lParam))));
			box.Items.push_back(Item{Wide(reinterpret_cast<WideChar const *>(lParam)), true, false});
			return static_cast<std::intptr_t>(box.Items.size()) - 1;
		case 0x4A8: { // a cell
			NetShare::ListCell const * const cell = reinterpret_cast<NetShare::ListCell const *>(lParam);
			box.Cells.push_back(Cell{static_cast<int>(wParam & 0xFFFF), static_cast<int>(wParam >> 16), cell->Kind,
				Narrow(Wide(cell->Text.PeekBuffer())), cell->Color, cell->Image});
			return 0;
		}
		default:
			box.Log.push_back(std::to_string(message) + " " + std::to_string(static_cast<std::intptr_t>(wParam)) + " "
				+ std::to_string(lParam));
			return message == 0x18E ? 2 : 0; // LB_GETTOPINDEX: 2
		}
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int) {
		if (window == List) {
			box.Log.push_back("invalidate");
		}
		return 1;
	};
	Platform::UpdateWindowHandler = [](void * window) {
		if (window == List) {
			box.Log.push_back("update");
		}
		return 1;
	};
}

void Items(std::vector<Item> items, std::intptr_t style, std::intptr_t current)
{
	box = ListBox{};
	box.Items = std::move(items);
	box.Style = style;
	box.Current = current;
}

WideWstring Key(char16_t const * text)
{
	return WideWstring(reinterpret_cast<WideChar const *>(text));
}

bool Holds(NetShare::NameSet & set, char16_t const * text)
{
	return set.Find(Key(text)) != nullptr;
}

void Free(NetShare::NameSet & set)
{
	for (unsigned b = 0; b < set.TableSize; ++b) {
		NetShare::NameSet::Node * node = set.Table[b];
		while (node != nullptr) {
			NetShare::NameSet::Node * const next = node->Next;
			delete node;
			node = next;
		}
	}
	::operator delete(set.Table);
	set.Table = nullptr;
}

// --- the selection ---------------------------------------------------------------

void TestRemember()
{
	// A multiple-selection list: the selected items, wide and narrow.
	Items({{u"Ann", true, true}, {u"Bob", true, false}, {u"Cid", false, true}}, 8, -1);
	NetShare::NameSet set(0x80, &NetShare::HashWideName);
	NetShare::Remember_Selection(List, &set);
	Check("remember: multiple", set.Count == 2 && Holds(set, u"Ann") && Holds(set, u"Cid") && !Holds(set, u"Bob"));
	Free(set);

	// Growth (0x5EF010): a set of 4 buckets doubles once Count reaches
	// 0.8 of them (the fourth name), again at the seventh.
	std::vector<Item> many;
	char16_t const * const names[7] = {u"a", u"b", u"c", u"d", u"e", u"f", u"g"};
	for (char16_t const * name : names) {
		many.push_back(Item{name, true, true});
	}
	Items(many, 8, -1);
	NetShare::NameSet small(4, &NetShare::HashWideName);
	NetShare::Remember_Selection(List, &small);
	bool all = small.Count == 7 && small.TableSize == 16 && small.TableBits == 4;
	for (char16_t const * name : names) {
		all = all && Holds(small, name);
	}
	Check("remember: the set grew to 16 buckets, every name found", all);
	// KeepSize: no growth.
	Free(small);
	NetShare::NameSet kept(4, &NetShare::HashWideName);
	kept.KeepSize = true;
	NetShare::Remember_Selection(List, &kept);
	Check("remember: KeepSize, no growth", kept.Count == 7 && kept.TableSize == 4 && Holds(kept, u"g"));
	Free(kept);

	// A single-selection list: the current item (narrow here).
	Items({{u"Ann", true, false}, {u"Bob", false, false}}, 0, 1);
	NetShare::NameSet single(0x80, &NetShare::HashWideName);
	NetShare::Remember_Selection(List, &single);
	Check("remember: single", single.Count == 1 && Holds(single, u"Bob"));
	Free(single);
	// No current item, LBS_NOSEL, an empty list: nothing.
	Items({{u"Ann", true, true}}, 0, -1);
	NetShare::NameSet none(0x80, &NetShare::HashWideName);
	NetShare::Remember_Selection(List, &none);
	Items({{u"Ann", true, true}}, 0x4000, 0);
	NetShare::Remember_Selection(List, &none);
	Items({}, 8, 0);
	NetShare::Remember_Selection(List, &none);
	Check("remember: nothing", none.Count == 0);
	Free(none);
}

void TestRestore()
{
	// Multiple selection: every item the set holds selected.
	Items({{u"Ann", true, false}, {u"Bob", false, false}, {u"Cid", true, false}}, 8, -1);
	NetShare::NameSet set(0x80, &NetShare::HashWideName);
	set.Insert(Key(u"Bob"), true);
	set.Insert(Key(u"Cid"), true);
	set.Insert(Key(u"Zed"), true);
	NetShare::Restore_Selection(List, &set);
	Check("restore: multiple", box.Log == std::vector<std::string>{"setsel 1 1", "setsel 1 2"} && set.Count == 3);
	Free(set);

	// Single selection: the first name of the set (the head of its first
	// bucket that is not empty) taken out and made current.
	Items({{u"Ann", true, false}, {u"Bob", true, false}}, 0, -1);
	NetShare::NameSet one(0x80, &NetShare::HashWideName);
	one.Insert(Key(u"Bob"), true);
	NetShare::Restore_Selection(List, &one);
	Check("restore: single", box.Log == std::vector<std::string>{"find Bob", "cursel 1"} && one.Count == 0
		&& one.TableSize == 0x80);
	// A name the list does not hold: found nowhere, nothing selected.
	box.Log.clear();
	one.Insert(Key(u"Zed"), true);
	NetShare::Restore_Selection(List, &one);
	Check("restore: not in the list", box.Log == std::vector<std::string>{"find Zed"} && one.Count == 0);
	// An empty set, LBS_NOSEL, an empty list: nothing.
	box.Log.clear();
	NetShare::Restore_Selection(List, &one);
	box.Style = 0x4000;
	one.Insert(Key(u"Ann"), true);
	NetShare::Restore_Selection(List, &one);
	Check("restore: nothing", box.Log.empty() && one.Count == 1);
	Free(one);

	// The shrink (0x5EEF60): a set grown to 16 buckets over a minimum of 4
	// shrinks when the load before the removal, (Count - 1) / TableSize,
	// is at most 0.2: with 4 names 3/16 = 0.1875 (one halving per removal).
	NetShare::NameSet grown(4, &NetShare::HashWideName);
	for (char16_t const * name : {u"a", u"b", u"c", u"d", u"e", u"f", u"g"}) {
		grown.Insert(Key(name), true);
	}
	Check("shrink: grown", grown.TableSize == 16);
	Items({{u"x", true, false}}, 0, -1);
	for (int i = 0; i < 3; ++i) {
		NetShare::Restore_Selection(List, &grown); // 7/16 .. 5/16: no shrink
	}
	Check("shrink: 6/16, 5/16, 4/16 kept", grown.Count == 4 && grown.TableSize == 16);
	NetShare::Restore_Selection(List, &grown);
	Check("shrink: 3/16 halves", grown.Count == 3 && grown.TableSize == 8 && grown.TableBits == 3);
	NetShare::Restore_Selection(List, &grown); // 2/8 = 0.25: kept
	Check("shrink: 2/8 kept", grown.Count == 2 && grown.TableSize == 8);
	NetShare::Restore_Selection(List, &grown); // 1/8: halves to 4, the minimum
	Check("shrink: 1/8 halves", grown.Count == 1 && grown.TableSize == 4);
	NetShare::Restore_Selection(List, &grown); // 0/4: at the minimum, kept
	Check("shrink: not below the minimum", grown.Count == 0 && grown.TableSize == 4);
	// KeepSize: never.
	grown.Insert(Key(u"a"), true);
	grown.MinTableSize = 1;
	grown.KeepSize = true;
	NetShare::Restore_Selection(List, &grown);
	Check("shrink: KeepSize", grown.Count == 0 && grown.TableSize == 4);
	Free(grown);
}

// --- the player list ---------------------------------------------------------------

void Load_Strings()
{
	static char const * const labels[2] = {"TXT_GDI", "TXT_NOD"};
	static char16_t const * const texts[2] = {u"Allies", u"Soviets"};
	StringTable::Labels = new CSFLabel[2]{};
	StringTable::Values = new WideChar *[2];
	StringTable::ExtraValues = new char *[2];
	for (int i = 0; i < 2; ++i) {
		std::strcpy(StringTable::Labels[i].Name, labels[i]);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		std::size_t length = 0;
		while (texts[i][length] != 0) {
			++length;
		}
		StringTable::Values[i] = new WideChar[length + 1];
		for (std::size_t c = 0; c <= length; ++c) {
			StringTable::Values[i][c] = texts[i][c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = 2;
	StringTable::ValueCount = 2;
	StringTable::IsLoaded = true;
}

struct Mode : MPGameModeClass
{
	void * Slot30 = nullptr;
	void vt_entry_78(void * value) override { Slot30 = value; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

NodeNameType host{};
NodeNameType ann{};
NodeNameType bob{};
NodeNameType yuri{};

void Set_Player(NodeNameType & node, char16_t const * name, int country, int color)
{
	node = NodeNameType{};
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = name[i];
	}
	node.Name[i] = 0;
	node.Country = country;
	node.InitialCountry = -1;
	node.Color = color;
	node.InitialColor = -1;
}

void TestPlayerList()
{
	SessionClass & session = SessionClass::Instance;
	UI::DialogStack[0] = UI::DialogStackEntry{Dialog, 0x99};
	UI::DialogCount = 1;
	UI::TopDialog = Dialog;
	UI::TopDialogValue = 0x99;
	std::memcpy(Game::NetworkText, u"Host", sizeof u"Host");
	Set_Player(host, u"Host", 1, 0);
	Set_Player(ann, u"Ann", 6, 3);
	Set_Player(bob, u"Bob", 2, 4); // (colour 12, past the table, with the fix below)
	Set_Player(yuri, u"Yuri", 9, 8);
	ann.unknown_int_77 = 1;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&host);
	NodeNameType::Array.AddItem(&ann);
	NodeNameType::Array.AddItem(&bob);
	NodeNameType::Array.AddItem(&yuri);
	Mode mode;
	session.MPGameMode = &mode;
	NetShare::PlayerListMode = 1;

	// The game's players, Bob selected before.
	Items({{u"Old", true, false}, {u"Bob", true, false}}, 0, 1);
	NetShare::Refresh_Player_List(true);
	std::vector<std::string> const log{"398 0 0", "1181 0 1", "reset", "add -1 Host", "add -1 Ann", "add -1 Bob",
		"add -1 Yuri", "find Bob", "cursel 2", "407 2 0", "1181 0 0", "invalidate", "update"};
	Check("player list: the lines and the steps", box.Log == log);
	if (box.Log != log) {
		for (std::string const & line : box.Log) {
			std::printf("  [%s]\n", line.c_str());
		}
	}
	Check("player list: three cells a player", box.Cells.size() == 12);
	if (box.Cells.size() == 12) {
		// Every column word is 0 (never written: quirk kept); the row in
		// the high word.
		bool columns = true;
		for (std::size_t i = 0; i < 12; ++i) {
			columns = columns && box.Cells[i].Column == 0 && box.Cells[i].Row == static_cast<int>(i / 3);
		}
		Check("player list: columns 0, rows by player", columns);
		Check("player list: the host's swatch, side and mark",
			box.Cells[0].Kind == 4 && box.Cells[0].Color == 0x0DE2DD && box.Cells[0].Text.empty()
			&& box.Cells[1].Kind == 2 && box.Cells[1].Text == "Allies" && box.Cells[2].Kind == 2
			&& box.Cells[2].Text.empty());
		Check("player list: Ann (accepted, Soviet)", box.Cells[3].Color == 0x2ED13E && box.Cells[4].Text == "Soviets"
			&& box.Cells[5].Kind == 2);
		Check("player list: Bob (colour 4; no mark)", box.Cells[6].Color == 0x19A0FF
			&& box.Cells[7].Text == "Allies" && box.Cells[8].Kind == 0);
		Check("player list: Yuri keeps the side text of the row before", box.Cells[9].Color == 0x606060
			&& box.Cells[10].Text == "Allies" && box.Cells[11].Kind == 0);
	}
	Check("player list: the host's mark set", host.unknown_int_77 == 1);
	Check("player list: slot 30 given the dialog", mode.Slot30 == Dialog);
	// A colour outside 0 to 8: the executable reads the words around its
	// table.
	if constexpr (Fixes::Enabled) {
		bob.Color = 12;
		Items({{u"Old", true, false}, {u"Bob", true, false}}, 0, 1);
		NetShare::Refresh_Player_List(true);
		Check("player list: Bob's colour outside the table is 0 (fix)", box.Cells.size() == 12 && box.Cells[6].Color == 0);
		bob.Color = 4;
	}
	// Yuri on the first row: the executable shows its side text as it is
	// on the stack (never set); with the fix it is empty.
	if constexpr (Fixes::Enabled) {
		NodeNameType::Array.Items[0] = &yuri;
		NodeNameType::Array.Items[3] = &host;
		Items({{u"Old", true, false}, {u"Bob", true, false}}, 0, 1);
		NetShare::Refresh_Player_List(true);
		Check("player list: Yuri first, an empty side text (fix)", box.Cells.size() == 12 && box.Cells[1].Text.empty());
		NodeNameType::Array.Items[0] = &host;
		NodeNameType::Array.Items[3] = &yuri;
	}

	// The channel's players (PlayerListMode 0): the handle, then the
	// nodes of the session's list at +0x280C past the first.
	NetShare::PlayerListMode = 0;
	std::strcpy(session.Handle, "Me");
	session.unknown_vector_280C.Clear();
	session.unknown_vector_280C.AddItem(&yuri);
	session.unknown_vector_280C.AddItem(&ann);
	session.unknown_vector_280C.AddItem(&bob);
	mode.Slot30 = nullptr;
	Items({{u"Ann", true, false}}, 0, 0);
	NetShare::Refresh_Player_List(false);
	std::vector<std::string> const channel{"398 0 0", "1181 0 1", "reset", "add 0 Me", "add 1 Ann", "add 2 Bob",
		"find Ann", "cursel 1", "407 2 0", "1181 0 0", "invalidate", "update"};
	Check("player list: the channel", box.Log == channel && box.Cells.empty() && mode.Slot30 == nullptr);
	if (box.Log != channel) {
		for (std::string const & line : box.Log) {
			std::printf("  [%s]\n", line.c_str());
		}
	}

	// The lobby (0xBC or 0xBD) on top, or below as OwnerDraw knows it: its
	// rows refreshed instead (nothing done to the list here). The rows are
	// closed (the executable reads an empty row's null node there).
	box.Log.clear();
	NodeNameType closed{};
	NodeNameType * const savedClosed = NetShare::ClosedSlot;
	NetShare::ClosedSlot = &closed;
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = &closed;
	}
	char lobby = 0;
	UI::DialogStack[0] = UI::DialogStackEntry{&lobby, 0xBD};
	UI::DialogStack[1] = UI::DialogStackEntry{Dialog, 0x99};
	UI::DialogCount = 2;
	session.MPGameMode = nullptr;
	OwnerDrawDialogElement lobbyEntry;
	lobbyEntry.DialogID = 0xBD;
	OwnerDraw::Dialogs.Insert(&lobby, lobbyEntry);
	NetShare::Refresh_Player_List(false);
	Check("player list: the lobby below, its rows instead", box.Log.empty());
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	NetShare::ClosedSlot = savedClosed;
	OwnerDrawDialogElement gone;
	OwnerDraw::Dialogs.Remove(&lobby, &gone);
	// No dialog: nothing.
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	NetShare::Refresh_Player_List(false);
	Check("player list: no dialog", box.Log.empty());
	NodeNameType::Array.Clear();
	session.unknown_vector_280C.Clear();
	Game::NetworkText[0] = 0;
}

} // namespace

int main()
{
	Install();
	Load_Strings();

	TestRemember();
	TestRestore();
	TestPlayerList();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
