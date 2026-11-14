#include "pending/seams_lower.h"

#include "runtime/pending.h"
#include "techno/technoclass.h"

namespace Seam {

// pending 0x706640 TechnoClass::DrawVoxel(VoxelStruct const &, int, int, IndexClass<VoxelCacheStruct *> &, RectangleStruct &, Point2D &, Matrix3D &, int, int, int)
void TechnoClass_DrawVoxel(TechnoClass * self, VoxelStruct const * voxel, int frame, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, int intensity, int tint, int unknown10)
{
	Pending::Call<void>(0x706640, self, voxel, frame, key, cache, bounds, location, matrix, intensity, tint, unknown10);
}

// TechnoClass::GetGuardRange(int) const (0x707E60, converted in wave 13b,
// technoslots13.cpp): a call through slot 199.
int TechnoClass_GetGuardRange(TechnoClass const * self, int mode)
{
	return self->GetGuardRange(mode); // slot 199
}

// pending 0x6AC210 SidebarClass::GetToolTip(unsigned int) (?)
WideChar const * SidebarClass_GetToolTip(SidebarClass * self, unsigned id)
{
	return Pending::Call<WideChar const *>(0x6AC210, self, id);
}

// pending 0x574000 MapClass::DestroyConcreteBridgeAt(CellStruct const &)
void MapClass_DestroyConcreteBridgeAt(MapClass * self, CellStruct const & cell)
{
	Pending::Call<void>(0x574000, self, &cell);
}

// pending 0x574C20 MapClass::DestroyWoodBridgeAt(CellStruct const &)
void MapClass_DestroyWoodBridgeAt(MapClass * self, CellStruct const & cell)
{
	Pending::Call<void>(0x574C20, self, &cell);
}

} // namespace Seam
