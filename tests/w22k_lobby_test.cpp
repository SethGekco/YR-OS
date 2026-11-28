// Wave 22a (lobby pass): the lobby's rows and options. A row's name combo
// changed (NetShare::Row_Node_Changed, 0x5EC9F0), the scenario chosen
// (Choose_Scenario, 0x5E7BF0), the kept options applied to the lobby
// (Apply_Session_Options, 0x5ED5A0), the jump into Refresh_Player_List
// (0x5DAFD0), the own acceptance withdrawn (Withdraw_Accept, 0x5E3AB0),
// the options shown (Show_Game_Options, 0x5E3010) and the preview fetched
// (Fetch_Preview, 0x5E74E0), the message box (Message_Box, 0x5E2CD0, its
// dialog a stand-in window, the modal run ended by the service) and its
// procedure (0x5E2E40, not in the ledger).
//
// Expected values by hand from the pseudocode and the disassembly (no
// Python model). The dialog's controls are stand-ins: GetDlgItem answers
// 0x10000 + the id; the calls are followed through an event list
// ("enable <id> <flag>", "check <id> <state>", "redraw <id>", "msg <id>
// <message> <wParam> <lParam>" for the slider and button messages). Map
// files are written in this test's own directory (w22k_lobby.d).
// VERIFIES 0x5EC9F0
// VERIFIES 0x5E7BF0
// VERIFIES 0x5ED5A0
// VERIFIES 0x5DAFD0
// VERIFIES 0x5E3AB0
// VERIFIES 0x5E3010
// VERIFIES 0x5E74E0
// VERIFIES 0x5E2CD0
#include "w24u_b_standins.h"
#include "lobby/lobby.h"

#include "file/rawfileclass.h"
#include "game/globals.h"
#include "ipx/modemlobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "runtime/fixes.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/wdt.h"

#include <sys/stat.h>
#include <unistd.h>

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

// --- the dialog's controls ---------------------------------------------------

char dialogWindow = 0;
void * const Dialog = &dialogWindow;
char boxWindow = 0; // the message box made from the template

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	if (window == Dialog) {
		return -1;
	}
	if (window == &boxWindow) {
		return -2;
	}
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::string Id(int id)
{
	return id == -1 ? std::string("dialog") : id == -2 ? std::string("box") : std::to_string(id);
}

std::map<int, std::vector<std::intptr_t>> Combos; // each item's data
std::map<int, std::intptr_t> CurSel;
std::map<int, int> Enabled;
int WindowEnabled = 0; // IsWindowEnabled's answer
bool LogShows = false;

void Install()
{
	Platform::DialogItemHandler = [](void *, int id) { return WindowOf(id); };
	Platform::ShowWindowHandler = [](void * window, int command) {
		if (LogShows) {
			Events.push_back("show " + Id(IdOf(window)) + " " + std::to_string(command));
		}
		return 1;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		int const id = IdOf(window);
		Events.push_back("enable " + Id(id) + " " + std::to_string(enable));
		Enabled[id] = enable;
		return 0;
	};
	Platform::WindowEnabledHandler = [](void *) { return WindowEnabled; };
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
			return static_cast<std::intptr_t>(items.size());
		case 0x150: // CB_GETITEMDATA
			return wParam < items.size() ? items[wParam] : -1;
		case 0x14E: // CB_SETCURSEL
			CurSel[id] = static_cast<std::intptr_t>(wParam);
			return 0;
		case 0x147: // CB_GETCURSEL
			return CurSel.count(id) != 0 ? CurSel[id] : -1;
		case 0xF1: // BM_SETCHECK
			Events.push_back("check " + Id(id) + " " + std::to_string(wParam));
			return 0;
		case 0x4B2:
			if (LogShows) {
				Events.push_back("text " + Id(id));
			}
			return 0;
		case 0x405: // TBM_SETPOS
		case 0x406: // TBM_SETRANGE
		case 0x4AB:
		case 0x4DC:
		case 0x4F1: {
			char line[96];
			std::snprintf(line, sizeof(line), "msg %d %x %lu %lx", id, message, static_cast<unsigned long>(wParam),
				static_cast<unsigned long>(lParam));
			Events.push_back(line);
			return 0;
		}
		default:
			return 0;
		}
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int) {
		Events.push_back("redraw " + Id(IdOf(window)));
		return 1;
	};
}

// --- the game mode --------------------------------------------------------------

struct Mode : MPGameModeClass
{
	int Most = -1;
	int Side = -2;
	int Slot11 = -2;
	int Slot12 = -2;
	int Calls18 = 0;
	int Calls20 = 0;
	int Calls24 = 0;
	int Unfixes = 0;

	int vt_entry_98() override { return Most; }
	int vt_entry_28() override { return Side; }
	int vt_entry_2C() override { return Slot11; }
	int vt_entry_30() override { return Slot12; }
	bool vt_entry_18() override
	{
		++Calls18;
		return true;
	}
	void vt_entry_20() override { ++Calls20; }
	void vt_entry_24() override { ++Calls24; }
	bool UnfixAlliances() override
	{
		++Unfixes;
		return true;
	}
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

void Standard()
{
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
	session.Config.AIPlayers = 7;
	session.GameMode = 3;
	session.MPGameMode = &TheMode;
	session.OwnRow = 0;
	TheMode.Most = -1;
	TheMode.Slot12 = 3;
	NetShare::ObserverRow = -1;
	Game::ObserverMode = 0;
	WOL::Chat = nullptr;
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	Combos.clear();
	CurSel.clear();
	Enabled.clear();
	Events.clear();
}

// The name combo of `row` holding open, closed and the three computer
// players, in that order.
void Fill_Name_Combo(int row)
{
	std::vector<std::intptr_t> & items = Combos[NetShare::RowControlId(row)];
	items = {Data(&openSlot), Data(&closedSlot), Data(&easySlot), Data(&normalSlot), Data(&hardSlot)};
	CurSel[NetShare::RowControlId(row)] = -1;
}

void Test_Row_Node_Changed()
{
	SessionClass & session = SessionClass::Instance;
	AISlotsStruct & slots = session.Config.AISlots;

	// An open row (1, combo 0x412) given the easy computer player by mode 0.
	Standard();
	NetShare::Row_Node_Changed(Dialog, 0x412, &easySlot, 0);
	Check("ai in: the row holds it", session.PlayerRowNodes[1] == &easySlot);
	CheckIs("ai in: difficulty 2", slots.Difficulties[1], 2);
	CheckIs("ai in: country -2", slots.Countries[1], -2);
	CheckIs("ai in: colour -2", slots.Colors[1], -2);
	CheckIs("ai in: start -2", slots.Starts[1], -2);
	CheckIs("ai in: the mode's slot 12 as team", slots.Allies[1], 3);
	CheckIs("ai in: one computer player", session.Config.AIPlayers, 1);
	CheckIs("ai in: other rows untouched", slots.Difficulties[2], 9);

	// The hard one next to it (row 2): difficulty 0; two computer players.
	NetShare::Row_Node_Changed(Dialog, 0x413, &hardSlot, 0);
	CheckIs("hard: difficulty 0", slots.Difficulties[2], 0);
	CheckIs("hard: two computer players", session.Config.AIPlayers, 2);
	NetShare::Row_Node_Changed(Dialog, 0x414, &normalSlot, 0);
	CheckIs("normal: difficulty 1", slots.Difficulties[3], 1);
	CheckIs("normal: three", session.Config.AIPlayers, 3);

	// Row 1's computer player closed: its slot emptied, two left.
	NetShare::Row_Node_Changed(Dialog, 0x412, &closedSlot, 0);
	Check("ai out: closed", session.PlayerRowNodes[1] == &closedSlot);
	CheckIs("ai out: difficulty -1", slots.Difficulties[1], -1);
	CheckIs("ai out: country -1", slots.Countries[1], -1);
	CheckIs("ai out: colour -1", slots.Colors[1], -1);
	CheckIs("ai out: start -1", slots.Starts[1], -1);
	CheckIs("ai out: team -1", slots.Allies[1], -1);
	CheckIs("ai out: two left", session.Config.AIPlayers, 2);

	// The same node again: nothing (not even the count).
	session.Config.AIPlayers = 42;
	NetShare::Row_Node_Changed(Dialog, 0x412, &closedSlot, 0);
	CheckIs("same node: nothing", session.Config.AIPlayers, 42);

	// Open to closed: no computer player came or went, the count is kept.
	NetShare::Row_Node_Changed(Dialog, 0x415, &closedSlot, 0);
	Check("open to closed: held", session.PlayerRowNodes[4] == &closedSlot);
	CheckIs("open to closed: no count", session.Config.AIPlayers, 42);
	CheckIs("open to closed: slot kept", slots.Difficulties[4], 9);

	// An id of no row: nothing (FIX LobbyRowNoRow; the executable takes it
	// as row -1, writing before the rows and the AI slots).
	if constexpr (Fixes::Enabled) {
		Standard();
		NetShare::Row_Node_Changed(Dialog, 0x500, &easySlot, 0);
		CheckIs("no row: count kept (fix)", session.Config.AIPlayers, 7);
		Check("no row: own row kept (fix)", session.OwnRow == 0);
	}

	// Observer mode: a computer player is refused; the combo shows the row's
	// node again (open, item 0).
	Standard();
	Game::ObserverMode = 1;
	Fill_Name_Combo(2);
	CurSel[0x413] = 4;
	NetShare::Row_Node_Changed(Dialog, 0x413, &hardSlot, 1);
	Check("observer mode: refused", session.PlayerRowNodes[2] == &openSlot);
	CheckIs("observer mode: combo back on open", CurSel[0x413], 0);
	CheckIs("observer mode: no count", session.Config.AIPlayers, 7);
	// A row that held a computer player shows GUI:Closed (item 1) instead.
	session.PlayerRowNodes[2] = &normalSlot;
	NetShare::Row_Node_Changed(Dialog, 0x413, &hardSlot, 1);
	Check("observer mode: the old ai kept", session.PlayerRowNodes[2] == &normalSlot);
	CheckIs("observer mode: combo on closed", CurSel[0x413], 1);

	// The observer row (3) holding the open observer placeholder refuses a
	// computer player in another row; the observer row itself may take one.
	Standard();
	NetShare::ObserverRow = 3;
	session.PlayerRowNodes[3] = &observerSlot;
	Fill_Name_Combo(1);
	NetShare::Row_Node_Changed(Dialog, 0x412, &easySlot, 0);
	Check("observer row: refused", session.PlayerRowNodes[1] == &openSlot);
	session.PlayerRowNodes[3] = &openSlot;
	NetShare::Row_Node_Changed(Dialog, 0x412, &easySlot, 0);
	Check("observer row open: taken", session.PlayerRowNodes[1] == &easySlot);

	// The open observer placeholder put in row 3 closes the computer players
	// of rows 1 and 5 (each changed with mode 0); the observer's row gets
	// the observer's combos (0x4F1 with 1 to its name combo) and its
	// difficulty, country and colour emptied, its start and team kept.
	Standard();
	session.PlayerRowNodes[1] = &easySlot;
	session.PlayerRowNodes[5] = &hardSlot;
	Fill_Name_Combo(1);
	Fill_Name_Combo(5);
	NetShare::Row_Node_Changed(Dialog, 0x414, &observerSlot, 0);
	Check("observer in: row 1 closed", session.PlayerRowNodes[1] == &closedSlot);
	Check("observer in: row 5 closed", session.PlayerRowNodes[5] == &closedSlot);
	CheckIs("observer in: row 1 combo on closed", CurSel[0x412], 1);
	CheckIs("observer in: row 5 combo on closed", CurSel[0x416], 1);
	CheckIs("observer in: row 1 slot emptied", slots.Difficulties[1], -1);
	Check("observer in: row 3 holds it", session.PlayerRowNodes[3] == &observerSlot);
	CheckIs("observer in: difficulty -1", slots.Difficulties[3], -1);
	CheckIs("observer in: country -1", slots.Countries[3], -1);
	CheckIs("observer in: colour -1", slots.Colors[3], -1);
	CheckIs("observer in: start kept", slots.Starts[3], 9);
	CheckIs("observer in: team kept", slots.Allies[3], 9);
	CheckIs("observer in: no computer players", session.Config.AIPlayers, 0);
	bool sent = false;
	for (std::string const & line : Events) {
		sent = sent || line == "msg 1044 4f1 0 1";
	}
	Check("observer in: 0x4F1 with 1 to combo 0x414", sent);

	// And out again (open): 0x4F1 with 0, all five emptied.
	Events.clear();
	NetShare::Row_Node_Changed(Dialog, 0x414, &openSlot, 0);
	CheckIs("observer out: start -1", slots.Starts[3], -1);
	CheckIs("observer out: team -1", slots.Allies[3], -1);
	sent = false;
	for (std::string const & line : Events) {
		sent = sent || line == "msg 1044 4f1 0 0";
	}
	Check("observer out: 0x4F1 with 0", sent);
}

// --- the scenario -------------------------------------------------------------

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

char const MapText[] = "[Waypoints]\n0=100\n1=200\n2=300\n";
MultiMission MapEntry;
MultiMission MissingEntry;

void Set_Maps()
{
	SessionClass & session = SessionClass::Instance;
	std::strcpy(MapEntry.FileName, "w22k_three.map");
	std::strcpy(MapEntry.Digest, "abc123");
	MapEntry.TournamentMap = true;
	for (int i = 0; i < 6; ++i) {
		MapEntry.Description[i] = static_cast<WideChar>(u"Triple"[i]);
	}
	std::strcpy(MissingEntry.FileName, "w22k_none.map");
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&MapEntry);
	session.MultiMission.AddItem(&MissingEntry);
}

void Test_Choose_Scenario()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	Set_Maps();
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	// The executable copies the file name into the scenario unchecked (FIX
	// LobbyScenarioNoInstance passes a null one over).
	static ScenarioClass scenario;
	scenario.FileName[0] = 0;
	ScenarioClass::Instance = Fixes::Enabled ? nullptr : &scenario;

	// -1: every field emptied, false.
	session.unknown_8CC = 5;
	session.unknown_8D0 = true;
	session.ScenarioMaxPlayers = 5;
	session.Config.MapDescription[0] = 'x';
	session.ScenarioFilename[0] = 'x';
	session.unknown_8AA[0] = 'x';
	Check("-1: false", !NetShare::Choose_Scenario(-1));
	CheckIs("-1: size", session.unknown_8CC, 0);
	Check("-1: tournament", !session.unknown_8D0);
	CheckIs("-1: players", session.ScenarioMaxPlayers, 0);
	CheckIs("-1: description", session.Config.MapDescription[0], 0);
	CheckIs("-1: file name", session.ScenarioFilename[0], 0);
	CheckIs("-1: digest", session.unknown_8AA[0], 0);

	// Map 0: three start waypoints; the mode allows any number.
	Check("map 0: true", NetShare::Choose_Scenario(0));
	Check("map 0: file name", std::strcmp(session.ScenarioFilename, "w22k_three.map") == 0);
	Check("map 0: digest", std::strcmp(session.unknown_8AA, "abc123") == 0);
	Check("map 0: description", session.Config.MapDescription[0] == 'T' && session.Config.MapDescription[5] == 'e'
		&& session.Config.MapDescription[6] == 0);
	Check("map 0: tournament flag", session.unknown_8D0);
	if constexpr (!Fixes::Enabled) {
		Check("map 0: the scenario's file name", std::strcmp(scenario.FileName, "w22k_three.map") == 0);
	}
	CheckIs("map 0: players", session.ScenarioMaxPlayers, 3);
	CheckIs("map 0: file size", session.unknown_8CC, static_cast<long long>(std::strlen(MapText)));

	// The mode's slot 38 cuts it to 2; -1 does not.
	TheMode.Most = 2;
	NetShare::Choose_Scenario(0);
	CheckIs("slot 38: two", session.ScenarioMaxPlayers, 2);
	TheMode.Most = 5;
	NetShare::Choose_Scenario(0);
	CheckIs("slot 38 above: three", session.ScenarioMaxPlayers, 3);

	// Online: a team-locked game rounds down to even, a tournament is 2.
	TheMode.Most = -1;
	session.GameMode = 4;
	WOL::GameFlags = 0x100;
	NetShare::Choose_Scenario(0);
	CheckIs("team locked: even", session.ScenarioMaxPlayers, 2);
	WOL::GameFlags = 0;
	WOL::GameTournament = 1;
	TheMode.Most = 1;
	NetShare::Choose_Scenario(0);
	CheckIs("tournament: 2 whatever the mode says", session.ScenarioMaxPlayers, 2);
	WOL::GameTournament = 0;
	session.GameMode = 3;

	ScenarioClass::Instance = savedScenario;
}

void Test_Apply_Session_Options()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	Set_Maps();
	// Choose_Scenario copies into the scenario unchecked (FIX
	// LobbyScenarioNoInstance guards it): one scenario.
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	static ScenarioClass applyScenario;
	ScenarioClass::Instance = &applyScenario;
	MPGameModeClass::ModeList()->Clear();
	TheMode.MPModeIndex = 1;
	TheMode.Side = 4;
	TheMode.Slot11 = 6;
	MPGameModeClass::ModeList()->AddItem(&TheMode);
	session.MPGameMode = nullptr;
	for (int row = 0; row < 8; ++row) {
		Fill_Name_Combo(row);
		session.PlayerRowNodes[row] = &openSlot;
	}
	session.PlayerRowNodes[1] = &waitingSlot; // so that closing it is a change

	SessionOptionsClass options;
	options.MPGameMode = 9; // out of range: the first mode
	options.ScenIndex = 5;  // out of range: map 0
	options.GameSpeed = 2;
	options.Credits = 7500;
	options.UnitCount = 12;
	options.ShortGame = true;
	options.SuperWeaponsAllowed = false;
	options.BuildOffAlly = true;
	options.MCVRepacks = true;
	options.CratesAppear = false;
	int const kinds[8] = {0, 3, 2, 7, 3, 3, 2, 3};
	for (int row = 0; row < 8; ++row) {
		options.SlotData[row][0] = kinds[row];
	}
	NetShare::Apply_Session_Options(Dialog, &options);
	CheckIs("apply: mode index", options.MPGameMode, 1);
	CheckIs("apply: config mode", session.Config.MPModeIndex, 1);
	CheckIs("apply: map", options.ScenIndex, 0);
	CheckIs("apply: config map", session.Config.ScenarioIndex, 0);
	Check("apply: the mode", session.MPGameMode == &TheMode);
	Check("apply: scenario chosen", std::strcmp(session.ScenarioFilename, "w22k_three.map") == 0);
	CheckIs("apply: slot 8", TheMode.Calls20, 1);
	CheckIs("apply: slot 9", TheMode.Calls24, 1);
	CheckIs("apply: slot 6", TheMode.Calls18, 1);
	CheckIs("apply: slot 31", TheMode.Unfixes, 1);
	Check("apply: row 1 closed", session.PlayerRowNodes[1] == &closedSlot);
	Check("apply: row 2 open", session.PlayerRowNodes[2] == &openSlot);
	Check("apply: row 3 (observer kind) open", session.PlayerRowNodes[3] == &openSlot);
	Check("apply: row 4 closed", session.PlayerRowNodes[4] == &closedSlot);
	Check("apply: row 6 open", session.PlayerRowNodes[6] == &openSlot);
	Check("apply: row 7 closed", session.PlayerRowNodes[7] == &closedSlot);
	CheckIs("apply: row 1 combo on closed", CurSel[0x412], 1);
	CheckIs("apply: row 3 combo on open", CurSel[0x414], 0);
	for (int row = 1; row < 8; ++row) {
		CheckIs("apply: column A disabled", Enabled[GDlgSupp::ControlAId(row)], 0);
		CheckIs("apply: column D disabled", Enabled[GDlgSupp::ControlDId(row)], 0);
	}
	Check("apply: row 0 left", Enabled.count(GDlgSupp::ControlAId(0)) == 0);
	CheckIs("apply: speed", session.Config.GameSpeed, 2);
	CheckIs("apply: money", session.Config.Money, 7500);
	CheckIs("apply: units", session.Config.UnitCount, 12);
	Check("apply: switches", session.Config.ShortGame && !session.Config.SWAllowed && session.Config.BuildOffAlly
		&& session.Config.MCVRedeploy && !session.Config.Crates);

	// A tournament online with the observer row at 0: computer players
	// become open, and only rows below 2 + 1 keep their kind.
	Standard();
	session.GameMode = 4;
	WOL::GameTournament = 1;
	NetShare::ObserverRow = 0;
	for (int row = 0; row < 8; ++row) {
		Fill_Name_Combo(row);
		session.PlayerRowNodes[row] = &waitingSlot;
	}
	int const tournament[8] = {0, 4, 3, 2, 2, 2, 2, 2};
	for (int row = 0; row < 8; ++row) {
		options.SlotData[row][0] = tournament[row];
	}
	options.MPGameMode = 1;
	options.ScenIndex = 0;
	NetShare::Apply_Session_Options(Dialog, &options);
	Check("tournament: row 1 open", session.PlayerRowNodes[1] == &openSlot);
	Check("tournament: row 2 closed", session.PlayerRowNodes[2] == &closedSlot);
	Check("tournament: row 3 closed (past 3)", session.PlayerRowNodes[3] == &closedSlot);
	Check("tournament: row 7 closed", session.PlayerRowNodes[7] == &closedSlot);
	Check("tournament: row 0 left", session.PlayerRowNodes[0] == &waitingSlot);
	WOL::GameTournament = 0;
	NetShare::ObserverRow = -1;
	MPGameModeClass::ModeList()->Clear();
	ScenarioClass::Instance = savedScenario;
}

// --- the player list jump --------------------------------------------------------------

void Test_Refresh_Jump()
{
	Standard();
	V seen[2];
	for (int i = 0; i < 2; ++i) {
		Events.clear();
		Platform::DialogItemHandler = [](void *, int id) {
			Events.push_back("get " + std::to_string(id));
			return WindowOf(id);
		};
		if (i == 0) {
			NetShare::Refresh_Player_List(false);
		} else {
			NetShare::Refresh_Player_List_Jump();
		}
		seen[i] = Events;
	}
	Install();
	Check("jump: as Refresh_Player_List", seen[0] == seen[1] && !seen[0].empty());
}

// --- the acceptance ------------------------------------------------------------------

V WolCalls;

void Test_Withdraw_Accept()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	std::strcpy(session.Handle, "Bob");
	std::memcpy(Game::NetworkText, u"Ann", 4 * sizeof(WideChar));

	// LAN, not accepted (no node, the handle is not the game's name): the
	// button cleared; disabled with the scenario here: enabled, repainted.
	session.unknown_2878 = true;
	NetShare::HaveScenario = true;
	WindowEnabled = 0;
	NetShare::Withdraw_Accept();
	Check("lan: +0x2878 cleared", !session.unknown_2878);
	Check_Events("lan: enabled and repainted", {"msg 1439 4dc 0 0", "enable 1439 1", "redraw 1439"});

	// Already enabled: only the clear.
	Events.clear();
	WindowEnabled = 1;
	NetShare::Withdraw_Accept();
	Check_Events("lan: enabled already", {"msg 1439 4dc 0 0"});

	// Disabled without the scenario: only the clear.
	Events.clear();
	WindowEnabled = 0;
	NetShare::HaveScenario = false;
	NetShare::Withdraw_Accept();
	Check_Events("lan: no scenario", {"msg 1439 4dc 0 0"});

	// Accepted (this computer hosts: the handle is the game's name): its
	// mark cleared, "A0" sent (to no other node) and the button enabled as
	// HaveScenario says, whatever its state.
	std::strcpy(session.Handle, "Ann");
	Events.clear();
	WindowEnabled = 1;
	NetShare::HaveScenario = false;
	NetShare::Withdraw_Accept();
	Check_Events("lan accepted: disabled", {"msg 1439 4dc 0 0", "enable 1439 0", "redraw 1439"});
	Events.clear();
	NetShare::HaveScenario = true;
	NetShare::Withdraw_Accept();
	Check_Events("lan accepted: enabled", {"msg 1439 4dc 0 0", "enable 1439 1", "redraw 1439"});

	// Online: the WOL list's mark (WOL::Node_Mark of the empty name: this
	// player's nickname, not the game's name "Ann", no node: -1) and the
	// WOL clear (the same 0x4DC to the top dialog's button).
	static char chat = 0;
	WOL::Chat = reinterpret_cast<WOL::IChat *>(&chat);
	// The game's name is lowered by the real WideWstring::LowerCopy
	// (0x7B7740, wave 22u) now; no WOL call is made.
	WolCalls.clear();
	Events.clear();
	WindowEnabled = 0;
	NetShare::Withdraw_Accept();
	Check("online: the WOL mark made no other WOL call", WolCalls.empty());
	Check_Events("online: enabled", {"msg 1439 4dc 0 0", "enable 1439 1", "redraw 1439"});
	WOL::Chat = nullptr;
	std::strcpy(session.Handle, "");
	Game::NetworkText[0] = 0;
}

// --- the options shown ---------------------------------------------------------------

void Test_Show_Game_Options()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = new RulesClass;
	session.Config.GameSpeed = 2;
	session.Config.Money = 5000;
	session.Config.UnitCount = 7;
	session.Config.ShortGame = true;
	session.Config.SWAllowed = false;
	session.Config.BuildOffAlly = true;
	session.Config.MCVRedeploy = false;
	session.Config.Crates = true;

	V const shown = {"msg 1321 405 1 4", "msg 1026 405 1 1388", "msg 1359 405 1 7", "check 1358 1", "check 1690 0",
		"check 1693 1", "check 1000 0", "check 1357 1"};
	NetShare::Show_Game_Options(Dialog, false);
	Check_Events("shown", shown);

	// Set up (LAN): the ranges first; the rules' 2,500 .. 10,000 money by 100
	// and 1 .. 20 units.
	Events.clear();
	NetShare::Show_Game_Options(Dialog, true);
	V setUp = {"msg 1321 406 1 60000", "msg 1026 406 1 271009c4", "msg 1026 4ab 0 64", "msg 1359 406 1 140001"};
	setUp.insert(setUp.end(), shown.begin(), shown.end());
	Check_Events("set up", setUp);

	// A ladder game (Internet, +0x0C 3): its rules (looked up by +0x08)
	// allow money and the MCV redeploy only.
	session.GameMode = 4;
	session.unknown_0C = 3;
	session.unknown_08 = 77;
	// The real look-up (WOL::Ladder_Rules 0x7B0390, wave 22u): the
	// campaign's one conflict refers to rules of key 77 (their +0x08,
	// WDTTerritory::Key; the lobby reads their switches at +0x3C).
	auto * const ladder = new WDTTerritory;
	ladder->Key = 77;
	ladder->unknown_3C = 0x20000 | 0x20; // the option switches (+0x3C)
	auto * const conflict = new WorldDominationTour::Conflict;
	conflict->unknown_08.Assign(ladder);
	rc_ptr<WorldDominationTour::Conflict> conflicts[1];
	conflicts[0].Assign(conflict);
	auto * const campaign = new WorldDominationTour::Campaign;
	campaign->Conflicts.Items = conflicts;
	campaign->Conflicts.Count = 1;
	WOL::CurrentCampaign.Assign(campaign);
	Events.clear();
	NetShare::Show_Game_Options(Dialog, true);
	V ladderEvents = {"enable 1348 0", "enable 1748 0", "enable 1359 0", "enable 1358 0", "enable 1357 0"};
	ladderEvents.insert(ladderEvents.end(), setUp.begin(), setUp.end());
	Check_Events("ladder", ladderEvents);
	CheckIs("ladder: the rules released again", ladder->RefCount, 1);

	// Another key: no conflict, no rules.
	session.unknown_08 = 78;
	Events.clear();
	NetShare::Show_Game_Options(Dialog, true);
	Check_Events("ladder: unknown key", setUp);

	// Not a ladder (+0x0C 2): no look-up.
	session.unknown_08 = 77;
	session.unknown_0C = 2;
	Events.clear();
	NetShare::Show_Game_Options(Dialog, true);
	Check_Events("no ladder", setUp);
	WOL::CurrentCampaign.Assign(nullptr); // the campaign deleted
	conflicts[0].Assign(nullptr);         // the conflict, then the rules
	session.GameMode = 3;
	session.unknown_0C = 0;
	session.unknown_08 = 0;
	delete RulesClass::Instance;
	RulesClass::Instance = savedRules;
}

// --- the preview -------------------------------------------------------------------

void Test_Fetch_Preview()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	static ScenarioClass scenario; // ReadPreview reads the start points into it
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	// Skirmish (5), the file here: a new picture, the dialog repainted.
	session.GameMode = 5;
	std::strcpy(session.ScenarioFilename, "w22k_three.map");
	ModemLobby::Preview = new PreviewClass;
	PreviewClass * const old = ModemLobby::Preview;
	NetShare::Fetch_Preview(Dialog);
	Check("here: a picture", ModemLobby::Preview != nullptr);
	Check_Events("here: repainted", {"redraw dialog"});
	(void)old;

	// The file missing: the old picture deleted, none made, no repaint.
	std::strcpy(session.ScenarioFilename, "w22k_none.map");
	Events.clear();
	NetShare::Fetch_Preview(Dialog);
	Check("missing: no picture", ModemLobby::Preview == nullptr);
	Check_Events("missing: no repaint", {});

	// LAN with the top dialog not 0xBD: from the file as well.
	session.GameMode = 3;
	std::strcpy(session.ScenarioFilename, "w22k_three.map");
	Events.clear();
	NetShare::Fetch_Preview(Dialog);
	Check("lan: a picture", ModemLobby::Preview != nullptr);
	Check_Events("lan: repainted", {"redraw dialog"});

	// Online without the lobby dialog (0xC9): from the file as well.
	session.GameMode = 4;
	Events.clear();
	NetShare::Fetch_Preview(Dialog);
	Check("online, no dialog: a picture", ModemLobby::Preview != nullptr);
	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	session.GameMode = 3;
	ScenarioClass::Instance = savedScenario;
}

// --- the message box ------------------------------------------------------------------

int ResourceId = 0;

void Test_Message_Box()
{
	Standard();
	static char dialogTemplate = 0;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		ResourceId = static_cast<int>(reinterpret_cast<std::uintptr_t>(name));
		return &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		return proc == &NetShare::Message_Box_Proc ? &boxWindow : nullptr;
	};
	Platform::WindowLongHandler = [](void *, int index) -> std::intptr_t { return index == -16 ? 0x100 : 0; };
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (index != -16) {
			return 0; // RegisterWindow's subclassing (-4)
		}
		char line[64];
		std::snprintf(line, sizeof(line), "style %d %d %lx", IdOf(window), index, static_cast<unsigned long>(value));
		Events.push_back(line);
		return 0;
	};
	// The modal run ends when the service answers true: closed with 2.
	bool (*const done)() = []() { return true; };
	CheckIs("box: null text", NetShare::Message_Box(nullptr, 1, nullptr, false), 0);
	CheckIs("box: empty text", NetShare::Message_Box(u"", 1, nullptr, false), 0);
	Check("box: no dialog for no text", ResourceId == 0 && Events.empty());

	LogShows = true;
	CheckIs("box kind 1: closed by the service, 2", NetShare::Message_Box(u"Hi", 1, done, false), 2);
	CheckIs("box kind 1: dialog 0xFC", ResourceId, 0xFC);
	Check_Events("box kind 1", {"style 1 -16 10000100", "style 2 -16 10000100", "text 1456", "show box 1",
		"show box 1"});
	Events.clear();
	NetShare::Message_Box(u"Hi", 4, done, false);
	CheckIs("box kind 4: dialog 0x126", ResourceId, 0x126);
	Check_Events("box kind 4", {"style 6 -16 10000100", "style 7 -16 10000100", "text 1456", "show box 1",
		"show box 1"});
	Events.clear();
	NetShare::Message_Box(u"Hi", 0, done, false);
	CheckIs("box kind 0: dialog 0xD0", ResourceId, 0xD0);
	Check_Events("box kind 0", {"style 1 -16 10000100", "text 1456", "show box 1", "show box 1"});
	Events.clear();
	NetShare::Message_Box(u"Hi", 3, done, true);
	CheckIs("box flag: dialog 0xFB", ResourceId, 0xFB);
	Check_Events("box kind 3: no buttons", {"text 1456", "show box 1", "show box 1"});
	Events.clear();
	NetShare::Message_Box(u"Hi", 2, done, false);
	CheckIs("box kind 2: dialog 0xFB", ResourceId, 0xFB);
	LogShows = false;
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::CreateDialogIndirectHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::SetWindowLongHandler = nullptr;

	// The procedure: erase 1, buttons 1, 2, 6, 7 close (1), 3 to 5 and 8
	// not (0), other messages 0.
	CheckIs("proc: erase", NetShare::Message_Box_Proc(Dialog, 0x14, 0, 0), 1);
	CheckIs("proc: button 1", NetShare::Message_Box_Proc(Dialog, 0x111, 1, 0), 1);
	CheckIs("proc: button 2 (high word ignored)", NetShare::Message_Box_Proc(Dialog, 0x111, 0x30002, 0), 1);
	CheckIs("proc: button 3", NetShare::Message_Box_Proc(Dialog, 0x111, 3, 0), 0);
	CheckIs("proc: button 5", NetShare::Message_Box_Proc(Dialog, 0x111, 5, 0), 0);
	CheckIs("proc: button 6", NetShare::Message_Box_Proc(Dialog, 0x111, 6, 0), 1);
	CheckIs("proc: button 7", NetShare::Message_Box_Proc(Dialog, 0x111, 7, 0), 1);
	CheckIs("proc: button 8", NetShare::Message_Box_Proc(Dialog, 0x111, 8, 0), 0);
	CheckIs("proc: button 0", NetShare::Message_Box_Proc(Dialog, 0x111, 0, 0), 0);
	CheckIs("proc: other", NetShare::Message_Box_Proc(Dialog, 0x10, 0, 0), 0);
}

} // namespace

int main()
{
	mkdir("w22k_lobby.d", 0755);
	if (chdir("w22k_lobby.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	WriteText("w22k_three.map", MapText);
	Install();
	Test_Row_Node_Changed();
	Test_Choose_Scenario();
	Test_Apply_Session_Options();
	Test_Refresh_Jump();
	Test_Withdraw_Accept();
	Test_Show_Game_Options();
	Test_Fetch_Preview();
	Test_Message_Box();
	RawFileClass("w22k_three.map").DeleteFile();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		++failures;
	}
	rmdir("w22k_lobby.d");
	if (failures == 0) {
		std::printf("w22k_lobby: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
