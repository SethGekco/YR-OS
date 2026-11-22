// VERIFIES 0x6ADC20
// VERIFIES 0x6ACD60
// VERIFIES 0x6ACCA0
// SkirmishDialog::Computer_Choice_Changed (wave 22u, upper range): the
// changed combo's id picks the row (0x50E row 2, 0x51D row 7, any other id
// row 0); with a game mode the row's team combo (rows 1 to 7 for row 0)
// selects team 3 when the mode allows allies (+0x3C read directly), else
// none (-2); the combo's selected data 0..2 enables the row's colour,
// side, start and team controls, anything else sets colour, side and start
// back to random (the row's colour and start choices freed) and disables
// them. Expected values by hand from the disassembly; the dialog calls go
// to a small combo box model keyed by control id (as in w14d_gdlgsupp).
// Update_Team_Controls: control 0x76D enabled with allies; rows 1 to 7's
// team combos enabled with allies and a choice whose data is not -1;
// nothing without 0x76D. Any_Computer_From: rows `row`..7 searched for
// data 0..2 in the dialog at SkirmishDialog::Window; row 0 asks control -1
// first (here a window of its own, answering what the model holds).

#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/skirmishdialog.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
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

struct Combo
{
	std::vector<std::intptr_t> Data;
	std::intptr_t Selected = -1;
	bool Visible = true;
};

std::map<int, Combo> combos;
std::vector<std::pair<int, int>> enables; // (control id, enable)
void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xD1A0));

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
}

void * ItemHandler(void * dialog, int id)
{
	return dialog == Dialog ? WindowOf(id) : nullptr;
}

int ShowHandler(void * window, int command)
{
	Combo & combo = combos[IdOf(window)];
	bool const was = combo.Visible;
	combo.Visible = command != 0;
	return was ? 1 : 0;
}

int EnableHandler(void * window, int enable)
{
	enables.push_back({IdOf(window), enable});
	return 0;
}

std::intptr_t SendHandler(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == nullptr) {
		return -1;
	}
	Combo & combo = combos[IdOf(window)];
	switch (message) {
	case 0x14B:
		combo.Data.clear();
		combo.Selected = -1;
		return 0;
	case 0x4C2:
		combo.Data.push_back(0);
		return static_cast<std::intptr_t>(combo.Data.size() - 1);
	case 0x151:
		combo.Data.at(wParam) = lParam;
		return 0;
	case 0x14E:
		combo.Selected = static_cast<std::intptr_t>(wParam);
		return 0;
	case 0x146:
		return static_cast<std::intptr_t>(combo.Data.size());
	case 0x147:
		return combo.Selected;
	case 0x150:
		return wParam < combo.Data.size() ? combo.Data[wParam] : -1;
	default:
		return 0;
	}
}

void MakeCombo(int id, std::vector<std::intptr_t> const & data, std::intptr_t selected)
{
	Combo & combo = combos[id];
	combo = Combo{};
	combo.Data = data;
	combo.Selected = selected;
}

struct Mode : MPGameModeClass
{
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

// The team combos of rows 0..7: none (-2), then teams 0 to 3; nothing
// selected.
void MakeTeamCombos()
{
	for (int row = 0; row < 8; ++row) {
		MakeCombo(GDlgSupp::ControlDId(row), {-2, 0, 1, 2, 3}, -1);
	}
}

std::vector<std::pair<int, int>> Expected_Enables(int row, int enable)
{
	return {{GDlgSupp::ControlBId(row), enable}, {GDlgSupp::ControlAId(row), enable},
		{GDlgSupp::ControlCId(row), enable}, {GDlgSupp::ControlDId(row), enable}};
}

void Free_Choices()
{
	for (GDlgSupp::Choice & choice : GDlgSupp::ColorChoices) {
		choice.Owner = -1;
	}
	for (GDlgSupp::Choice & choice : GDlgSupp::StartChoices) {
		choice.Owner = -1;
	}
	for (GDlgSupp::Choice & choice : GDlgSupp::TeamChoices) {
		choice.Owner = -1;
	}
}

} // namespace

int main()
{
	Platform::DialogItemHandler = &ItemHandler;
	Platform::ShowWindowHandler = &ShowHandler;
	Platform::SendMessageHandler = &SendHandler;
	Platform::EnableWindowHandler = &EnableHandler;
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	SessionClass & session = SessionClass::Instance;
	int const savedGameMode = session.GameMode;
	MPGameModeClass * const savedMode = session.MPGameMode;
	session.GameMode = 0; // not a network game: no observer rows
	Mode mode;
	session.MPGameMode = &mode;

	// Row 2 (0x50E), allies allowed, a computer chosen (data 1): its team
	// combo selects team 3 (item 4) and holds it; the other rows' team
	// combos are left alone; the four controls are enabled.
	Free_Choices();
	MakeTeamCombos();
	MakeCombo(0x50E, {-1, 0, 1, 2}, 2);
	enables.clear();
	mode.AlliesAllowed = true;
	SkirmishDialog::Computer_Choice_Changed(Dialog, 0x50E);
	Check("row 2: team 3 selected and held", combos[GDlgSupp::ControlDId(2)].Selected == 4
		&& GDlgSupp::TeamChoices[3].Owner == 2);
	Check("row 2: the other team combos untouched", combos[GDlgSupp::ControlDId(1)].Selected == -1
		&& combos[GDlgSupp::ControlDId(3)].Selected == -1 && combos[GDlgSupp::ControlDId(0)].Selected == -1);
	Check("row 2: enabled (colour, side, start, team)", enables == Expected_Enables(2, 1));

	// Row 7 (0x51D), no allies, the slot closed (data -1): team none (item
	// 0, nothing held); colour, side and start back to random, the row's
	// colour and start choices freed (a choice held by another row kept);
	// the four controls disabled.
	Free_Choices();
	MakeTeamCombos();
	MakeCombo(0x51D, {-1, 0, 1, 2}, 0);
	int const sideId = GDlgSupp::ControlAId(7);
	MakeCombo(sideId, {-2, 0, 1}, 2);
	GDlgSupp::ColorChoices[4].Owner = 7;
	GDlgSupp::ColorChoices[5].Owner = 3;
	GDlgSupp::StartChoices[2].Owner = 7;
	enables.clear();
	mode.AlliesAllowed = false;
	SkirmishDialog::Computer_Choice_Changed(Dialog, 0x51D);
	Check("row 7: team none selected, nothing held", combos[GDlgSupp::ControlDId(7)].Selected == 0
		&& GDlgSupp::TeamChoices[0].Owner == -1 && GDlgSupp::TeamChoices[3].Owner == -1);
	Check("row 7: colour and start choices freed", GDlgSupp::ColorChoices[4].Owner == -1
		&& GDlgSupp::StartChoices[2].Owner == -1 && GDlgSupp::ColorChoices[5].Owner == 3);
	Check("row 7: side back to random", combos[sideId].Selected == 0);
	Check("row 7: disabled", enables == Expected_Enables(7, 0));

	// Another id: row 0. The team combos of rows 1 to 7 select team 3 (each
	// holds it in turn: the last, row 7, keeps it); row 0's own is left
	// alone; data 0 enables row 0's controls.
	Free_Choices();
	MakeTeamCombos();
	MakeCombo(0x600, {0}, 0);
	enables.clear();
	mode.AlliesAllowed = true;
	SkirmishDialog::Computer_Choice_Changed(Dialog, 0x600);
	bool allRows = true;
	for (int row = 1; row < 8; ++row) {
		allRows = allRows && combos[GDlgSupp::ControlDId(row)].Selected == 4;
	}
	Check("row 0: rows 1 to 7 take team 3", allRows && GDlgSupp::TeamChoices[3].Owner == 7);
	Check("row 0: its own team combo untouched", combos[GDlgSupp::ControlDId(0)].Selected == -1);
	Check("row 0: enabled", enables == Expected_Enables(0, 1));

	// No game mode: no team chosen; data 3 (not a computer) disables.
	Free_Choices();
	MakeTeamCombos();
	MakeCombo(0x516, {3}, 0);
	enables.clear();
	session.MPGameMode = nullptr;
	SkirmishDialog::Computer_Choice_Changed(Dialog, 0x516);
	Check("no mode: no team chosen", combos[GDlgSupp::ControlDId(3)].Selected == -1);
	Check("no mode: data 3 disables row 3", enables == Expected_Enables(3, 0));

	// Update_Team_Controls: allies, rows 1..7 data {0, -1, 5, 1, -1, 2, 9}.
	std::vector<std::intptr_t> const rowData{0, -1, 5, 1, -1, 2, 9};
	int const playerIds[7] = {0x50B, 0x50E, 0x516, 0x51A, 0x51B, 0x51C, 0x51D};
	for (int place = 0; place < 7; ++place) {
		MakeCombo(playerIds[place], {rowData[static_cast<std::size_t>(place)]}, 0);
	}
	session.MPGameMode = &mode;
	mode.AlliesAllowed = true;
	enables.clear();
	SkirmishDialog::Update_Team_Controls(Dialog);
	std::vector<std::pair<int, int>> expected{{0x76D, 1}};
	for (int place = 0; place < 7; ++place) {
		expected.push_back({GDlgSupp::ControlDId(place + 1), rowData[static_cast<std::size_t>(place)] != -1 ? 1 : 0});
	}
	Check("team controls: allies, -1 rows disabled", enables == expected);
	mode.AlliesAllowed = false;
	enables.clear();
	SkirmishDialog::Update_Team_Controls(Dialog);
	expected.assign({{0x76D, 0}});
	for (int place = 0; place < 7; ++place) {
		expected.push_back({GDlgSupp::ControlDId(place + 1), 0});
	}
	Check("team controls: no allies, all disabled", enables == expected);
	session.MPGameMode = nullptr;
	mode.AlliesAllowed = true;
	enables.clear();
	SkirmishDialog::Update_Team_Controls(Dialog);
	Check("team controls: no mode counts as no allies", enables == expected);
	// No dialog: UI::FindDialog(0x102) finds none, so no control 0x76D.
	enables.clear();
	SkirmishDialog::Update_Team_Controls(nullptr);
	Check("team controls: no dialog, nothing", enables.empty());

	// Any_Computer_From: computers (data 0..2) in rows 1, 4 and 6.
	SkirmishDialog::Window = Dialog;
	Check("any computer: from row 1", SkirmishDialog::Any_Computer_From(1));
	Check("any computer: from row 5 (row 6 has data 2)", SkirmishDialog::Any_Computer_From(5));
	Check("any computer: from row 7 (data 9): none", !SkirmishDialog::Any_Computer_From(7));
	Check("any computer: from row 8: nothing asked", !SkirmishDialog::Any_Computer_From(8));
	MakeCombo(0x51C, {5}, 0); // row 6 no longer a computer
	Check("any computer: from row 5 now none", !SkirmishDialog::Any_Computer_From(5));
	MakeCombo(-1, {1}, 0); // the control -1 row 0 asks first
	Check("any computer: row 0 asks control -1 first", SkirmishDialog::Any_Computer_From(0)
		&& !SkirmishDialog::Any_Computer_From(7));
	SkirmishDialog::Window = nullptr;
	Check("any computer: no window, nothing found", !SkirmishDialog::Any_Computer_From(1));

	session.GameMode = savedGameMode;
	session.MPGameMode = savedMode;
	Free_Choices();
	StringTable::Unload();
	Platform::DialogItemHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	if (failures == 0) {
		std::printf("w22u_b_skirmish: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
