// The map layers' Init_IO (wave 16b): the radar layer's (its two buttons),
// the sidebar layer's (its buttons, strips, layout and the diplomacy table)
// and the ladder look-up the table uses in an internet game. Expected
// values by hand from the disassembly; the layout numbers are worked from
// SetSideLayout and PlaceSidebar's rules (Allied side, sidebar bounds
// {632, 158, 168, 442}, an 800 x 600 screen) in the comments below. The
// display layer's Init_IO (0x4A8930) is real since wave 17a: it is seen
// by its effect on the map's button list (a probe gadget forgotten, the
// battlefield's gadget made the list outside Armageddon mode); when it
// ran relative to the layout is not seen any more.
// VERIFIES 0x653010
// VERIFIES 0x6A5310
// VERIFIES 0x77DA50
#include "w12u_shapespy.h"

#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "display/displaytacticalclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "radar/radarclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

bool Is(RectangleStruct const & r, int x, int y, int width, int height)
{
	return r.X == x && r.Y == y && r.Width == width && r.Height == height;
}

// The button list the display layer's Init_IO forgets: a probe gadget
// the fixture puts there. After it, the list is empty in Armageddon mode
// and the battlefield's gadget otherwise.
GadgetClass ButtonProbe;

bool DisplayRan(bool armageddon)
{
	return DisplayClass::Buttons == (armageddon ? nullptr : &DisplayTacticalClass::Instance);
}

// What the layers' Init_IO read: the player's side, an 800 x 600 screen
// with the sidebar on the left, the sidebar's surface (InitGUI measures
// it), a tool tip manager (the radar layer's InitGUI adds its tips
// unchecked), the sidebar palette; the sidebar hidden, a campaign.
struct Fixture
{
	Fixture()
	{
		static ScenarioClass scenario;
		SavedScenario = ScenarioClass::Instance;
		ScenarioClass::Instance = &scenario;
		scenario.PlayerSideIndex = 0;
		SavedSidebar = DSurface::Sidebar;
		DSurface::Sidebar = &SidebarSurface;
		SavedTips = ToolTipManager::GameInstance;
		ToolTipManager::GameInstance = &Tips;
		SavedPalette = FileSystem::SIDEBAR_PAL;
		FileSystem::SIDEBAR_PAL = Pal.Get();
		SavedSidebarMode = GameOptionsClass::Instance.SidebarMode;
		SavedWidth = GameOptionsClass::Instance.ScreenWidth;
		SavedHeight = GameOptionsClass::Instance.ScreenHeight;
		GameOptionsClass::Instance.SidebarMode = false;
		GameOptionsClass::Instance.ScreenWidth = 800;
		GameOptionsClass::Instance.ScreenHeight = 600;
		SavedBounds = DSurface::SidebarBounds;
		DSurface::SidebarBounds = RectangleStruct{632, 158, 168, 442};
		SessionClass::Instance.GameMode = 0;
		TabClass::Instance.IsSidebarActive = false;
		Unsorted::ArmageddonMode = false;
		SavedButtons = DisplayClass::Buttons;
		DisplayClass::Buttons = &ButtonProbe;
	}
	~Fixture()
	{
		DisplayTacticalClass::Instance.LinkClass::Zap();
		DisplayClass::Buttons = SavedButtons;
		ScenarioClass::Instance = SavedScenario;
		DSurface::Sidebar = SavedSidebar;
		ToolTipManager::GameInstance = SavedTips;
		FileSystem::SIDEBAR_PAL = SavedPalette;
		GameOptionsClass::Instance.SidebarMode = SavedSidebarMode;
		GameOptionsClass::Instance.ScreenWidth = SavedWidth;
		GameOptionsClass::Instance.ScreenHeight = SavedHeight;
		DSurface::SidebarBounds = SavedBounds;
		SessionClass::Instance.GameMode = 0;
		TabClass::Instance.IsSidebarActive = false;
		Unsorted::ArmageddonMode = false;
	}

	GadgetClass * SavedButtons = nullptr;
	ShapeSpy::Palette Pal;
	BSurface SidebarSurface{168, 400};
	ToolTipManager Tips{};
	ScenarioClass * SavedScenario = nullptr;
	Surface * SavedSidebar = nullptr;
	ToolTipManager * SavedTips = nullptr;
	ConvertClass * SavedPalette = nullptr;
	bool SavedSidebarMode = false;
	int SavedWidth = 0;
	int SavedHeight = 0;
	RectangleStruct SavedBounds{};
};

void TestRadarInitIO()
{
	Fixture fixture;
	ShapeButtonClass & diplomacy = InitialValues::g_b04978;
	ShapeButtonClass & options = InitialValues::g_b04910;
	ShapeSpy::Sprite diplomacyShape(30, 20, 1);
	ShapeSpy::Sprite optionsShape(24, 16, 1);
	RadarClass::DiplomacyButtonShape = diplomacyShape.Get();
	RadarClass::OptionsButtonShape = optionsShape.Get();
	RadarClass::DiplomacyButtonPlace = Point2D{10, 20};
	RadarClass::OptionsButtonPlace = Point2D{50, 60};

	// Armageddon mode: the display layer's part only.
	diplomacy.ID = 7;
	options.ID = 7;
	Unsorted::ArmageddonMode = true;
	RadarClass::Instance.Init_IO();
	Check("radar, Armageddon: the display layer's on the map object, the buttons untouched",
		DisplayRan(true) && diplomacy.ID == 7 && options.ID == 7);
	Unsorted::ArmageddonMode = false;

	for (ShapeButtonClass * button : {&diplomacy, &options}) {
		button->IsOn = true;
		button->ToggleType = 2;
		button->Flags = 0;
		button->UseSidebarSurface = false;
		button->NeedsRedraw = false;
		button->Drawer = nullptr;
	}
	DisplayClass::Buttons = &ButtonProbe;
	RadarClass::Instance.Init_IO();
	Check("radar: the display layer's first", DisplayRan(false));
	Check("radar: the diplomacy button, 0xF2 at its place with its shape",
		diplomacy.ID == 0xF2 && diplomacy.UseSidebarSurface && diplomacy.Drawer == fixture.Pal.Get() && !diplomacy.IsOn
			&& diplomacy.ToggleType == 0 && diplomacy.Flags == 5 && diplomacy.X == 10 && diplomacy.Y == 20
			&& diplomacy.ShapeData == diplomacyShape.Get() && diplomacy.Width == 30 && diplomacy.Height == 20
			&& diplomacy.NeedsRedraw);
	Check("radar: the options button, 0xF3 at its place with its shape",
		options.ID == 0xF3 && options.UseSidebarSurface && options.Drawer == fixture.Pal.Get() && !options.IsOn
			&& options.ToggleType == 0 && options.Flags == 5 && options.X == 50 && options.Y == 60
			&& options.ShapeData == optionsShape.Get() && options.Width == 24 && options.Height == 16
			&& options.NeedsRedraw);

	diplomacy.SetShape(nullptr, 0, 0);
	options.SetShape(nullptr, 0, 0);
	diplomacy.Drawer = nullptr;
	options.Drawer = nullptr;
	RadarClass::DiplomacyButtonShape = nullptr;
	RadarClass::OptionsButtonShape = nullptr;
}

// The layout, worked by hand. SetSideLayout (side 0): SellButtonOffset
// 0x40, TabButtonSpacing 0x1D, RepairButtonY 158 + 8 = 166, TabButtonY
// 166 + 31 = 197, StripTop 197 + 30 = 227. PlaceSidebar(false), the
// sidebar on the left: the bounds kept; rows (442 - 227 - 26 - 7 + 158) /
// 50 = 6, StripHeight 300, ScrollButtonY 227 + 7 + 300 = 534, spacing 46;
// CameoX 632 + 22 = 654, ScrollButtonX 671, RepairButtonX 652, TabButtonX
// 658. InitGUI places the buttons the same way again (draw X -632).
// PlaceSidebar(true): the view {168, 0, 632, 568}, so the bounds become
// {800, 158, 168, 442} and RepairButtonX 820, CameoX 822, with the buttons
// and strips left where they were.
void TestSidebarInitIO()
{
	Fixture fixture;
	TabClass & tab = TabClass::Instance;
	ShapeButtonClass & repair = InitialValues::SidebarClass_ToggleRepairButton;
	ShapeButtonClass & sell = InitialValues::g_b07df8;
	ShapeButtonClass & down = InitialValues::g_b0b328;
	ShapeButtonClass & up = InitialValues::g_b0b408;

	// Armageddon mode: the radar layer's part, the side's layout and the
	// place; nothing else.
	SidebarClass::StripTop = -1;
	repair.ID = 7;
	tab.unknown_550C = 9;
	tab.DiplomacyNumHouses = 5;
	Unsorted::ArmageddonMode = true;
	tab.SidebarClass::Init_IO();
	Check("Armageddon: the radar layer's, then the layout", DisplayRan(true)
		&& SidebarClass::StripTop == 227 && SidebarClass::RepairButtonX == 652);
	Check("Armageddon: no buttons, no table, +0x550C kept", repair.ID == 7 && tab.unknown_550C == 9
		&& tab.DiplomacyNumHouses == 5);
	Unsorted::ArmageddonMode = false;

	SidebarClass::StripTop = -1;
	DisplayClass::Buttons = &ButtonProbe;
	repair.FlashDelay = 3;
	repair.IsToFlash = true;
	for (ShapeButtonClass * button : {&repair, &sell}) {
		button->IsSticky = false;
		button->UseFlash = false;
		button->IsOn = true;
		button->UseSidebarSurface = false;
	}
	for (ShapeButtonClass & button : SidebarClass::TabButtons) {
		button.Disabled = false;
		button.IsOn = true;
	}
	down.IsOn = true;
	down.DrawPosition.Y = 5;
	for (int i = 0; i < 4; ++i) {
		tab.Tabs[i].Index = 9;
		tab.Tabs[i].CameoCount = 0;
	}
	tab.SidebarClass::Init_IO();

	Check("the radar layer's first", DisplayClass::Buttons == &DisplayTacticalClass::Instance);
	Check("repair toggle: 0x65, sticky, flashing, off, type 1", repair.ID == 0x65 && repair.IsSticky
		&& repair.UseFlash && !repair.IsOn && repair.ToggleType == 1 && repair.UseSidebarSurface
		&& repair.Drawer == fixture.Pal.Get());
	Check("repair toggle: at the first layout, drawn at the sidebar's X, its flash stopped",
		repair.X == 652 && repair.Y == 166 && repair.DrawPosition.X == -632 && repair.DrawPosition.Y == 0
		&& repair.FlashDelay == 0 && !repair.IsToFlash);
	Check("sell button: 0x66, SellButtonOffset right of the repair toggle", sell.ID == 0x66 && sell.X == 716
		&& sell.Y == 166 && sell.IsSticky && sell.UseFlash && !sell.IsOn && sell.ToggleType == 1
		&& sell.UseSidebarSurface && sell.Drawer == fixture.Pal.Get() && sell.DrawPosition.Y == 0);
	bool tabsOk = true;
	for (int i = 0; i < 4; ++i) {
		ShapeButtonClass const & button = SidebarClass::TabButtons[i];
		tabsOk = tabsOk && button.ID == static_cast<unsigned>(0xCB + i) && button.X == 658 + 29 * i
			&& button.Y == 197 && button.ToggleType == 2 && button.Disabled && button.IsSticky && button.UseFlash
			&& !button.IsOn && button.UseSidebarSurface && button.Drawer == fixture.Pal.Get()
			&& button.DrawPosition.X == -632 && button.DrawPosition.Y == 0;
	}
	Check("tabs: 0xCB to 0xCE, type 2, disabled, TabButtonSpacing apart", tabsOk);
	Check("scroll buttons: 0xC9 down, 0xC8 up, flags 0x55, the rest left", down.ID == 0xC9 && up.ID == 0xC8
		&& down.Flags == 0x55 && up.Flags == 0x55 && down.IsSticky && up.IsSticky && down.UseSidebarSurface
		&& down.Drawer == fixture.Pal.Get() && down.IsOn && down.DrawPosition.Y == 5 && down.X == 671
		&& down.Y == 534 && up.X == 717);
	bool stripsOk = true;
	for (int i = 0; i < 4; ++i) {
		StripClass const & strip = tab.Tabs[i];
		stripsOk = stripsOk && strip.Location.X == 654 && strip.Location.Y == 227
			&& Is(strip.Bounds, 0, 0, 0x3C, 300) && strip.Index == i;
	}
	Check("strips: at (CameoX, StripTop), 0x3C x StripHeight, readied with their index", stripsOk);
	Check("then placed beside the view", Is(DSurface::SidebarBounds, 800, 158, 168, 442)
		&& SidebarClass::RepairButtonX == 820 && SidebarClass::CameoX == 822 && repair.X == 652);
	Check("a campaign: no rows, +0x550C cleared", tab.DiplomacyNumHouses == 0 && tab.unknown_550C == 0);

	// A shown sidebar is hidden and shown again: the tabs disabled above,
	// then the one with cameos enabled by the showing.
	DSurface::SidebarBounds = RectangleStruct{632, 158, 168, 442};
	tab.IsSidebarActive = true;
	tab.ActiveTabIndex = 0;
	tab.Tabs[1].CameoCount = 2;
	tab.SidebarClass::Init_IO();
	Check("shown: hidden and shown again", tab.IsSidebarActive && !SidebarClass::TabButtons[1].Disabled
		&& SidebarClass::TabButtons[0].Disabled && SidebarClass::TabButtons[2].Disabled
		&& SidebarClass::TabButtons[3].Disabled && SidebarClass::TabButtons[0].IsOn);
	tab.Tabs[1].CameoCount = 0;
	tab.IsSidebarActive = false;
	for (ShapeButtonClass * button : {&repair, &sell, &down, &up}) {
		button->Drawer = nullptr;
	}
	for (ShapeButtonClass & button : SidebarClass::TabButtons) {
		button.Drawer = nullptr;
	}
}

// A ladder record with distinct words.
WOL::TLadder Record(unsigned base)
{
	WOL::TLadder record;
	record.SKU = base;
	record.wins = base + 8;
	record.losses = base + 0xC;
	record.points = base + 0x10;
	record.rung = base + 0x1C;
	record.disconnects = base + 0x20;
	record.win_streak = base + 0x30;
	return record;
}

bool Zero(WOL::TLadder const & record)
{
	WOL::TLadder const zero{};
	return std::memcmp(&record, &zero, sizeof(zero)) == 0;
}

bool Same(WOL::TLadder const & a, WOL::TLadder const & b)
{
	return a.SKU == b.SKU && a.wins == b.wins && a.losses == b.losses && a.points == b.points && a.rung == b.rung
		&& a.disconnects == b.disconnects && a.win_streak == b.win_streak;
}

unsigned AnyHash(Wstring const &)
{
	return 0x1234; // the mask (TableBits 0) makes every key bucket 0
}

using LadderNode = Dictionary<Wstring, WOL::TLadder>::Node;

// One bucket: bob, then alice.
struct LadderTable
{
	explicit LadderTable(Dictionary<Wstring, WOL::TLadder> & table, unsigned base)
		: Table(table)
	{
		Bob.Key = "bob";
		Bob.Value = Record(1000);
		Bob.Next = &Alice;
		Alice.Key = "alice";
		Alice.Value = Record(base);
		Buckets[0] = &Bob;
		Table.Table = Buckets;
		Table.Count = 2;
		Table.TableBits = 0;
		Table.HashFunction = &AnyHash;
	}
	~LadderTable()
	{
		Table.Table = nullptr;
		Table.TableSize = 0;
		Table.Count = 0;
		Table.HashFunction = nullptr;
	}
	Dictionary<Wstring, WOL::TLadder> & Table;
	LadderNode Bob;
	LadderNode Alice;
	LadderNode * Buckets[1] = {};
};

void TestFindLadder()
{
	// Empty: a zeroed record all the same.
	WOL::TLadder * none = WOL::FindLadder(u"Alice");
	Check("ladder: an empty table, a zeroed record", none != nullptr && Zero(*none));
	delete none;

	LadderTable ladders(WOL::Ladders, 100);
	WOL::TLadder * found = WOL::FindLadder(u"ALICE");
	Check("ladder: the name lower-cased, the bucket walked, a copy", found != nullptr
		&& found != &ladders.Alice.Value && Same(*found, Record(100)));
	delete found;
	WOL::TLadder * missing = WOL::FindLadder(u"carol");
	Check("ladder: no record, a zeroed one", missing != nullptr && Zero(*missing));
	delete missing;

	// Tournament 2: the other table.
	LadderTable tournament(WOL::TournamentLadders, 500);
	WOL::Tournament = 2;
	WOL::TLadder * other = WOL::FindLadder(u"alice");
	Check("ladder: tournament 2 reads the other table", other != nullptr && Same(*other, Record(500)));
	delete other;
	WOL::Tournament = 1;
	WOL::TLadder * normal = WOL::FindLadder(u"alice");
	Check("ladder: another tournament, the usual table", normal != nullptr && Same(*normal, Record(100)));
	delete normal;
	WOL::Tournament = 0;
}

// A colour scheme named `id` with `shades` rows (default-made: it lists
// itself in ColorScheme::Array).
void Name(ColorScheme & scheme, char const * id, int shades)
{
	std::size_t const length = std::strlen(id) + 1;
	scheme.ID = static_cast<char *>(std::malloc(length)); // the destructor frees it
	std::memcpy(scheme.ID, id, length);
	scheme.ShadeCount = shades;
}

void TestDiplomacy()
{
	Fixture fixture;
	TabClass & tab = TabClass::Instance;
	ColorScheme red;
	ColorScheme greyMany;
	ColorScheme grey;
	ColorScheme blue;
	Name(red, "Red", 1);
	Name(greyMany, "grey", 53); // the wrong shade count: passed over
	Name(grey, "Grey", 1);
	Name(blue, "Blue", 1);

	// Never destroyed: a type's destructor needs RulesClass::Instance.
	HouseTypeClass & country = *new HouseTypeClass();
	HouseTypeClass & passive = *new HouseTypeClass();
	passive.MultiplayPassive = true;
	static HouseClass alice;    // row 0
	static HouseClass computer; // not a human
	static HouseClass neutral;  // a passive country
	static HouseClass watcher;  // the observer
	static HouseClass dave;     // row 1, defeated
	static HouseClass erin;     // row 2
	for (HouseClass * house : {&alice, &computer, &neutral, &watcher, &dave, &erin}) {
		house->Type = &country;
		house->IsHumanPlayer = true;
	}
	computer.IsHumanPlayer = false;
	neutral.Type = &passive;
	std::memcpy(alice.UIName, u"Alice", sizeof(u"Alice"));
	std::memcpy(dave.UIName, u"Dave", sizeof(u"Dave"));
	std::memcpy(erin.UIName, u"Erin", sizeof(u"Erin"));
	alice.KilledUnitsOfHouses[0] = 3;
	alice.KilledUnitsOfHouses[19] = 4;
	alice.KilledBuildingsOfHouses[5] = 10;
	alice.OwnedAircraft = 1;
	alice.OwnedInfantry = 2;
	alice.OwnedBuildings = 3;
	alice.OwnedUnits = 4;
	alice.Balance = 500;
	alice.ColorSchemeIndex = 0;
	dave.Defeated = true;
	dave.Balance = -20;
	dave.ColorSchemeIndex = 3;
	dave.KilledBuildingsOfHouses[19] = 2;
	erin.ColorSchemeIndex = 3;
	erin.Balance = 75;
	erin.OwnedUnits = 6;
	HouseClass * houses[] = {&alice, nullptr, &computer, &neutral, &watcher, &dave, &erin};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 7;
	HouseClass::Observer = &watcher;

	// A LAN game: three rows.
	for (int i = 0; i < 8; ++i) {
		tab.DiplomacyKills[i] = 77;
		tab.unknown_544C[i] = 99;
		tab.unknown_54EC[i] = 99;
	}
	SessionClass::Instance.GameMode = 3;
	tab.SidebarClass::Init_IO();
	Check("LAN: the human players' rows, the observer, the passive country and the computer left out",
		tab.DiplomacyNumHouses == 3 && tab.DiplomacyHouses[0] == &alice && tab.DiplomacyHouses[1] == &dave
			&& tab.DiplomacyHouses[2] == &erin && tab.DiplomacyHouses[3] == nullptr);
	Check("LAN: kills summed over both lists", tab.DiplomacyKills[0] == 17 && tab.DiplomacyKills[1] == 2
		&& tab.DiplomacyKills[2] == 0 && tab.DiplomacyKills[3] == 77);
	Check("LAN: what each owns", tab.DiplomacyOwned[0] == 10 && tab.DiplomacyOwned[1] == 0
		&& tab.DiplomacyOwned[2] == 6);
	Check("LAN: the credits, none below 0", tab.DiplomacyPowerDrain[0] == 500 && tab.DiplomacyPowerDrain[1] == 0
		&& tab.DiplomacyPowerDrain[2] == 75);
	Check("LAN: the house's scheme, Grey (one row) when defeated", tab.DiplomacyColors[0] == &red
		&& tab.DiplomacyColors[1] == &grey && tab.DiplomacyColors[2] == &blue);
	Check("LAN: no ladder words, zeroed for each row", tab.unknown_544C[0] == 0 && tab.unknown_544C[2] == 0
		&& tab.unknown_54EC[1] == 0 && tab.unknown_544C[3] == 99);
	Check("LAN: +0x550C cleared", tab.unknown_550C == 0);

	// An internet game: Alice's ladder record, none for the others.
	{
		LadderTable ladders(WOL::Ladders, 100);
		ladders.Alice.Key = "alice";
		for (int i = 0; i < 8; ++i) {
			tab.unknown_546C[i] = 99;
		}
		SessionClass::Instance.GameMode = 4;
		tab.SidebarClass::Init_IO();
		Check("internet: the rows as before", tab.DiplomacyNumHouses == 3 && tab.DiplomacyHouses[2] == &erin);
		Check("internet: rung, points, wins, losses, disconnects, streak from the record",
			tab.unknown_544C[0] == 100 + 0x1C && tab.unknown_546C[0] == 100 + 0x10 && tab.unknown_548C[0] == 100 + 8
				&& tab.unknown_54AC[0] == 100 + 0xC && tab.unknown_54CC[0] == 100 + 0x20
				&& tab.unknown_54EC[0] == 100 + 0x30);
		Check("internet: no record, zeros", tab.unknown_544C[1] == 0 && tab.unknown_546C[2] == 0
			&& tab.unknown_546C[3] == 99);
	}

	// Eight players: the search for a ninth stores past the houses, in the
	// first row's kills (0 here); with nine, the ninth's address.
	static HouseClass eight[9];
	HouseClass * all[9];
	for (int i = 0; i < 9; ++i) {
		eight[i].Type = &country;
		eight[i].IsHumanPlayer = true;
		eight[i].KilledUnitsOfHouses[0] = i + 1;
		all[i] = &eight[i];
	}
	HouseClass::ArrayItems = all;
	HouseClass::ArrayCount = 8;
	SessionClass::Instance.GameMode = 3;
	tab.SidebarClass::Init_IO();
	Check("eight: eight rows", tab.DiplomacyNumHouses == 8 && tab.DiplomacyHouses[0] == &eight[0]
		&& tab.DiplomacyHouses[7] == &eight[7]);
	Check("eight: the first row's kills overwritten with the missing ninth (0)", tab.DiplomacyKills[0] == 0
		&& tab.DiplomacyKills[1] == 2 && tab.DiplomacyKills[7] == 8);
	HouseClass::ArrayCount = 9;
	tab.SidebarClass::Init_IO();
	Check("nine: eight rows, the ninth's address in the first row's kills", tab.DiplomacyNumHouses == 8
		&& tab.DiplomacyHouses[7] == &eight[7]
		&& tab.DiplomacyKills[0]
			== static_cast<int>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&eight[8]))));

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::Observer = savedObserver;
	for (ShapeButtonClass * button : {&InitialValues::SidebarClass_ToggleRepairButton, &InitialValues::g_b07df8,
			 &InitialValues::g_b0b328, &InitialValues::g_b0b408}) {
		button->Drawer = nullptr;
	}
	for (ShapeButtonClass & button : SidebarClass::TabButtons) {
		button.Drawer = nullptr;
	}
}

} // namespace

int main()
{
	TestRadarInitIO();
	TestSidebarInitIO();
	TestFindLadder();
	TestDiplomacy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
