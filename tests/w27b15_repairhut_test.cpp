// RMG::PlaceRepairHut (0x5904B0), on the W10a world. Expected values by
// hand from the disassembly: the cells from (X, Y) to (X + W, Y + H), both
// included (a row and a column more than the rectangle), row by row; the
// first without overlay (+0x44 is -1), blank (CellClass::Tile_Is_Blank)
// and with no object (+0xE4) gets a building: HouseClass::FindByCountryIndex
// of HouseTypeClass::FindIndexOfName("Neutral"), BuildingTypeClass::
// FindIndex("CABHUT"), operator new (0x720) and BuildingClass's
// constructor (type from BuildingTypeClass::Array at that index, the
// house), then Unlimbo (slot 54) at the cell's centre (X x 256 + 128,
// Y x 256 + 128, 0) facing 0, whatever it answers: true. None: false and
// nothing made. The game is not running (Game::IsActive false), so
// Unlimbo refuses and the hut stays in limbo (and in memory: the
// executable does not delete it); the place it was offered is therefore
// not seen here. The types and houses are `*new` and lent to their arrays
// (never deleted), as tests/w23a_r_rmgplace_test.cpp does.
// VERIFIES 0x5904B0
#include "w10a_world.h"
#include "w20r_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "mapseed/rmgcells.h"
#include "scenario/scenarioclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using W10a::Check;
using W20r::Cell;

template<class T>
T * Named(char const * id, int index)
{
	T * const type = new T;
	std::strcpy(type->ID, id);
	type->ArrayIndex = index;
	return type;
}

int Made()
{
	return ScenarioClass::Instance->UniqueID;
}

void Bare()
{
	W10a::World::Last->Reset();
}

// The four cells (6 .. 7, 6 .. 7) of the rectangle (6, 6, 1, 1) blocked,
// each a different way, but those `open` names (0 .. 3, row by row).
ObjectClass * const Someone = reinterpret_cast<ObjectClass *>(static_cast<std::uintptr_t>(0x5150)); // read only
void Block(int open)
{
	Bare();
	if (open != 0) {
		Cell(6, 6)->OverlayTypeIndex = 4;
	}
	if (open != 1) {
		Cell(7, 6)->IsoTileTypeIndex = 300;
	}
	if (open != 2) {
		Cell(6, 7)->FirstObject = Someone;
	}
	if (open != 3) {
		Cell(7, 7)->OverlayTypeIndex = 0;
	}
}

void TestPlaceRepairHut()
{
	CellStruct foundation[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	// Neutral at index 1 of the countries, its house second of the houses;
	// CABHUT at index 1 of the building types.
	static std::vector<HouseTypeClass *> countries{Named<HouseTypeClass>("Special", 0), Named<HouseTypeClass>("Neutral", 1)};
	static std::vector<BuildingTypeClass *> buildings{Named<BuildingTypeClass>("GAPOWR", 0),
		Named<BuildingTypeClass>("CABHUT", 1)};
	static std::vector<HouseClass *> houses;
	if (houses.empty()) {
		for (HouseTypeClass * country : countries) {
			std::strcpy(country->Name, country->ID);
			HouseClass * const house = new HouseClass;
			house->Type = country;
			houses.push_back(house);
		}
		for (BuildingTypeClass * type : buildings) {
			type->FoundationData = foundation;
		}
	}
	W10a::LentArray<HouseTypeClass *> countryLent(HouseTypeClass::Array, countries.data(), 2);
	W10a::LentArray<BuildingTypeClass *> buildingLent(BuildingTypeClass::Array, buildings.data(), 2);
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	int const savedCapacity = HouseClass::ArrayCapacity;
	HouseClass::ArrayItems = houses.data();
	HouseClass::ArrayCount = 2;
	HouseClass::ArrayCapacity = 2;

	RectangleStruct const r{6, 6, 1, 1};
	// Every one of the four blocked: false, nothing made (a free cell two
	// past the rectangle is not looked at).
	Block(-1);
	int const before = Made();
	int const listed = BuildingClass::Array.Count;
	Check("hut: no free cell, false", !RMG::PlaceRepairHut(&r));
	Check("hut: nothing made", Made() == before && BuildingClass::Array.Count == listed);

	// Any one of the four free, (7, 7) the corner past the rectangle
	// among them: a hut.
	for (int open = 0; open < 4; ++open) {
		Block(open);
		int const made = Made();
		int const count = BuildingClass::Array.Count;
		Check("hut: one free cell, true", RMG::PlaceRepairHut(&r));
		bool const one = Made() == made + 1 && BuildingClass::Array.Count == count + 1;
		BuildingClass const * const hut = one ? BuildingClass::Array.Items[count] : nullptr;
		Check("hut: one building made", one);
		Check("hut: a CABHUT of the Neutral country's house", hut != nullptr && hut->Type == buildings[1]
			&& hut->Owner == houses[1]);
	}

	// All four of (8 .. 9, 8 .. 9) free: one hut for the call.
	Bare();
	int const made = Made();
	RectangleStruct const s{8, 8, 1, 1};
	Check("hut: all four free, one hut", RMG::PlaceRepairHut(&s) && Made() == made + 1);

	for (int y = 6; y < 8; ++y) {
		for (int x = 6; x < 8; ++x) {
			Cell(x, y)->FirstObject = nullptr;
		}
	}
	Bare();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::ArrayCapacity = savedCapacity;
}

} // namespace

int main()
{
	static W10a::World world;
	TestPlaceRepairHut();
	if (W10a::failures == 0) {
		std::printf("w27b15 repair hut: all passed\n");
	}
	return W10a::failures == 0 ? 0 : 1;
}
