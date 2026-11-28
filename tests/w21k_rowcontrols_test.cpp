// Wave 21a (lobby pass): the lobby's row controls. The most players of a
// map (NetShare::MapMaxPlayers, 0x5E64C0), rows hidden from one on
// (HideRowsFrom, 0x5EBC00), a row's columns enabled (EnableRow, 0x5E9E70),
// the observer row shown (ShowObserverRow, 0x5EBA00), a rows' text code
// read back (PlaceholderOfCode, 0x5EDFC0), whether the name combos hold
// someone (RowsInUse, 0x5EC880), the map list's selection
// (SelectedMapItem, 0x5E66D0), the netshare copy of the node vector's
// RemoveItem (0x5E23D0), a placeholder code recognised
// (IsPlaceholderCode, 0x5EE100) and the observer choice shown
// (ShowObserverChoice, 0x5EE200), rows shown (ShowRows, 0x5EB7B0), the
// teams reset (ResetRowTeams, 0x5EE510) and the team combos enabled
// (EnableTeamCombos, 0x5EE3A0).
//
// Expected values by hand from the disassembly. The dialog's controls are
// stand-ins: GetDlgItem answers 0x10000 + the id; the calls are followed
// through an event list ("get <id>", "show <id> <command>", "enable <id>
// <flag>" and "count <id>" for CB_GETCOUNT, which each of GDlgSupp's
// selects sends once to its combo). Map files are written next to the
// test (w21k_*.map) and removed after.
// VERIFIES 0x5E64C0
// VERIFIES 0x5EBC00
// VERIFIES 0x5E9E70
// VERIFIES 0x5EBA00
// VERIFIES 0x5EDFC0
// VERIFIES 0x5EC880
// VERIFIES 0x5E66D0
// VERIFIES 0x5E23D0
// VERIFIES 0x5EE100
// VERIFIES 0x5EE200
// VERIFIES 0x5EB7B0
// VERIFIES 0x5EE510
// VERIFIES 0x5EE3A0
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

using V = std::vector<std::string>;
V Events;
bool LogGets = false;
bool LogShows = false;

void Show(char const * what, V const & got)
{
	std::printf("  %s:", what);
	for (std::string const & line : got) {
		std::printf(" [%s]", line.c_str());
	}
	std::printf("\n");
}

void Check_Events(char const * what, V const & expected)
{
	if (Events != expected) {
		Check(what, false);
		Show("got", Events);
		Show("expected", expected);
	}
}

// --- the dialog's controls ----------------------------------------------------

char dialogWindow = 0;
void * const Dialog = &dialogWindow;
char mapWindow = 0;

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
std::map<int, std::intptr_t> CurSel;              // -1 when not set
std::map<int, bool> Visible;                      // a control not listed is visible
std::map<int, int> Enabled;
void * LastDialog = nullptr;
std::vector<int> Missing; // controls the dialog does not have

std::string Narrow(WideChar const * text)
{
	if (text == nullptr) {
		return "(null)";
	}
	std::string out;
	for (; *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) {
		LastDialog = dialog;
		if (LogGets) {
			Events.push_back("get " + Id(id));
		}
		for (int missing : Missing) {
			if (missing == id) {
				return static_cast<void *>(nullptr);
			}
		}
		return WindowOf(id);
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		int const id = IdOf(window);
		if (LogShows) {
			Events.push_back("show " + Id(id) + " " + std::to_string(command));
		}
		bool const was = Visible.count(id) == 0 || Visible[id];
		Visible[id] = command != 0;
		return was ? 1 : 0;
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
		std::vector<std::intptr_t> & items = Combos[id];
		switch (message) {
		case 0x14B: // CB_RESETCONTENT
			items.clear();
			CurSel[id] = -1;
			return 0;
		case 0x4C2:
			items.push_back(0);
			return static_cast<std::intptr_t>(items.size()) - 1;
		case 0x151: // CB_SETITEMDATA
			if (wParam < items.size()) {
				items[wParam] = lParam;
			}
			return 0;
		case 0x146: // CB_GETCOUNT
			Events.push_back("count " + Id(id));
			return static_cast<std::intptr_t>(items.size());
		case 0x150: // CB_GETITEMDATA
			return wParam < items.size() ? items[wParam] : -1;
		case 0x14E: // CB_SETCURSEL
			CurSel[id] = static_cast<std::intptr_t>(wParam);
			return 0;
		case 0x147: // CB_GETCURSEL
		case 0x188: // LB_GETCURSEL
			return CurSel.count(id) != 0 ? CurSel[id] : -1;
		case 0xF1: // BM_SETCHECK
			Events.push_back("check " + Id(id) + " " + std::to_string(wParam));
			return 0;
		case 0x4B2:
			Events.push_back("text " + Id(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 0;
		default:
			return 0;
		}
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int) {
		Events.push_back("redraw " + Id(IdOf(window)));
		return 1;
	};
}

// --- the game mode ----------------------------------------------------------

struct Mode : MPGameModeClass
{
	int Most = -1;
	int Slot11 = -2;
	int Slot12 = -2;
	int Calls11 = 0;

	int vt_entry_98() override { return Most; }
	int vt_entry_2C() override
	{
		++Calls11;
		return Slot11;
	}
	int vt_entry_30() override { return Slot12; }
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

// --- the rows -----------------------------------------------------------------

NodeNameType host{};
NodeNameType guest{};
NodeNameType watcher{}; // a player marked an observer (SpectatorFlag -1)
NodeNameType spare{};   // a player standing in for an empty row (see Team_Rows)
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

void Set_Player(NodeNameType & node, int country)
{
	node = NodeNameType{};
	node.Country = country;
	node.InitialCountry = -1;
}

void Standard()
{
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	Set_Player(host, 1);
	Set_Player(guest, 0);
	Set_Player(watcher, -3);
	watcher.SpectatorFlag = 0xFFFFFFFFu;
	SessionClass & session = SessionClass::Instance;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = nullptr;
	}
	session.GameMode = 0;
	session.MPGameMode = nullptr;
	session.Config.ScenarioIndex = -1;
	session.ScenarioMaxPlayers = 0;
	NetShare::ObserverRow = -1;
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	Combos.clear();
	CurSel.clear();
	Visible.clear();
	Enabled.clear();
	Events.clear();
	LogGets = false;
	LogShows = false;
}

// --- map files ------------------------------------------------------------------

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

void RemoveFile(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

char const * const MapNames[2] = {"w21k_six.map", "w21k_five.map"};
std::vector<MultiMission> MapEntries(2);
std::vector<MultiMission *> MapItems;

// Two maps: [RandomMap] NumPlayers 6, and 5.
void Write_Maps()
{
	WriteText(MapNames[0], "[RandomMap]\nNumPlayers=6\n");
	WriteText(MapNames[1], "[RandomMap]\nNumPlayers=5\n");
	MapItems.clear();
	for (int i = 0; i < 2; ++i) {
		std::strcpy(MapEntries[static_cast<std::size_t>(i)].FileName, MapNames[i]);
		MapItems.push_back(&MapEntries[static_cast<std::size_t>(i)]);
	}
	DynamicVectorClass<MultiMission *> & list = SessionClass::Instance.MultiMission;
	list.Items = MapItems.data();
	list.Count = 2;
}

void Remove_Maps()
{
	DynamicVectorClass<MultiMission *> & list = SessionClass::Instance.MultiMission;
	list.Items = nullptr;
	list.Count = 0;
	for (char const * name : MapNames) {
		RemoveFile(name);
	}
}

// --- 0x5E64C0 ---------------------------------------------------------------------

void TestMaxPlayers()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	Mode mode;
	CheckIs("max: no map, 8", NetShare::MapMaxPlayers(-1), 8);
	mode.Most = 2;
	session.MPGameMode = &mode;
	CheckIs("max: no map, 8 whatever the mode", NetShare::MapMaxPlayers(-1), 8);
	session.MPGameMode = nullptr;
	CheckIs("max: past the list, MapPlayerCount's 0", NetShare::MapMaxPlayers(5), 0);

	Write_Maps();
	CheckIs("max: the map's count", NetShare::MapMaxPlayers(0), 6);
	session.MPGameMode = &mode;
	mode.Most = 4;
	CheckIs("max: lowered to the mode's slot 38", NetShare::MapMaxPlayers(0), 4);
	mode.Most = 7;
	CheckIs("max: slot 38 above the map's: the map's", NetShare::MapMaxPlayers(0), 6);
	mode.Most = -1;
	CheckIs("max: slot 38 -1: the map's", NetShare::MapMaxPlayers(0), 6);
	session.GameMode = 4;
	CheckIs("max: internet game, neither", NetShare::MapMaxPlayers(1), 5);
	WOL::GameFlags = 0x100;
	CheckIs("max: team-locked, made even", NetShare::MapMaxPlayers(1), 4);
	WOL::GameFlags = 0;
	WOL::GameTournament = 1;
	CheckIs("max: tournament, 2", NetShare::MapMaxPlayers(1), 2);
	session.GameMode = 3;
	CheckIs("max: the tournament flag outside an internet game", NetShare::MapMaxPlayers(1), 5);
	Remove_Maps();
	Standard();
}

// --- 0x5EBC00 ---------------------------------------------------------------------

V Hide_Row(int row)
{
	int const ids[7] = {0x6D2 + row, 0x411 + row, GDlgSupp::ControlEId(row), GDlgSupp::ControlAId(row),
		GDlgSupp::ControlBId(row), GDlgSupp::ControlCId(row), GDlgSupp::ControlDId(row)};
	V events;
	for (int id : ids) {
		events.push_back("get " + Id(id));
	}
	for (int id : ids) {
		events.push_back("show " + Id(id) + " 0");
	}
	return events;
}

V Join(V first, V const & rest)
{
	first.insert(first.end(), rest.begin(), rest.end());
	return first;
}

void TestHide()
{
	Standard();
	LogGets = LogShows = true;
	NetShare::ObserverRow = 6;
	NetShare::HideRowsFrom(Dialog, 5);
	Check_Events("hide: rows 5 and 7, the observer row skipped", Join(Hide_Row(5), Hide_Row(7)));
	Check("hide: on the dialog", LastDialog == Dialog);
	Events.clear();
	NetShare::ObserverRow = -1;
	NetShare::HideRowsFrom(Dialog, 7);
	Check_Events("hide: row 7 only", Hide_Row(7));
	Events.clear();
	NetShare::HideRowsFrom(Dialog, 8);
	Check_Events("hide: from 8, nothing", {});
	Standard();
}

// --- 0x5E9E70 ---------------------------------------------------------------------

// Columns A of every row hold every side (-3 .. 9 but -1), so that the
// side selected shows as the combo's selection.
void Fill_Sides()
{
	for (int row = 0; row < 8; ++row) {
		std::vector<std::intptr_t> & items = Combos[GDlgSupp::ControlAId(row)];
		for (int side = -3; side <= 9; ++side) {
			if (side != -1) {
				items.push_back(side);
			}
		}
	}
}

void Hide_All(int row)
{
	Visible[GDlgSupp::ControlAId(row)] = false;
	Visible[GDlgSupp::ControlBId(row)] = false;
	Visible[GDlgSupp::ControlCId(row)] = false;
	Visible[GDlgSupp::ControlDId(row)] = false;
}

V Counts(int row)
{
	return {"count " + Id(GDlgSupp::ControlAId(row)), "count " + Id(GDlgSupp::ControlBId(row)),
		"count " + Id(GDlgSupp::ControlCId(row)), "count " + Id(GDlgSupp::ControlDId(row))};
}

V Enables(int row, int a, int b, int c, int d)
{
	return {"enable " + Id(GDlgSupp::ControlAId(row)) + " " + std::to_string(a),
		"enable " + Id(GDlgSupp::ControlBId(row)) + " " + std::to_string(b),
		"enable " + Id(GDlgSupp::ControlCId(row)) + " " + std::to_string(c),
		"enable " + Id(GDlgSupp::ControlDId(row)) + " " + std::to_string(d)};
}

bool Shown(int row, bool b, bool c, bool d)
{
	return Visible[GDlgSupp::ControlBId(row)] == b && Visible[GDlgSupp::ControlCId(row)] == c
		&& Visible[GDlgSupp::ControlDId(row)] == d && !Visible[GDlgSupp::ControlAId(row)];
}

void TestEnable()
{
	SessionClass & session = SessionClass::Instance;
	Mode mode;
	mode.AlliesAllowed = true;

	{
		// The open observer row: side -3 (item 0), -2 elsewhere; A
		// disabled; B, C, D disabled and hidden (shown before).
		Standard();
		Fill_Sides();
		NetShare::ObserverRow = 7;
		session.PlayerRowNodes[7] = &observerSlot;
		NetShare::EnableRow(Dialog, 7, true);
		Check_Events("enable: observer row", Join(Counts(7), Enables(7, 0, 0, 0, 0)));
		CheckIs("enable: observer row: side -3", CurSel[GDlgSupp::ControlAId(7)], 0);
		Check("enable: observer row: B to D hidden", !Visible[GDlgSupp::ControlBId(7)]
			&& !Visible[GDlgSupp::ControlCId(7)] && !Visible[GDlgSupp::ControlDId(7)]);
	}
	{
		// A player marked an observer's on the observer row: the same.
		Standard();
		Fill_Sides();
		NetShare::ObserverRow = 3;
		session.PlayerRowNodes[3] = &watcher;
		NetShare::EnableRow(Dialog, 3, true);
		Check_Events("enable: an observer's row", Join(Counts(3), Enables(3, 0, 0, 0, 0)));
	}
	{
		// Quirk kept: row 0 as the observer row is an observer's whatever
		// it holds.
		Standard();
		Fill_Sides();
		NetShare::ObserverRow = 0;
		session.PlayerRowNodes[0] = &host;
		NetShare::EnableRow(Dialog, 0, true);
		Check_Events("enable: observer row 0 holding a player", Join(Counts(0), Enables(0, 0, 0, 0, 0)));
	}
	if constexpr (Fixes::Enabled) {
		// An empty observer row: the executable reads its null node's
		// SpectatorFlag; with the fix it is not an observer's, the row as
		// any other (no map: 8 players, row 3 shown).
		Standard();
		Fill_Sides();
		Hide_All(3);
		NetShare::ObserverRow = 3;
		NetShare::EnableRow(Dialog, 3, true);
		Check_Events("enable: empty observer row (fix)", Enables(3, 1, 1, 1, 1));
		Check("enable: empty observer row: shown (fix)", Shown(3, true, true, true));
	}
	{
		// A player's row, enabled, no game mode: all four, shown.
		Standard();
		Fill_Sides();
		Hide_All(2);
		session.PlayerRowNodes[2] = &host;
		NetShare::EnableRow(Dialog, 2, true);
		Check_Events("enable: a row", Enables(2, 1, 1, 1, 1));
		Check("enable: a row: B, C, D shown, A not", Shown(2, true, true, true));
		// A game mode that allows allies: the same; one that does not:
		// column D disabled.
		Events.clear();
		session.MPGameMode = &mode;
		NetShare::EnableRow(Dialog, 2, true);
		Check_Events("enable: allies allowed", Enables(2, 1, 1, 1, 1));
		Events.clear();
		mode.AlliesAllowed = false;
		NetShare::EnableRow(Dialog, 2, true);
		Check_Events("enable: no allies: D disabled", Enables(2, 1, 1, 1, 0));
		mode.AlliesAllowed = true;
	}
	{
		// Disabled: -2 selected in all four first (side -2: item 1).
		Standard();
		Fill_Sides();
		Hide_All(2);
		session.PlayerRowNodes[2] = &host;
		NetShare::EnableRow(Dialog, 2, false);
		Check_Events("enable: disabled", Join(Counts(2), Enables(2, 0, 0, 0, 0)));
		CheckIs("enable: disabled: side -2", CurSel[GDlgSupp::ControlAId(2)], 1);
		Check("enable: disabled: still shown within the players", Shown(2, true, true, true));
	}
	{
		// The map's players decide the rows shown: 5 (the second map).
		Standard();
		Write_Maps();
		Fill_Sides();
		session.Config.ScenarioIndex = 1;
		for (int row = 0; row < 8; ++row) {
			Hide_All(row);
		}
		NetShare::EnableRow(Dialog, 4, true);
		NetShare::EnableRow(Dialog, 5, true);
		Check("enable: map of 5: row 4 shown", Shown(4, true, true, true));
		Check("enable: map of 5: row 5 not", Shown(5, false, false, false));
		CheckIs("enable: map of 5: row 5 still enabled", Enabled[GDlgSupp::ControlBId(5)], 1);
		// Observer row 0: one row further (6 below 7).
		NetShare::ObserverRow = 0;
		NetShare::EnableRow(Dialog, 5, true);
		NetShare::EnableRow(Dialog, 6, true);
		Check("enable: observer row 0: row 5 shown", Shown(5, true, true, true));
		Check("enable: observer row 0: row 6 not", Shown(6, false, false, false));
		// The observer row is shown past the players (holding a player).
		NetShare::ObserverRow = 7;
		session.PlayerRowNodes[7] = &guest;
		NetShare::EnableRow(Dialog, 7, true);
		Check("enable: the observer row past the players: shown", Shown(7, true, true, true));
		// A team-locked internet game: D not shown.
		session.GameMode = 4;
		WOL::GameFlags = 0x100;
		NetShare::ObserverRow = -1;
		NetShare::EnableRow(Dialog, 1, true);
		Check("enable: team-locked: D not shown", Shown(1, true, true, false));
		Remove_Maps();
	}
	Standard();
}

// --- 0x5EBA00 ---------------------------------------------------------------------

V Observer_Events(int row, bool observer, bool teams)
{
	int const accept = 0x6D2 + row;
	int const name = 0x411 + row;
	int const e = GDlgSupp::ControlEId(row);
	int const a = GDlgSupp::ControlAId(row);
	int const b = GDlgSupp::ControlBId(row);
	int const c = GDlgSupp::ControlCId(row);
	int const d = GDlgSupp::ControlDId(row);
	V events = {"get " + Id(accept), "get " + Id(name), "get " + Id(e), "get " + Id(b), "get " + Id(a),
		"get " + Id(c), "get " + Id(d), "show " + Id(accept) + " 5", "show " + Id(name) + " 5",
		"show " + Id(e) + " 5"};
	if (observer) {
		events.push_back("show " + Id(b) + " 0");
		events.push_back("show " + Id(c) + " 0");
		events.push_back("show " + Id(d) + " 0");
	} else {
		events.push_back("show " + Id(b) + " 5");
		events.push_back("show " + Id(c) + " 5");
		if (teams) {
			events.push_back("show " + Id(d) + " 5");
		}
	}
	events.push_back("show " + Id(a) + " 5");
	return events;
}

void TestObserverRow()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	LogGets = LogShows = true;
	NetShare::ShowObserverRow(Dialog);
	Check_Events("observer row: none", {});

	// Row 0: the session's ScenarioMaxPlayers (6) instead; a player there.
	NetShare::ObserverRow = 0;
	session.ScenarioMaxPlayers = 6;
	session.PlayerRowNodes[6] = &guest;
	NetShare::ShowObserverRow(Dialog);
	Check_Events("observer row 0: row 6, a player's", Observer_Events(6, false, true));
	Events.clear();
	session.ScenarioMaxPlayers = 8;
	NetShare::ShowObserverRow(Dialog);
	Check_Events("observer row 0, 8 players: nothing", {});

	// Row 7 holding the open observer placeholder; a player marked an
	// observer's; the open placeholder marked so (not: a placeholder).
	NetShare::ObserverRow = 7;
	session.PlayerRowNodes[7] = &observerSlot;
	Events.clear();
	NetShare::ShowObserverRow(Dialog);
	Check_Events("observer row 7: the open observer", Observer_Events(7, true, true));
	session.PlayerRowNodes[7] = &watcher;
	Events.clear();
	NetShare::ShowObserverRow(Dialog);
	Check_Events("observer row 7: an observer", Observer_Events(7, true, true));
	openSlot.SpectatorFlag = 0xFFFFFFFFu;
	session.PlayerRowNodes[7] = &openSlot;
	Events.clear();
	NetShare::ShowObserverRow(Dialog);
	Check_Events("observer row 7: the open placeholder", Observer_Events(7, false, true));
	openSlot.SpectatorFlag = 0;
	// Empty: not an observer's.
	session.PlayerRowNodes[7] = nullptr;
	Events.clear();
	NetShare::ShowObserverRow(Dialog);
	Check_Events("observer row 7: empty", Observer_Events(7, false, true));
	// A team-locked internet game: D not shown for a player's row.
	session.PlayerRowNodes[7] = &guest;
	session.GameMode = 4;
	WOL::GameFlags = 0x100;
	Events.clear();
	NetShare::ShowObserverRow(Dialog);
	Check_Events("observer row 7: team-locked", Observer_Events(7, false, false));
	Standard();
}

// --- 0x5EDFC0 ---------------------------------------------------------------------

void TestCodes()
{
	Standard();
	struct Case
	{
		char16_t const * Text;
		NodeNameType * Node;
	};
	Case const cases[] = {{u"@Open@", &openSlot}, {u"@Closed@", &closedSlot}, {u"@Waiting@", &waitingSlot},
		{u"@EasyAI@", &easySlot}, {u"@MediumAI@", &normalSlot}, {u"@HardAI@", &hardSlot},
		{u"@OpenObserver@", &observerSlot}, {u"@open@", nullptr}, {u"@NormalAI@", nullptr}, {u"Host", nullptr},
		{u"", nullptr}, {u"Ā@Open@", nullptr}};
	for (Case const & entry : cases) {
		WideWstring const code(entry.Text);
		std::string what = "code: ";
		for (char16_t const * c = entry.Text; *c != 0; ++c) {
			what += static_cast<char>(*c);
		}
		Check(what.c_str(), NetShare::PlaceholderOfCode(code) == entry.Node);
	}
	// The round trip through PlaceholderCode.
	NodeNameType * const nodes[7] = {&openSlot, &closedSlot, &waitingSlot, &easySlot, &normalSlot, &hardSlot,
		&observerSlot};
	bool same = true;
	for (NodeNameType * node : nodes) {
		WideWstring wide;
		wide.FromNarrow(NetShare::PlaceholderCode(node));
		same = same && NetShare::PlaceholderOfCode(wide) == node;
	}
	Check("code: the round trip", same);
	// A null string is narrowable; its narrow form "" is no code.
	WideWstring const empty;
	Check("code: null string", NetShare::PlaceholderOfCode(empty) == nullptr);
}

// --- 0x5EC880 ---------------------------------------------------------------------

// Row `row`'s name combo holds `node` (selected) after an item of its own.
void Put(int row, NodeNameType * node)
{
	Combos[0x411 + row] = {Data(&closedSlot), Data(node)};
	CurSel[0x411 + row] = 1;
}

void TestInUse()
{
	SessionClass & session = SessionClass::Instance;
	Mode mode;
	Standard();
	// Nothing selected anywhere (CB_ERR): none.
	Check("in use: nothing selected", !NetShare::RowsInUse(Dialog, 0, false, false));
	Check("in use: on the dialog", LastDialog == Dialog);
	// Placeholders only: none.
	Put(0, &openSlot);
	Put(1, &closedSlot);
	Put(2, &waitingSlot);
	Put(3, &observerSlot);
	Check("in use: placeholders", !NetShare::RowsInUse(Dialog, 0, false, false));

	// A computer before the start row: with a game mode and not ignored.
	Put(1, &easySlot);
	Check("in use: a computer, no mode", !NetShare::RowsInUse(Dialog, 4, false, false));
	session.MPGameMode = &mode;
	Check("in use: a computer before the start", NetShare::RowsInUse(Dialog, 4, false, false));
	Check("in use: a computer ignored", !NetShare::RowsInUse(Dialog, 4, true, false));
	// From the start row a computer counts even when ignored (its
	// placeholder's country is 0, not -3).
	Check("in use: a computer from the start, ignored", NetShare::RowsInUse(Dialog, 1, true, false));
	Put(1, &closedSlot);

	// A player: from the start row only.
	Put(5, &guest);
	Check("in use: a player from the start", NetShare::RowsInUse(Dialog, 5, true, true));
	Check("in use: a player before the start", !NetShare::RowsInUse(Dialog, 6, false, false));
	// Observer row 0: one row further.
	NetShare::ObserverRow = 0;
	Check("in use: observer row 0, a player on the start row", !NetShare::RowsInUse(Dialog, 5, false, false));
	Check("in use: observer row 0, the row before", NetShare::RowsInUse(Dialog, 4, false, false));
	NetShare::ObserverRow = -1;
	Put(5, &closedSlot);

	// An observer (country -3): with a game mode and not ignored.
	Put(6, &watcher);
	Check("in use: an observer", NetShare::RowsInUse(Dialog, 2, true, false));
	Check("in use: an observer ignored", !NetShare::RowsInUse(Dialog, 2, false, true));
	session.MPGameMode = nullptr;
	Check("in use: an observer, no mode", !NetShare::RowsInUse(Dialog, 2, false, false));
	Standard();
}

// --- 0x5E66D0 ---------------------------------------------------------------------

void TestMapItem()
{
	Standard();
	NetShare::MapDialog = &mapWindow;
	CheckIs("map item: none selected", NetShare::SelectedMapItem(), -1);
	CurSel[0x553] = 4;
	CheckIs("map item: list 0x553's selection", NetShare::SelectedMapItem(), 4);
	Check("map item: of the map dialog", LastDialog == &mapWindow);
	NetShare::MapDialog = nullptr;
}

// --- 0x5E23D0 ---------------------------------------------------------------------

void TestRemove()
{
	DynamicVectorClass<NodeNameType *> nodes;
	nodes.AddItem(&host);
	nodes.AddItem(&guest);
	nodes.AddItem(&watcher);
	Check("remove: the middle", nodes.RemoveItem(1) && nodes.Count == 2 && nodes.Items[0] == &host
		&& nodes.Items[1] == &watcher);
	Check("remove: past the count", !nodes.RemoveItem(2) && nodes.Count == 2);
	Check("remove: the last", nodes.RemoveItem(1) && nodes.Count == 1 && nodes.Items[0] == &host);
}

// --- 0x5EE100 ---------------------------------------------------------------------

void TestIsCode()
{
	for (char const * code : {"@Open@", "@Closed@", "@Waiting@", "@EasyAI@", "@MediumAI@", "@HardAI@",
			 "@OpenObserver@"}) {
		Check(code, NetShare::IsPlaceholderCode(Wstring(code)));
	}
	for (char const * text : {"@open@", "@NormalAI@", "Open", "", "@Open@ "}) {
		Check(text, !NetShare::IsPlaceholderCode(Wstring(text)));
	}
	Check("is code: a null string", !NetShare::IsPlaceholderCode(Wstring()));
}

// --- 0x5EE200 ---------------------------------------------------------------------

void Load_Strings()
{
	// Sorted as _stricmp sorts them (the table is searched with bsearch).
	static char const * const labels[3] = {"GUI:Join", "GUI:JoinGame", "GUI:Observe"};
	static char16_t const * const texts[3] = {u"join", u"join game", u"observe"};
	StringTable::Labels = new CSFLabel[3]{};
	StringTable::Values = new WideChar *[3];
	StringTable::ExtraValues = new char *[3];
	for (int i = 0; i < 3; ++i) {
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
	StringTable::LabelCount = 3;
	StringTable::ValueCount = 3;
	StringTable::IsLoaded = true;
}

void TestObserverChoice()
{
	Standard();
	Load_Strings();
	BSurface on(2, 2);
	BSurface off(2, 2);
	PCX::Entry entry;
	entry.Surface = &on;
	PCX::Instance.Pictures.Insert(Wstring("wolob.pcx"), entry);
	entry.Surface = &off;
	PCX::Instance.Pictures.Insert(Wstring("wolnob.pcx"), entry);
	OwnerDraw::Dialogs.Insert(WindowOf(0x75F), OwnerDrawDialogElement{});
	auto picture = [] { return OwnerDraw::Dialogs.Find(WindowOf(0x75F))->ControlImage; };
	// SetStaticPCX redraws the picture's control (0x75F, "redraw 1887").

	NetShare::ShowObserverChoice(nullptr);
	Check_Events("observer choice: no dialog", {});

	Game::ObserverMode = 1;
	NetShare::ShowObserverChoice(Dialog);
	Check_Events("observer choice: observing", {"check 1888 1", "redraw 1887", "text 1741 observe", "redraw 1741",
		"text 1581 observe", "redraw 1581"});
	Check("observer choice: observing: wolob.pcx", picture() == &on);

	Events.clear();
	Game::ObserverMode = 0;
	NetShare::ShowObserverChoice(Dialog);
	Check_Events("observer choice: joining", {"check 1888 0", "redraw 1887", "text 1741 join", "redraw 1741", "text 1581 join",
		"redraw 1581"});
	Check("observer choice: joining: wolnob.pcx", picture() == &off);

	// The dialog pushed with 0x113: GUI:JoinGame on the button.
	UI::DialogStack[0] = UI::DialogStackEntry{Dialog, 0x113};
	UI::DialogCount = 1;
	Events.clear();
	NetShare::ShowObserverChoice(Dialog);
	Check_Events("observer choice: the 0x113 dialog", {"check 1888 0", "redraw 1887", "text 1741 join", "redraw 1741",
		"text 1581 join game", "redraw 1581"});
	UI::DialogStack[0] = UI::DialogStackEntry{};
	UI::DialogCount = 0;

	// Controls missing: their steps left out.
	Missing = {0x760, 0x62D};
	Events.clear();
	NetShare::ShowObserverChoice(Dialog);
	Check_Events("observer choice: no box, no button", {"redraw 1887", "text 1741 join", "redraw 1741"});
	Missing = {0x6CD};
	Events.clear();
	Game::ObserverMode = 2;
	NetShare::ShowObserverChoice(Dialog);
	Check_Events("observer choice: no label", {"check 1888 1", "redraw 1887", "text 1581 observe", "redraw 1581"});
	Missing.clear();
	Game::ObserverMode = 0;

	PCX::Instance.Pictures.Remove(Wstring("wolob.pcx"), &entry);
	PCX::Instance.Pictures.Remove(Wstring("wolnob.pcx"), &entry);
	OwnerDrawDialogElement element;
	OwnerDraw::Dialogs.Remove(WindowOf(0x75F), &element);
	Standard();
}

// --- 0x5EB7B0 ---------------------------------------------------------------------

void TestShowRows()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	LogGets = LogShows = true;
	session.PlayerRowNodes[0] = &guest;
	session.PlayerRowNodes[1] = &watcher;
	session.PlayerRowNodes[6] = &observerSlot;
	session.PlayerRowNodes[7] = &host;
	NetShare::ShowRows(Dialog, 6, 5);
	Check_Events("rows: 6 and 7 (cut at 8)", Join(Observer_Events(6, true, true), Observer_Events(7, false, true)));
	Events.clear();
	// A negative first row counts as 0; the count is added after.
	NetShare::ShowRows(Dialog, -3, 2);
	Check_Events("rows: from -3, 2: rows 0 and 1", Join(Observer_Events(0, false, true),
		Observer_Events(1, true, true)));
	Events.clear();
	NetShare::ShowRows(Dialog, 2, 0);
	Check_Events("rows: none", {});
	// The observer row is not skipped; team-locked: no D.
	NetShare::ObserverRow = 7;
	session.GameMode = 4;
	WOL::GameFlags = 0x100;
	NetShare::ShowRows(Dialog, 7, 1);
	Check_Events("rows: team-locked", Observer_Events(7, false, false));
	Standard();
}

// --- 0x5EE510 and 0x5EE3A0 ---------------------------------------------------------

// The lobby rows of the team tests: 0 the guest, 1 an easy computer, 2
// the host, 3 a spare player (the executable writes through an empty
// row's null node: the fix's empty row is checked apart; a player's row
// gives the same events and values), 4 open, 5 closed, 6 waiting, 7 the
// open observer. Column D combos hold the teams -2 .. 3.
void Team_Rows()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	spare = NodeNameType{};
	NodeNameType * const rows[8] = {&guest, &easySlot, &host, &spare, &openSlot, &closedSlot, &waitingSlot,
		&observerSlot};
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = rows[row];
		session.Config.AISlots.Allies[row] = 9;
		std::vector<std::intptr_t> & items = Combos[GDlgSupp::ControlDId(row)];
		for (int team = -2; team <= 3; ++team) {
			items.push_back(team);
		}
	}
	for (NodeNameType * node : {&guest, &host, &waitingSlot, &observerSlot, &openSlot, &closedSlot, &easySlot}) {
		node->Team = 7;
		node->InitialTeam = -1;
	}
	std::strcpy(session.Handle, "Host");
	std::memcpy(Game::NetworkText, u"Host", sizeof u"Host");
	session.OwnRow = 2;
	UI::DialogStack[0] = UI::DialogStackEntry{Dialog, 0xC9};
	UI::DialogCount = 1;
}

void End_Team_Rows()
{
	UI::DialogStack[0] = UI::DialogStackEntry{};
	UI::DialogCount = 0;
	Standard();
}

std::string Allies()
{
	std::string out;
	for (int value : SessionClass::Instance.Config.AISlots.Allies) {
		out += std::to_string(value) + ",";
	}
	return out;
}

// The team selected in row `row`'s column D combo (its item's data).
std::intptr_t Team_Shown(int row)
{
	int const id = GDlgSupp::ControlDId(row);
	std::intptr_t const index = CurSel.count(id) != 0 ? CurSel[id] : -1;
	return index < 0 ? -9 : Combos[id][static_cast<std::size_t>(index)];
}

void TestResetTeams()
{
	Mode mode;
	mode.Slot11 = 1;
	mode.Slot12 = 3;
	SessionClass & session = SessionClass::Instance;

	// Every row: computers slot 12, the others slot 11; the players'
	// (and the waiting placeholder's) nodes get the team.
	Team_Rows();
	session.MPGameMode = &mode;
	NetShare::ResetRowTeams(-1);
	CheckIs("reset: Allies", Allies() == "1,3,1,1,1,1,1,1," ? 1 : 0, 1);
	Check("reset: the teams selected", Team_Shown(0) == 1 && Team_Shown(1) == 3 && Team_Shown(2) == 1
		&& Team_Shown(3) == 1 && Team_Shown(4) == 1 && Team_Shown(5) == 1 && Team_Shown(6) == 1
		&& Team_Shown(7) == 1);
	Check("reset: the players' nodes", guest.GetTeam() == 1 && host.GetTeam() == 1 && waitingSlot.GetTeam() == 1);
	Check("reset: the placeholders' nodes kept", openSlot.Team == 7 && closedSlot.Team == 7
		&& observerSlot.Team == 7 && easySlot.Team == 7);
	// Slot 11 three times for a player's row, twice for the open, closed
	// and open observer rows: 3 x 4 + 2 x 3.
	CheckIs("reset: slot 11 calls", mode.Calls11, 18);
	// An empty row (null node): the executable calls SetTeam through null.
	if constexpr (Fixes::Enabled) {
		Team_Rows();
		session.PlayerRowNodes[3] = nullptr;
		session.MPGameMode = &mode;
		NetShare::ResetRowTeams(-1);
		Check("reset: an empty row's node not written (fix)", Allies() == "1,3,1,1,1,1,1,1," && Team_Shown(3) == 1
			&& guest.GetTeam() == 1);
	}

	// One row; 8 means every row; a row without its control is skipped.
	Team_Rows();
	session.MPGameMode = &mode;
	NetShare::ResetRowTeams(1);
	Check("reset: row 1 only", Allies() == "9,3,9,9,9,9,9,9," && Team_Shown(0) == -9 && guest.Team == 7);
	Missing = {GDlgSupp::ControlDId(2)};
	NetShare::ResetRowTeams(8);
	Check("reset: 8, row 2 without its control", Allies() == "1,3,9,1,1,1,1,1," && host.Team == 7
		&& guest.GetTeam() == 1);
	Missing.clear();

	// No game mode, or no lobby dialog: nothing.
	Team_Rows();
	NetShare::ResetRowTeams(-1);
	Check("reset: no mode", Allies() == "9,9,9,9,9,9,9,9," && guest.Team == 7);
	session.MPGameMode = &mode;
	UI::DialogCount = 0;
	NetShare::ResetRowTeams(-1);
	Check("reset: no dialog", Allies() == "9,9,9,9,9,9,9,9," && guest.Team == 7);
	End_Team_Rows();
}

std::string D(int row, int enable)
{
	return "enable " + Id(GDlgSupp::ControlDId(row)) + " " + std::to_string(enable);
}

void TestEnableTeams()
{
	Mode mode;
	SessionClass & session = SessionClass::Instance;

	// The host, allies allowed: the computer's and its own combo on, the
	// open and closed rows' off.
	Team_Rows();
	mode.AlliesAllowed = true;
	session.MPGameMode = &mode;
	NetShare::EnableTeamCombos();
	Check_Events("teams: host, allies", {D(1, 1), D(2, 1), D(4, 0), D(5, 0)});
	Check("teams: host, allies: nothing written", Allies() == "9,9,9,9,9,9,9,9," && guest.Team == 7);

	// No game mode: allies allowed.
	Events.clear();
	session.MPGameMode = nullptr;
	NetShare::EnableTeamCombos();
	Check_Events("teams: no mode", {D(1, 1), D(2, 1), D(4, 0), D(5, 0)});

	// The host, no allies: the combos off, the computer's Allies -2, every
	// other node's team -2 (not the open and closed placeholders').
	Events.clear();
	mode.AlliesAllowed = false;
	session.MPGameMode = &mode;
	NetShare::EnableTeamCombos();
	Check_Events("teams: host, no allies", {D(1, 0), D(2, 0), D(4, 0), D(5, 0)});
	Check("teams: host, no allies: the computer's Allies", Allies() == "9,-2,9,9,9,9,9,9,");
	Check("teams: host, no allies: the teams", guest.GetTeam() == -2 && host.GetTeam() == -2
		&& waitingSlot.GetTeam() == -2 && observerSlot.GetTeam() == -2);
	Check("teams: host, no allies: open, closed, computer kept", openSlot.Team == 7 && closedSlot.Team == 7
		&& easySlot.Team == 7);
	// An empty row (null node): the executable calls SetTeam(-2) through
	// null.
	if constexpr (Fixes::Enabled) {
		Team_Rows();
		session.PlayerRowNodes[3] = nullptr;
		mode.AlliesAllowed = false;
		session.MPGameMode = &mode;
		Events.clear();
		NetShare::EnableTeamCombos();
		Check_Events("teams: an empty row passed over (fix)", {D(1, 0), D(2, 0), D(4, 0), D(5, 0)});
		Check("teams: an empty row: the others written (fix)", guest.GetTeam() == -2 && host.GetTeam() == -2);
	}

	// A guest (its own row 0), no allies: its own combo off, the
	// computer's row as a player's; nothing written.
	Team_Rows();
	std::strcpy(session.Handle, "Guest");
	session.OwnRow = 0;
	mode.AlliesAllowed = false;
	session.MPGameMode = &mode;
	NetShare::EnableTeamCombos();
	Check_Events("teams: guest, no allies", {D(0, 0), D(4, 0), D(5, 0)});
	Check("teams: guest: nothing written", Allies() == "9,9,9,9,9,9,9,9," && guest.Team == 7 && host.Team == 7);

	// No lobby dialog: nothing.
	Team_Rows();
	UI::DialogCount = 0;
	NetShare::EnableTeamCombos();
	Check_Events("teams: no dialog", {});
	End_Team_Rows();
}

} // namespace

int main()
{
	Install();
	TestMaxPlayers();
	TestHide();
	TestEnable();
	TestObserverRow();
	TestCodes();
	TestInUse();
	TestMapItem();
	TestRemove();
	TestIsCode();
	TestObserverChoice();
	TestShowRows();
	TestResetTeams();
	TestEnableTeams();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
