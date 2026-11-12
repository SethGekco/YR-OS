#include "pending/seams_lower.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x706640 TechnoClass::DrawVoxel(VoxelStruct const &, int, int, IndexClass<VoxelCacheStruct *> &, RectangleStruct &, Point2D &, Matrix3D &, int, int, int)
void TechnoClass_DrawVoxel(TechnoClass * self, VoxelStruct const * voxel, int frame, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, int intensity, int tint, int unknown10)
{
	Pending::Call<void>(0x706640, self, voxel, frame, key, cache, bounds, location, matrix, intensity, tint, unknown10);
}

// pending 0x70AA60 TechnoClass::DrawExtraInfo(Point2D const *, Point2D const *, RectangleStruct const *)
void TechnoClass_DrawExtraInfo(TechnoClass * self, Point2D const * location, Point2D const * original,
	RectangleStruct const * bounds)
{
	Pending::Call<void>(0x70AA60, self, location, original, bounds);
}

} // namespace Seam
