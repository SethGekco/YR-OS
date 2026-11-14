// The map's tool tip chain (wave 14a), on the wave 10a ground: the sidebar
// layer's answer (scroll and tab buttons, a disabled button's second line,
// the cameos of the showing strip), the power bar's, the radar's hand-on
// and DisplayClass's battlefield tip under the mouse (the cell's
// coordinates, the shroud, an object's name), the strip's cameo tips and
// the scroll layer's drag question. The strings come from a small string
// table. Expected values by hand from the disassembly.
// VERIFIES 0x693060
// VERIFIES 0x6A92E0
// VERIFIES 0x6AC210
// VERIFIES 0x640450
// VERIFIES 0x658770
// VERIFIES 0x4AE4F0
#include "w10a_world.h"

#include "display/displayclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "power/powerclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

using namespace W10a;

namespace {

World * world = nullptr;

std::u16string Text(WideChar const * text)
{
	return text == nullptr ? std::u16string(u"<null>") : std::u16string(text);
}

// The labels the chain asks for, in the table's (case-blind) order.
struct Strings
{
	Strings()
	{
		static char const * const names[] = {"Tip:Disabled", "Tip:ScrollDown", "Tip:ScrollUp", "Tip:Tab1", "Tip:Tab2",
			"Tip:Tab3", "Tip:Tab4", "TXT_MONEY_FORMAT_1", "TXT_MONEY_FORMAT_2", "TXT_POWER_DRAIN", "TXT_SHADOW"};
		static WideChar disabled[] = u"Disabled";
		static WideChar down[] = u"Down";
		static WideChar up[] = u"Up";
		static WideChar tab1[] = u"Tab one";
		static WideChar tab2[] = u"Tab two";
		static WideChar tab3[] = u"Tab three";
		static WideChar tab4[] = u"Tab four";
		static WideChar money1[] = u"$%d";
		static WideChar money2[] = u"%s $%d";
		static WideChar power[] = u"Power %d/%d";
		static WideChar shadow[] = u"Shroud";
		static WideChar * values[11] = {disabled, down, up, tab1, tab2, tab3, tab4, money1, money2, power, shadow};
		static char * extras[11] = {};
		for (int i = 0; i < 11; ++i) {
			std::strcpy(Labels[i].Name, names[i]);
			Labels[i].NumValues = 1;
			Labels[i].FirstValueIndex = i;
		}
		StringTable::Labels = Labels;
		StringTable::LabelCount = 11;
		StringTable::Values = values;
		StringTable::ExtraValues = extras;
	}
	~Strings()
	{
		StringTable::Labels = nullptr;
		StringTable::LabelCount = 0;
		StringTable::Values = nullptr;
		StringTable::ExtraValues = nullptr;
	}
	CSFLabel Labels[11] = {};
};

// A mouse at `At`.
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void GetCoords(Point2D * buffer) const override { *buffer = At; }
	Point2D At{};
};

// A thing whose name is asked.
struct Thing : FakeObject
{
	Thing() : FakeObject(AbstractType::Terrain) {}
	WideChar const * GetUIName() const override
	{
		++Asked;
		return u"thing";
	}
	mutable int Asked = 0;
};

struct Tank : FakeTechno
{
	Tank() : FakeTechno(AbstractType::Unit) {}
	WideChar const * GetUIName() const override
	{
		++Asked;
		return u"tank";
	}
	mutable int Asked = 0;
};

// A view position over the cell (x, y) where the tactical view's cell and
// lepton position agree (as in w11l_click_test).
bool FindPixel(int x, int y, Point2D & out)
{
	for (int py = 0; py < 400; ++py) {
		for (int px = 0; px < 640; ++px) {
			Point2D const screen{px + DSurface::ViewBounds.X, py + DSurface::ViewBounds.Y};
			CellStruct cell;
			world->Tactical.CoordsToCell(&cell, &screen);
			CoordStruct coords;
			world->Tactical.ClientToCoords(&coords, screen);
			if (cell.X == x && cell.Y == y && coords.X / 256 == x && coords.Y / 256 == y) {
				out = Point2D{px, py};
				return true;
			}
		}
	}
	return false;
}

void TestDragging()
{
	ScrollClass & scroll = ScrollClass::Instance;
	world->Tactical.field_D8 = 0.0f;
	Check("drag: nothing", !scroll.DraggingInProgress());
	scroll.unknown_byte_555A = true;
	Check("drag: the byte at +0x555A", scroll.DraggingInProgress());
	scroll.unknown_byte_555A = false;
	Unsorted::UserInputLocked = true;
	Check("drag: input locked", scroll.DraggingInProgress());
	Unsorted::UserInputLocked = false;
	world->Tactical.field_D8 = 0.5f;
	Check("drag: the view moving", scroll.DraggingInProgress());
	world->Tactical.field_D8 = -0.25f;
	Check("drag: the view moving back", scroll.DraggingInProgress());
	world->Tactical.field_D8 = std::numeric_limits<float>::quiet_NaN();
	Check("drag: NaN compares equal", !scroll.DraggingInProgress());
	world->Tactical.field_D8 = 0.5f;
	TacticalClass::Instance = nullptr;
	Check("drag: no view", !scroll.DraggingInProgress());
	TacticalClass::Instance = &world->Tactical;
	world->Tactical.field_D8 = 0.0f;
}

UnitTypeClass * tank = nullptr;
int tankIndex = -1;
SuperWeaponTypeClass * nuke = nullptr;
int nukeIndex = -1;

void SetCameo(BuildType & cameo, AbstractType kind, int index)
{
	cameo.ItemType = kind;
	cameo.ItemIndex = index;
}

void TestStripTip()
{
	Strings strings;
	StripClass & strip = *new StripClass; // 0xF94 bytes; never deleted
	strip.CameoCount = 3;
	SetCameo(strip.Cameos[0], AbstractType::Special, nukeIndex);
	SetCameo(strip.Cameos[1], AbstractType::UnitType, tankIndex);
	SetCameo(strip.Cameos[2], AbstractType::Terrain, 0);

	Game::IsActive = false;
	Check("tip: game not running", strip.GetTip(0) == nullptr && strip.GetTip(1) == nullptr);
	Game::IsActive = true;
	Check("tip: a superweapon's UI name", strip.GetTip(0) == nuke->UIName);
	WideChar const * const tip = strip.GetTip(1);
	Check("tip: the techno's name and cost, spaces broken", tip == SidebarClass::TooltipBuffer
		&& Text(tip) == u"Grizzly\nBattle\nTank\n$700");
	StripClass::HideName = true;
	Check("tip: the cost alone", Text(strip.GetTip(1)) == u"$700");
	StripClass::HideName = false;
	Check("tip: a kind without a type array", strip.GetTip(2) == nullptr);
	Check("tip: past the cameos", strip.GetTip(3) == nullptr && strip.GetTip(10) == nullptr);
	// Two cameos a row from the top row on.
	strip.TopRowIndex = 1;
	Check("tip: top row 1, slot -1 is cameo 1", Text(strip.GetTip(-1)) == u"Grizzly\nBattle\nTank\n$700");
	Check("tip: top row 1, slot 0 is cameo 2", strip.GetTip(0) == nullptr);
	Check("tip: top row 1, slot 1 is past", strip.GetTip(1) == nullptr);
	strip.TopRowIndex = 0;
	// Quirk: the count, not the index, is held against 75.
	strip.CameoCount = 74;
	Check("tip: 74 listed", strip.GetTip(1) == SidebarClass::TooltipBuffer);
	strip.CameoCount = 75;
	Check("tip: 75 listed, nothing", strip.GetTip(0) == nullptr && strip.GetTip(1) == nullptr);
	strip.CameoCount = 3;
	Game::IsActive = false;
}

void TestSidebarTip()
{
	Strings strings;
	TabClass & map = TabClass::Instance;
	Game::IsActive = true;

	// The scroll buttons, enabled and not.
	InitialValues::g_b0b408.Disabled = false;
	InitialValues::g_b0b328.Disabled = false;
	Check("sidebar: scroll up", Text(map.GetToolTip(200)) == u"Up");
	Check("sidebar: scroll down", Text(map.GetToolTip(201)) == u"Down");
	InitialValues::g_b0b408.Disabled = true;
	WideChar const * const up = map.GetToolTip(200);
	Check("sidebar: scroll up disabled", up == SidebarClass::DisabledTipBuffer && Text(up) == u"Up\n(Disabled)");
	InitialValues::g_b0b408.Disabled = false;
	InitialValues::g_b0b328.Disabled = true;
	Check("sidebar: scroll down disabled", Text(map.GetToolTip(201)) == u"Down\n(Disabled)");
	InitialValues::g_b0b328.Disabled = false;

	// The tabs.
	Check("sidebar: tab 1", Text(map.GetToolTip(203)) == u"Tab one");
	Check("sidebar: tab 2", Text(map.GetToolTip(204)) == u"Tab two");
	Check("sidebar: tab 4", Text(map.GetToolTip(206)) == u"Tab four");
	SidebarClass::TabButtons[2].Disabled = true;
	Check("sidebar: tab 3 disabled", Text(map.GetToolTip(205)) == u"Tab three\n(Disabled)");
	SidebarClass::TabButtons[2].Disabled = false;
	Check("sidebar: 202 and 207 unknown", map.GetToolTip(202) == nullptr && map.GetToolTip(207) == nullptr);
	Check("sidebar: 1 and a negative id unknown", map.GetToolTip(1) == nullptr && map.GetToolTip(0xFFFFFFFFu) == nullptr);

	// The cameos of the showing strip: (133 - 0 - 0x1A - 7 + 0) / 50 * 2 =
	// 4 slots for the Allied side.
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 133};
	SidebarClass::StripTop = 0;
	world->Scenario.PlayerSideIndex = 0;
	map.ActiveTabIndex = 1;
	StripClass & strip = map.Tabs[1];
	strip.CameoCount = 2;
	SetCameo(strip.Cameos[0], AbstractType::UnitType, tankIndex);
	SetCameo(strip.Cameos[1], AbstractType::Special, nukeIndex);
	Check("sidebar: cameo 0", map.GetToolTip(1000) == SidebarClass::TooltipBuffer
		&& Text(SidebarClass::TooltipBuffer) == u"Grizzly\nBattle\nTank\n$700");
	Check("sidebar: cameo 1", map.GetToolTip(1001) == nuke->UIName);
	Check("sidebar: an empty slot", map.GetToolTip(1003) == nullptr);
	Check("sidebar: past the slots shown", map.GetToolTip(1004) == nullptr);
	// The other sides' top part is 8 pixels shorter: 80 high gives (80 -
	// 0x12 - 7) / 50 * 2 = 2 slots for them and (80 - 0x1A - 7) / 50 * 2 =
	// 0 for the Allies.
	DSurface::SidebarBounds.Height = 80;
	world->Scenario.PlayerSideIndex = 1;
	Check("sidebar: Soviet, two slots", map.GetToolTip(1001) == nuke->UIName && map.GetToolTip(1002) == nullptr);
	world->Scenario.PlayerSideIndex = 0;
	Check("sidebar: Allied, no slots", map.GetToolTip(1000) == nullptr);
	strip.CameoCount = 0;
	map.ActiveTabIndex = 0;
	DSurface::SidebarBounds = RectangleStruct{};
	Game::IsActive = false;
}

void TestPowerTip()
{
	Strings strings;
	HouseClass house;
	house.PowerOutput = 150;
	house.PowerDrain = 100;
	HouseClass * const saved = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	WideChar const * const tip = PowerClass::Instance.GetToolTip(999);
	Check("power: the bar", tip == PowerClass::PowerTipBuffer && Text(tip) == u"Power 150/100");
	Check("power: through the sidebar", TabClass::Instance.GetToolTip(999) == PowerClass::PowerTipBuffer);
	Check("power: anything else to the radar", PowerClass::Instance.GetToolTip(998) == nullptr
		&& PowerClass::Instance.GetToolTip(200) == nullptr);
	HouseClass::CurrentPlayer = saved;
}

void TestCellTip(Point2D const & over55)
{
	Strings strings;
	Mouse mouse;
	mouse.At = over55;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = reinterpret_cast<void *>(0x1234);
	HouseClass house;
	house.ArrayIndex = 3;
	HouseClass::CurrentPlayer = &house;
	CellClass & cell = world->At(5, 5);
	cell.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	DisplayClass & display = DisplayClass::Instance;

	// Nothing there.
	Check("cell: nothing", display.GetCellToolTip(500) == nullptr && display.GetCellToolTip(900) == nullptr);

	// The cell's coordinates in the debug mode, for 500 to 900 only.
	ToolTipManager::DebugCellTips = true;
	WideChar const * const where = display.GetCellToolTip(600);
	Check("cell: debug coordinates", where == DisplayClass::CellTipBuffer && Text(where) == u"(5,5)");
	Check("cell: 499 and 901 unknown", display.GetCellToolTip(499) == nullptr && display.GetCellToolTip(901) == nullptr);
	Check("cell: a negative id unknown", display.GetCellToolTip(0x80000000u) == nullptr);
	ScrollClass::Instance.unknown_byte_555A = true;
	Check("cell: not while dragging", display.GetCellToolTip(600) == nullptr);
	ScrollClass::Instance.unknown_byte_555A = false;
	Check("cell: through the radar", RadarClass::Instance.GetToolTip(700) == DisplayClass::CellTipBuffer);
	Check("cell: through power and sidebar", TabClass::Instance.GetToolTip(700) == DisplayClass::CellTipBuffer);
	ToolTipManager::DebugCellTips = false;

	// The shroud, with a game window.
	cell.AltFlags = 0;
	Check("cell: shroud", Text(display.GetCellToolTip(600)) == u"Shroud");
	Game::hWnd = nullptr;
	Check("cell: shroud without a window, nothing there", display.GetCellToolTip(600) == nullptr);
	Game::hWnd = reinterpret_cast<void *>(0x1234);
	cell.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);

	// Something not a techno: its name is asked and dropped; the cell's
	// name (no tiberium: null) answers.
	Thing thing;
	cell.FirstObject = &thing;
	Check("cell: a thing, the cell's name", display.GetCellToolTip(600) == nullptr && thing.Asked == 1);

	// A techno: its name, the player's or another's.
	UnitTypeClass type;
	Tank unit;
	unit.TypePtr = &type;
	unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	unit.IsOwnedByCurrentPlayer = true;
	cell.FirstObject = &unit;
	Check("cell: own techno", Text(display.GetCellToolTip(600)) == u"tank" && unit.Asked == 1);
	unit.IsOwnedByCurrentPlayer = false;
	Check("cell: another's techno", Text(display.GetCellToolTip(800)) == u"tank");
	Check("cell: through the chain", Text(TabClass::Instance.GetToolTip(800)) == u"tank");
	// Cloaked where the player has no sensors, or of an Invisible type:
	// nothing (ProcessClickCoords already drops it).
	unit.CloakState = 2;
	Check("cell: cloaked, unsensed", display.GetCellToolTip(600) == nullptr);
	cell.SensorsOfHouses[3] = 1;
	Check("cell: cloaked, sensed", Text(display.GetCellToolTip(600)) == u"tank");
	cell.SensorsOfHouses[3] = 0;
	unit.CloakState = 0;
	type.Invisible = true;
	Check("cell: invisible type", display.GetCellToolTip(600) == nullptr);
	unit.IsOwnedByCurrentPlayer = true;
	Check("cell: own invisible type", Text(display.GetCellToolTip(600)) == u"tank");

	cell.FirstObject = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	Game::hWnd = savedWindow;
	WWMouseClass::Instance = savedMouse;
	world->Reset();
}

} // namespace

int main()
{
	static World w;
	world = &w;
	// A type of each array the cameos name (never deleted).
	tank = new UnitTypeClass;
	tank->UIName = u"Grizzly Battle Tank";
	tank->Cost = 700;
	tankIndex = UnitTypeClass::Array.Count;
	UnitTypeClass::Array.AddItem(tank);
	nuke = new SuperWeaponTypeClass;
	nuke->UIName = u"Nuke";
	nukeIndex = SuperWeaponTypeClass::Array.Count;
	SuperWeaponTypeClass::Array.AddItem(nuke);

	// A plain view (as in w11l_click_test): a pixel is 16 leptons each way.
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	Matrix3D & m = w.Tactical.IsoTransformMatrix;
	std::memset(&m, 0, sizeof(m));
	m.row[0][0] = 16.0f;
	m.row[1][1] = 16.0f;
	m.row[2][2] = 1.0f;
	Point2D over55;
	if (!FindPixel(5, 5, over55)) {
		std::printf("FAIL no view position over (5, 5)\n");
		return 1;
	}
	TestDragging();
	TestStripTip();
	TestSidebarTip();
	TestPowerTip();
	TestCellTip(over55);

	UnitTypeClass::Array.Count = tankIndex;
	SuperWeaponTypeClass::Array.Count = nukeIndex;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
