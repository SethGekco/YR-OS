// The online lobby's rows and option texts (wave 20a, WOL pass):
// NetShare::RowIsSettled (a computer row, or a node marked 1 at +0x77; an
// empty row's null node only with the fix), RowCountry (-2, or the mode's slot 10 in an
// online or LAN game with a mode; the computer slot's country; -3 for the
// open observer; the node's, its random -2 included), RowColor, RowStart
// and RowTeam (the computer slot's value, -2 for the placeholders, the
// node's otherwise; -2 for an empty row with the fix), RowAcceptControl
// (0x6D2 + row, -1 outside 0..7), the three "%d," row texts,
// SelectRowStarts / SelectRowTeams (each row's value selected in its
// column C / D combo: the choices then held by the rows; stand-in combos
// answering their item data), ClearOptionTexts (the four first bytes),
// ReadObserverMode ([MultiPlayer] ObserverMode of the settings INI, 0
// without one), Clear_Accept_Button (message 0x4DC 0 0 to control 0x59F of
// the top dialog) and the two name hashes. Expected values by hand from
// the disassembly; the hashes from a small Python model of 0x5E2620 /
// 0x5E2670 (h = len; for i, c: h = (h + c + i) mod 2^32, c signed for the
// narrow one; h = (h << 8 mod 2^32) ^ (h >> 24)): "Ab" 0x436300, "" 0,
// bytes E9 41 0xFFEC41FF, "player1" 0xE0E49A7C; wide E9 41 0xEB4200,
// 4E2D 6587 41 0x9588434E.
// VERIFIES 0x5EA8E0
// VERIFIES 0x5EA920
// VERIFIES 0x5EA9B0
// VERIFIES 0x5EAA10
// VERIFIES 0x5EAA70
// VERIFIES 0x5EAAD0
// VERIFIES 0x5EAB30
// VERIFIES 0x5EAC00
// VERIFIES 0x5EACD0
// VERIFIES 0x5EADA0
// VERIFIES 0x5EAE40
// VERIFIES 0x5E8B40
// VERIFIES 0x5EE190
// VERIFIES 0x5E23A0
// VERIFIES 0x5E2620
// VERIFIES 0x5E2670
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/netsharemarks.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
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

struct Mode : MPGameModeClass
{
	int vt_entry_28() override { return 6; }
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

NodeNameType human{};
NodeNameType guest{};
NodeNameType openSlot{};
NodeNameType closedSlot{};
NodeNameType easySlot{};
NodeNameType normalSlot{};
NodeNameType hardSlot{};
NodeNameType waitingSlot{};
NodeNameType observerSlot{};

// Rows: 0 a settled human (country 5, colour 2, start 3, team 1), 1 easy,
// 2 open, 3 the open observer, 4 a guest with all random, 5 hard,
// 6 waiting, 7 closed (an empty row's null node is read through in the
// executable; the fix's empty row is checked on its own).
void SetRows()
{
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;

	human = NodeNameType{};
	human.Country = 5;
	human.InitialCountry = -1;
	human.Color = 2;
	human.InitialColor = -1;
	human.StartPoint = 3;
	human.InitialStartPoint = -1;
	human.Team = 1;
	human.InitialTeam = -1;
	human.unknown_int_77 = 1;

	guest = NodeNameType{};
	guest.SetCountry(NodeNameType::Random);
	guest.SetColor(NodeNameType::Random);
	guest.SetStartPoint(NodeNameType::Random);
	guest.SetTeam(NodeNameType::Random);

	NodeNameType * const rows[8] = {&human, &easySlot, &openSlot, &observerSlot, &guest, &hardSlot, &waitingSlot, &closedSlot};
	SessionClass & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = rows[row];
		session.Config.AISlots.Countries[row] = 10 + row;
		session.Config.AISlots.Colors[row] = 20 + row;
		session.Config.AISlots.Starts[row] = row;
		session.Config.AISlots.Allies[row] = row % 4;
	}
	session.GameMode = 0;
	session.MPGameMode = nullptr;
}

std::vector<int> Values(int (*value)(int))
{
	std::vector<int> values;
	for (int row = 0; row < 8; ++row) {
		values.push_back(value(row));
	}
	return values;
}

void TestValues()
{
	SetRows();
	std::vector<bool> settled;
	for (int row = 0; row < 8; ++row) {
		settled.push_back(NetShare::RowIsSettled(row));
	}
	Check("settled", settled == std::vector<bool>{true, true, false, false, false, true, false, false});

	Check("country: no mode", Values(NetShare::RowCountry) == std::vector<int>{5, 11, -2, -3, -2, 15, -2, -2});
	Mode mode;
	SessionClass::Instance.MPGameMode = &mode;
	Check("country: a mode outside an online or LAN game",
		Values(NetShare::RowCountry) == std::vector<int>{5, 11, -2, -3, -2, 15, -2, -2});
	SessionClass::Instance.GameMode = 3;
	Check("country: the mode's slot 10 by default",
		Values(NetShare::RowCountry) == std::vector<int>{5, 11, 6, -3, -2, 15, 6, 6});
	SessionClass::Instance.GameMode = 4;
	Check("country: online", NetShare::RowCountry(2) == 6);
	SessionClass::Instance.MPGameMode = nullptr;
	Check("country: online without a mode", NetShare::RowCountry(2) == -2);
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.PlayerRowNodes[2] = &closedSlot;
	Check("country: closed", NetShare::RowCountry(2) == -2);

	Check("colour", Values(NetShare::RowColor) == std::vector<int>{2, 21, -2, -2, -2, 25, -2, -2});
	Check("start", Values(NetShare::RowStart) == std::vector<int>{3, 1, -2, -2, -2, 5, -2, -2});
	Check("team", Values(NetShare::RowTeam) == std::vector<int>{1, 1, -2, -2, -2, 1, -2, -2});
	SessionClass::Instance.PlayerRowNodes[1] = &normalSlot;
	Check("normal computer", NetShare::RowColor(1) == 21 && NetShare::RowIsSettled(1));

	Check("accept control", NetShare::RowAcceptControl(0) == 0x6D2 && NetShare::RowAcceptControl(7) == 0x6D9
		&& NetShare::RowAcceptControl(-1) == -1 && NetShare::RowAcceptControl(8) == -1);

	char text[64];
	std::memset(text, 'x', sizeof text);
	text[sizeof text - 1] = '\0';
	NetShare::RowColorsText(text);
	Check("colours text", std::string(text) == "2,21,-2,-2,-2,25,-2,-2,");
	NetShare::RowStartsText(text);
	Check("starts text", std::string(text) == "3,1,-2,-2,-2,5,-2,-2,");
	NetShare::RowTeamsText(text);
	Check("teams text", std::string(text) == "1,1,-2,-2,-2,1,-2,-2,");

	// An empty row (null node): the executable reads its mark and calls
	// its getters through null.
	if constexpr (Fixes::Enabled) {
		SessionClass::Instance.PlayerRowNodes[7] = nullptr;
		Check("empty row: not settled (fix)", !NetShare::RowIsSettled(7));
		Check("empty row: country kept (fix)", NetShare::RowCountry(7) == -2);
		Check("empty row: colour, start, team -2 (fix)", NetShare::RowColor(7) == -2 && NetShare::RowStart(7) == -2
			&& NetShare::RowTeam(7) == -2);
		NetShare::RowColorsText(text);
		Check("empty row: colours text (fix)", std::string(text) == "2,21,-2,-2,-2,25,-2,-2,");
		SessionClass::Instance.PlayerRowNodes[7] = &closedSlot;
	}
	// A value of three characters with its comma overruns the executable's
	// 4-byte local; whole with the fix.
	if constexpr (Fixes::Enabled) {
		NodeNameType * const keep = SessionClass::Instance.PlayerRowNodes[0];
		NodeNameType wide{};
		wide.Color = 100;
		SessionClass::Instance.PlayerRowNodes[0] = &wide;
		NetShare::RowColorsText(text);
		Check("colours text: 100 whole (fix)", std::string(text) == "100,21,-2,-2,-2,25,-2,-2,");
		SessionClass::Instance.PlayerRowNodes[0] = keep;
	}
}

// The combos: the dialog's item `id` is the window 0x10000 + id (the top
// dialog's 0x20000 + id, logged as "top"). A start
// combo (column C) answers random (-2), then 0 to 7; a team combo
// (column D) -2, then 0 to 3. The selections are recorded.
void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xD1A0));
std::map<int, std::intptr_t> selected;
std::vector<std::string> log;

bool IsStartCombo(int id)
{
	return GDlgSupp::RowOfControlC(id) != -1;
}

bool IsTeamCombo(int id)
{
	return GDlgSupp::RowOfControlD(id) != -1;
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::uintptr_t const handle = reinterpret_cast<std::uintptr_t>(window);
	int const id = static_cast<int>(handle & 0xFFFF);
	char text[64];
	std::snprintf(text, sizeof text, "0x%X to %s0x%X %d %d", message, (handle >> 16) == 2 ? "top " : "",
		static_cast<unsigned>(id), static_cast<int>(wParam), static_cast<int>(lParam));
	log.emplace_back(text);
	if (message == 0x146) { // CB_GETCOUNT
		return IsStartCombo(id) ? 9 : IsTeamCombo(id) ? 5 : 0;
	}
	if (message == 0x150) { // CB_GETITEMDATA
		return wParam == 0 ? -2 : static_cast<std::intptr_t>(wParam) - 1;
	}
	if (message == 0x14E) { // CB_SETCURSEL
		selected[id] = static_cast<std::intptr_t>(wParam);
	}
	return 0;
}

char topDialog = 0;

void * Item(void * dialog, int id)
{
	std::uintptr_t const base = dialog == Dialog ? 0x10000 : dialog == &topDialog ? 0x20000 : 0x30000;
	return reinterpret_cast<void *>(base + static_cast<std::uintptr_t>(id));
}

std::vector<int> Owners(GDlgSupp::Choice const * choices, int count)
{
	std::vector<int> owners;
	for (int i = 0; i < count; ++i) {
		owners.push_back(choices[i].Owner);
	}
	return owners;
}

void TestSelect()
{
	SetRows();
	GDlgSupp::InitStartChoices();
	GDlgSupp::InitTeamChoices(); // the names only
	for (GDlgSupp::Choice & choice : GDlgSupp::TeamChoices) {
		choice.Owner = -1;
	}
	Platform::DialogItemHandler = Item;
	Platform::SendMessageHandler = Send;
	Platform::ShowWindowHandler = [](void *, int) -> int { return 0; };

	log.clear();
	NetShare::SelectRowStarts(Dialog);
	// Row 0 start 3, row 1 (easy) slot 1, row 5 (hard) slot 5; the others
	// random (item 0, nothing held). Each SelectStart refills the combos
	// (FillStartCombos), so only the choices held are read here.
	Check("starts: held", Owners(GDlgSupp::StartChoices, 9) == std::vector<int>{-1, 1, -1, 0, -1, 5, -1, -1, -1});
	bool sawRow0 = false;
	char row0[64];
	std::snprintf(row0, sizeof row0, "0x14E to 0x%X 4 0", static_cast<unsigned>(GDlgSupp::ControlCId(0)));
	for (std::string const & line : log) {
		sawRow0 = sawRow0 || line == row0;
	}
	Check("starts: row 0's item of 3 selected", sawRow0);

	selected.clear();
	NetShare::SelectRowTeams(Dialog);
	// Row 0 team 1 (item 2), row 1 team 1, row 5 team 1; -2 (item 0) for
	// the rest. The old teams are not freed: TeamChoices[1] ends as row 5's.
	Check("teams: held", Owners(GDlgSupp::TeamChoices, 5) == std::vector<int>{-1, 5, -1, -1, -1});
	std::vector<std::intptr_t> items;
	for (int row = 0; row < 8; ++row) {
		items.push_back(selected[GDlgSupp::ControlDId(row)]);
	}
	Check("teams: selected", items == std::vector<std::intptr_t>{2, 2, 0, 0, 0, 2, 0, 0});

	// The accept button of the top dialog.
	UI::TopDialog = &topDialog;
	log.clear();
	NetShare::Clear_Accept_Button();
	char expected[64];
	std::snprintf(expected, sizeof expected, "0x4DC to top 0x%X 0 0", 0x59Fu);
	Check("accept button", log == std::vector<std::string>{expected});
	UI::TopDialog = nullptr;

	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
}

void TestTexts()
{
	std::strcpy(NetShare::OldColorsText, "1,2,");
	std::strcpy(NetShare::ColorsText, "3,4,");
	std::strcpy(NetShare::OptionsText, "options");
	std::strcpy(NetShare::OldOptionsText, "old");
	NetShare::ClearOptionTexts();
	Check("texts: cleared", NetShare::OldColorsText[0] == 0 && NetShare::ColorsText[0] == 0
		&& NetShare::OptionsText[0] == 0 && NetShare::OldOptionsText[0] == 0);
	Check("texts: only the first byte", NetShare::OldColorsText[1] == ',' && NetShare::OptionsText[1] == 'p');

	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);
	Game::ObserverMode = 7;
	NetShare::ReadObserverMode();
	Check("observer mode: 0 by default", Game::ObserverMode == 0);
	CCINIClass::INI_RA2MD.WriteInteger("MultiPlayer", "ObserverMode", 1, 0);
	NetShare::ReadObserverMode();
	Check("observer mode: read", Game::ObserverMode == 1);
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);
	Game::ObserverMode = 0;
}

void TestHashes()
{
	Check("hash: Ab", NetShare::HashName(Wstring("Ab")) == 0x436300u);
	Check("hash: empty", NetShare::HashName(Wstring("")) == 0u);
	char const high[] = {static_cast<char>(0xE9), 'A', '\0'};
	Check("hash: a signed character", NetShare::HashName(Wstring(high)) == 0xFFEC41FFu);
	Check("hash: player1", NetShare::HashName(Wstring("player1")) == 0xE0E49A7Cu);
	WideChar const wide1[] = {0xE9, 'A', 0};
	Check("wide hash: unsigned", NetShare::HashWideName(WideWstring(wide1)) == 0xEB4200u);
	WideChar const wide2[] = {0x4E2D, 0x6587, 'A', 0};
	Check("wide hash: wide characters", NetShare::HashWideName(WideWstring(wide2)) == 0x9588434Eu);
}

} // namespace

int main()
{
	TestValues();
	TestSelect();
	TestTexts();
	TestHashes();
	for (NodeNameType *& node : SessionClass::Instance.PlayerRowNodes) {
		node = nullptr;
	}
	if (failures == 0) {
		std::printf("w20w_netsharerows_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
