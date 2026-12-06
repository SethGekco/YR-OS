// Wave 27 batch 26: three lobby row functions left by earlier batches.
// The name combos of all eight rows enabled with their columns off, one
// row's columns on (NetShare::Enable_Name_Combos, 0x5EA0D0); the rows from
// one on given back open or closed (Reset_Rows_From, 0x5EC290); a row's
// name combo set to a placeholder by its kind (Set_Row_Kind, 0x5ED270).
//
// Expected values by hand from the disassembly (no Python model). The
// dialog's controls are stand-ins as in tests/w22k_lobby_test.cpp:
// GetDlgItem answers 0x10000 + the id, the calls are followed through an
// event list ("enable <id> <flag>", "show <id> <command>", "msg <id>
// <message> <wParam>" for every message, "list" for a GetDlgItem of the
// player list 0x53E, which answers null). The callees (EnableRow 0x5E9E70,
// Row_Node_Changed 0x5EC9F0, HideRowsFrom 0x5EBC00, Refresh_Player_List
// 0x5DAFE0, WOL::Refresh_Lobby_Lists 0x783C80, Send_Game_Options 0x5E32D0)
// are pinned by their own tests; here they are seen by what they leave:
// the rows' nodes, the slot list packets (command 0x16) the LAN's
// Row_Node_Changed sends for mode 1 or 2 through a channel of this test's,
// the player list asked for by the LAN refresh only (a dialog 0x6B on the
// stack ends the WOL one before it asks), and the forced send that
// Send_Game_Options(true, false) keeps for later when the options went out
// this second (OptionsForcePending; a case run again when the second
// turned during it).
// VERIFIES 0x5EA0D0
// VERIFIES 0x5EC290
// VERIFIES 0x5ED270
#include "w19n_fakechat.h"

#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lobby/lobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iterator>
#include <map>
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

using V = std::vector<std::string>;
V Events;

void Show(char const * what, V const & got)
{
	std::printf("  %s:", what);
	for (std::string const & line : got) {
		std::printf(" [%s]", line.c_str());
	}
	std::printf("\n");
}

void Check_Same(char const * what, V const & got, V const & expected)
{
	if (got != expected) {
		Check(what, false);
		// The first difference and a few events after it.
		std::size_t at = 0;
		while (at < got.size() && at < expected.size() && got[at] == expected[at]) {
			++at;
		}
		std::printf("  at %zu of %zu (expected %zu)\n", at, got.size(), expected.size());
		auto const part = [at](V const & all) {
			return V(all.begin() + static_cast<std::ptrdiff_t>(std::min(at, all.size())),
				all.begin() + static_cast<std::ptrdiff_t>(std::min(at + 6, all.size())));
		};
		Show("got", part(got));
		Show("expected", part(expected));
	}
}

// --- the dialog's controls ---------------------------------------------------

char dialogWindow = 0;
void * const Dialog = &dialogWindow;
char coverWindow = 0; // the dialog 0x6B on the stack

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::string Id(int id)
{
	return std::to_string(id);
}

std::map<int, std::vector<std::intptr_t>> Combos; // each item's data
std::map<int, std::intptr_t> CurSel;
std::map<int, int> Enabled;

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (id == 0x53E) {
			Events.push_back(dialog == &coverWindow ? "list cover" : "list other");
			return nullptr;
		}
		return WindowOf(id);
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Events.push_back("show " + Id(IdOf(window)) + " " + std::to_string(command));
		return 1;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		int const id = IdOf(window);
		Events.push_back("enable " + Id(id) + " " + std::to_string(enable));
		Enabled[id] = enable;
		return 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		char line[64];
		std::snprintf(line, sizeof(line), "msg %d %x %lu", id, message, static_cast<unsigned long>(wParam));
		Events.push_back(line);
		std::vector<std::intptr_t> & items = Combos[id];
		switch (message) {
		case 0x14B: // CB_RESETCONTENT
			items.clear();
			CurSel[id] = -1;
			return 0;
		case 0x4C2:
		case 0x143: // CB_ADDSTRING
			items.push_back(0);
			return static_cast<std::intptr_t>(items.size()) - 1;
		case 0x151: // CB_SETITEMDATA
			if (wParam < items.size()) {
				items[wParam] = lParam;
			}
			return 0;
		case 0x146: // CB_GETCOUNT
			return static_cast<std::intptr_t>(items.size());
		case 0x150: // CB_GETITEMDATA
			return wParam < items.size() ? items[wParam] : -1;
		case 0x14E: // CB_SETCURSEL
			CurSel[id] = static_cast<std::intptr_t>(wParam);
			return 0;
		case 0x147: // CB_GETCURSEL
			return CurSel.count(id) != 0 ? CurSel[id] : -1;
		default:
			return 0;
		}
	};
}

// --- the game mode --------------------------------------------------------------

struct Mode : MPGameModeClass
{
	int vt_entry_98() override { return -1; }
	int vt_entry_28() override { return -2; }
	int vt_entry_2C() override { return -2; }
	int vt_entry_30() override { return 3; }
	bool vt_entry_18() override { return true; }
	void vt_entry_20() override {}
	void vt_entry_24() override {}
	bool UnfixAlliances() override { return true; }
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

Mode TheMode;

// --- the network ---------------------------------------------------------------

// The LAN's global channel: the slot list packets (command 0x16) counted.
struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const *, int, unsigned short, int) override
	{
		int command = 0;
		std::memcpy(&command, buf, sizeof command);
		if (command == 0x16 && buflen == 0x1C7) {
			++SlotLists;
		} else {
			++Others;
		}
		return 1;
	}

	int SlotLists = 0;
	int Others = 0;
};

Channel * channel = nullptr;
NodeNameType Nodes[2] = {};

// The other node in the node list (Send_Slot_List sends to nodes 1 on).
void Network_On()
{
	NodeNameType::Array.Clear();
	for (NodeNameType & node : Nodes) {
		NodeNameType::Array.AddItem(&node);
	}
	channel->SlotLists = 0;
	channel->Others = 0;
}

void Network_Off()
{
	NodeNameType::Array.Clear();
}

// --- the rows -------------------------------------------------------------------

NodeNameType openSlot{};
NodeNameType closedSlot{};
NodeNameType easySlot{};
NodeNameType normalSlot{};
NodeNameType hardSlot{};
NodeNameType waitingSlot{};
NodeNameType observerSlot{};

std::intptr_t Data(NodeNameType const * node)
{
	return reinterpret_cast<std::intptr_t>(node);
}

void Clear_Stack()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
}

// The dialog 0x6B alone on the stack.
void Cover()
{
	Clear_Stack();
	UI::DialogStack[0] = UI::DialogStackEntry{&coverWindow, 0x6B};
	UI::DialogCount = 1;
	UI::TopDialog = &coverWindow;
	UI::TopDialogValue = 0x6B;
}

// The choice tables as the program started (the selects make rows their
// owners).
GDlgSupp::Choice savedStarts[9];
GDlgSupp::Choice savedTeams[5];
GDlgSupp::Choice savedColors[9];

void Save_Choices()
{
	std::copy(std::begin(GDlgSupp::StartChoices), std::end(GDlgSupp::StartChoices), savedStarts);
	std::copy(std::begin(GDlgSupp::TeamChoices), std::end(GDlgSupp::TeamChoices), savedTeams);
	std::copy(std::begin(GDlgSupp::ColorChoices), std::end(GDlgSupp::ColorChoices), savedColors);
}

void Standard()
{
	std::copy(std::begin(savedStarts), std::end(savedStarts), GDlgSupp::StartChoices);
	std::copy(std::begin(savedTeams), std::end(savedTeams), GDlgSupp::TeamChoices);
	std::copy(std::begin(savedColors), std::end(savedColors), GDlgSupp::ColorChoices);
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	SessionClass & session = SessionClass::Instance;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = &openSlot;
	}
	for (int i = 0; i < 8; ++i) {
		session.Config.AISlots.Difficulties[i] = 9;
		session.Config.AISlots.Countries[i] = 9;
		session.Config.AISlots.Colors[i] = 9;
		session.Config.AISlots.Starts[i] = 9;
		session.Config.AISlots.Allies[i] = 9;
	}
	session.Config.AIPlayers = 0;
	session.Config.ScenarioIndex = -1; // eight rows (MapMaxPlayers)
	session.GameMode = 0;
	session.MPGameMode = &TheMode;
	TheMode.AlliesAllowed = true;
	NetShare::ObserverRow = -1;
	Game::ObserverMode = 0;
	WOL::Chat = nullptr;
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	NetShare::OptionsForcePending = false;
	Network_Off();
	Clear_Stack();
	Combos.clear();
	CurSel.clear();
	Enabled.clear();
	Events.clear();
}

// The name combo of `row` holding open, closed, the three computer
// players, the open observer placeholder and an item with no data, in
// that order.
void Fill_Name_Combo(int row)
{
	int const id = NetShare::RowControlId(row);
	Combos[id] = {Data(&openSlot), Data(&closedSlot), Data(&easySlot), Data(&normalSlot), Data(&hardSlot),
		Data(&observerSlot), 0};
	CurSel[id] = -1;
}

int Now()
{
	return static_cast<int>(std::time(nullptr));
}

// --- Enable_Name_Combos ---------------------------------------------------------

// The four columns of `row`.
std::vector<int> Columns(int row)
{
	return {GDlgSupp::ControlAId(row), GDlgSupp::ControlBId(row), GDlgSupp::ControlCId(row),
		GDlgSupp::ControlDId(row)};
}

void Test_Enable_Name_Combos()
{
	for (int const target : {3, 0, 7}) {
		// The disassembly's order: for each row 0 to 7 the name combo
		// (0x411 + row) enabled with 1, then EnableRow(row, false); last
		// EnableRow(target, true). Its own events replayed from the same
		// start.
		Standard();
		NetShare::Enable_Name_Combos(Dialog, target);
		V const got = Events;
		std::map<int, int> const enabled = Enabled;

		Standard();
		V expected;
		for (int row = 0; row < 8; ++row) {
			expected.push_back("enable " + Id(0x411 + row) + " 1");
			Events.clear();
			NetShare::EnableRow(Dialog, row, false);
			expected.insert(expected.end(), Events.begin(), Events.end());
		}
		Events.clear();
		NetShare::EnableRow(Dialog, target, true);
		expected.insert(expected.end(), Events.begin(), Events.end());
		Check_Same(target == 3 ? "name combos (3): the calls in order"
			: target == 0 ? "name combos (0): the calls in order" : "name combos (7): the calls in order",
			got, expected);

		// By hand: every name combo on; every column off but the target
		// row's (its team column too: the mode allows allies).
		bool ok = true;
		for (int row = 0; row < 8; ++row) {
			ok = ok && enabled.count(0x411 + row) != 0 && enabled.at(0x411 + row) == 1;
			for (int const id : Columns(row)) {
				ok = ok && enabled.count(id) != 0 && enabled.at(id) == (row == target ? 1 : 0);
			}
		}
		Check("name combos: the combos on, only the target's columns on", ok);
	}

	// The observer row (5) holding the open observer placeholder: its
	// columns stay off even as the target (EnableRow's observer branch).
	Standard();
	NetShare::ObserverRow = 5;
	SessionClass::Instance.PlayerRowNodes[5] = &observerSlot;
	NetShare::Enable_Name_Combos(Dialog, 5);
	bool off = true;
	for (int const id : Columns(5)) {
		off = off && Enabled[id] == 0;
	}
	Check("name combos, observer row: its columns off", off && Enabled[0x416] == 1);
}

// --- Set_Row_Kind ---------------------------------------------------------------

void Test_Set_Row_Kind()
{
	SessionClass & session = SessionClass::Instance;
	struct Case
	{
		int Kind;
		NodeNameType * Node; // what the kind stands for
		std::intptr_t Item;  // the combo item it selects (-1: none)
		char const * What;
	};
	Case const cases[] = {
		{2, &openSlot, 0, "kind 2: open"},
		{3, &closedSlot, 1, "kind 3: closed"},
		{4, &easySlot, 2, "kind 4: easy"},
		{5, &normalSlot, 3, "kind 5: normal"},
		{6, &hardSlot, 4, "kind 6: hard"},
		{7, &observerSlot, 5, "kind 7: open observer"},
		{1, nullptr, 6, "kind 1: none (the item with no data)"},
		{8, nullptr, 6, "kind 8: none"},
		{0, nullptr, 6, "kind 0: none"},
		{-1, nullptr, 6, "kind -1: none"},
	};
	for (Case const & c : cases) {
		Standard();
		Network_On();
		session.PlayerRowNodes[2] = &waitingSlot; // row 2 (combo 0x413) changes whatever the kind
		Fill_Name_Combo(2);
		NetShare::Set_Row_Kind(Dialog, 0x413, c.Kind);
		std::string what = c.What;
		Check((what + ": the row holds it").c_str(), session.PlayerRowNodes[2] == c.Node);
		Check((what + ": the item selected").c_str(), CurSel[0x413] == c.Item);
		// The combo hidden, counted, read item by item up to the match,
		// that one selected, the combo shown; then Row_Node_Changed.
		V expected = {"show 1043 0", "msg 1043 146 0"};
		for (std::intptr_t i = 0; i <= c.Item; ++i) {
			expected.push_back("msg 1043 150 " + std::to_string(i));
		}
		expected.push_back("msg 1043 14e " + std::to_string(c.Item));
		expected.push_back("show 1043 5");
		V const head(Events.begin(), Events.begin() + std::min(Events.size(), expected.size()));
		Check_Same((what + ": the combo's calls first").c_str(), head, expected);
		// Mode 0: no slot list sent, no list refreshed (mode 2 would for a
		// computer player).
		Check((what + ": mode 0 (no slot list)").c_str(), channel->SlotLists == 0 && channel->Others == 0);
		bool refreshed = false;
		for (std::string const & line : Events) {
			refreshed = refreshed || line.compare(0, 4, "list") == 0;
		}
		Check((what + ": mode 0 (no refresh)").c_str(), !refreshed);
	}

	// A combo without the node: nothing selected, still hidden and shown;
	// the row takes it all the same.
	Standard();
	Combos[0x412] = {Data(&openSlot), Data(&closedSlot)};
	CurSel[0x412] = -1;
	session.PlayerRowNodes[1] = &closedSlot;
	NetShare::Set_Row_Kind(Dialog, 0x412, 6);
	Check_Same("not in the combo: hidden, two reads, shown",
		V(Events.begin(), Events.begin() + std::min<std::size_t>(Events.size(), 5)),
		V{"show 1042 0", "msg 1042 146 0", "msg 1042 150 0", "msg 1042 150 1", "show 1042 5"});
	Check("not in the combo: none selected", CurSel[0x412] == -1);
	Check("not in the combo: the row holds hard", session.PlayerRowNodes[1] == &hardSlot
		&& session.Config.AISlots.Difficulties[1] == 0);
	// An empty combo: no item read.
	Standard();
	Combos[0x414].clear();
	session.PlayerRowNodes[3] = &openSlot;
	NetShare::Set_Row_Kind(Dialog, 0x414, 3);
	Check_Same("empty combo: hidden, counted, shown",
		V(Events.begin(), Events.begin() + std::min<std::size_t>(Events.size(), 3)),
		V{"show 1044 0", "msg 1044 146 0", "show 1044 5"});
	Check("empty combo: the row closed", session.PlayerRowNodes[3] == &closedSlot);
	// The first matching item wins.
	Standard();
	Combos[0x415] = {Data(&easySlot), Data(&normalSlot), Data(&normalSlot)};
	NetShare::Set_Row_Kind(Dialog, 0x415, 5);
	Check("twice in the combo: the first", CurSel[0x415] == 1 && session.PlayerRowNodes[4] == &normalSlot);
}

// --- Reset_Rows_From ------------------------------------------------------------

// The hides of HideRowsFrom for `rows`: the accept mark, the name combo,
// columns E, A, B, C, D of each.
V Hides(std::vector<int> const & rows)
{
	V out;
	for (int const row : rows) {
		for (int const id : {NetShare::RowAcceptControl(row), NetShare::RowControlId(row), GDlgSupp::ControlEId(row),
				 GDlgSupp::ControlAId(row), GDlgSupp::ControlBId(row), GDlgSupp::ControlCId(row),
				 GDlgSupp::ControlDId(row)}) {
			out.push_back("show " + Id(id) + " 0");
		}
	}
	return out;
}

// The events from the first hide of `first` on (HideRowsFrom and what
// follows it), the messages left out.
V Tail(int first)
{
	std::string const start = "show " + Id(NetShare::RowAcceptControl(first)) + " 0";
	V out;
	bool on = false;
	for (std::string const & line : Events) {
		on = on || line == start;
		if (on && line.compare(0, 4, "msg ") != 0) {
			out.push_back(line);
		}
	}
	return out;
}

int Lists()
{
	int count = 0;
	for (std::string const & line : Events) {
		count += line.compare(0, 4, "list") == 0 ? 1 : 0;
	}
	return count;
}

// Reset_Rows_From(Dialog, first) run in the second of the last options
// sent (OptionsSentTime), again when the second turned during it; whether
// the call fell in one second.
bool Run_Reset(int first, void (*setup)())
{
	for (int tries = 0; tries < 20; ++tries) {
		setup();
		int const before = Now();
		NetShare::OptionsSentTime = before;
		NetShare::OptionsForcePending = false;
		NetShare::Reset_Rows_From(Dialog, first);
		if (Now() == before) {
			return true;
		}
	}
	return false;
}

void Setup_Lan()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	Network_On();
	Cover();
	NetShare::ObserverRow = 5;
	session.PlayerRowNodes[0] = &waitingSlot;
	session.PlayerRowNodes[1] = &closedSlot;
	session.PlayerRowNodes[2] = &closedSlot;
	session.PlayerRowNodes[3] = &easySlot;
	session.PlayerRowNodes[4] = &openSlot;
	session.PlayerRowNodes[5] = &waitingSlot;
	session.PlayerRowNodes[6] = &closedSlot;
	session.PlayerRowNodes[7] = &hardSlot;
	session.Config.AIPlayers = 2;
}

void Setup_Tournament()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	Cover();
	session.GameMode = 4;
	WOL::GameTournament = 1;
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = row < 2 ? &closedSlot : &openSlot;
	}
}

void Setup_Team_Locked()
{
	Setup_Tournament();
	WOL::GameFlags = 0x100; // team locked (and so a tournament): six rows
}

void Setup_Internet()
{
	Setup_Tournament();
	WOL::GameTournament = 0; // no tournament: six rows
}

W19nFakeChat TheChat;

void Setup_Wol()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	Cover();
	WOL::Chat = &TheChat;
	// Already as Reset_Rows_From leaves them: Row_Node_Changed does nothing.
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = &openSlot;
	}
}

void Test_Reset_Rows_From()
{
	SessionClass & session = SessionClass::Instance;

	// LAN, eight rows, from row 2: rows 2 to 7 open but the observer row
	// (5), each changed with mode 1 (a slot list sent for each change: rows
	// 2, 3, 6, 7; row 4 held open already); rows 0 and 1 left. The
	// computer players' rows emptied (Row_Node_Changed's own work). Then
	// rows 2 to 7 but 5 hidden, the LAN list refreshed once (mode 2 would
	// have refreshed it again for the computer players that went), the
	// options' forced send kept for later.
	bool const lan = Run_Reset(2, Setup_Lan);
	Check("lan: one second", lan);
	Check("lan: rows 0, 1 left", session.PlayerRowNodes[0] == &waitingSlot && session.PlayerRowNodes[1] == &closedSlot);
	Check("lan: rows 2, 3, 4, 6, 7 open", session.PlayerRowNodes[2] == &openSlot && session.PlayerRowNodes[3] == &openSlot
		&& session.PlayerRowNodes[4] == &openSlot && session.PlayerRowNodes[6] == &openSlot
		&& session.PlayerRowNodes[7] == &openSlot);
	Check("lan: the observer row left", session.PlayerRowNodes[5] == &waitingSlot);
	Check("lan: a slot list per change (mode 1)", channel->SlotLists == 4 && channel->Others == 0);
	Check("lan: the computer players gone", session.Config.AIPlayers == 0
		&& session.Config.AISlots.Difficulties[3] == -1 && session.Config.AISlots.Difficulties[7] == -1);
	V expected = Hides({2, 3, 4, 6, 7});
	expected.push_back("list cover");
	Check_Same("lan: hidden from row 2 (not 5), then the LAN list", Tail(2), expected);
	Check("lan: the list refreshed once", Lists() == 1);
	Check("lan: forced, not now", NetShare::OptionsForcePending);

	// A tournament on the Internet (no chat here: the LAN's way): two rows;
	// from row 0, rows 0 and 1 open, 2 to 7 closed. No other nodes: no
	// slot list.
	Check("tournament: one second", Run_Reset(0, Setup_Tournament));
	bool ok = true;
	for (int row = 0; row < 8; ++row) {
		ok = ok && session.PlayerRowNodes[row] == (row < 2 ? &openSlot : &closedSlot);
	}
	Check("tournament: two open, six closed", ok);
	Check_Same("tournament: all hidden, the LAN list", Tail(0), [] {
		V hides = Hides({0, 1, 2, 3, 4, 5, 6, 7});
		hides.push_back("list cover");
		return hides;
	}());
	Check("tournament: forced, not now", NetShare::OptionsForcePending);

	// Team locked (a tournament too): six rows; from row 4, rows 4 and 5
	// open, 6 and 7 closed, 0 to 3 left (0, 1 closed; 2, 3 open).
	Check("team locked: one second", Run_Reset(4, Setup_Team_Locked));
	ok = session.PlayerRowNodes[0] == &closedSlot && session.PlayerRowNodes[1] == &closedSlot
		&& session.PlayerRowNodes[2] == &openSlot && session.PlayerRowNodes[3] == &openSlot
		&& session.PlayerRowNodes[4] == &openSlot && session.PlayerRowNodes[5] == &openSlot
		&& session.PlayerRowNodes[6] == &closedSlot && session.PlayerRowNodes[7] == &closedSlot;
	Check("team locked: six rows", ok);
	// No tournament: six rows as well.
	Check("internet: one second", Run_Reset(5, Setup_Internet));
	ok = session.PlayerRowNodes[5] == &openSlot && session.PlayerRowNodes[6] == &closedSlot
		&& session.PlayerRowNodes[7] == &closedSlot && session.PlayerRowNodes[4] == &openSlot;
	Check("internet: six rows", ok);

	// With a chat: WOL's lists refreshed (the dialog 0x6B ends it before
	// it asks for the list), not the LAN's.
	Check("wol: one second", Run_Reset(3, Setup_Wol));
	Check_Same("wol: hidden from row 3, no LAN list", Tail(3), Hides({3, 4, 5, 6, 7}));
	Check("wol: no list asked", Lists() == 0);
	Check("wol: forced, not now", NetShare::OptionsForcePending);

	// From row 8: no row, nothing hidden; the list and the send all the
	// same.
	Check("from 8: one second", Run_Reset(8, Setup_Lan));
	bool shown = false;
	for (std::string const & line : Events) {
		shown = shown || line.compare(0, 5, "show ") == 0;
	}
	Check("from 8: nothing hidden, the LAN list", !shown && Lists() == 1 && Events.back() == "list cover");
	Check("from 8: rows left", session.PlayerRowNodes[3] == &easySlot && channel->SlotLists == 0);
	Check("from 8: forced, not now", NetShare::OptionsForcePending);

	// The forced send's other half: a call outside the second of the last
	// send sends the options at once (OptionsSentTime moved on), which
	// Send_Game_Options(true, ...) does whatever `now` is.
	Setup_Wol();
	WOL::Chat = nullptr;
	NetShare::OptionsSentTime = Now() + 100000;
	NetShare::OptionsForcePending = false;
	NetShare::Reset_Rows_From(Dialog, 8);
	Check("far from the last send: sent (forced)", NetShare::OptionsSentTime <= Now()
		&& NetShare::OptionsSentTime >= Now() - 1 && !NetShare::OptionsForcePending);
}

} // namespace

int main()
{
	IPXAddressClass::SetProtocol(2);
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	for (NodeNameType & node : Nodes) {
		std::memset(&node, 0, sizeof node);
	}
	std::strcpy(SessionClass::Instance.Handle, "me");
	Install();
	Save_Choices();

	Test_Enable_Name_Combos();
	Test_Set_Row_Kind();
	Test_Reset_Rows_From();

	Standard();
	SessionClass::Instance.MPGameMode = nullptr;
	for (NodeNameType *& node : SessionClass::Instance.PlayerRowNodes) {
		node = nullptr;
	}
	Network_Off();
	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	Platform::DialogItemHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w27b26_lobbyrows: all passed\n");
	return 0;
}
