// CellClass: the placement grid's square (wave 18, lower range). The
// square goes through CC_Draw_Shape (0x4AED70, converted and separately
// verified) onto tests/w12u_shapespy.h's screen: the placement shape
// (DisplayClass::PlaceShape) is a spy sprite of six frames, so the frame,
// the point (the shape is centred: flag 0x200), the blitter entry for the
// flags, the brightness and the depth (the spy's model of BitBlitClip's
// formula, gradient 0) are read back. Whether the cell is legal for the
// placed building goes through converted callees (IsLocationShrouded,
// CanThisExistHere with ScenarioInit set, which answers true at once,
// FindTechnoNearestTo, BuildingClass::CanTakeUpgrade). Expected values by
// hand from the disassembly.
// VERIFIES 0x47EC90
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "ui/shapebuttonclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

unsigned const Placed = static_cast<unsigned>(AltCellFlag::ContainsBuilding);
unsigned const Copied = static_cast<unsigned>(AltCellFlag::Unknown_4);
unsigned const Mapped = static_cast<unsigned>(AltCellFlag::Mapped);

struct Stage
{
	Stage()
	{
		SavedPalette = ShapeButtonClass::PalettePal;
		SavedShape = DisplayClass::PlaceShape;
		ShapeButtonClass::PalettePal = Palette.Get();
		DisplayClass::PlaceShape = Shape.Get();
		Spy.Watch(Shape);
	}
	~Stage()
	{
		ShapeButtonClass::PalettePal = SavedPalette;
		DisplayClass::PlaceShape = SavedShape;
	}
	ShapeSpy::Spy Spy;
	ShapeSpy::Palette Palette;
	ShapeSpy::Sprite Shape{60, 30, 6};
	ConvertClass * SavedPalette = nullptr;
	void * SavedShape = nullptr;
};

Stage * stage = nullptr;

// The one square drawn, or a frame of -2 when none or more were.
ShapeSpy::Drawn Square()
{
	std::vector<ShapeSpy::Drawn> const draws = stage->Spy.Draws();
	if (draws.size() != 1) {
		ShapeSpy::Drawn none{};
		none.Frame = -2;
		return none;
	}
	return draws[0];
}

Point2D const Where{200, 150};
RectangleStruct const Bounds{0, 0, 640, 400};

bool Draw(CellClass & cell, bool alpha = false)
{
	stage->Spy.Clear();
	return cell.DrawPlacement(&Where, &Bounds, alpha);
}

void TestNothing()
{
	CellClass & cell = worldPointer->At(5, 5);
	cell.AltFlags = Mapped;
	Check("none: neither flag, false", !Draw(cell));
	CheckIs("none: nothing drawn", static_cast<long long>(stage->Spy.Count()), 0);
}

void TestCopy(BuildingTypeClass & type)
{
	DisplayClass & display = DisplayClass::Instance;
	CellClass & cell = worldPointer->At(5, 5);
	cell.AltFlags = Copied;
	cell.Level = 2;
	display.CurrentBuildingTypeCopy = &type;
	display.PlacementNearBase = true;
	Check("copy: never legal", !Draw(cell));
	ShapeSpy::Drawn d = Square();
	CheckIs("copy: frame 1", d.Frame, 1);
	// yOffset -1 - 15 * 2 = -31; zAdjust -2 - 30 = -32.
	Check("copy: 30 right, 31 up", d.Where.X == Where.X + 30 && d.Where.Y == Where.Y - 31);
	CheckIs("copy: depth -32", d.Depth, ShapeSpy::Spy::DepthAt(d.Pixel.Y, -32, 0));
	CheckIs("copy: brightness 1000", d.Brightness, 1000);
	CheckIs("copy: not alpha, flags 0x20600", d.Entry, stage->Palette.EntryFor(0x20600));
	Draw(cell, true);
	d = Square();
	CheckIs("copy: alpha, flags 0x10600", d.Entry, stage->Palette.EntryFor(0x10600));
	// A slope: ten more off the depth, the frame still 1.
	cell.SlopeIndex = 4;
	Draw(cell);
	d = Square();
	CheckIs("copy: sloped, frame 1", d.Frame, 1);
	CheckIs("copy: sloped, depth -42", d.Depth, ShapeSpy::Spy::DepthAt(d.Pixel.Y, -42, 0));
	cell.SlopeIndex = 0;
	cell.Level = 0;
	// The placed flag wins the type asked; the copy's frame still shows.
	cell.AltFlags = Copied | Placed | Mapped;
	display.CurrentBuildingType = &type;
	Unsorted::ScenarioInit = 1; // CanThisExistHere: yes
	Check("copy and placed: legal answered", Draw(cell));
	CheckIs("copy and placed: frame 1", Square().Frame, 1);
	Unsorted::ScenarioInit = 0;
	display.CurrentBuildingTypeCopy = nullptr;
	display.CurrentBuildingType = nullptr;
}

void TestShrouded(BuildingTypeClass & type)
{
	DisplayClass & display = DisplayClass::Instance;
	CellClass & cell = worldPointer->At(5, 5);
	cell.AltFlags = Placed; // not mapped: shrouded
	display.CurrentBuildingType = &type;
	display.PlacementNearBase = true;
	type.ToTile = nullptr;
	Check("shrouded: no ToTile, not legal", !Draw(cell));
	CheckIs("shrouded: frame 2", Square().Frame, 2);
	static IsometricTileTypeClass * const tile = reinterpret_cast<IsometricTileTypeClass *>(0x1234); // only compared
	type.ToTile = tile;
	Check("shrouded: a ToTile near the base, legal", Draw(cell));
	CheckIs("shrouded: legal, frame 0", Square().Frame, 0);
	display.PlacementNearBase = false;
	Check("shrouded: not near the base, not legal", !Draw(cell));
	type.ToTile = nullptr;
	display.CurrentBuildingType = nullptr;
}

void TestOpen(BuildingTypeClass & type)
{
	DisplayClass & display = DisplayClass::Instance;
	CellClass & cell = worldPointer->At(5, 5);
	cell.AltFlags = Placed | Mapped;
	display.CurrentBuildingType = &type;
	display.PlacementNearBase = true;
	Unsorted::ScenarioInit = 1; // CanThisExistHere: yes
	Check("open: near the base, legal", Draw(cell));
	ShapeSpy::Drawn d = Square();
	CheckIs("open: frame 0", d.Frame, 0);
	Check("open: 30 right, 1 up", d.Where.X == Where.X + 30 && d.Where.Y == Where.Y - 1);
	CheckIs("open: depth -2", d.Depth, ShapeSpy::Spy::DepthAt(d.Pixel.Y, -2, 0));

	display.PlacementNearBase = false;
	Check("open: not near the base, not legal", !Draw(cell));
	CheckIs("open: not legal, frame 2", Square().Frame, 2);
	cell.SlopeIndex = 3;
	Draw(cell);
	d = Square();
	CheckIs("open: not legal on slope 3, frame 5", d.Frame, 5);
	CheckIs("open: sloped, depth -12", d.Depth, ShapeSpy::Spy::DepthAt(d.Pixel.Y, -12, 0));
	cell.SlopeIndex = 0;
	display.PlacementNearBase = true;

	// A paved building (ToTile) is not placed on a road; any other ground
	// does.
	static IsometricTileTypeClass * const tile = reinterpret_cast<IsometricTileTypeClass *>(0x1234); // only compared
	type.ToTile = tile;
	cell.Land = LandType::Road;
	Check("open: a ToTile on a road, not legal", !Draw(cell));
	CheckIs("open: road, frame 2", Square().Frame, 2);
	cell.Land = LandType::Clear;
	Check("open: a ToTile on clear ground, legal", Draw(cell));
	type.ToTile = nullptr;
	cell.Land = LandType::Road;
	Check("open: no ToTile on a road, legal", Draw(cell));
	cell.Land = LandType::Clear;

	// The cell cannot take it (the usable area is asked once the scenario
	// is no longer starting: cell (0, 0) is outside it).
	Unsorted::ScenarioInit = 0;
	CellClass & corner = worldPointer->At(0, 0);
	corner.AltFlags = Placed | Mapped;
	Check("open: outside the usable area, not legal", !Draw(corner));
	CheckIs("open: outside, frame 2", Square().Frame, 2);
	corner.AltFlags = 0;
	Unsorted::ScenarioInit = 1;

	// The placed flag with nothing placed (the original asks the null type
	// its kind): nothing legal, the square drawn (deliberate).
	display.CurrentBuildingType = nullptr;
	Check("open: nothing placed, not legal", !Draw(cell));
	CheckIs("open: nothing placed, frame 2", Square().Frame, 2);
	Unsorted::ScenarioInit = 0;
	display.CurrentBuildingType = nullptr;
}

void TestUpgrade(BuildingTypeClass & upgrade, BuildingTypeClass & plant)
{
	DisplayClass & display = DisplayClass::Instance;
	CellClass & cell = worldPointer->At(5, 5);
	cell.AltFlags = Placed | Mapped;
	display.CurrentBuildingType = &upgrade;
	display.PlacementNearBase = false; // not asked for an upgrade
	std::strcpy(upgrade.PowersUpBuilding, "GAPOWR");
	upgrade.PowersUpToLevel = -1;
	HouseClass * const player = reinterpret_cast<HouseClass *>(0x1000); // only compared
	HouseClass::CurrentPlayer = player;

	Check("upgrade: nothing here, not legal", !Draw(cell));
	CheckIs("upgrade: nothing here, frame 2", Square().Frame, 2);

	static FakeBuilding building;
	building.Type = &plant;
	building.Owner = player;
	building.UpgradeLevel = 0;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.NextObject = nullptr;
	cell.FirstObject = &building;
	Check("upgrade: the player's plant here, legal", Draw(cell));
	CheckIs("upgrade: legal, frame 0", Square().Frame, 0);
	building.Owner = reinterpret_cast<HouseClass *>(0x2000);
	Check("upgrade: another house's plant, not legal", !Draw(cell));
	building.Owner = player;
	building.UpgradeLevel = 1; // the plant takes one
	Check("upgrade: no level left, not legal", !Draw(cell));

	cell.FirstObject = nullptr;
	Retire(building);
	HouseClass::CurrentPlayer = nullptr;
	upgrade.PowersUpBuilding[0] = '\0';
	display.CurrentBuildingType = nullptr;
	cell.AltFlags = 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	static World world;
	worldPointer = &world;
	static Stage theStage;
	stage = &theStage;
	static BuildingTypeClass type;
	static BuildingTypeClass upgrade;
	static BuildingTypeClass plant;
	std::strcpy(plant.ID, "GAPOWR");
	plant.Upgrades = 1;

	TestNothing();
	TestCopy(type);
	TestShrouded(type);
	TestOpen(type);
	TestUpgrade(upgrade, plant);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_cellplacement: all passed\n");
	return 0;
}
