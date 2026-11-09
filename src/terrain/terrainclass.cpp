#include "terrain/terrainclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"

// gamemd 0x71C070 TerrainClass::UnmarkAllOccupationBits(CoordStruct const &)
void TerrainClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	// Theater 1 is snow (YRpp TheaterType); the type is read unchecked.
	unsigned const bits = ScenarioClass::Instance->Theater == 1
		? static_cast<unsigned>(Type->SnowOccupationBits)
		: static_cast<unsigned>(Type->TemperateOccupationBits);
	// Leptons to cells, divided by 256 toward zero, then MapClass::GetCellAt.
	CellStruct const cell{
		static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
	CellClass * const found = MapClass::Instance.GetCellAt(cell);
	if ((bits & 1) != 0) {
		found->OccupationFlags &= ~0x4u;
	}
	if ((bits & 2) != 0) {
		found->OccupationFlags &= ~0x8u;
	}
	if ((bits & 4) != 0) {
		found->OccupationFlags &= ~0x10u;
	}
}
