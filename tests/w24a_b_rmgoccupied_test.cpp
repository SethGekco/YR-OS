// RMG::CanReshapeOccupied (wave 24a, fork B): the hills' test of a cell
// that units and infantry may stand on.
// VERIFIES 0x6B25C0
//
// Expected values by hand from the disassembly. The world's map is
// W10a's: (5, 5) is a legal cell, its north neighbour (AdjacentCell[0])
// is (5, 4) and its west neighbour (AdjacentCell[6]) is (4, 5).
#include "w10a_world.h"

#include "mapseed/rmgcells.h"
#include "object/objectclass.h"

namespace {

using W10a::Check;

// An object of a chosen kind (ObjectClass's only pure slot is WhatAmI).
struct Thing : ObjectClass
{
	explicit Thing(AbstractType kind, bool alive) : Kind(kind)
	{
		IsAlive = alive;
	}
	AbstractType WhatAmI() const override
	{
		++Asked;
		return Kind;
	}
	AbstractType Kind;
	mutable int Asked = 0;
};

CellClass & At(int x, int y)
{
	return *MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

void Clean(CellClass & cell)
{
	cell.FirstObject = nullptr;
	cell.AltObject = nullptr;
	cell.Flags = 0;
	cell.OverlayTypeIndex = -1;
	cell.IsoTileTypeIndex = 0xFFFF;
}

void Reset()
{
	Clean(At(5, 5));
	Clean(At(5, 4));
	Clean(At(4, 5));
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	Reset();
	CellClass & cell = At(5, 5);
	Check("a bare legal cell", RMG::CanReshapeOccupied(&cell));

	// Objects: units and infantry pass, alive or not; anything else alive
	// fails (each asked twice: once for infantry, once for unit); a dead
	// one of any kind is not asked.
	Thing infantry(AbstractType::Infantry, true);
	Thing unit(AbstractType::Unit, true);
	Thing deadBuilding(AbstractType::Building, false);
	Thing building(AbstractType::Building, true);
	cell.FirstObject = &infantry;
	infantry.NextObject = &unit;
	unit.NextObject = &deadBuilding;
	deadBuilding.NextObject = nullptr;
	Check("infantry, a unit and a dead building", RMG::CanReshapeOccupied(&cell));
	Check("infantry asked once, the unit twice, the dead building never",
		infantry.Asked == 1 && unit.Asked == 2 && deadBuilding.Asked == 0);
	deadBuilding.NextObject = &building;
	building.NextObject = nullptr;
	Check("a live building", !RMG::CanReshapeOccupied(&cell));
	Check("the building asked twice", building.Asked == 2);
	unit.NextObject = nullptr;
	cell.FirstObject = nullptr;

	// Something on the bridge; a bridge head or body on the cell.
	cell.AltObject = &unit;
	Check("an object on the bridge", !RMG::CanReshapeOccupied(&cell));
	cell.AltObject = nullptr;
	cell.Flags = 0x100;
	Check("a bridge head", !RMG::CanReshapeOccupied(&cell));
	cell.Flags = 0x400;
	Check("a bridge body", !RMG::CanReshapeOccupied(&cell));
	cell.Flags = 0x800;
	Check("0x800 alone on the cell", RMG::CanReshapeOccupied(&cell));
	cell.Flags = 0;

	// The north neighbour: a bridge with 0x800 fails, without it passes.
	At(5, 4).Flags = 0x400 | 0x800;
	Check("north: a bridge with 0x800", !RMG::CanReshapeOccupied(&cell));
	At(5, 4).Flags = 0x100;
	Check("north: a bridge without 0x800", RMG::CanReshapeOccupied(&cell));
	At(5, 4).Flags = 0x800;
	Check("north: 0x800 alone", RMG::CanReshapeOccupied(&cell));
	At(5, 4).Flags = 0;

	// The west neighbour: the other way round.
	At(4, 5).Flags = 0x100;
	Check("west: a bridge without 0x800", !RMG::CanReshapeOccupied(&cell));
	At(4, 5).Flags = 0x400 | 0x800;
	Check("west: a bridge with 0x800", RMG::CanReshapeOccupied(&cell));
	At(4, 5).Flags = 0;

	// An overlay; a cell the map does not have ((2, 2): x + y not above 4).
	cell.OverlayTypeIndex = 3;
	Check("an overlay", !RMG::CanReshapeOccupied(&cell));
	cell.OverlayTypeIndex = -1;
	Clean(At(2, 2));
	Clean(At(2, 1));
	Clean(At(1, 2));
	Check("outside the legal cells", !RMG::CanReshapeOccupied(&At(2, 2)));

	// The tile: Morphable answers; none (0xFFFF) or past the list passes.
	IsometricTileTypeClass * const fixed = static_cast<IsometricTileTypeClass *>(::operator new(sizeof(IsometricTileTypeClass)));
	fixed->Morphable = false;
	IsometricTileTypeClass * const morphable = static_cast<IsometricTileTypeClass *>(::operator new(sizeof(IsometricTileTypeClass)));
	morphable->Morphable = true;
	int const savedCount = IsometricTileTypeClass::Array.Count;
	IsometricTileTypeClass ** const savedItems = IsometricTileTypeClass::Array.Items;
	IsometricTileTypeClass * items[2] = {fixed, morphable};
	IsometricTileTypeClass::Array.Items = items;
	IsometricTileTypeClass::Array.Count = 2;
	cell.IsoTileTypeIndex = 0;
	Check("a tile that is not Morphable", !RMG::CanReshapeOccupied(&cell));
	cell.IsoTileTypeIndex = 1;
	Check("a Morphable tile", RMG::CanReshapeOccupied(&cell));
	cell.IsoTileTypeIndex = 2;
	Check("a tile past the list", RMG::CanReshapeOccupied(&cell));
	IsometricTileTypeClass::Array.Items = savedItems;
	IsometricTileTypeClass::Array.Count = savedCount;
	::operator delete(fixed);
	::operator delete(morphable);
	Reset();

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w24a_b_rmgoccupied: all passed\n");
	return 0;
}
