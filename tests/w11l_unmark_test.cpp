// BuildingClass: the base-spacing marks taken off for a building leaving the
// map (wave 11b, lower range).
// VERIFIES 0x4561F0 (BuildingClass::UnmarkBaseSpacing (?))
//
// Expected values by hand from the disassembly. The marks are put down
// first with the converted MarkBaseSpacing (0x455F10, separately
// verified).
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "unittype/unittypeclass.h"

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

void Stand(FakeBuilding & building, int x, int y)
{
	CellClass & cell = world.At(x, y);
	building.NextObject = cell.FirstObject;
	cell.FirstObject = &building;
	building.InLimbo = false;
}

bool InRim(DynamicVectorClass<CellStruct> const & rim, int x, int y)
{
	for (int i = 0; i < rim.Count; ++i) {
		if (rim.Items[i].X == x && rim.Items[i].Y == y) {
			return true;
		}
	}
	return false;
}

void Test_Unmark()
{
	bool const active = Game::IsActive;
	Game::IsActive = true; // CellClass::GetBuilding looks only in a running game
	int const spacing = world.Rules.AIBaseSpacing;
	world.Rules.AIBaseSpacing = 1;
	world.Reset();
	HouseClass house;
	house.ArrayIndex = 3;
	unsigned const bit = 1u << 3;

	// The building leaving: 2 x 2 at (6, 6), its area (5, 5) to (8, 8).
	BuildingTypeClass bigType;
	bigType.Shape = Foundation::_2x2;
	FakeBuilding leaving;
	leaving.Type = &bigType;
	leaving.Owner = &house;
	leaving.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	Stand(leaving, 6, 6); // itself is passed over

	// A neighbour at (9, 6), 1 x 1: its area (8, 5) to (10, 7) overlaps
	// the leaving one's column 8.
	BuildingTypeClass smallType;
	smallType.Shape = Foundation::_1x1;
	FakeBuilding neighbour;
	neighbour.Type = &smallType;
	neighbour.Owner = &house;
	neighbour.Location = CoordStruct{9 * 256 + 128, 6 * 256 + 128, 0};
	Stand(neighbour, 9, 6);

	// A deployed harvester (UndeploysInto and ResourceGatherer) at (5, 10),
	// within reach: it does not mark (its area would reach (4, 11)).
	UnitTypeClass harvester;
	BuildingTypeClass deployedType;
	deployedType.Shape = Foundation::_1x1;
	deployedType.UndeploysInto = &harvester;
	deployedType.ResourceGatherer = true;
	FakeBuilding deployed;
	deployed.Type = &deployedType;
	deployed.Owner = &house;
	deployed.Location = CoordStruct{5 * 256 + 128, 10 * 256 + 128, 0};
	Stand(deployed, 5, 10);

	leaving.MarkBaseSpacing(false);
	neighbour.MarkBaseSpacing(false);
	DynamicVectorClass<CellStruct> & rim = house.Base.Cells_24;
	rim.AddItem(CellStruct{2, 2}); // out of reach: stays

	leaving.BuildingClass::UnmarkBaseSpacing();

	// What stays marked: the neighbour's area alone.
	bool marks = true;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			bool const kept = x >= 8 && x <= 10 && y >= 5 && y <= 7;
			marks = marks && (world.At(x, y).BaseSpacerOfHouses == (kept ? bit : 0u));
		}
	}
	Check("unmark: only the neighbour's area keeps the bit", marks);
	Check("unmark: the overlap marked again by the neighbour", world.At(8, 6).BaseSpacerOfHouses == bit);
	Check("unmark: the deployed harvester marks nothing", world.At(4, 11).BaseSpacerOfHouses == 0);

	// The rim: the neighbour's eight border cells, and the cell out of
	// reach.
	bool border = rim.Count == 9 && InRim(rim, 2, 2) && !InRim(rim, 9, 6);
	for (int y = 5; y <= 7; ++y) {
		for (int x = 8; x <= 10; ++x) {
			if (x != 9 || y != 6) {
				border = border && InRim(rim, x, y);
			}
		}
	}
	Check("unmark: the rim list is the neighbour's border", border);

	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).BaseSpacerOfHouses = 0;
		}
	}
	rim.Clear();
	world.Reset();
	world.Rules.AIBaseSpacing = spacing;
	Game::IsActive = active;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	Test_Unmark();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
