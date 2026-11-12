#include "pending/seams_units.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x6FDD50 TechnoClass::Fire(AbstractClass *, int)
BulletClass * TechnoClass_Fire(TechnoClass * self, AbstractClass * target, int weaponIndex)
{
	return Pending::Call<BulletClass *>(0x6FDD50, self, target, weaponIndex);
}

// pending 0x705D70 TechnoClass::GetRemapColour() const
LightConvertClass * TechnoClass_GetRemapColour(TechnoClass const * self)
{
	return Pending::Call<LightConvertClass *>(0x705D70, self);
}

// pending 0x464AC0 BuildingTypeClass::CanPlaceHere(CellStruct *, HouseClass *)
bool BuildingTypeClass_CanPlaceHere(BuildingTypeClass * self, CellStruct * cell, HouseClass * owner)
{
	return Pending::Call<bool>(0x464AC0, self, cell, owner);
}

// pending 0x4DBDF0 FootClass::GetDestination(CoordStruct *, TechnoClass *) const
CoordStruct * FootClass_GetDestination(FootClass const * self, CoordStruct * result, TechnoClass * docker)
{
	return Pending::Call<CoordStruct *>(0x4DBDF0, self, result, docker);
}

} // namespace Seam
