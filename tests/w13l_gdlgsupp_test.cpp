// The multiplayer dialog's choice lists and combo boxes (GDlgSupp.cpp,
// wave 13b, lower range).
// VERIFIES 0x4E38A0 (GDlgSupp::SideName)
// VERIFIES 0x4E3A00 (GDlgSupp::FillSideCombo)
// VERIFIES 0x4E3B00 (GDlgSupp::FillObserverCombo)
// VERIFIES 0x4E4170 (GDlgSupp::SelectedSide)
// VERIFIES 0x4E42A0 (GDlgSupp::ColorName)
// VERIFIES 0x4E43C0 (GDlgSupp::InitColorChoices)
// VERIFIES 0x4E4580 (GDlgSupp::ColorTaken)
// VERIFIES 0x4E45A0 (GDlgSupp::FillColorCombo)
// VERIFIES 0x4E4770 (GDlgSupp::FillRandomColorCombo)
// VERIFIES 0x4E4E20 (GDlgSupp::SelectedColor)
// VERIFIES 0x4E4F30 (GDlgSupp::HostStartText)
// VERIFIES 0x4E4F50 (GDlgSupp::InitStartChoices)
// VERIFIES 0x4E4FC0 (GDlgSupp::ResetStartChoices)
// VERIFIES 0x4E50A0 (GDlgSupp::StartTaken)
// VERIFIES 0x4E50C0 (GDlgSupp::FillStartCombo)
// VERIFIES 0x4E5260 (GDlgSupp::FillRandomStartCombo)
// VERIFIES 0x4E5900 (GDlgSupp::SelectedStart)
// VERIFIES 0x4E5AC0 (GDlgSupp::InitTeamChoices)
// VERIFIES 0x4E5CB0 (GDlgSupp::FillNoTeamCombo)
// VERIFIES 0x4E6030 (GDlgSupp::SelectedTeam)
//
// Expected values by hand from the disassembly. The string table is
// "loaded" with no labels, so every text is the MISSING:'label' string and
// names its label; the dialog calls go to a small combo box model that
// keeps the items and logs the messages in order.
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"

#include <cstdint>
#include <cstdio>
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

std::string Narrow(WideChar const * text)
{
	std::string out;
	if (text == nullptr) {
		return "<null>";
	}
	for (; *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Missing(char const * label)
{
	return std::string("MISSING:'") + label + "'";
}

// --- a combo box model --------------------------------------------------

struct Item
{
	void const * Text = nullptr;
	std::intptr_t Data = 0;
	std::intptr_t Color = 0;
};

struct Combo
{
	std::vector<Item> Items;
	std::intptr_t Selected = -1;
	bool Visible = true;
	std::vector<unsigned> Log;         // message ids in order
	std::map<unsigned, std::intptr_t> Last; // lParam (or wParam for 0x14E) of the last 0x4DD/0x4DE/0x4F1/0x14E
	int Shows = 0;
};

std::map<int, Combo> combos;
void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xD1A0));

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

Combo & ComboOf(void * window)
{
	return combos[static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000)];
}

void * ItemHandler(void * dialog, int id)
{
	return dialog == Dialog ? WindowOf(id) : nullptr;
}

int ShowHandler(void * window, int command)
{
	Combo & combo = ComboOf(window);
	bool const was = combo.Visible;
	combo.Visible = command != 0;
	++combo.Shows;
	return was ? 1 : 0;
}

std::intptr_t SendHandler(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Combo & combo = ComboOf(window);
	combo.Log.push_back(message);
	switch (message) {
	case 0x14B:
		combo.Items.clear();
		combo.Selected = -1;
		return 0;
	case 0x4C2:
		combo.Items.push_back(Item{reinterpret_cast<void const *>(static_cast<std::uintptr_t>(lParam)), 0, 0});
		return static_cast<std::intptr_t>(combo.Items.size() - 1);
	case 0x151:
		combo.Items.at(wParam).Data = lParam;
		return 0;
	case 0x498:
		combo.Items.at(wParam).Color = lParam;
		return 0;
	case 0x14E:
		combo.Selected = static_cast<std::intptr_t>(wParam);
		combo.Last[message] = static_cast<std::intptr_t>(wParam);
		return 0;
	case 0x147:
		return combo.Selected;
	case 0x150:
		return wParam < combo.Items.size() ? combo.Items[wParam].Data : -1;
	default:
		combo.Last[message] = lParam;
		return 0;
	}
}

std::string TextOf(Item const & item)
{
	return Narrow(static_cast<WideChar const *>(item.Text));
}

bool LogIs(Combo const & combo, std::vector<unsigned> const & expected)
{
	return combo.Log == expected;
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

// --- the texts --------------------------------------------------------------

void TestTexts()
{
	Check("side -2", Narrow(GDlgSupp::SideName(-2)) == Missing("STT:PlayerSideRandom"));
	Check("side -3", Narrow(GDlgSupp::SideName(-3)) == Missing("STT:PlayerSideObserver"));
	Check("side 0", Narrow(GDlgSupp::SideName(0)) == Missing("STT:PlayerSideAmerica"));
	Check("side 4", Narrow(GDlgSupp::SideName(4)) == Missing("STT:PlayerSideBritain"));
	Check("side 9", Narrow(GDlgSupp::SideName(9)) == Missing("STT:PlayerSideYuriCountry"));
	Check("side 10: none", GDlgSupp::SideName(10) == nullptr && GDlgSupp::SideName(-1) == nullptr);
	// Library Alpha 1 (RockPatch 1.02): STT:Countryn past the tenth.
	Library::Select(Library::Id::Alpha1);
	Check("alpha1 side 10", Narrow(GDlgSupp::SideName(10)) == Missing("STT:Country10")
		&& Narrow(GDlgSupp::SideName(23)) == Missing("STT:Country23") && GDlgSupp::SideName(-1) == nullptr);
	Library::Clear();

	Check("colour -2", Narrow(GDlgSupp::ColorName(-2)) == Missing("STT:PlayerColorRandom"));
	Check("colour 0", Narrow(GDlgSupp::ColorName(0)) == Missing("STT:PlayerColorGold"));
	Check("colour 5", Narrow(GDlgSupp::ColorName(5)) == Missing("STT:PlayerColorSkyBlue"));
	Check("colour 8", Narrow(GDlgSupp::ColorName(8)) == Missing("STT:PlayerColorObserver"));
	Check("colour 9 and -1: none", GDlgSupp::ColorName(9) == nullptr && GDlgSupp::ColorName(-1) == nullptr);

	Check("host start", Narrow(GDlgSupp::HostStartText()) == Missing("STT:HostComboStart"));
}

// --- the choice lists -------------------------------------------------------

void TestChoices()
{
	GDlgSupp::InitColorChoices();
	Check("colours: abbreviations", Narrow(GDlgSupp::ColorChoices[0].Name) == Missing("GUI:GoldAbbrev")
		&& Narrow(GDlgSupp::ColorChoices[5].Name) == Missing("GUI:SkyBlueAbbrev")
		&& Narrow(GDlgSupp::ColorChoices[8].Name) == Missing("GUI:GrayAbbrev"));
	Check("colours: the COLORREFs", GDlgSupp::ColorChoices[0].Value == 0x0DE2DD && GDlgSupp::ColorChoices[1].Value == 0x1919FF
		&& GDlgSupp::ColorChoices[8].Value == 0x606060);
	bool allFree = true;
	for (GDlgSupp::Choice const & c : GDlgSupp::ColorChoices) {
		allFree = allFree && c.Owner == -1;
	}
	Check("colours: all free", allFree && !GDlgSupp::ColorTaken(0) && !GDlgSupp::ColorTaken(8));
	GDlgSupp::ColorChoices[3].Owner = 2;
	Check("colours: one taken", GDlgSupp::ColorTaken(3));

	GDlgSupp::StartChoices[4].Value = 77;
	GDlgSupp::InitStartChoices();
	Check("starts: 1 .. 8, then 0", Narrow(GDlgSupp::StartChoices[0].Name) == "1" && Narrow(GDlgSupp::StartChoices[7].Name) == "8"
		&& Narrow(GDlgSupp::StartChoices[8].Name) == "0");
	Check("starts: free, values untouched", GDlgSupp::StartChoices[8].Owner == -1 && GDlgSupp::StartChoices[4].Value == 77
		&& !GDlgSupp::StartTaken(0));
	GDlgSupp::ResetStartChoices(4);
	Check("reset 4: four free, the rest closed", GDlgSupp::StartChoices[3].Owner == -1 && GDlgSupp::StartChoices[4].Owner == -2
		&& GDlgSupp::StartChoices[8].Owner == -2 && GDlgSupp::StartTaken(4) && !GDlgSupp::StartTaken(3));
	GDlgSupp::ResetStartChoices(9);
	Check("reset 9: all free", GDlgSupp::StartChoices[8].Owner == -1 && GDlgSupp::StartChoices[4].Owner == -1);
	GDlgSupp::ResetStartChoices(0);
	Check("reset 0: all closed", GDlgSupp::StartChoices[0].Owner == -2 && GDlgSupp::StartChoices[8].Owner == -2);

	GDlgSupp::InitTeamChoices();
	Check("teams: A to D and 0", Narrow(GDlgSupp::TeamChoices[0].Name) == Missing("LETTER_A")
		&& Narrow(GDlgSupp::TeamChoices[3].Name) == Missing("LETTER_D") && Narrow(GDlgSupp::TeamChoices[4].Name) == "0");
}

// --- the combos ---------------------------------------------------------------

void TestSideCombos()
{
	static WideChar const alpha[] = u"Alpha";
	static WideChar const beta[] = u"Beta";
	static WideChar const empty[] = u"";
	struct Spec
	{
		WideChar const * Name;
		bool Multiplay;
		int Index;
	};
	Spec const specs[] = {
		{alpha, true, 0},    // listed
		{beta, false, 1},    // not Multiplay
		{beta, true, -3},    // below -2
		{beta, true, 10},    // above 9
		{empty, true, 2},    // no name
		{beta, true, 9},     // listed
		{alpha, true, -2},   // listed (the "random" index)
	};
	HouseTypeClass::Array.Clear();
	for (Spec const & spec : specs) {
		// Never freed: a country's destructor reaches the rules.
		HouseTypeClass * const country = new HouseTypeClass;
		country->UIName = spec.Name;
		country->Multiplay = spec.Multiplay;
		country->ArrayIndex = spec.Index;
		HouseTypeClass::Array.AddItem(country);
	}
	HouseTypeClass::Array.AddItem(nullptr); // a gap is passed over

	Combo & sides = combos[0x6A1];
	GDlgSupp::FillSideCombo(Dialog, 0x6A1);
	Check("sides: random, then the three countries", sides.Items.size() == 4 && TextOf(sides.Items[0]) == Missing("GUI:RandomEx")
		&& sides.Items[0].Data == -2 && TextOf(sides.Items[1]) == "Alpha" && sides.Items[1].Data == 0
		&& TextOf(sides.Items[2]) == "Beta" && sides.Items[2].Data == 9 && TextOf(sides.Items[3]) == "Alpha"
		&& sides.Items[3].Data == -2);
	Check("sides: the messages in order", LogIs(sides, {0x14B, 0x4DE, 0x4C2, 0x151, 0x4C2, 0x151, 0x4C2, 0x151, 0x4C2, 0x151, 0x4F1, 0x14E}));
	Check("sides: 0x4DE 7, 0x4F1 0, the first selected", sides.Last[0x4DE] == 7 && sides.Last[0x4F1] == 0 && sides.Selected == 0);
	Check("sides: was visible, shown again", sides.Visible && sides.Shows == 2);

	Combo & hidden = combos[0x510];
	hidden.Visible = false;
	GDlgSupp::FillObserverCombo(Dialog, 0x510);
	Check("observer: one item, -3", hidden.Items.size() == 1 && TextOf(hidden.Items[0]) == Missing("GUI:Observer")
		&& hidden.Items[0].Data == -3);
	Check("observer: the messages", LogIs(hidden, {0x14B, 0x4DE, 0x4C2, 0x151, 0x14E, 0x4F1}) && hidden.Last[0x4F1] == 1
		&& hidden.Last[0x4DE] == 7);
	Check("observer: was hidden, stays hidden", !hidden.Visible && hidden.Shows == 1);

	// The selection's data; out of range, the mode's slot 10 (or -2).
	GDlgSupp::FillSideCombo(Dialog, 0x6A1);
	sides.Selected = 2;
	Check("selected side: the selection's data", GDlgSupp::SelectedSide(Dialog, 0x6A1, -1) == 9);
	Check("selected side: item 1", GDlgSupp::SelectedSide(Dialog, 0x6A1, 1) == 0);
	sides.Items[1].Data = 10;
	MPGameModeClass * const saved = SessionClass::Instance.MPGameMode;
	SessionClass::Instance.MPGameMode = nullptr;
	Check("selected side: 10 without a mode, -2", GDlgSupp::SelectedSide(Dialog, 0x6A1, 1) == -2);
	Mode mode;
	SessionClass::Instance.MPGameMode = &mode;
	Check("selected side: 10, the mode's answer", GDlgSupp::SelectedSide(Dialog, 0x6A1, 1) == 6);
	sides.Items[1].Data = -4;
	Check("selected side: -4, the mode's answer", GDlgSupp::SelectedSide(Dialog, 0x6A1, 1) == 6);
	sides.Items[1].Data = -3;
	Check("selected side: -3 kept", GDlgSupp::SelectedSide(Dialog, 0x6A1, 1) == -3);
	SessionClass::Instance.MPGameMode = saved;

	// Library Alpha 1 (RockPatch 1.02): the country at index 10 is offered
	// and chosen; an index no country has still goes to the mode.
	Library::Select(Library::Id::Alpha1);
	GDlgSupp::FillSideCombo(Dialog, 0x6A1);
	Check("alpha1 sides: random, then the four countries", sides.Items.size() == 5
		&& TextOf(sides.Items[2]) == "Beta" && sides.Items[2].Data == 10 && sides.Items[3].Data == 9);
	SessionClass::Instance.MPGameMode = &mode;
	while (HouseTypeClass::ArrayCount <= 12) {
		HouseTypeClass::Array.AddItem(nullptr); // room for index 10 (gaps; the game's indexes are places)
	}
	sides.Items[1].Data = 10;
	Check("alpha1 selected side: 10 kept", HouseTypeClass::ArrayCount > 10
		&& GDlgSupp::SelectedSide(Dialog, 0x6A1, 1) == 10);
	sides.Items[1].Data = HouseTypeClass::ArrayCount;
	Check("alpha1 selected side: past the countries, the mode's", GDlgSupp::SelectedSide(Dialog, 0x6A1, 1) == 6);
	SessionClass::Instance.MPGameMode = saved;
	Library::Clear();

	// Library Gamma 2 (Ares 0.2): ListIndex= orders the list (ties in
	// [Countries] order; Gamma 1 offers index 10 now there are 13); a
	// negative one is not listed.
	Library::Select(Library::Id::Gamma2);
	{
		char const * const ids[] = {"G2LA", "G2LB", "G2LC", "G2LD", "G2LE", "G2LF", "G2LG"};
		for (int i = 0; i < 7; ++i) {
			std::snprintf(HouseTypeClass::Array.Items[i]->ID, sizeof(HouseTypeClass::Array.Items[i]->ID), "%s", ids[i]);
		}
		CCINIClass ini;
		ini.WriteString("G2LA", "ListIndex", "200");
		ini.WriteString("G2LF", "ListIndex", "1");
		ini.WriteString("G2LG", "ListIndex", "-1");
		Library::Gamma2::Read_List_Index(&ini);
	}
	GDlgSupp::FillSideCombo(Dialog, 0x6A1);
	Check("gamma2 sides: random, Beta (1), Beta (100), Alpha (200); the negative one gone", sides.Items.size() == 4
		&& TextOf(sides.Items[1]) == "Beta" && sides.Items[1].Data == 9 && TextOf(sides.Items[2]) == "Beta"
		&& sides.Items[2].Data == 10 && TextOf(sides.Items[3]) == "Alpha" && sides.Items[3].Data == 0);
	Library::Clear();
	GDlgSupp::FillSideCombo(Dialog, 0x6A1);
	Check("cleared: gamemd's order", sides.Items.size() == 4 && sides.Items[1].Data == 0 && sides.Items[2].Data == 9);

	HouseTypeClass::Array.Clear();
}

void TestColorCombos()
{
	GDlgSupp::InitColorChoices();
	GDlgSupp::ColorChoices[1].Owner = 3; // red: row 3's
	GDlgSupp::ColorChoices[2].Owner = 5; // blue: row 5's
	GDlgSupp::ColorChoices[8].Owner = -1; // gray is never offered (eight only)

	// Row 3's colour control is 0x524.
	Combo & row3 = combos[0x524];
	GDlgSupp::FillColorCombo(Dialog, 0x524);
	Check("colours row 3: random, then gold, red (its own), green .. pink", row3.Items.size() == 8
		&& TextOf(row3.Items[0]) == Missing("GUI:RandomAsSymbols") && row3.Items[0].Data == -2 && row3.Items[0].Color == -1
		&& row3.Items[1].Data == 0 && row3.Items[1].Color == 0x0DE2DD && row3.Items[2].Data == 1
		&& row3.Items[2].Color == 0x1919FF && row3.Items[3].Data == 3 && row3.Items[7].Data == 7);
	Check("colours row 3: swatches are \"ab\"", std::string(static_cast<char const *>(row3.Items[1].Text)) == "ab");
	Check("colours row 3: its own selected, 0x4DD 1, 0x4DE 9, 0x4F1 0", row3.Selected == 2 && row3.Last[0x4DD] == 1
		&& row3.Last[0x4DE] == 9 && row3.Last[0x4F1] == 0);
	std::vector<unsigned> expected{0x14B, 0x4DD, 0x4DE, 0x4C2, 0x151, 0x498};
	for (int i = 0; i < 7; ++i) {
		expected.insert(expected.end(), {0x4C2, 0x498, 0x151});
	}
	expected.insert(expected.end(), {0x14E, 0x4F1});
	Check("colours row 3: the messages in order", LogIs(row3, expected));

	// A control of no row: row -1 matches the free colours, the last
	// free one is selected (quirk of the comparison).
	Combo & stray = combos[0x999];
	GDlgSupp::FillColorCombo(Dialog, 0x999);
	Check("colours, no row: the free six, the last selected", stray.Items.size() == 7 && stray.Items[6].Data == 7
		&& stray.Selected == 6);

	Combo & randomOnly = combos[0x522];
	GDlgSupp::FillRandomColorCombo(Dialog, 0x522);
	Check("random colour: one item", randomOnly.Items.size() == 1 && TextOf(randomOnly.Items[0]) == Missing("GUI:RandomAsSymbols")
		&& randomOnly.Items[0].Data == -2 && randomOnly.Items[0].Color == -1 && randomOnly.Selected == 0);
	Check("random colour: the messages", LogIs(randomOnly, {0x14B, 0x4DD, 0x4DE, 0x4C2, 0x151, 0x498, 0x14E, 0x4F1})
		&& randomOnly.Last[0x4F1] == 1);

	row3.Selected = 3;
	Check("selected colour: the selection's data", GDlgSupp::SelectedColor(Dialog, 0x524, -1) == 3);
	Check("selected colour: item 2", GDlgSupp::SelectedColor(Dialog, 0x524, 2) == 1);
	row3.Items[2].Data = 40;
	Check("selected colour: unchecked", GDlgSupp::SelectedColor(Dialog, 0x524, 2) == 40);
}

void TestStartCombos()
{
	GDlgSupp::InitStartChoices();
	GDlgSupp::ResetStartChoices(6);   // 0..5 free, 6.. closed
	GDlgSupp::StartChoices[1].Owner = 6; // row 6's (control 0x6AA)
	GDlgSupp::StartChoices[4].Owner = 0;

	Combo & row6 = combos[0x6AA];
	GDlgSupp::FillStartCombo(Dialog, 0x6AA);
	Check("starts row 6: random, 1, 2 (its own), 3, 4, 6", row6.Items.size() == 6
		&& TextOf(row6.Items[0]) == Missing("GUI:RandomAsSymbols") && row6.Items[0].Data == -2 && TextOf(row6.Items[1]) == "1"
		&& row6.Items[2].Data == 1 && TextOf(row6.Items[2]) == "2" && row6.Items[3].Data == 2 && row6.Items[5].Data == 5
		&& TextOf(row6.Items[5]) == "6");
	Check("starts row 6: its own selected", row6.Selected == 2 && row6.Last[0x4F1] == 0);
	std::vector<unsigned> expected{0x14B, 0x4DD, 0x4DE, 0x4C2, 0x151};
	for (int i = 0; i < 5; ++i) {
		expected.insert(expected.end(), {0x4C2, 0x151});
	}
	expected.insert(expected.end(), {0x14E, 0x4F1});
	Check("starts row 6: the messages in order (no colour for random)", LogIs(row6, expected));

	Combo & randomOnly = combos[0x6A3];
	GDlgSupp::FillRandomStartCombo(Dialog, 0x6A3);
	Check("random start: one item", randomOnly.Items.size() == 1 && randomOnly.Items[0].Data == -2
		&& LogIs(randomOnly, {0x14B, 0x4DD, 0x4DE, 0x4C2, 0x151, 0x498, 0x14E, 0x4F1}));

	row6.Selected = 3;
	Check("selected start", GDlgSupp::SelectedStart(Dialog, 0x6AA, -1) == 2 && GDlgSupp::SelectedStart(Dialog, 0x6AA, 5) == 5);
}

void TestTeamCombos()
{
	Combo & team = combos[0x6E5];
	team.Visible = false;
	GDlgSupp::FillNoTeamCombo(Dialog, 0x6E5);
	Check("no team: one item", team.Items.size() == 1 && TextOf(team.Items[0]) == Missing("GUI:NoneAsSymbols")
		&& team.Items[0].Data == -2 && team.Items[0].Color == -1 && team.Selected == 0 && !team.Visible);
	team.Items[0].Data = 3;
	Check("selected team", GDlgSupp::SelectedTeam(Dialog, 0x6E5, -1) == 3 && GDlgSupp::SelectedTeam(Dialog, 0x6E5, 0) == 3);
}

} // namespace

int main()
{
	// A loaded table without labels (one empty entry; Unload frees it).
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	Platform::DialogItemHandler = ItemHandler;
	Platform::ShowWindowHandler = ShowHandler;
	Platform::SendMessageHandler = SendHandler;

	TestTexts();
	TestChoices();
	TestSideCombos();
	TestColorCombos();
	TestStartCombos();
	TestTeamCombos();

	Platform::DialogItemHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	StringTable::Unload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w13l_gdlgsupp: all passed\n");
	return 0;
}
