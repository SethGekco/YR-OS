// VERIFIES 0x485130 (CellClass::PointerGotInvalid), VERIFIES 0x481180
// (FindInfantrySubposition), VERIFIES 0x4834A0 (IsClearToMove) and
// VERIFIES 0x47C620 (CanThisExistHere). Expected values worked out by hand: the
// sub-position offsets are (128, 128), (64, 64), (192, 64), (64, 192),
// (192, 192) from the cell's corner; a point at (200, 50) within its cell
// is 106 leptons from the centre, in the north-eastern quarter (position
// 2), whose fallback order is 0, 1, 4, 3; the usable area of the test map
// (width 50, visible rectangle 2, 3, 40, 60) is 56 < x + y <= 178,
// x - y < 34, y - x < 46. The one random pick is compared with a copy of
// the generator.
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "terraintype/terraintypeclass.h"
#include "trigger/tagclass.h"
#include "w12a_typerules.h"

#include <cstdio>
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

bool Is(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	int const savedLevelHeight = Unsorted::LevelHeight;
	int const savedBridgeHeight = Unsorted::BridgeHeight;
	Unsorted::LevelHeight = 104;
	Unsorted::BridgeHeight = 416;

	std::vector<CellClass *> cells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());

	// PointerGotInvalid
	{
		static CellClass cell;
		static CellClass other;
		cell.MapCoords = CellStruct{5, 6};
		TagClass tag;
		cell.ReplaceTag(&tag);
		Check("the tag is attached", tag.InstanceCount == 1 && CellClass::TaggedCells.Count == 1);
		cell.BridgeOwnerCell = &other;
		cell.unknown_30 = &other;

		static FakeObject unrelated(AbstractType::Unit);
		cell.PointerGotInvalid(&unrelated);
		Check("an unrelated pointer changes nothing", cell.AttachedTag == &tag && cell.BridgeOwnerCell == &other
			&& cell.unknown_30 == &other && tag.InstanceCount == 1 && CellClass::TaggedCells.Count == 1);

		cell.PointerGotInvalid(&tag);
		Check("the tag goes: one instance less, the cell leaves the list", cell.AttachedTag == nullptr
			&& tag.InstanceCount == 0 && CellClass::TaggedCells.Count == 0);
		Check("the other pointers stay", cell.BridgeOwnerCell == &other && cell.unknown_30 == &other);

		cell.PointerGotInvalid(&other);
		Check("the bridge owner and the +0x30 pointer are cleared", cell.BridgeOwnerCell == nullptr && cell.unknown_30 == nullptr);

		// Fogged objects: only a pointer that says it is one is looked up.
		static FakeObject fogA(AbstractType::FoggedObject);
		static FakeObject fogB(AbstractType::FoggedObject);
		static FakeObject impostor(AbstractType::Unit);
		DynamicVectorClass<FoggedObjectClass *> fogged;
		fogged.AddItem(reinterpret_cast<FoggedObjectClass *>(&fogA));
		fogged.AddItem(reinterpret_cast<FoggedObjectClass *>(&impostor));
		fogged.AddItem(reinterpret_cast<FoggedObjectClass *>(&fogB));
		cell.FoggedObjects = &fogged;
		cell.PointerGotInvalid(&impostor);
		Check("an entry that is no fogged object stays", fogged.Count == 3);
		cell.PointerGotInvalid(&fogA);
		Check("a fogged object leaves the list, the rest closes up", fogged.Count == 2
			&& fogged.Items[0] == reinterpret_cast<FoggedObjectClass *>(&impostor)
			&& fogged.Items[1] == reinterpret_cast<FoggedObjectClass *>(&fogB));
		cell.PointerGotInvalid(&fogA);
		Check("one that is not listed changes nothing", fogged.Count == 2);
		cell.PointerGotInvalid(nullptr);
		Check("null with no tag attached is harmless", fogged.Count == 2 && cell.AttachedTag == nullptr);
		cell.FoggedObjects = nullptr;
	}

	// FindInfantrySubposition
	{
		static CellClass cell;
		static CellClass east;
		cell.MapCoords = CellStruct{3, 7};
		cell.Level = 2;
		east.MapCoords = CellStruct{4, 7};
		east.Level = 5;
		cells[7 * 0x200 + 3] = &cell;
		cells[7 * 0x200 + 4] = &east;
		ScenarioClass scenario;
		ScenarioClass::Instance = &scenario;
		bool const savedActive = Game::IsActive;
		Game::IsActive = true;

		CoordStruct const northEast{3 * 256 + 200, 7 * 256 + 50, 999};
		CoordStruct result{-1, -1, -1};
		Check("the result pointer is returned", cell.FindInfantrySubposition(&result, northEast, true, false, false) == &result);
		Check("whatever stands there: the quarter's centre at the map's height", Is(result, 768 + 192, 1792 + 64, 208));
		cell.OccupationFlags = 0xFF;
		cell.FindInfantrySubposition(&result, northEast, true, false, false);
		Check("occupation is not looked at then", Is(result, 960, 1856, 208));
		cell.OccupationFlags = 0;
		cell.FindInfantrySubposition(&result, northEast, true, true, false);
		Check("on the bridge: the bridge height on top", Is(result, 960, 1856, 208 + 416));

		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("free: the wanted position", Is(result, 960, 1856, 208));
		cell.OccupationFlags = 0x04;
		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("taken: position 4 is next (0 and 1 are skipped)", Is(result, 768 + 192, 1792 + 192, 208));
		cell.OccupationFlags = 0x04 | 0x10 | 0x03;
		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("then position 3", Is(result, 768 + 64, 1792 + 192, 208));
		cell.OccupationFlags = 0x04 | 0x10 | 0x08;
		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("quirk: 2, 3 and 4 taken leaves nothing though 0 and 1 are free", Is(result, 0, 0, 0));
		cell.AltOccupationFlags = 0x04;
		cell.FindInfantrySubposition(&result, northEast, false, true, false);
		Check("the bridge has its own flags", Is(result, 960, 1984, 208 + 416));
		cell.AltOccupationFlags = 0x20;
		cell.OccupationFlags = 0;
		cell.FindInfantrySubposition(&result, northEast, false, true, false);
		Check("a vehicle on the bridge: nothing", Is(result, 0, 0, 0));
		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("the ground below is free", Is(result, 960, 1856, 208));
		cell.AltOccupationFlags = 0;
		cell.OccupationFlags = 0x20;
		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("a vehicle: nothing", Is(result, 0, 0, 0));

		// An object's bit: only an open gate lets infantry in.
		cell.OccupationFlags = 0x40;
		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("an object and no building: nothing", Is(result, 0, 0, 0));
		BuildingTypeClass wallType;
		BuildingTypeClass gateType;
		gateType.Gate = true;
		static FakeBuilding building;
		building.Type = &wallType;
		cell.FirstObject = &building;
		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("a building that is no gate: nothing", Is(result, 0, 0, 0));
		building.Type = &gateType;
		cell.FindInfantrySubposition(&result, northEast, false, false, false);
		Check("a closed gate: nothing", Is(result, 0, 0, 0));
		cell.FindInfantrySubposition(&result, northEast, false, true, false);
		Check("the ground's object bit counts for the bridge as well", Is(result, 0, 0, 0));
		cell.FirstObject = nullptr;
		cell.OccupationFlags = 0;
		Retire(building); // its types are gone at exit; the destructor is real (tests/fakes.h)

		// The cell's own corner with another cell's point: the quarter and
		// the height are the point's.
		CoordStruct const elsewhere{4 * 256 + 10, 7 * 256 + 250, 0};
		cell.FindInfantrySubposition(&result, elsewhere, false, false, true);
		Check("useCellCoords: this cell's corner, the point's quarter and height", Is(result, 768 + 64, 1792 + 192, 520));
		cell.FindInfantrySubposition(&result, elsewhere, false, false, false);
		Check("without: the point's cell", Is(result, 1024 + 64, 1792 + 192, 520));

		// Near the centre one of four orders is picked at random; with 2
		// and 3 taken every order ends at 4.
		CoordStruct const middle{3 * 256 + 130, 7 * 256 + 120, 0};
		cell.FindInfantrySubposition(&result, middle, true, false, false);
		Check("the centre itself when occupation does not matter", Is(result, 768 + 128, 1792 + 128, 208));
		cell.OccupationFlags = 0x04 | 0x08;
		cell.FindInfantrySubposition(&result, middle, false, false, false);
		Check("near the centre with 2 and 3 taken: 4", Is(result, 960, 1984, 208));
		cell.OccupationFlags = 0;
		static int const firstOfOrder[4] = {2, 2, 3, 4};
		static int const offsetX[5] = {128, 64, 192, 64, 192};
		static int const offsetY[5] = {128, 64, 64, 192, 192};
		bool randomOk = true;
		for (int i = 0; i < 16; ++i) {
			Randomizer copy = scenario.Random;
			int const spot = firstOfOrder[copy.RandomRanged(0, 3)];
			cell.FindInfantrySubposition(&result, middle, false, false, false);
			randomOk = randomOk && Is(result, 768 + offsetX[spot], 1792 + offsetY[spot], 208);
		}
		Check("near the centre: the first of 2, 3, 4 in the order picked (never the centre)", randomOk);

		Game::IsActive = savedActive;
		ScenarioClass::Instance = nullptr;
		cells[7 * 0x200 + 3] = nullptr;
		cells[7 * 0x200 + 4] = nullptr;
	}

	// IsClearToMove (any zone)
	{
		GroundType::Data const savedClear = GroundType::Array[0];
		GroundType::Data const savedWater = GroundType::Array[2];
		GroundType::Array[0].Cost[0] = 1.0f;
		GroundType::Array[0].Cost[1] = 0.5f;
		GroundType::Array[2].Cost[0] = 0.0f;
		GroundType::Array[2].Cost[1] = 0.0f;
		MovementZone const normal = MovementZone::Normal;

		static CellClass cell;
		cell.MapCoords = CellStruct{9, 9};
		cell.Level = 2;
		Check("clear ground is clear", cell.IsClearToMove(0, false, false, -1, normal, -1, false));
		cell.OccupationFlags = 0xFF;
		Check("fliers (speed type 4) always may", cell.IsClearToMove(4, false, false, 5, normal, 77, false));
		cell.OccupationFlags = 0x01;
		Check("infantry in the way", !cell.IsClearToMove(0, false, false, -1, normal, -1, false));
		Check("unless infantry is ignored", cell.IsClearToMove(0, true, false, -1, normal, -1, false));
		cell.OccupationFlags = 0x20;
		Check("a vehicle is in the way of that", !cell.IsClearToMove(0, true, false, -1, normal, -1, false));
		Check("unless vehicles are ignored", cell.IsClearToMove(0, false, true, -1, normal, -1, false));
		cell.OccupationFlags = 0x80;
		Check("a building's bit goes with the vehicles'", cell.IsClearToMove(0, false, true, -1, normal, -1, false));
		cell.OccupationFlags = 0x40;
		Check("an object's bit is never ignored", !cell.IsClearToMove(0, true, true, -1, normal, -1, false));
		cell.OccupationFlags = 0x100;
		Check("only the low byte counts", cell.IsClearToMove(0, false, false, -1, normal, -1, false));
		cell.OccupationFlags = 0;

		Check("the cell's level passes", cell.IsClearToMove(0, false, false, -1, normal, 2, false));
		Check("another level does not", !cell.IsClearToMove(0, false, false, -1, normal, 3, false));
		Check("nor the bridge level without a bridge", !cell.IsClearToMove(0, false, false, -1, normal, 6, false));
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		Check("under a bridge at ground level: not for something not on a bridge (quirk of the flag's sense)",
			!cell.IsClearToMove(0, false, false, -1, normal, 2, false));
		Check("with the bridge flag it passes", cell.IsClearToMove(0, false, false, -1, normal, 2, true));
		Check("the bridge level passes", cell.IsClearToMove(0, false, false, -1, normal, 6, false));
		cell.AltOccupationFlags = 0x20;
		Check("the bridge's own occupation counts there", !cell.IsClearToMove(0, false, false, -1, normal, 6, false));
		Check("and with any level", !cell.IsClearToMove(0, false, false, -1, normal, -1, false));
		Check("not at ground level", cell.IsClearToMove(0, false, false, -1, normal, 2, true));
		cell.AltOccupationFlags = 0;
		cell.Land = LandType::Water;
		Check("on the bridge the ground below does not matter", cell.IsClearToMove(0, false, false, -1, normal, 6, false));
		Check("below it does", !cell.IsClearToMove(0, false, false, -1, normal, 2, true));
		cell.Flags = 0;
		Check("impassable ground", !cell.IsClearToMove(1, false, false, -1, normal, -1, false));

		// Walls: the ground counts as clear for those that go through.
		OverlayTypeClass fence;
		OverlayTypeClass wall;
		wall.Wall = true;
		OverlayTypeClass::Array.AddItem(&fence);
		OverlayTypeClass::Array.AddItem(&wall);
		cell.OverlayTypeIndex = 0;
		Check("an overlay that is no wall changes nothing", !cell.IsClearToMove(0, false, false, -1, normal, -1, false));
		cell.OverlayTypeIndex = 1;
		Check("a wall stops the normal zone", !cell.IsClearToMove(0, false, false, -1, normal, -1, false));
		Check("destroyers go through, the ground counting as clear",
			cell.IsClearToMove(0, false, false, -1, MovementZone::Destroyer, -1, false)
			&& cell.IsClearToMove(0, false, false, -1, MovementZone::AmphibiousDestroyer, -1, false)
			&& cell.IsClearToMove(0, false, false, -1, MovementZone::InfantryDestroyer, -1, false)
			&& cell.IsClearToMove(0, false, false, -1, MovementZone::CrusherAll, -1, false));
		Check("crushers do not through a wall that cannot be crushed",
			!cell.IsClearToMove(0, false, false, -1, MovementZone::Crusher, -1, false)
			&& !cell.IsClearToMove(0, false, false, -1, MovementZone::AmphibiousCrusher, -1, false));
		wall.Crushable = true;
		Check("they do through a crushable one", cell.IsClearToMove(0, false, false, -1, MovementZone::Crusher, -1, false)
			&& cell.IsClearToMove(0, false, false, -1, MovementZone::AmphibiousCrusher, -1, false));
		Check("the others still do not", !cell.IsClearToMove(0, false, false, -1, MovementZone::Amphibious, -1, false)
			&& !cell.IsClearToMove(0, false, false, -1, MovementZone::Infantry, -1, false));
		OverlayTypeClass::Array.Clear();
		GroundType::Array[0] = savedClear;
		GroundType::Array[2] = savedWater;
	}

	// CanThisExistHere
	{
		RectangleStruct const savedMapRect = MapClass::Instance.MapRect;
		RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
		bool const savedActive = Game::IsActive;
		GroundType::Data const savedClear = GroundType::Array[0];
		GroundType::Data const savedWater = GroundType::Array[2];
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 50, 70};
		MapClass::Instance.VisibleRect = RectangleStruct{2, 3, 40, 60};
		GroundType::Array[0].Buildable = true;
		GroundType::Array[0].Cost[0] = 1.0f;
		GroundType::Array[2].Buildable = false;
		GroundType::Array[2].Cost[0] = 0.0f;
		GroundType::Array[2].Cost[1] = 1.0f;
		Game::IsActive = true;
		Unsorted::ArmageddonMode = false;
		RulesClass rules;
		RulesClass * const oldRules = RulesClass::Instance;
		RulesClass::Instance = &rules;
		HouseClass own;
		HouseClass enemy;
		HouseClass * houses[2] = {&own, &enemy};
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 2;

		static CellClass cell;
		cell.MapCoords = CellStruct{30, 40};
		BuildingTypeClass plain;

		Unsorted::ScenarioInit = 1;
		cell.OccupationFlags = 0xFF;
		Check("while a scenario is set up: always", cell.CanThisExistHere(-1, &plain, &own));
		Unsorted::ScenarioInit = 0;
		Check("occupied: no", !cell.CanThisExistHere(-1, &plain, &own));
		cell.OccupationFlags = 0x80;
		Check("quirk: a building's bit alone is not looked at", cell.CanThisExistHere(-1, &plain, &own));
		cell.OccupationFlags = 0;
		Check("buildable ground", cell.CanThisExistHere(-1, &plain, &own));
		Check("no type: the ground alone", cell.CanThisExistHere(-1, nullptr, nullptr));
		cell.Land = LandType::Water;
		Check("ground that is not buildable", !cell.CanThisExistHere(-1, &plain, &own));
		Check("a speed type asks its cost instead", cell.CanThisExistHere(1, nullptr, nullptr) && !cell.CanThisExistHere(0, nullptr, nullptr));
		cell.Land = LandType::Clear;
		cell.SlopeIndex = 1;
		Check("no building on a slope", !cell.CanThisExistHere(-1, &plain, &own));
		Check("a speed type does not mind", cell.CanThisExistHere(0, nullptr, nullptr));
		cell.SlopeIndex = 0;
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeBody);
		Check("nor under a bridge", !cell.CanThisExistHere(-1, &plain, &own));
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		Check("nor under its head", !cell.CanThisExistHere(-1, &plain, &own));
		cell.Flags = 0;

		// Naval types want one of the 14 water tiles.
		int const savedWaterSet = IsometricTileTypeClass::WaterSet;
		IsometricTileTypeClass::WaterSet = 100;
		BuildingTypeClass naval;
		naval.Naval = true;
		cell.IsoTileTypeIndex = 99;
		Check("naval: below the water set", !cell.CanThisExistHere(-1, &naval, &own));
		cell.IsoTileTypeIndex = 100;
		Check("naval: the first water tile", cell.CanThisExistHere(-1, &naval, &own));
		cell.IsoTileTypeIndex = 113;
		Check("naval: the last", cell.CanThisExistHere(-1, &naval, &own));
		cell.IsoTileTypeIndex = 114;
		Check("naval: past it", !cell.CanThisExistHere(-1, &naval, &own));
		// LIBRARY Delta3 (Phobos 0.3): WaterBound=no (speed type -1) puts a
		// naval building on land like any other; Delta 2 keeps the water.
		naval.SpeedType = -1;
		Library::Clear();
		Library::Select(Library::Id::Delta3);
		Check("delta3 naval: WaterBound=no on buildable land", cell.CanThisExistHere(-1, &naval, &own));
		naval.SpeedType = 5;
		Check("delta3 naval: WaterBound=yes still wants water", !cell.CanThisExistHere(-1, &naval, &own));
		naval.SpeedType = -1;
		Library::Clear();
		Library::Select(Library::Id::Delta2);
		Check("delta2 naval: only on water", !cell.CanThisExistHere(-1, &naval, &own));
		Library::Clear();
		cell.IsoTileTypeIndex = 0;
		IsometricTileTypeClass::WaterSet = savedWaterSet;

		// The usable area; with the armageddon switch any legal cell.
		static CellClass edge;
		edge.MapCoords = CellStruct{28, 28}; // x + y = 56 is outside the usable area, inside the map
		Check("outside the usable area", !edge.CanThisExistHere(-1, &plain, &own));
		Unsorted::ArmageddonMode = true;
		Check("armageddon: any legal cell", edge.CanThisExistHere(-1, &plain, &own));
		edge.MapCoords = CellStruct{25, 25};
		Check("armageddon: not off the map", !edge.CanThisExistHere(-1, &plain, &own));
		Unsorted::ArmageddonMode = false;

		// What stands here.
		BuildingTypeClass fenceType;
		fenceType.LaserFence = true;
		BuildingTypeClass postType;
		postType.LaserFencePost = true;
		BuildingTypeClass gateType;
		gateType.Gate = true;
		static FakeBuilding building;
		building.Type = &plain;
		building.Owner = &own;
		cell.FirstObject = &building;
		Check("a building in the way", !cell.CanThisExistHere(-1, &plain, &own));
		Check("in a fence section's way", !cell.CanThisExistHere(-1, &fenceType, &own));
		Check("in a post's way", !cell.CanThisExistHere(-1, &postType, &own));
		building.Type = &fenceType;
		Check("a post goes onto the house's own fence section", cell.CanThisExistHere(-1, &postType, &own));
		Check("so does a gate", cell.CanThisExistHere(-1, &gateType, &own));
		Check("not onto another house's", !cell.CanThisExistHere(-1, &postType, &enemy));
		Check("a plain building does not", !cell.CanThisExistHere(-1, &plain, &own));
		cell.OccupationFlags = 0x01;
		Check("nor a post where infantry stands", !cell.CanThisExistHere(-1, &postType, &own));
		cell.OccupationFlags = 0;
		Game::IsActive = false;
		Check("the nearest techno is found without a game running", !cell.CanThisExistHere(-1, &plain, &own));
		Check("a fence section's search is not", cell.CanThisExistHere(-1, &fenceType, &own));
		Game::IsActive = true;
		static FakeTerrain tree;
		cell.FirstObject = &tree;
		Check("a tree in the way", !cell.CanThisExistHere(-1, &plain, &own));
		Check("in a fence section's way", !cell.CanThisExistHere(-1, &fenceType, &own));
		Check("in a post's way", !cell.CanThisExistHere(-1, &postType, &own));
		static FakeObject plane(AbstractType::Aircraft);
		cell.FirstObject = &plane;
		Check("an aircraft in the way", !cell.CanThisExistHere(-1, &plain, &own));
		Check("quirk: not in a fence section's", cell.CanThisExistHere(-1, &fenceType, &own));

		// A building that turns into a tile looks at the tile and at
		// buildings only.
		IsometricTileTypeClass fixedTile;
		IsometricTileTypeClass softTile;
		softTile.Morphable = true;
		IsometricTileTypeClass::Array.AddItem(&fixedTile);
		IsometricTileTypeClass::Array.AddItem(&softTile);
		BuildingTypeClass paver;
		paver.ToTile = &softTile;
		cell.IsoTileTypeIndex = 0;
		cell.FirstObject = nullptr;
		Check("a tile that may not be replaced", !cell.CanThisExistHere(-1, &paver, &own));
		cell.IsoTileTypeIndex = 1;
		Check("one that may", cell.CanThisExistHere(-1, &paver, &own));
		cell.IsoTileTypeIndex = 7;
		Check("a tile index past the array is not looked up", cell.CanThisExistHere(-1, &paver, &own));
		cell.IsoTileTypeIndex = 1;
		cell.OccupationFlags = 0x3F;
		cell.FirstObject = &plane;
		Check("quirk: occupation and aircraft are not looked at", cell.CanThisExistHere(-1, &paver, &own));
		cell.FirstObject = &building;
		Check("a building is", !cell.CanThisExistHere(-1, &paver, &own));
		cell.FirstObject = nullptr;
		Retire(building); // its types are gone at exit; the destructor is real (tests/fakes.h)
		cell.OccupationFlags = 0;
		cell.IsoTileTypeIndex = 0;
		IsometricTileTypeClass::Array.Clear();

		// Overlays.
		OverlayTypeClass types[2];
		types[0].ArrayIndex = 0;
		types[1].ArrayIndex = 1;
		types[0].Wall = true;
		OverlayTypeClass::Array.AddItem(&types[0]);
		OverlayTypeClass::Array.AddItem(&types[1]);
		BuildingTypeClass tower;
		BuildingTypeClass gdiGate;
		BuildingTypeClass nodGate;
		BuildingTypeClass wallBuilding;
		wallBuilding.ToOverlay = &types[0];
		rules.WallTower = &tower;
		rules.GDIGateTwo = &gdiGate;
		rules.NodGateOne = &nodGate;
		cell.OverlayTypeIndex = 0;
		cell.WallOwnerIndex = 0;
		cell.OverlayData = 0;
		Check("an overlay in the way", !cell.CanThisExistHere(-1, &plain, &own));
		Check("a wall tower goes onto the house's own wall", cell.CanThisExistHere(-1, &tower, &own));
		Check("a GDI gate too", cell.CanThisExistHere(-1, &gdiGate, &own));
		Check("a Nod gate not onto that wall", !cell.CanThisExistHere(-1, &nodGate, &own));
		Check("not onto another house's wall", !cell.CanThisExistHere(-1, &tower, &enemy));
		cell.WallOwnerIndex = -1;
		Check("a wall nobody owns matches no house", cell.CanThisExistHere(-1, &tower, nullptr) && !cell.CanThisExistHere(-1, &tower, &own));
		cell.WallOwnerIndex = 0;
		Check("the wall's own building: not below frame 16", !cell.CanThisExistHere(-1, &wallBuilding, &own));
		cell.OverlayData = 16;
		Check("from frame 16 on", cell.CanThisExistHere(-1, &wallBuilding, &own));
		cell.OverlayData = 0;
		cell.OverlayTypeIndex = 0x1A;
		Check("overlay 26: the Nod gates", cell.CanThisExistHere(-1, &nodGate, &own) && !cell.CanThisExistHere(-1, &gdiGate, &own));
		Check("overlay 26 with no type: in the way", !cell.CanThisExistHere(0, nullptr, nullptr));
		cell.OverlayTypeIndex = 0x7E;
		Check("a fence section goes over overlay 126", cell.CanThisExistHere(-1, &fenceType, &own));
		cell.SlopeIndex = 3;
		Check("not on a slope", !cell.CanThisExistHere(-1, &fenceType, &own));
		cell.SlopeIndex = 0;
		Check("a post does not", !cell.CanThisExistHere(-1, &postType, &own));
		Unsorted::ArmageddonMode = true;
		cell.OverlayTypeIndex = 1;
		Check("armageddon: an overlay that is no wall is not in the way", cell.CanThisExistHere(-1, &plain, &own));
		cell.OverlayTypeIndex = 0;
		cell.WallOwnerIndex = 1;
		Check("armageddon: a wall is", !cell.CanThisExistHere(-1, &plain, &own));
		Unsorted::ArmageddonMode = false;
		OverlayTypeClass::Array.Clear();

		HouseClass::ArrayItems = nullptr;
		HouseClass::ArrayCount = 0;
		RulesClass::Instance = oldRules; // not null: the overlay types here still go
		Game::IsActive = savedActive;
		GroundType::Array[0] = savedClear;
		GroundType::Array[2] = savedWater;
		MapClass::Instance.MapRect = savedMapRect;
		MapClass::Instance.VisibleRect = savedVisible;
	}

	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	Unsorted::LevelHeight = savedLevelHeight;
	Unsorted::BridgeHeight = savedBridgeHeight;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
