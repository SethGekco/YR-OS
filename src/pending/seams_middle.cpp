#include "pending/seams_middle.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4DF7F0 FootClass::ChronoWarpTo(CoordStruct)
bool FootClass_ChronoWarpTo(FootClass * self, CoordStruct coords)
{
	return Pending::Call<bool>(0x4DF7F0, self, coords);
}

// pending 0x522FE0 InfantryClass::ChronoWarpTo(CoordStruct)
bool InfantryClass_ChronoWarpTo(FootClass * self, CoordStruct coords)
{
	return Pending::Call<bool>(0x522FE0, self, coords);
}

// pending 0x53C280 ScenarioClass::UpdateLighting()
void ScenarioClass_UpdateLighting()
{
	Pending::Call<void>(0x53C280);
}

// pending 0x426590 AnimClass::~AnimClass() (deleting)
void AnimClass_DeletingDestructor(AnimClass * self, unsigned flags)
{
	Pending::Call<void>(0x426590, self, flags);
}

// pending 0x688380 ScenarioClass::StartingCells() (?)
void ScenarioClass_StartingCells(DynamicVectorClass<CellStruct> * out)
{
	Pending::Call<void>(0x688380, out);
}

// pending 0x487E80 CellClass::~CellClass() (deleting)
void CellClass_DeletingDestructor(CellClass * self, unsigned flags)
{
	Pending::Call<void>(0x487E80, self, flags);
}

} // namespace Seam
