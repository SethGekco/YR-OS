#include "pending/seams_lower.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4FAA10 HouseClass::AbandonProduction(AbstractType, int, bool, bool) (?)
int HouseClass_AbandonProduction(HouseClass * self, AbstractType rtti, int arrayIndex, bool naval, bool all)
{
	return Pending::Call<int>(0x4FAA10, self, rtti, arrayIndex, naval, all);
}

// pending 0x706640 TechnoClass::DrawVoxel(VoxelStruct const &, int, int, IndexClass<VoxelCacheStruct *> &, RectangleStruct &, Point2D &, Matrix3D &, int, int, int)
void TechnoClass_DrawVoxel(TechnoClass * self, VoxelStruct const * voxel, int frame, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, int intensity, int tint, int unknown10)
{
	Pending::Call<void>(0x706640, self, voxel, frame, key, cache, bounds, location, matrix, intensity, tint, unknown10);
}

} // namespace Seam
