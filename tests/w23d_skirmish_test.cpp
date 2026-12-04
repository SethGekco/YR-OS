// The skirmish set-up dialog (wave 23a, dialog pass): the team reset, the
// rows shown and hidden, the map change, the run, the procedure (its
// tooltips and commands), the preparation and the commands (the combos,
// the start and back buttons with their refusals in a real message box,
// the map button with the map list answered from the game's callback, where
// its idle work 0x5E66F0 ends), on the stage of tests/w23d_stage.h with a
// model of the combo boxes (an item list with data and a selection per
// control), the sliders' positions and the check boxes' states. The string
// table is loaded without labels, so a label's text is "MISSING:'label'".
// Two map files are written in a scratch directory (five and three start
// waypoints) and a random map seed (RandMap.Sed, four players). Expected
// values by hand from the disassembly. The 0x5C0 (back) answer of Run,
// which draws the dialog frame, is not run here.
// VERIFIES 0x6ACEE0
// VERIFIES 0x6ACE80
// VERIFIES 0x6ADDF0
// VERIFIES 0x6ADF00
// VERIFIES 0x6AE080
// VERIFIES 0x6AE2C0
// VERIFIES 0x6AE3F0
// VERIFIES 0x6AE6E0
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ipx/modemlobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/skirmishdialog.h"

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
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

void * Dialog()
{
	return &W23dStage::Windows[0];
}

std::uintptr_t Words(unsigned low, unsigned high)
{
	return static_cast<std::uintptr_t>(low) | (static_cast<std::uintptr_t>(high) << 16);
}

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -0x10000;
}

// --- the combo boxes -------------------------------------------------------

struct Combo
{
	std::vector<std::intptr_t> Data;
	std::intptr_t Selected = -1;
};

std::map<int, Combo> Combos;
std::u16string NameText;   // the text edit 0x6A0 was sent, copied when sent
std::u16string NameAnswer; // the text edit 0x6A0 answers (0x4B3)
std::u16string BoxText;    // the message box's text (0x5B0), copied when sent
std::map<int, std::intptr_t> Positions; // a slider's position (TBM_GETPOS) or a box's state (BM_GETCHECK)

std::intptr_t Combo_Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	if (id == 0x6A0 && message == 0x4B2) {
		NameText = reinterpret_cast<char16_t const *>(lParam);
		return 0;
	}
	if (id == 0x6A0 && message == 0x4B3) {
		char16_t * const out = reinterpret_cast<char16_t *>(lParam);
		std::size_t const room = static_cast<std::size_t>(wParam);
		std::size_t const length = NameAnswer.size() < room ? NameAnswer.size() : room - 1;
		NameAnswer.copy(out, length);
		out[length] = 0;
		return static_cast<std::intptr_t>(length);
	}
	if (id == 0x5B0 && message == 0x4B2) {
		BoxText = reinterpret_cast<char16_t const *>(lParam);
		return 0;
	}
	if (message == 0x400 || message == 0xF0) {
		return Positions.count(id) != 0 ? Positions[id] : 0;
	}
	Combo & combo = Combos[id];
	std::intptr_t const index = static_cast<std::intptr_t>(wParam);
	switch (message) {
	case 0x14B: // CB_RESETCONTENT
		combo.Data.clear();
		combo.Selected = -1;
		return 0;
	case 0x143: // CB_ADDSTRING
	case 0x4C2: // the owner-drawn add
		combo.Data.push_back(0);
		return static_cast<std::intptr_t>(combo.Data.size()) - 1;
	case 0x151: // CB_SETITEMDATA
		if (index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())) {
			combo.Data[static_cast<std::size_t>(index)] = lParam;
		}
		return 0;
	case 0x146: // CB_GETCOUNT
		return static_cast<std::intptr_t>(combo.Data.size());
	case 0x150: // CB_GETITEMDATA
		return index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())
			? combo.Data[static_cast<std::size_t>(index)] : -1;
	case 0x147: // CB_GETCURSEL
		return combo.Selected;
	case 0x14E: // CB_SETCURSEL
		combo.Selected = index;
		return index;
	default:
		return 0;
	}
}

void Install()
{
	W23dStage::Install();
	W23dStage::Answer = Combo_Answer;
	Combos.clear();
	Positions.clear();
	BoxText.clear();
}

void Set_Combo(int id, std::vector<std::intptr_t> data, std::intptr_t selected)
{
	Combo & combo = Combos[id];
	combo.Data = std::move(data);
	combo.Selected = selected;
}

int const PlayerCombos[7] = {0x50B, 0x50E, 0x516, 0x51A, 0x51B, 0x51C, 0x51D};

// The ShowWindow calls logged with `command`, as control ids.
std::vector<int> Shown(int command)
{
	std::vector<int> ids;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'W' && static_cast<int>(call.WParam) == command) {
			ids.push_back(Id_Of(call.Window));
		}
	}
	return ids;
}

// The ShowWindow 0 calls logged before the first ShowWindow 5, as ids.
std::vector<int> Hidden_Before_Shown()
{
	std::vector<int> ids;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'W' && call.WParam == 5) {
			break;
		}
		if (call.Kind == 'W' && call.WParam == 0) {
			ids.push_back(Id_Of(call.Window));
		}
	}
	return ids;
}

// A row's six controls in Show_Rows' order (player, E, B, A, C, D) or
// Hide_Rows' (player, E, A, B, C, D).
std::vector<int> Row_Controls(int row, bool showing)
{
	int const player = PlayerCombos[row - 1];
	if (showing) {
		return {player, GDlgSupp::ControlEId(row), GDlgSupp::ControlBId(row), GDlgSupp::ControlAId(row),
			GDlgSupp::ControlCId(row), GDlgSupp::ControlDId(row)};
	}
	return {player, GDlgSupp::ControlEId(row), GDlgSupp::ControlAId(row), GDlgSupp::ControlBId(row),
		GDlgSupp::ControlCId(row), GDlgSupp::ControlDId(row)};
}

std::vector<int> Rows(int first, int last, bool showing)
{
	std::vector<int> ids;
	for (int row = first; row <= last; ++row) {
		std::vector<int> const one = Row_Controls(row, showing);
		ids.insert(ids.end(), one.begin(), one.end());
	}
	return ids;
}

std::vector<int> Tail(std::vector<int> const & all, std::size_t count)
{
	return all.size() < count ? all : std::vector<int>(all.end() - static_cast<std::ptrdiff_t>(count), all.end());
}

// The first EnableWindow of control `id` (-1 when none).
int First_Enable(int id)
{
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'E' && Id_Of(call.Window) == id) {
			return static_cast<int>(call.WParam);
		}
	}
	return -1;
}

// --- the game mode and the maps --------------------------------------------

struct Mode : MPGameModeClass
{
	int Valid = 0;
	int Calls20 = 0;
	bool Refuses = false; // the mode's own check (slot 5) refuses
	int FirstValidMapIndex() override { return Valid; }
	void vt_entry_20() override { ++Calls20; }
	bool vt_entry_14(WideWstring * message) override
	{
		if (Refuses) {
			*message = u"Mode says no";
			return false;
		}
		return true;
	}
};

Mode TheMode;
MultiMission FiveMap;
MultiMission ThreeMap;
MultiMission RandomA;
MultiMission RandomB;

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

void Set_Maps(bool randoms)
{
	SessionClass & session = SessionClass::Instance;
	std::strcpy(FiveMap.FileName, "w23d_five.map");
	std::strcpy(ThreeMap.FileName, "w23d_three.map");
	std::strcpy(RandomA.FileName, "RandMap.Sed");
	std::strcpy(RandomB.FileName, "RandMap.Sed");
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&FiveMap);
	session.MultiMission.AddItem(&ThreeMap);
	if (randoms) {
		session.MultiMission.AddItem(&RandomA);
		session.MultiMission.AddItem(&RandomB);
	}
}

void Team_Combos()
{
	for (int row = 1; row < 8; ++row) {
		Set_Combo(GDlgSupp::ControlDId(row), {-2, 0, 1, 2, 3, 4}, 0);
	}
}

// --- the tests -------------------------------------------------------------

void TestResetTeams()
{
	SessionClass & session = SessionClass::Instance;
	Install();
	session.GameMode = 5;
	session.MPGameMode = &TheMode;
	TheMode.AlliesAllowed = true;
	Team_Combos();
	SkirmishDialog::Reset_Row_Teams(Dialog(), 3);
	Check("teams: row 3 team 3", Combos[GDlgSupp::ControlDId(3)].Selected == 4);
	Check("teams: row 2 untouched", Combos[GDlgSupp::ControlDId(2)].Selected == 0);

	TheMode.AlliesAllowed = false;
	SkirmishDialog::Reset_Row_Teams(Dialog(), 3);
	Check("teams: no allies, none (-2)", Combos[GDlgSupp::ControlDId(3)].Selected == 0);

	TheMode.AlliesAllowed = true;
	SkirmishDialog::Reset_Row_Teams(Dialog(), 0);
	bool all = true;
	for (int row = 1; row < 8; ++row) {
		all = all && Combos[GDlgSupp::ControlDId(row)].Selected == 4;
	}
	Check("teams: row 0 means rows 1 to 7", all);
	Team_Combos();
	SkirmishDialog::Reset_Row_Teams(Dialog(), 8);
	all = true;
	for (int row = 1; row < 8; ++row) {
		all = all && Combos[GDlgSupp::ControlDId(row)].Selected == 4;
	}
	Check("teams: row 8 means rows 1 to 7", all);

	W23dStage::Log.clear();
	session.MPGameMode = nullptr;
	SkirmishDialog::Reset_Row_Teams(Dialog(), 3);
	Check("teams: no mode, nothing", W23dStage::Log.empty());
	session.MPGameMode = &TheMode;
	SkirmishDialog::Reset_Row_Teams(nullptr, 3);
	Check("teams: no dialog, nothing", W23dStage::Log.empty());
	W23dStage::Remove();
}

void TestRows()
{
	SessionClass & session = SessionClass::Instance;
	session.MPGameMode = nullptr;
	Install();
	Set_Combo(0x50E, {-1, 2, 1, 0}, 1);
	Set_Combo(0x516, {-1, 2, 1, 0}, 0);
	SkirmishDialog::Show_Rows(Dialog(), 2, 2);
	Check("show: rows 2 and 3, player E B A C D", Shown(5) == Rows(2, 3, true));
	Check("show: row 2's computer enables its colour", First_Enable(GDlgSupp::ControlBId(2)) == 1);
	Check("show: row 3 without one disables it", First_Enable(GDlgSupp::ControlBId(3)) == 0);
	W23dStage::Remove();

	Install();
	Set_Combo(0x51C, {0, 2, -1, 1, -1}, 0);
	Set_Combo(0x51D, {1, -1}, 0);
	SkirmishDialog::Hide_Rows(Dialog(), 6);
	Check("hide: the first none chosen", Combos[0x51C].Selected == 2 && Combos[0x51D].Selected == 1);
	Check("hide: then rows 6 and 7 hidden, player E A B C D", Tail(Shown(0), 12) == Rows(6, 7, false));
	Check("hide: the choice applied (colour disabled)", First_Enable(GDlgSupp::ControlBId(6)) == 0);
	W23dStage::Log.clear();
	SkirmishDialog::Hide_Rows(Dialog(), 8);
	Check("hide: row 8, nothing", W23dStage::Log.empty());
	W23dStage::Remove();
}

void TestPlayersChanged()
{
	SessionClass & session = SessionClass::Instance;
	Set_Maps(true);
	session.MPGameMode = nullptr;

	// None (8) to three: rows 3 on hidden.
	Install();
	SkirmishDialog::Players_Changed(Dialog(), -1, 1);
	Check("players: 8 to 3, rows 3 to 7 hidden", Tail(Shown(0), 30) == Rows(3, 7, false));
	Check("players: nothing shown", Shown(5).empty());
	W23dStage::Remove();

	// Three to five: rows 3 and 4 shown.
	Install();
	SkirmishDialog::Players_Changed(Dialog(), 1, 0);
	Check("players: 3 to 5, rows 3 and 4 shown", Shown(5) == Rows(3, 4, true));
	W23dStage::Remove();

	// Two random maps (four players each): rows 1 on hidden, rows 1 to 3 shown.
	Install();
	SkirmishDialog::Players_Changed(Dialog(), 2, 3);
	Check("players: two random maps, rows 1 to 3 shown", Shown(5) == Rows(1, 3, true));
	Check("players: two random maps, rows 1 to 7 hidden first", Tail(Hidden_Before_Shown(), 42) == Rows(1, 7, false));
	W23dStage::Remove();

	// The same count with a mode: only the teams reset.
	Install();
	session.MPGameMode = &TheMode;
	TheMode.AlliesAllowed = true;
	Team_Combos();
	SkirmishDialog::Players_Changed(Dialog(), 0, 0);
	bool all = Shown(5).empty();
	for (int row = 1; row < 8; ++row) {
		all = all && Combos[GDlgSupp::ControlDId(row)].Selected == 4;
	}
	Check("players: same count, the teams reset", all);
	session.MPGameMode = nullptr;
	W23dStage::Remove();
}

void TestRun()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	CCINIClass rules;
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;

	// Started: the answer 0x617 from the first pump round.
	W23dStage::Install([](int round) {
		if (round == 0 && W23dStage::Answer_Of() != nullptr) {
			*W23dStage::Answer_Of() = 0x617;
		}
	});
	ModemLobby::Preview = new PreviewClass();
	RawFileClass("RA2MD.INI").DeleteFile();
	bool const started = SkirmishDialog::Run();
	Check("run: 0x617 starts", started);
	Check("run: dialog 0x102 with the procedure", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0x102
		&& W23dStage::Opened[0].Proc == &SkirmishDialog::Procedure);
	Check("run: the window forgotten, the dialog ended", SkirmishDialog::Window == nullptr && W23dStage::Destroyed.size() == 1);
	Check("run: the preview deleted", ModemLobby::Preview == nullptr);
	Check("run: the settings written", RawFileClass("RA2MD.INI").Exists());
	W23dStage::Remove();

	// No template: no dialog, the answer -1, the settings still written.
	W23dStage::Install();
	W23dStage::Missing.push_back(0x102);
	RawFileClass("RA2MD.INI").DeleteFile();
	Check("run: no dialog, false", !SkirmishDialog::Run() && W23dStage::Opened.empty());
	Check("run: no dialog, the settings written", RawFileClass("RA2MD.INI").Exists());
	RawFileClass("RA2MD.INI").DeleteFile();
	W23dStage::Remove();
	CCINIClass::INI_Rules = savedRules;
}

void TestProcedure()
{
	Install();
	SessionClass::Instance.MPGameMode = &TheMode;
	Set_Combo(0x516, {-1, 2, 1, 0}, 0); // row 3: none
	std::intptr_t const answer = SkirmishDialog::Procedure(Dialog(), 0x111, Words(0x516, 1),
		reinterpret_cast<std::intptr_t>(W23dStage::Item(0x516)));
	Check("procedure: a command goes on (row 3's colour disabled), 1", answer == 1
		&& First_Enable(GDlgSupp::ControlBId(3)) == 0);
	SessionClass::Instance.MPGameMode = nullptr;

	ModemLobby::Preview = nullptr;
	Check("procedure: a paint without a preview, 0", SkirmishDialog::Procedure(Dialog(), 0xF, 0, 0) == 0);
	Check("procedure: another message, 0", SkirmishDialog::Procedure(Dialog(), 0x113, 0, 0) == 0);

	// Tooltips.
	Set_Combo(0x50B, {-1, 2, 1, 0, 7}, 0);
	auto tip = [](void * control, int value) {
		OwnerDraw::TooltipTextRequest request;
		request.Control = control;
		request.Value = value;
		request.Text = u"old";
		std::intptr_t const result = SkirmishDialog::Procedure(Dialog(), 0x4E9, 0, reinterpret_cast<std::intptr_t>(&request));
		std::u16string text;
		if (request.Text.PeekBuffer() != nullptr) {
			text = reinterpret_cast<char16_t const *>(request.Text.PeekBuffer());
		}
		return result == 1 ? text : std::u16string(u"<not 1>");
	};
	void * const player = W23dStage::Item(0x50B);
	Check("tooltip: none", tip(player, 0) == u"MISSING:'STT:PlayerNone'");
	Check("tooltip: easy", tip(player, 1) == u"MISSING:'STT:PlayerDumbAI'");
	Check("tooltip: normal", tip(player, 2) == u"MISSING:'STT:PlayerSmartAI'");
	Check("tooltip: hard", tip(player, 3) == u"MISSING:'STT:PlayerGeniusAI'");
	Check("tooltip: other data, empty", tip(player, 4).empty());
	Check("tooltip: value -1, empty", tip(player, -1).empty());
	Check("tooltip: no control, empty", tip(nullptr, 1).empty());
	Set_Combo(GDlgSupp::ControlCId(2), {-2, 0, 1}, 0);
	Check("tooltip: a start combo", tip(W23dStage::Item(GDlgSupp::ControlCId(2)), 1) == u"MISSING:'STT:HostComboStart'");
	Check("tooltip: another control, empty", tip(W23dStage::Item(0x601), 1).empty());
	W23dStage::Remove();
}

void Options()
{
	SessionClass & session = SessionClass::Instance;
	SessionOptionsClass & options = session.Skirmish;
	std::strcpy(session.Handle, "Tester");
	options.MPGameMode = 9; // past the modes: the first
	options.ScenIndex = 7;  // past the maps: 0
	options.GameSpeed = 2;
	options.Credits = 7500;
	options.UnitCount = 12;
	options.ShortGame = true;
	options.SuperWeaponsAllowed = false;
	options.BuildOffAlly = true;
	options.MCVRepacks = true;
	options.CratesAppear = false;
	int const kinds[8] = {0, 4, 1, 6, 5, 3, 1, 1};
	for (int row = 0; row < 8; ++row) {
		options.SlotData[row][0] = kinds[row];
		options.SlotData[row][1] = -2;
		options.SlotData[row][2] = -2;
	}
	session.Config.AIPlayers = 5;
}

// The messages sent to control `id`, as "msg w l" (hex message, decimal
// parameters).
std::vector<std::string> Sent_To(int id)
{
	std::vector<std::string> out;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'S' && Id_Of(call.Window) == id) {
			char line[64];
			std::snprintf(line, sizeof line, "%x %lu %ld", call.Message, static_cast<unsigned long>(call.WParam),
				static_cast<long>(call.LParam));
			out.push_back(line);
		}
	}
	return out;
}

void TestPrepare()
{
	SessionClass & session = SessionClass::Instance;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = new RulesClass; // money 2500 to 10000 by 100, units 1 to 20
	static ScenarioClass scenario; // the preview reads the start points into it
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	session.GameMode = 5;
	MPGameModeClass::ModeList()->Clear();
	TheMode.MPModeIndex = 1;
	TheMode.AlliesAllowed = true;
	TheMode.MapFilter = "standard";
	TheMode.Calls20 = 0;
	MPGameModeClass::ModeList()->AddItem(&TheMode);
	Set_Maps(false);
	session.MPGameMode = nullptr;
	Options();

	Install();
	std::intptr_t const answer = SkirmishDialog::Procedure(Dialog(), 0x497, 0, 0);
	Check("prepare: 0", answer == 0);
	Check("prepare: no computer players", session.Config.AIPlayers == 0);
	Check("prepare: the name", NameText == u"Tester" && Sent_To(0x6A0).size() == 3 && Sent_To(0x6A0)[0] == "c5 19 0"
		&& Sent_To(0x6A0)[2] == "4d1 1 0");
	bool filled = true;
	for (int const id : PlayerCombos) {
		filled = filled && Combos[id].Data == std::vector<std::intptr_t>{-1, 2, 1, 0};
	}
	Check("prepare: the player combos none, easy, normal, hard", filled);
	// Rows 1 hard, 2 none, 3 easy, 4 normal; 5 to 7 none (the five-player
	// map hides them, choosing none).
	std::intptr_t const chosen[7] = {3, 0, 1, 2, 0, 0, 0};
	bool selected = true;
	for (int i = 0; i < 7; ++i) {
		selected = selected && Combos[PlayerCombos[i]].Selected == chosen[i];
	}
	Check("prepare: the computers from the slots", selected);
	Check("prepare: row 2 without one, its side disabled", First_Enable(GDlgSupp::ControlAId(2)) == 0);
	std::vector<int> playersHidden;
	for (int const id : Shown(0)) {
		for (int const player : PlayerCombos) {
			if (id == player) {
				playersHidden.push_back(id);
			}
		}
	}
	Check("prepare: rows 5 to 7 hidden", playersHidden == std::vector<int>({0x51B, 0x51C, 0x51D}));
	Check("prepare: the first mode", session.Skirmish.MPGameMode == 1 && session.Config.MPModeIndex == 1
		&& session.MPGameMode == &TheMode && TheMode.Calls20 == 1);
	Check("prepare: map 0", session.Skirmish.ScenIndex == 0 && session.Config.ScenarioIndex == 0
		&& std::strcmp(session.ScenarioFilename, "w23d_five.map") == 0);
	Check("prepare: the speed slider", Sent_To(0x529) == std::vector<std::string>({"406 1 393216", "405 1 4"}));
	Check("prepare: the money slider", Sent_To(0x511)
		== std::vector<std::string>({"406 1 " + std::to_string(2500 + (10000 << 16)), "405 1 7500", "4ab 0 100"}));
	Check("prepare: the units slider", Sent_To(0x50C) == std::vector<std::string>({"406 1 " + std::to_string(1 + (20 << 16)), "405 1 12"}));
	Check("prepare: the options", session.Config.GameSpeed == 2 && session.Config.Money == 7500
		&& session.Config.UnitCount == 12 && session.Config.ShortGame && !session.Config.SWAllowed
		&& session.Config.BuildOffAlly && session.Config.MCVRedeploy && !session.Config.Crates);
	Check("prepare: the check boxes", Sent_To(0x54E) == std::vector<std::string>({"f1 1 0"})
		&& Sent_To(0x69A) == std::vector<std::string>({"f1 0 0"}) && Sent_To(0x69D) == std::vector<std::string>({"f1 1 0"})
		&& Sent_To(0x693) == std::vector<std::string>({"f1 1 0"}) && Sent_To(0x696) == std::vector<std::string>({"f1 0 0"}));
	W23dStage::Remove();

	// The mode does not take map 0: its first valid map (1, three players).
	Options();
	TheMode.MapFilter = "other";
	TheMode.Valid = 1;
	Install();
	SkirmishDialog::Prepare(Dialog(), 0, 0);
	Check("prepare: another map", session.Skirmish.ScenIndex == 1 && session.Config.ScenarioIndex == 1
		&& std::strcmp(session.ScenarioFilename, "w23d_three.map") == 0);
	Check("prepare: three players, rows 3 to 7 hidden", Combos[0x516].Selected == 0 && Combos[0x51A].Selected == 0);
	W23dStage::Remove();

	if constexpr (Fixes::Enabled) {
		// No mode at all: the combos filled, nothing more (FIX
		// SkirmishPrepareNoMode: the executable reads through null).
		Options();
		MPGameModeClass::ModeList()->Clear();
		Install();
		SkirmishDialog::Prepare(Dialog(), 0, 0);
		Check("prepare: no mode, the combos filled", Combos[0x50B].Data.size() == 4);
		Check("prepare: no mode, index 0 and no sliders", session.Config.MPModeIndex == 0 && Sent_To(0x529).empty());
		W23dStage::Remove();
	}

	session.MPGameMode = nullptr;
	session.MultiMission.Clear();
	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	delete RulesClass::Instance;
	RulesClass::Instance = savedRules;
	ScenarioClass::Instance = savedScenario;
	session.GameMode = 0;
}


// --- the commands ----------------------------------------------------------

// The hidden surface: the dialog frame's clear and copy do nothing.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

// The EnableWindow values sent to control `id`, in order.
std::vector<int> Enables(int id)
{
	std::vector<int> values;
	for (W23dStage::Call const & call : W23dStage::Calls('E')) {
		if (Id_Of(call.Window) == id) {
			values.push_back(static_cast<int>(call.WParam));
		}
	}
	return values;
}

// Whether the map list is on the dialog stack.
bool Map_List_Open()
{
	for (int i = 0; i < UI::DialogCount; ++i) {
		if (UI::DialogStack[i].Window == NetShare::MapDialog) {
			return true;
		}
	}
	return false;
}

// The open map list closed with `result` (from the game's callback, where
// the list's idle work ends).
void Close_Map_List(int result)
{
	if (Map_List_Open()) {
		UI::CloseDialog(NetShare::MapDialog, result);
	}
}

// The ShowWindow commands and InvalidateRect calls of the dialog itself,
// as "show N" and "paint".
std::vector<std::string> Dialog_Calls()
{
	std::vector<std::string> out;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Window != Dialog()) {
			continue;
		}
		if (call.Kind == 'W') {
			out.push_back("show " + std::to_string(call.WParam));
		} else if (call.Kind == 'I') {
			out.push_back("paint");
		}
	}
	return out;
}

int TheAnswer = 0;

// The stage for a start or back press: the skirmish dialog made first (so
// the message box is the second window), its answer TheAnswer (-5), the
// message box's OK pressed in the first pump round it runs.
void Start_Stage()
{
	Install();
	W23dStage::Opened.push_back(W23dStage::Made{0x102, &SkirmishDialog::Procedure});
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&TheAnswer);
	TheAnswer = -5;
	W23dStage::OnPump = [](int) {
		if (W23dStage::Opened.size() > 1 && W23dStage::Opened.back().Template == 0xCE) {
			W23dStage::Press(0x5AE);
		}
	};
}

// Computers (data `data`, -1 none) in the seven player combos.
void Computers(std::vector<std::intptr_t> const & data)
{
	for (int place = 0; place < 7; ++place) {
		std::intptr_t const chosen = place < static_cast<int>(data.size()) ? data[static_cast<std::size_t>(place)] : -1;
		std::intptr_t const index = chosen == -1 ? 0 : chosen == 2 ? 1 : chosen == 1 ? 2 : 3;
		Set_Combo(PlayerCombos[place], {-1, 2, 1, 0}, index);
	}
}

void Clear_Nodes()
{
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		delete NodeNameType::Array.Items[i];
	}
	NodeNameType::Array.Clear();
}

void TestCommand()
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	session.GameMode = 5;
	MPGameModeClass::ModeList()->Clear();
	TheMode.MPModeIndex = 1;
	TheMode.AlliesAllowed = true;
	TheMode.MapFilter = "standard";
	TheMode.Refuses = false;
	MPGameModeClass::ModeList()->AddItem(&TheMode);
	session.MPGameMode = &TheMode;
	Set_Maps(false);
	config.MPModeIndex = 1;
	config.ScenarioIndex = 0; // five players
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	static Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Game::IsActive = true;

	// A player combo: the row's controls follow the choice.
	Install();
	Set_Combo(0x516, {-1, 2, 1, 0}, 0);
	SkirmishDialog::Command(Dialog(), 0x516, W23dStage::Item(0x516), 1);
	Check("command: row 3 none, its colour disabled", First_Enable(GDlgSupp::ControlBId(3)) == 0);
	Install();
	Set_Combo(0x516, {-1, 2, 1, 0}, 1);
	SkirmishDialog::Command(Dialog(), 0x516, W23dStage::Item(0x516), 1);
	Check("command: row 3 easy, its colour enabled", First_Enable(GDlgSupp::ControlBId(3)) == 1);
	W23dStage::Remove();

	// A side combo: its side asked for the row's icon (any code).
	Install();
	Set_Combo(0x513, {3}, 0);
	SkirmishDialog::Command(Dialog(), 0x513, W23dStage::Item(0x513), 0);
	Check("command: row 2's side asked", Sent_To(0x513) == std::vector<std::string>({"147 0 0", "150 0 0"}));
	W23dStage::Remove();

	// A colour or start combo: taken on a selection change (1) only, the
	// combos of every row filled again.
	Install();
	SkirmishDialog::Command(Dialog(), 0x6A2, W23dStage::Item(0x6A2), 0);
	SkirmishDialog::Command(Dialog(), 0x6A4, W23dStage::Item(0x6A4), 2);
	Check("command: colour and start, code not 1, nothing", W23dStage::Log.empty());
	auto refilled = [](int (*control)(int)) {
		bool all = true;
		for (int row = 0; row < 8; ++row) {
			std::vector<std::string> const sent = Sent_To(control(row));
			all = all && std::find(sent.begin(), sent.end(), "14b 0 0") != sent.end();
		}
		return all;
	};
	SkirmishDialog::Command(Dialog(), 0x6A2, W23dStage::Item(0x6A2), 1);
	Check("command: a colour taken, the colour combos filled again", refilled(&GDlgSupp::ControlBId));
	W23dStage::Log.clear();
	SkirmishDialog::Command(Dialog(), 0x6A4, W23dStage::Item(0x6A4), 1);
	Check("command: a start taken, the start combos filled again", refilled(&GDlgSupp::ControlCId));
	W23dStage::Remove();

	// The start button: not clicked (code 1), nothing.
	Start_Stage();
	SkirmishDialog::Command(Dialog(), 0x617, W23dStage::Item(0x617), 1);
	Check("start: code 1, nothing", W23dStage::Log.empty() && TheAnswer == -5);
	W23dStage::Remove();

	// Refused: six players on the five-player map.
	Start_Stage();
	Computers({0, 1, 2, 0, 1});
	SkirmishDialog::Command(Dialog(), 0x617, W23dStage::Item(0x617), 0);
	Check("start: too small, refused in a box", W23dStage::Opened.size() == 2 && W23dStage::Opened[1].Template == 0xCE
		&& BoxText == u"MISSING:'TXT_SCENARIO_TOO_SMALL'" && TheAnswer == -5);
	Check("start: too small, five computers counted", config.AIPlayers == 5);
	Check("start: too small, the button disabled then enabled", Enables(0x617) == std::vector<int>({0, 1}));
	W23dStage::Remove();

	// Refused: the player alone.
	Start_Stage();
	Computers({});
	SkirmishDialog::Command(Dialog(), 0x617, W23dStage::Item(0x617), 0);
	Check("start: alone, refused", BoxText == u"MISSING:'TXT_NEED_AT_LEAST_TWO_PLAYERS'" && TheAnswer == -5
		&& config.AIPlayers == 0);
	W23dStage::Remove();

	// Refused: the player on the team of every computer (rows 1 and 2).
	Start_Stage();
	Computers({0, 2});
	Set_Combo(0x76D, {1}, 0);
	Set_Combo(GDlgSupp::ControlDId(1), {1}, 0);
	Set_Combo(GDlgSupp::ControlDId(2), {1}, 0);
	SkirmishDialog::Command(Dialog(), 0x617, W23dStage::Item(0x617), 0);
	Check("start: one team, refused", BoxText == u"MISSING:'TXT_CANNOT_ALLY'" && TheAnswer == -5);
	W23dStage::Remove();

	// Refused by the mode: its message.
	Start_Stage();
	Computers({0});
	TheMode.Refuses = true;
	SkirmishDialog::Command(Dialog(), 0x617, W23dStage::Item(0x617), 0);
	Check("start: the mode refuses, its message", BoxText == u"Mode says no" && TheAnswer == -5
		&& Enables(0x617) == std::vector<int>({0, 1}));
	W23dStage::Remove();

	// Back with the mode refusing: no box, the options kept, the map 0
	// outside the list (no player checks: none counted on it).
	Start_Stage();
	Computers({0});
	config.ScenarioIndex = 5;
	session.Skirmish.ScenIndex = 3;
	SkirmishDialog::Command(Dialog(), 0x5C0, W23dStage::Item(0x5C0), 0);
	Check("back: no box, the answer 0x5C0", W23dStage::Opened.size() == 1 && TheAnswer == 0x5C0 && Enables(0x617).empty());
	Check("back: the map 0 outside the list", session.Skirmish.ScenIndex == 0 && session.Skirmish.MPGameMode == 1);
	TheMode.Refuses = false;
	config.ScenarioIndex = 0;
	Clear_Nodes();
	W23dStage::Remove();

	// Started: computers in rows 1 (hard) and 3 (easy), the player on team
	// 1 apart from row 1's team 0.
	Start_Stage();
	Computers({0, -1, 2});
	NameAnswer = u"Ann";
	Set_Combo(0x6A1, {3}, 0);
	Set_Combo(0x6A2, {5}, 0);
	Set_Combo(0x6A3, {2}, 0);
	Set_Combo(0x76D, {1}, 0);
	Set_Combo(GDlgSupp::ControlAId(1), {4}, 0);
	Set_Combo(GDlgSupp::ControlBId(1), {6}, 0);
	Set_Combo(GDlgSupp::ControlCId(1), {1}, 0);
	Set_Combo(GDlgSupp::ControlDId(1), {0}, 0);
	Set_Combo(GDlgSupp::ControlAId(3), {7}, 0);
	Set_Combo(GDlgSupp::ControlBId(3), {2}, 0);
	Set_Combo(GDlgSupp::ControlCId(3), {3}, 0);
	Set_Combo(GDlgSupp::ControlDId(3), {1}, 0);
	Positions = {{0x529, 2}, {0x511, 5000}, {0x50C, 7}, {0x54E, 1}, {0x69A, 0}, {0x69D, 1}, {0x693, 0}, {0x696, 1}};
	for (int slot = 0; slot < 8; ++slot) {
		config.AISlots.Difficulties[slot] = 9;
		config.AISlots.Countries[slot] = 9;
		config.AISlots.Colors[slot] = 9;
		config.AISlots.Starts[slot] = 9;
		config.AISlots.Allies[slot] = 9;
		session.Skirmish.SlotData[slot][0] = 9;
	}
	config.FogOfWar = true;
	config.BridgeDestruction = false;
	config.HarvesterTruce = true;
	config.MultiEngineer = true;
	GameOptionsClass::Instance.GameSpeed = 0;
	std::strcpy(session.Handle, "Old");
	Clear_Nodes();
	ModemLobby::Preview = new PreviewClass();
	SkirmishDialog::Command(Dialog(), 0x617, W23dStage::Item(0x617), 0);
	Check("start: no box, the answer 0x617", W23dStage::Opened.size() == 1 && TheAnswer == 0x617);
	Check("start: the button disabled only", Enables(0x617) == std::vector<int>({0}));
	Check("start: two computers, the mode and map kept", config.AIPlayers == 2 && session.Skirmish.MPGameMode == 1
		&& session.Skirmish.ScenIndex == 0);
	Check("start: the name, side and colour", std::strcmp(session.Handle, "Ann") == 0 && session.idxSide == 3
		&& session.PlayerColor == 5);
	AISlotsStruct const & slots = config.AISlots;
	Check("start: row 1's slot", slots.Difficulties[1] == 0 && slots.Countries[1] == 4 && slots.Colors[1] == 6
		&& slots.Starts[1] == 1 && slots.Allies[1] == 0);
	Check("start: row 3's slot", slots.Difficulties[3] == 2 && slots.Countries[3] == 7 && slots.Colors[3] == 2
		&& slots.Starts[3] == 3 && slots.Allies[3] == 1);
	Check("start: row 2's slot untouched", slots.Difficulties[2] == 9 && slots.Countries[2] == 9);
	int const (&data)[8][3] = session.Skirmish.SlotData;
	Check("start: the skirmish rows (hard 4, none 1, easy 6)", data[1][0] == 4 && data[1][1] == 4 && data[1][2] == 6
		&& data[2][0] == 1 && data[2][1] == -1 && data[2][2] == -1 && data[3][0] == 6 && data[3][1] == 7
		&& data[3][2] == 2 && data[7][0] == 1 && data[0][0] == 9);
	bool nodeOk = NodeNameType::Array.Count == 1;
	if (nodeOk) {
		NodeNameType const & node = *NodeNameType::Array.Items[0];
		nodeOk = std::u16string(reinterpret_cast<char16_t const *>(node.Name)) == u"Ann" && node.Country == 3
			&& node.Color == 5 && node.StartPoint == 2 && node.Team == 1 && node.Time == -1;
	}
	Check("start: the player's node", nodeOk);
	Check("start: the sliders", config.GameSpeed == 4 && GameOptionsClass::Instance.GameSpeed == 4
		&& config.Money == 5000 && config.UnitCount == 7 && session.Skirmish.GameSpeed == 4
		&& session.Skirmish.Credits == 5000 && session.Skirmish.UnitCount == 7);
	Check("start: the check boxes", config.ShortGame && !config.SWAllowed && config.BuildOffAlly && !config.MCVRedeploy
		&& config.Crates && session.Skirmish.ShortGame && !session.Skirmish.SuperWeaponsAllowed
		&& session.Skirmish.BuildOffAlly && !session.Skirmish.MCVRepacks && session.Skirmish.CratesAppear);
	Check("start: the fixed switches", !config.FogOfWar && config.BridgeDestruction && !config.HarvesterTruce
		&& !config.MultiEngineer);
	Check("start: the preview deleted", ModemLobby::Preview == nullptr);
	Clear_Nodes();
	W23dStage::Remove();

	// The map button, the list cancelled: the map chosen again, the dialog
	// hidden and shown, its preview fetched, two repaints.
	{
		CallBackProbe::Probe const service{[] { Close_Map_List(2); }};
		Install();
		W23dStage::Opened.push_back(W23dStage::Made{0x102, &SkirmishDialog::Procedure}); // the list is the second window
		config.ScenarioIndex = 1;
		config.MPModeIndex = 1;
		session.ScenarioFilename[0] = 0;
		SkirmishDialog::Command(Dialog(), 0x5AA, W23dStage::Item(0x5AA), 0);
		Check("map: cancelled, the map again", config.ScenarioIndex == 1
			&& std::strcmp(session.ScenarioFilename, "w23d_three.map") == 0);
		Check("map: cancelled, hidden, fetched, shown, fetched, repainted", Dialog_Calls()
			== std::vector<std::string>({"show 0", "paint", "show 5", "paint", "paint"}));
		W23dStage::Remove();
	}
	// Picked: map 0 (five players), rows 3 and 4 shown.
	{
		CallBackProbe::Probe const service{[] {
			if (Map_List_Open()) {
				SessionClass::Instance.Config.ScenarioIndex = 0;
				UI::CloseDialog(NetShare::MapDialog, 1);
			}
		}};
		Install();
		W23dStage::Opened.push_back(W23dStage::Made{0x102, &SkirmishDialog::Procedure});
		config.ScenarioIndex = 1;
		SkirmishDialog::Command(Dialog(), 0x5AA, W23dStage::Item(0x5AA), 0);
		Check("map: picked, the map", config.ScenarioIndex == 0
			&& std::strcmp(session.ScenarioFilename, "w23d_five.map") == 0);
		std::vector<int> shown;
		for (int const id : Shown(5)) {
			for (int const player : PlayerCombos) {
				if (id == player) {
					shown.push_back(id);
				}
			}
		}
		Check("map: picked, rows 3 and 4 shown", shown == std::vector<int>({0x516, 0x51A}));
		Check("map: picked, hidden, shown, fetched", Dialog_Calls()
			== std::vector<std::string>({"show 0", "show 5", "paint"}));
		W23dStage::Remove();
	}

	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	session.MPGameMode = nullptr;
	session.MultiMission.Clear();
	MPGameModeClass::ModeList()->Clear();
	DSurface::Hidden = savedHidden;
	ScenarioClass::Instance = savedScenario;
	session.GameMode = 0;
}
} // namespace

int main()
{
	StringTable::Labels = new CSFLabel[1]; // a loaded table without labels, kept to the end
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	mkdir("w23d_skirmish.d", 0755);
	if (chdir("w23d_skirmish.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	WriteText("w23d_five.map", "[Waypoints]\n0=100\n1=200\n2=300\n3=400\n4=500\n");
	WriteText("w23d_three.map", "[Waypoints]\n0=100\n1=200\n2=300\n");
	WriteText("RandMap.Sed", "[RandomMap]\nNumPlayers=4\n");
	TestResetTeams();
	TestRows();
	TestPlayersChanged();
	TestRun();
	TestProcedure();
	TestPrepare();
	TestCommand();
	RawFileClass("w23d_five.map").DeleteFile();
	RawFileClass("w23d_three.map").DeleteFile();
	RawFileClass("RandMap.Sed").DeleteFile();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		++failures;
	}
	rmdir("w23d_skirmish.d");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_skirmish: all passed\n");
	return 0;
}
