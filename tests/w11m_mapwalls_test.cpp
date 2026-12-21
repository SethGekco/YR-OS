// MapClass: the wall pieces a wall building lays toward its neighbours and
// the infantry sub-position under a position (wave 11b, middle range).
// VERIFIES 0x588570 (MapClass::BuildingToFirestormWall)
// VERIFIES 0x588750 (MapClass::BuildingToWall)
// VERIFIES 0x4ACA10 (MapClass::PickInfantrySublocation)
//
// Expected values by hand from the disassembly. The converted callees
// (CellClass::GetBuilding, CanThisExistHere, FindInfantrySubposition,
// MapClass::GetCellAt and GetTargetCell) are separately verified; the
// type's CreateObject (slot 35) and the piece's Unlimbo (slot 54) are
// recorded by test doubles.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "base/baseclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A wall building whose CreateObject hands out recorders.
struct WallType : BuildingTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Owners.push_back(owner);
		FakeTechno * const piece = new FakeTechno(AbstractType::Building);
		Pieces.push_back(piece);
		return piece;
	}
	std::vector<HouseClass *> Owners;
	std::vector<FakeTechno *> Pieces;
};

// Every piece was unlimboed once, at the centre of these cells in this
// order, at height 0 facing 0, for `house`.
bool Laid(WallType const & type, HouseClass * house, std::vector<CellStruct> const & cells)
{
	if (type.Pieces.size() != cells.size() || type.Owners.size() != cells.size()) {
		return false;
	}
	for (std::size_t i = 0; i < cells.size(); ++i) {
		FakeTechno const * const piece = type.Pieces[i];
		CoordStruct const & at = piece->LastUnlimboCoords;
		if (piece->Unlimbos != 1 || type.Owners[i] != house || at.X != cells[i].X * 256 + 128
			|| at.Y != cells[i].Y * 256 + 128 || at.Z != 0 || piece->LastUnlimboFacing != DirType::North) {
			return false;
		}
	}
	return true;
}

// Two houses on the list.
struct Houses
{
	Houses()
	{
		house.Type = &country;
		other.Type = &country;
		house.ArrayIndex = 0;
		other.ArrayIndex = 1;
		items[0] = &house;
		items[1] = &other;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = items;
		HouseClass::ArrayCount = 2;
	}
	~Houses()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass country;
	HouseClass house;
	HouseClass other;
	HouseClass * items[2];
	HouseClass ** SavedItems;
	int SavedCount;
};

// A building of `type` for `owner` standing alone on a cell.
FakeBuilding * Stand(BuildingTypeClass * type, HouseClass * owner, int x, int y)
{
	FakeBuilding * const building = new FakeBuilding;
	building->Type = type;
	building->Owner = owner;
	building->NextObject = nullptr;
	world.At(x, y).FirstObject = building;
	return building;
}

void ClearObjects()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).FirstObject = nullptr;
		}
	}
}

CellStruct const Origin{8, 8};

// --- 0x588570 ---------------------------------------------------------------

void TestFirestormWall()
{
	world.Reset();
	Houses houses;
	HouseClass * const house = &houses.house;
	HouseClass * const other = &houses.other;
	Game::IsActive = true; // GetBuilding sees buildings only in a game
	static BuildingTypeClass firestorm;
	firestorm.FirestormWall = true;
	static BuildingTypeClass plain;

	// Range 3 (GuardRange 3 * 256 + 200, shifted). North: the house's wall
	// two cells away, one piece. East: three away, two pieces. South: four
	// away, out of range. West: water before the wall (no ground for speed
	// type 2), nothing.
	{
		WallType type;
		type.GuardRange = 3 * 256 + 200;
		type.SpeedType = 2;
		Stand(&firestorm, house, 8, 6);
		Stand(&firestorm, house, 11, 8);
		Stand(&firestorm, house, 8, 12);
		Stand(&firestorm, house, 6, 8);
		world.At(7, 8).Land = LandType::Water;
		MapClass::BuildingToFirestormWall(Origin, house, &type);
		Check("firestorm: north one piece, east two, south out of range, west blocked",
			Laid(type, house, {{8, 7}, {9, 8}, {10, 8}}));
		ClearObjects();
		world.Reset();
	}

	// Every cell allowed (ScenarioInit): another house's firestorm wall and
	// the house's own plain building are passed over; the end three cells
	// away gives two pieces.
	{
		WallType type;
		type.GuardRange = 3 * 256;
		type.SpeedType = 2;
		Stand(&firestorm, other, 8, 7);
		Stand(&plain, house, 8, 6);
		Stand(&firestorm, house, 8, 5);
		Unsorted::ScenarioInit = 1;
		MapClass::BuildingToFirestormWall(Origin, house, &type);
		Unsorted::ScenarioInit = 0;
		Check("firestorm: only the house's own firestorm wall ends the run", Laid(type, house, {{8, 7}, {8, 6}}));
		ClearObjects();
	}

	// GuardRange below one cell: nothing, even next to a wall.
	{
		WallType type;
		type.GuardRange = 255;
		type.SpeedType = 2;
		Stand(&firestorm, house, 8, 7);
		Stand(&firestorm, house, 8, 6);
		MapClass::BuildingToFirestormWall(Origin, house, &type);
		Check("firestorm: a range under one cell, nothing", type.Pieces.empty());
		ClearObjects();
	}

	// A wall right next to the building: found with nothing between.
	{
		WallType type;
		type.GuardRange = 2 * 256;
		type.SpeedType = 2;
		Stand(&firestorm, house, 9, 8);
		MapClass::BuildingToFirestormWall(Origin, house, &type);
		Check("firestorm: a neighbouring wall, no pieces", type.Pieces.empty());
		ClearObjects();
	}
	Game::IsActive = false;
	world.Reset();
}

// --- 0x588750 ---------------------------------------------------------------

void TestWall()
{
	world.Reset();
	Houses houses;
	HouseClass * const house = &houses.house;
	static OverlayTypeClass overlays[3];
	static OverlayTypeClass * overlayItems[3];
	for (int i = 0; i < 3; ++i) {
		overlays[i].ArrayIndex = i;
		overlayItems[i] = &overlays[i];
	}
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlayItems, 3);
	auto wallAt = [](int x, int y, int overlay, int owner) {
		world.At(x, y).OverlayTypeIndex = overlay;
		world.At(x, y).WallOwnerIndex = owner;
	};
	// North: the house's wall (overlay 1) two cells away, one piece. East:
	// the same wall of another house next door: not an end, and in the way.
	// South: another wall of the house next door: the same. West: the
	// house's wall three cells away, two pieces.
	auto plant = [&] {
		wallAt(8, 6, 1, 0);
		wallAt(9, 8, 1, 1);
		wallAt(8, 9, 2, 0);
		wallAt(5, 8, 1, 0);
	};

	{
		WallType type;
		type.GuardRange = 3 * 256;
		type.SpeedType = 2;
		plant();
		MapClass::BuildingToWall(Origin, house, &type);
		Check("wall: no overlay to turn into, nothing", type.Pieces.empty());

		type.ToOverlay = &overlays[1];
		MapClass::BuildingToWall(Origin, house, &type);
		Check("wall: north one piece, east and south in the way, west two", Laid(type, house, {{8, 7}, {7, 8}, {6, 8}}));
	}
	{
		// Range 2: the west end, three cells away, is out of reach.
		WallType type;
		type.GuardRange = 2 * 256 + 255;
		type.SpeedType = 2;
		type.ToOverlay = &overlays[1];
		MapClass::BuildingToWall(Origin, house, &type);
		Check("wall: range 2, the north piece only", Laid(type, house, {{8, 7}}));
	}
	{
		// LIBRARY Delta6 [AI] AINodeWallsOnly=yes (Phobos 0.5): a computer
		// house lays a piece only where its plan has a wall node, here
		// (7, 8): the north piece and the far west one are left out.
		WallType type;
		type.GuardRange = 3 * 256;
		type.SpeedType = 2;
		type.ToOverlay = &overlays[1];
		type.Wall = true;
		type.ArrayIndex = 0;
		BuildingTypeClass * types[1] = {&type};
		LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, types, 1);
		house->Base.BaseNodes.AddItem(BaseNodeClass{0, CellStruct{7, 8}, false, 0});
		house->Base.BaseNodes.AddItem(BaseNodeClass{-1, CellStruct{6, 8}, false, 0}); // not a wall's node
		CCINIClass ini;
		ini.WriteString("AI", "AINodeWallsOnly", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		MapClass::BuildingToWall(Origin, house, &type);
		Check("delta6 AINodeWallsOnly=yes, a computer: the node's piece only", Laid(type, house, {{7, 8}}));
		WallType human;
		human.GuardRange = 3 * 256;
		human.SpeedType = 2;
		human.ToOverlay = &overlays[1];
		human.Wall = true;
		house->IsHumanPlayer = true;
		MapClass::BuildingToWall(Origin, house, &human);
		Check("delta6 AINodeWallsOnly=yes, a human: every piece", Laid(human, house, {{8, 7}, {7, 8}, {6, 8}}));
		house->IsHumanPlayer = false;
		WallType earlier;
		earlier.GuardRange = 3 * 256;
		earlier.SpeedType = 2;
		earlier.ToOverlay = &overlays[1];
		earlier.Wall = true;
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&ini);
		MapClass::BuildingToWall(Origin, house, &earlier);
		Check("delta5 AINodeWallsOnly=yes: not read, every piece", Laid(earlier, house, {{8, 7}, {7, 8}, {6, 8}}));
		Library::Clear();
		house->Base.BaseNodes.Clear();
	}
	world.Reset();
}

// --- 0x4ACA10 ---------------------------------------------------------------

// The sub-position the cell under `coords` gives with `alt` (the converted
// CellClass::FindInfantrySubposition, with the scenario's random numbers
// as they were).
CoordStruct Direct(CoordStruct const & coords, bool ignoreContents, bool alt)
{
	Randomizer const saved = world.Scenario.Random;
	CoordStruct result;
	CellClass & cell = world.At(coords.X / 256, coords.Y / 256);
	cell.FindInfantrySubposition(&result, coords, ignoreContents, alt, false);
	world.Scenario.Random = saved;
	return result;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestPickInfantrySublocation()
{
	world.Reset();
	int const bridge = InitialValues::g_8a0740;
	CellClass & cell = world.At(6, 6);
	// A vehicle on the bridge only: with `alt` there is no room (0, 0, 0),
	// without it a real sub-position.
	cell.OccupationFlags = 0;
	cell.AltOccupationFlags = 0x20;
	CoordStruct const zero{0, 0, 0};

	auto pick = [](CoordStruct const & coords, bool ignoreContents) {
		CoordStruct result{-1, -1, -1};
		CoordStruct * const answer = MapClass::PickInfantrySublocation(&result, coords, ignoreContents);
		Check("pick: answers its result", answer == &result);
		return result;
	};

	// Off the centre, toward the bottom corner (sub-position 4): no random
	// choice of where to look first.
	CoordStruct high{6 * 256 + 200, 6 * 256 + 200, 4 * bridge};
	CoordStruct const ground = Direct(high, false, false);
	Check("pick: the test position is a real one on the ground", !Same(ground, zero) && Same(Direct(high, false, true), zero));

	// No bridge head: the ground, however high.
	Check("pick: no bridge, the ground", Same(pick(high, false), ground));

	// A bridge head at level 0: from 4 bridge heights up, on the bridge.
	cell.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	Check("pick: a bridge, 4 heights up, on the bridge", Same(pick(high, false), zero));
	CoordStruct low = high;
	low.Z = 4 * bridge - 1;
	Check("pick: a bridge, just under 4 heights, the ground", Same(pick(low, false), Direct(low, false, false)));

	// At level 2 the bridge is 6 heights up.
	cell.Level = 2;
	Check("pick: level 2, 4 heights, the ground", Same(pick(high, false), Direct(high, false, false)));
	CoordStruct top = high;
	top.Z = 6 * bridge;
	Check("pick: level 2, 6 heights, on the bridge", Same(pick(top, false), zero));
	// A level read signed: -1 puts the bridge 3 heights up.
	cell.Level = -1;
	CoordStruct three = high;
	three.Z = 3 * bridge;
	Check("pick: level -1, 3 heights, on the bridge", Same(pick(three, false), zero));

	// Contents ignored: the vehicle on the bridge does not matter.
	cell.Level = 0;
	Check("pick: contents ignored, the bridge position", Same(pick(high, true), Direct(high, true, true))
		&& !Same(pick(high, true), zero));

	cell.Flags = 0;
	cell.AltOccupationFlags = 0;
	world.Reset();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestFirestormWall();
	TestWall();
	TestPickInfantrySublocation();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
