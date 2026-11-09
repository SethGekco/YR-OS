#include "terrain/terrainclass.h"

#include "types/technotypeclass.h"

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

// gamemd 0x71D310 TerrainClass::GetClassID(ClassID *) const
long TerrainClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DCE, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DCE, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x71CFD0 TerrainClass::PointerExpired(AbstractClass *, bool)
void TerrainClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed);
	if (reinterpret_cast<AbstractClass *>(Type) == object) {
		Type = nullptr;
	}
}
