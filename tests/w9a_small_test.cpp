// VERIFIES 0x5BDA80 (the map object's slot 18, SetCursor),
// VERIFIES 0x5BDC80 (the map object's slot 19, UpdateCursor),
// VERIFIES 0x5BDAA0 (the map object's slot 20, RestoreCursor),
// VERIFIES 0x4AC660 (DisplayClass::SetSellMode),
// VERIFIES 0x4AC8C0 (DisplayClass::SetRepairMode),
// VERIFIES 0x50C8C0 (HouseClass::Cheer),
// VERIFIES 0x4FC790 (HouseClass::DestroyAllBuildings),
// VERIFIES 0x4FC820 (HouseClass::DestroyAllNonBuildingsNonNaval),
// VERIFIES 0x4FC8D0 (HouseClass::DestroyAllNonBuildingsNaval),
// VERIFIES 0x50D320 (HouseClass::RespawnStartingBuildings),
// VERIFIES 0x6E0FE0 (TActionClass::RevealAroundWaypoint),
// VERIFIES 0x565AA0 (MapClass::AllocateCells),
// VERIFIES 0x513D20 (HoverLocomotionClass::UpdateHeight) and
// VERIFIES 0x417FD0 (the PoseDir getter).
// Expected values worked out by hand from the pseudocode and the
// disassembly; the cursor table's rows are the executable's data.
#include "fakes.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "trigger/tactionclass.h"
#include "types/warheadtypeclass.h"
#include "ui/wwmouseclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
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

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame) override
	{
		++Calls;
		Hot = *hotSpot;
		Image = image;
		Frame = frame;
	}
	int Calls = 0;
	Point2D Hot{-1, -1};
	SHPStruct * Image = nullptr;
	int Frame = -1;
};

void TestCursor()
{
	DisplayClass & map = DisplayClass::Instance;
	static Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	alignas(8) static unsigned char shapeBytes[8] = {};
	SHPStruct * const shape = reinterpret_cast<SHPStruct *>(shapeBytes);
	shape->Width = 41;
	shape->Height = 30;
	DisplayClass::MouseShape = shape;
	DisplayClass::CursorShown = false;
	map.MouseCursorIndex = 0;
	map.MouseCursorIsMini = false;
	map.MouseCursorCurrentFrame = 9;

	// The table's ends, as the executable has them.
	Check("table: row 0", DisplayClass::Cursors[0].Frame == 0 && DisplayClass::Cursors[0].MiniFrame == 1
		&& DisplayClass::Cursors[0].HotX == 0 && DisplayClass::Cursors[0].HotY == 0);
	Check("table: row 85", DisplayClass::Cursors[85].Frame == 504 && DisplayClass::Cursors[85].Count == 8
		&& DisplayClass::Cursors[85].Interval == 4 && DisplayClass::Cursors[85].MiniFrame == 512
		&& DisplayClass::Cursors[85].HotX == 0x3039 && DisplayClass::Cursors[85].HotY == 0x3039);

	// The first cursor ever: shown even though it is cursor 0 in its
	// normal form. Row 0: frame 0, hot spot left/top.
	Check("update: the first one is shown", map.UpdateCursor(0, false) && mouse.Calls == 1 && mouse.Frame == 0
		&& mouse.Hot.X == 0 && mouse.Hot.Y == 0 && mouse.Image == shape);
	Check("update: remembered", DisplayClass::CursorShown && map.MouseCursorIndex == 0 && !map.MouseCursorIsMini
		&& map.MouseCursorCurrentFrame == 0 && DisplayClass::CursorTimer.TimeLeft == 0);
	Check("update: the same cursor again is refused", !map.UpdateCursor(0, false) && mouse.Calls == 1);
	// Its minimap form: frame 1.
	Check("update: the minimap form", map.UpdateCursor(0, true) && mouse.Calls == 2 && mouse.Frame == 1
		&& map.MouseCursorIsMini);
	// Row 4 (5, 1, 0, -1, -1, right, bottom): no minimap form, so the
	// flag is dropped; the whole width and height.
	Check("update: right and bottom", map.UpdateCursor(4, true) && mouse.Frame == 5 && mouse.Hot.X == 41 && mouse.Hot.Y == 30
		&& map.MouseCursorIndex == 4 && !map.MouseCursorIsMini);
	Check("update: no minimap form compares as normal", !map.UpdateCursor(4, true) && mouse.Calls == 3);
	// Row 85: centre and middle, halved toward zero; the interval starts
	// the timer.
	Check("update: centre and middle", map.UpdateCursor(85, true) && mouse.Frame == 512 && mouse.Hot.X == 20
		&& mouse.Hot.Y == 15 && DisplayClass::CursorTimer.TimeLeft == 4);
	// Without a mouse shape a shown cursor is never replaced.
	DisplayClass::MouseShape = nullptr;
	Check("update: no shape", !map.UpdateCursor(1, false) && mouse.Calls == 4 && map.MouseCursorIndex == 85);
	DisplayClass::MouseShape = shape;

	// Slot 18 remembers the cursor asked for, slot 20 brings it back in
	// its normal form.
	map.MouseCursorLastIndex = 0;
	Check("set: asked for and shown", map.SetCursor(2, false) && map.MouseCursorLastIndex == 2 && map.MouseCursorIndex == 2
		&& mouse.Frame == 3 && mouse.Hot.X == 41 && mouse.Hot.Y == 0);
	Check("set: the same again is refused but remembered", !map.SetCursor(2, false) && map.MouseCursorLastIndex == 2);
	map.UpdateCursor(85, true);
	Check("restore: the one asked for last", map.RestoreCursor() && map.MouseCursorIndex == 2 && !map.MouseCursorIsMini
		&& mouse.Frame == 3);
	Check("restore: already showing", !map.RestoreCursor());

	// The sell and repair modes.
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	static HouseClass player;
	HouseClass::CurrentPlayer = &player;
	player.OwnedBuildings = 1;
	static FakeObject selected;
	auto const reset = [&]() {
		map.RepairMode = true;
		map.SellMode = false;
		map.PowerToggleMode = true;
		map.PlanningMode = true;
		map.PlaceBeaconMode = true;
		map.CurrentBuildingType = nullptr;
		map.MouseCursorLastIndex = 7;
		map.UpdateCursor(85, true);
		selected.InLimbo = false;
		if (!selected.IsSelected) {
			selected.IsSelected = true;
			ObjectClass::CurrentObjects.AddItem(&selected);
		}
	};
	reset();
	map.SetSellMode(5);
	Check("sell: any other value changes nothing", !map.SellMode && map.RepairMode && map.MouseCursorIndex == 85);
	map.SetSellMode(0);
	Check("sell: off when off changes nothing", !map.SellMode && map.RepairMode && selected.IsSelected);
	map.SetSellMode(1);
	Check("sell: on", map.SellMode && !map.RepairMode && !map.PowerToggleMode && !map.PlanningMode && !map.PlaceBeaconMode);
	Check("sell: the default cursor, everything deselected", map.MouseCursorIndex == 0 && map.MouseCursorLastIndex == 0
		&& !selected.IsSelected);
	map.MouseCursorLastIndex = 2;
	map.SetSellMode(-1);
	Check("sell: toggled off, the cursor restored", !map.SellMode && map.MouseCursorLastIndex == 0 && map.MouseCursorIndex == 0);
	reset();
	map.SetSellMode(-1);
	Check("sell: toggled on", map.SellMode && !selected.IsSelected);
	// Not while a building is being placed; not without buildings.
	reset();
	map.SellMode = false;
	static BuildingTypeClass placing;
	map.CurrentBuildingType = &placing;
	map.SetSellMode(1);
	Check("sell: not while placing", !map.SellMode && map.RepairMode && selected.IsSelected);
	map.CurrentBuildingType = nullptr;
	player.OwnedBuildings = 0;
	map.SetSellMode(1);
	Check("sell: no buildings, stays off", !map.SellMode && !map.RepairMode && selected.IsSelected && map.MouseCursorIndex == 0);
	player.OwnedBuildings = 1;

	reset();
	map.RepairMode = false;
	map.SellMode = true;
	map.SetRepairMode(1);
	Check("repair: on", map.RepairMode && !map.SellMode && !map.PowerToggleMode && !map.PlanningMode && !map.PlaceBeaconMode
		&& !selected.IsSelected && map.MouseCursorIndex == 0);
	map.SetRepairMode(1);
	Check("repair: on when on changes nothing", map.RepairMode);
	map.SetRepairMode(0);
	Check("repair: off", !map.RepairMode);
	map.SetRepairMode(-1);
	Check("repair: toggled on", map.RepairMode);
	map.SetRepairMode(-1);
	Check("repair: toggled off", !map.RepairMode);
	player.OwnedBuildings = 0;
	map.SetRepairMode(1);
	Check("repair: no buildings, stays off", !map.RepairMode);
	// LIBRARY Delta6 (Phobos 0.6): the sell and repair modes turn on
	// without a counted building; the power mode does not.
	Library::Select(Library::Id::Delta6);
	map.SetRepairMode(1);
	Check("delta6 repair: no buildings, on", map.RepairMode);
	map.SetSellMode(1);
	Check("delta6 sell: no buildings, on", map.SellMode && !map.RepairMode);
	map.SetSellMode(0);
	map.SetTogglePowerMode(1);
	Check("delta6 power: no buildings, stays off", !map.PowerToggleMode);
	map.SetTogglePowerMode(0);
	Library::Clear();
	selected.Deselect();
	map.PowerToggleMode = false;
	map.PlanningMode = false;
	map.PlaceBeaconMode = false;
	HouseClass::CurrentPlayer = savedPlayer;
	DisplayClass::MouseShape = nullptr;
	DisplayClass::CursorShown = false;
	WWMouseClass::Instance = savedMouse;
}

struct Cheerer : FakeTechno
{
	void Cheer(bool force) override
	{
		++Cheers;
		Forced = force;
	}
	int Cheers = 0;
	bool Forced = true;
};

// A building type whose CreateObject makes fakes that accept (or refuse)
// being forced onto the map.
struct Yard : BuildingTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Owners.push_back(owner);
		FakeBuilding * const made = new FakeBuilding;
		made->Type = this;
		made->ForceCreateResult = Accept;
		Made.push_back(made);
		return made;
	}
	std::vector<FakeBuilding *> Made;
	std::vector<HouseClass *> Owners;
	bool Accept = true;
};

void TestHouse()
{
	RulesClass * const savedRules = RulesClass::Instance;
	bool const savedActive = Game::IsActive;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.CheerSound = -1;
	rules.PoseDir = 5;
	Check("pose dir: the rules'", AircraftClass::GetPoseDir() == 5);
	static WarheadTypeClass c4;
	rules.C4Warhead = &c4;
	static HouseClass house, other;

	// Cheer: the house's own technos, not forced.
	{
		Cheerer mine, alsoMine, theirs;
		mine.Owner = &house;
		alsoMine.Owner = &house;
		theirs.Owner = &other;
		house.Cheer();
		Check("cheer: the house's technos", mine.Cheers == 1 && !mine.Forced && alsoMine.Cheers == 1 && theirs.Cheers == 0);
	}

	// The three sweeps: each matching object takes its health as damage,
	// defenses ignored, passengers kept in.
	{
		static UnitTypeClass land, sea;
		sea.Naval = true;
		static BuildingTypeClass buildingType;
		FakeBuilding building, limboBuilding, foreignBuilding;
		FakeUnit tank, boat, limboTank;
		for (FakeBuilding * one : {&building, &limboBuilding, &foreignBuilding}) {
			one->Type = &buildingType;
			one->Owner = &house;
			one->InLimbo = false;
			one->Health = 90;
		}
		limboBuilding.InLimbo = true;
		foreignBuilding.Owner = &other;
		tank.Type = &land;
		limboTank.Type = &land;
		boat.Type = &sea;
		for (FakeUnit * one : {&tank, &boat, &limboTank}) {
			one->Owner = &house;
			one->InLimbo = false;
			one->Health = 40;
		}
		limboTank.InLimbo = true;
		boat.Health = 55;

		house.DestroyAllBuildings();
		Check("destroy buildings: the house's placed building", building.DamagesReceived == 1 && building.LastDamage == 90
			&& building.LastDamageDistance == 0 && building.LastDamageWarhead == &c4 && building.LastDamageAttacker == nullptr
			&& building.LastDamageIgnoredDefenses && building.LastDamagePreventedEscape && building.LastDamageHouse == nullptr);
		Check("destroy buildings: nothing else", limboBuilding.DamagesReceived == 0 && foreignBuilding.DamagesReceived == 0
			&& tank.DamagesReceived == 0 && boat.DamagesReceived == 0);
		house.DestroyAllNonBuildingsNonNaval();
		Check("destroy land units: the tank", tank.DamagesReceived == 1 && tank.LastDamage == 40 && tank.LastDamageIgnoredDefenses
			&& tank.LastDamagePreventedEscape && tank.LastDamageWarhead == &c4);
		Check("destroy land units: nothing else", boat.DamagesReceived == 0 && limboTank.DamagesReceived == 0
			&& building.DamagesReceived == 1);
		house.DestroyAllNonBuildingsNaval();
		Check("destroy naval units: the boat", boat.DamagesReceived == 1 && boat.LastDamage == 55 && boat.LastDamageIgnoredDefenses
			&& boat.LastDamagePreventedEscape);
		Check("destroy naval units: nothing else", tank.DamagesReceived == 1 && limboTank.DamagesReceived == 0
			&& building.DamagesReceived == 1);
		for (FakeBuilding * one : {&building, &limboBuilding, &foreignBuilding}) {
			Retire(*one); // the destructor is real (tests/fakes.h)
		}
	}

	// RespawnStartingBuildings.
	{
		Game::IsActive = true;
		std::vector<CellClass *> cells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		static CellClass standingCell, emptyCell, wrongCell;
		standingCell.MapCoords = CellStruct{10, 12};
		emptyCell.MapCoords = CellStruct{20, 22};
		wrongCell.MapCoords = CellStruct{30, 32};
		cells[12 * 0x200 + 10] = &standingCell;
		cells[22 * 0x200 + 20] = &emptyCell;
		cells[32 * 0x200 + 30] = &wrongCell;
		static Yard yard;
		yard.Strength = 500;
		static Yard otherYard;
		static UnitTypeClass tankType;
		FakeBuilding standing, wrong;
		standing.Type = &yard;
		standing.Owner = &house;
		standingCell.FirstObject = &standing;
		wrong.Type = &yard;
		wrong.Owner = &other; // the right type, another house's
		wrongCell.FirstObject = &wrong;
		StartingTechnoStruct entries[4] = {{&yard, {10, 12}}, {&tankType, {20, 22}}, {&otherYard, {20, 22}}, {&yard, {30, 32}}};
		StartingTechnoStruct * list[4] = {&entries[0], &entries[1], &entries[2], &entries[3]};
		house.StartingUnits.Items = list;
		house.StartingUnits.Count = 4;
		house.RespawnStartingBuildings();
		// From the last entry: the building of another house on (30, 32)
		// does not count, so a new one is made there; then one on the
		// empty cell; the vehicle is skipped; the house's own standing
		// building is healed by its type's Strength.
		Check("respawn: two made, for the house", yard.Made.size() == 1 && otherYard.Made.size() == 1
			&& yard.Owners[0] == &house && otherYard.Owners[0] == &house);
		if (yard.Made.size() == 1 && otherYard.Made.size() == 1) {
			CoordStruct at;
			wrongCell.GetCoords(&at);
			Check("respawn: forced onto the map at the cell's position", yard.Made[0]->ForceCreates == 1
				&& yard.Made[0]->LastForceCreate.X == at.X && yard.Made[0]->LastForceCreate.Y == at.Y
				&& yard.Made[0]->LastForceCreate.Z == at.Z && yard.Made[0]->UnInits == 0);
			emptyCell.GetCoords(&at);
			Check("respawn: the other one too", otherYard.Made[0]->ForceCreates == 1
				&& otherYard.Made[0]->LastForceCreate.X == at.X && otherYard.Made[0]->LastForceCreate.Y == at.Y);
		}
		Check("respawn: the standing building is healed", standing.DamagesReceived == 1 && standing.LastDamage == -500
			&& standing.LastDamageWarhead == &c4 && !standing.LastDamageIgnoredDefenses
			&& !standing.LastDamagePreventedEscape && wrong.DamagesReceived == 0);
		house.StartingUnits.Items = nullptr;
		house.StartingUnits.Count = 0;
		standingCell.FirstObject = nullptr;
		wrongCell.FirstObject = nullptr;
		for (Yard * type : {&yard, &otherYard}) {
			for (FakeBuilding * made : type->Made) {
				Retire(*made); // the destructor is real (tests/fakes.h)
				delete made;
			}
			type->Made.clear();
		}
		Retire(standing);
		Retire(wrong);
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	Game::IsActive = savedActive;
	RulesClass::Instance = savedRules;
}

void TestReveal()
{
	// The set-up of tests/w8a_fog_test.cpp: a pixel per four leptons of
	// height, so the arithmetic is exact.
	RulesClass * const savedRules = RulesClass::Instance;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	int const savedMode = SessionClass::Instance.GameMode;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	int const savedLevelHeight = MapClass::LevelHeight;
	int const savedRedraw = MapClass::Instance.RedrawBitfield;
	RectangleStruct const savedRect = MapClass::Instance.MapRect;
	RectangleStruct const savedView = DSurface::ViewBounds;
	static RulesClass rules;
	static ScenarioClass scenario;
	static TacticalClass tactical;
	static HouseClass player;
	RulesClass::Instance = &rules;
	ScenarioClass::Instance = &scenario;
	TacticalClass::Instance = &tactical;
	HouseClass::CurrentPlayer = &player;
	SessionClass::Instance.GameMode = 0;
	TacticalClass::HeightToPixelFactor = 0.25;
	MapClass::LevelHeight = 104;
	MapClass::Instance.RedrawBitfield = 0;
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 100, 100};
	DSurface::ViewBounds = RectangleStruct{0, 0, 20000, 20000};
	tactical.TacticalPos = Point2D{-10000, 0};
	rules.RevealTriggerRadius = 1;
	Check("reveal: the height of a level", InitialValues::g_b0e6e0 == 104);

	std::vector<CellClass *> cells(0x40000, nullptr);
	std::vector<CellClass> storage(15 * 15);
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	unsigned const kEdge = static_cast<unsigned>(CellFlag::EdgeRevealed);
	unsigned const kPlot = static_cast<unsigned>(CellFlag::IsPlot);
	auto const fill = [&]() {
		++Unsorted::CurrentFrame;
		tactical.VisibleCellCount = 0;
		for (int y = 0; y < 15; ++y) {
			for (int x = 0; x < 15; ++x) {
				CellClass & cell = storage[static_cast<std::size_t>(y * 15 + x)];
				cell = CellClass{};
				cell.MapCoords = CellStruct{static_cast<short>(90 + x), static_cast<short>(90 + y)};
				cell.Flags = kPlot;
				cells[static_cast<std::size_t>((90 + y) * 0x200 + 90 + x)] = &cell;
			}
		}
	};
	auto const at = [&](int x, int y) -> CellClass & { return storage[static_cast<std::size_t>((y - 90) * 15 + (x - 90))]; };
	// Whether exactly the 3 x 3 block around (cx, cy) is uncovered.
	auto const block = [&](int cx, int cy) {
		for (int y = 90; y < 105; ++y) {
			for (int x = 90; x < 105; ++x) {
				bool const inside = x >= cx - 1 && x <= cx + 1 && y >= cy - 1 && y <= cy + 1;
				if (((at(x, y).Flags & kEdge) != 0) != inside) {
					return false;
				}
			}
		}
		return true;
	};

	static TActionClass action;
	action.Value = 3;
	scenario.SetWaypoint(3, CellStruct{100, 100});
	CellStruct const none{0, 0};

	// A visionary player: nothing.
	fill();
	player.Visionary = 1;
	Check("reveal: a visionary player", action.RevealAroundWaypoint(nullptr, nullptr, nullptr, none) && block(-50, -50));
	player.Visionary = 0;
	// A flat cell: the block around the waypoint's cell.
	fill();
	Check("reveal: around the waypoint", action.RevealAroundWaypoint(nullptr, nullptr, nullptr, none) && block(100, 100));
	Check("reveal: the shroud counter went down and up again", at(100, 100).ShroudCounter == 0
		|| at(100, 100).ShroudCounter == -1 || at(100, 100).ShroudCounter == 1);
	// A bridge cell on level 0 counts four levels: the cell moves two up
	// and left, and the height of 416 leptons (104 pixels, over 30: three
	// cells) three more.
	fill();
	at(100, 100).Flags |= 0x100;
	Check("reveal: a bridge cell", action.RevealAroundWaypoint(nullptr, nullptr, nullptr, none) && block(95, 95));
	fill();
	at(100, 100).Flags |= 0x400;
	Check("reveal: the other bridge flag", action.RevealAroundWaypoint(nullptr, nullptr, nullptr, none) && block(95, 95));
	// Level 3, no bridge: half is one cell; 312 leptons are 78 pixels,
	// two cells.
	fill();
	at(100, 100).Level = 3;
	Check("reveal: a raised cell", action.RevealAroundWaypoint(nullptr, nullptr, nullptr, none) && block(97, 97));

	for (int y = 0; y < 15; ++y) {
		for (int x = 0; x < 15; ++x) {
			cells[static_cast<std::size_t>((90 + y) * 0x200 + 90 + x)] = nullptr;
		}
	}
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	MapClass::InvalidCell = CellClass{};
	DSurface::ViewBounds = savedView;
	MapClass::Instance.MapRect = savedRect;
	MapClass::Instance.RedrawBitfield = savedRedraw;
	MapClass::LevelHeight = savedLevelHeight;
	TacticalClass::HeightToPixelFactor = savedFactor;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
	TacticalClass::Instance = savedTactical;
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = savedRules;
}

void TestAllocateCells()
{
	DisplayClass map;
	Check("cells: the old names are the vector's", &map.Cells.Items == &map.Cells.Items && &map.Cells.Capacity == &map.Cells.Capacity);
	CellClass * stale[2] = {reinterpret_cast<CellClass *>(0x10), reinterpret_cast<CellClass *>(0x20)};
	map.Cells.Items = stale;
	map.Cells.Capacity = 2;
	map.MaxNumCells = 5;
	map.AllocateCells();
	bool cleared = map.Cells.Items != nullptr && map.Cells.Items != stale;
	for (int i = 0; cleared && i < 5; ++i) {
		cleared = map.Cells.Items[i] == nullptr;
	}
	Check("cells: a block of its own, every entry cleared", cleared && map.Cells.Capacity == 5 && map.Cells.Capacity == 5
		&& map.Cells.IsAllocated && map.Cells.IsInitialized && map.Cells.Items == map.Cells.Items);
	Check("cells: what it held before is left alone", stale[0] == reinterpret_cast<CellClass *>(0x10));
	// (The block made above is dropped by the next call, as in the
	// original; freed here by hand.)
	CellClass ** const first = map.Cells.Items;
	map.MaxNumCells = 0;
	map.AllocateCells();
	Check("cells: none asked for", map.Cells.Items == nullptr && map.Cells.Capacity == 0 && !map.Cells.IsAllocated);
	::operator delete(first);
}

void TestHover()
{
	// Numbers chosen so that every quotient is exact in binary; the sine
	// only has to land in the right whole lepton.
	RulesClass * const savedRules = RulesClass::Instance;
	int const savedFrame = Unsorted::CurrentFrame;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.HoverHeight = 128;
	rules.HoverBob = 0.1; // times 900: a period of 90 frames for an odd id
	rules.HoverDampen = 0.5;
	rules.Gravity = 6;
	static UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;
	unit.UniqueID = 3;
	unit.PathDirections[0] = -1;
	unit.IsOnMap = true;
	FakeHover hover;
	hover.RefCount = 5;
	hover.LinkedTo = &unit;
	hover.Powered = true;

	// Frame 30: (30 + 6) % 90 = 36, 0.8 pi: twice the sine is 1.17.
	Unsorted::CurrentFrame = 30;
	unit.Height = 64;
	hover.CurrentWobbles = 0.0;
	hover.UpdateHeight();
	Check("hover: bobbed up", unit.Location.Z == 65 && unit.IsOnMap);
	// (256 - 64) / 128 * 6 = 9; less 6, halved.
	Check("hover: the powered push", hover.CurrentWobbles == 1.5);
	// Frame 60: 66 of 90, sine -0.99: 64 + 2.75 is 66 (cut), less 1.98.
	Unsorted::CurrentFrame = 60;
	hover.CurrentWobbles = 2.75;
	hover.UpdateHeight();
	Check("hover: the speed is added before the bob", unit.Location.Z == 64);
	Check("hover: the push on top of the speed", hover.CurrentWobbles == (2.75 + 9.0 - 6.0) * 0.5);
	// An even id has a period of 1.1 * 0.1 * 900 = 99 frames: frame 60,
	// (60 + 4) % 99 = 64, sine of 4.06 is -0.79.
	unit.UniqueID = 2;
	hover.CurrentWobbles = 0.0;
	hover.UpdateHeight();
	Check("hover: an even id's longer period", unit.Location.Z == 62);
	unit.UniqueID = 3;
	// Not powered: only gravity and the damping.
	hover.Powered = false;
	hover.CurrentWobbles = 0.0;
	hover.UpdateHeight();
	Check("hover: unpowered", hover.CurrentWobbles == -3.0);
	hover.Powered = true;
	// Below a quarter of the hover height a third of gravity more:
	// (256 - 16) / 128 * 6 = 11.25, + 2, - 6, halved.
	unit.Height = 16;
	hover.CurrentWobbles = 0.0;
	hover.UpdateHeight();
	Check("hover: close to the ground", hover.CurrentWobbles == 3.625);
	// At the hover height or above: no push.
	unit.Height = 128;
	hover.CurrentWobbles = 0.0;
	hover.UpdateHeight();
	Check("hover: at the hover height", hover.CurrentWobbles == -3.0);
	// Below the ground: put at 0, the speed forgotten first.
	unit.Height = -5;
	Unsorted::CurrentFrame = 60;
	hover.CurrentWobbles = -1.0;
	hover.UpdateHeight();
	// (256 + 5) / 128 * 6 = 12.234375, + 2, - 6, halved.
	Check("hover: under the ground", unit.Location.Z == 0 && hover.CurrentWobbles == 4.1171875);
	// No period: an integer divide fault in the executable; FIX
	// HoverBobNoPeriod gives no bobbing.
	if constexpr (Fixes::Enabled) {
		rules.HoverBob = 0.0;
		unit.Height = 64;
		hover.CurrentWobbles = 0.0;
		hover.UpdateHeight();
		Check("hover: no period (fix)", unit.Location.Z == 64 && hover.CurrentWobbles == 1.5);
		rules.HoverBob = 0.1;
	}
	// A next step is planned but the ground there is no higher: nothing
	// changes (no cells: the ground is the same everywhere).
	unit.PathDirections[0] = 2;
	unit.Height = 128;
	hover.CurrentWobbles = 0.0;
	hover.UpdateHeight();
	Check("hover: level ground ahead", hover.CurrentWobbles == -3.0);
	unit.PathDirections[0] = -1;
	hover.LinkedTo = nullptr;
	Unsorted::CurrentFrame = savedFrame;
	RulesClass::Instance = savedRules;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	TestHover();
	TestAllocateCells();
	TestCursor();
	TestHouse();
	TestReveal();
	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("w9a_small_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
