#include "pending/seams_flight.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4AA440 MapClass::PickCellOnEdge(CellStruct &, Edge, CellStruct const &, CellStruct const &, SpeedType, bool, MovementZone) const
CellStruct * MapClass_PickCellOnEdge(MapClass const * self, CellStruct * buffer, int edge, CellStruct const * current,
	CellStruct const * fallback, int speedType, bool validate, int zone)
{
	return Pending::Call<CellStruct *>(0x4AA440, self, buffer, edge, current, fallback, speedType, validate, zone);
}

// pending 0x4DDC60 FootClass::IsLandZoneClear(AbstractClass *)
bool FootClass_IsLandZoneClear(FootClass * self, AbstractClass * destination)
{
	return Pending::Call<bool>(0x4DDC60, self, destination);
}

// pending 0x4D6AA0 FootClass::Mission_AreaGuard()
int FootClass_Mission_AreaGuard(FootClass * self)
{
	return Pending::Call<int>(0x4D6AA0, self);
}

// pending 0x4DF040 FootClass::TryNearestDockBuilding(TypeList<BuildingTypeClass *> *, int, int) const
BuildingClass * FootClass_TryNearestDockBuilding(FootClass const * self, DynamicVectorClass<BuildingTypeClass *> const * types,
	int unknown2, int unknown3)
{
	return Pending::Call<BuildingClass *>(0x4DF040, self, types, unknown2, unknown3);
}

// pending 0x709480 TechnoClass::Look_For_Target() (?)
bool TechnoClass_Look_For_Target(TechnoClass * self)
{
	return Pending::Call<bool>(0x709480, self);
}

} // namespace Seam
