// FootClass's voxel shadow at the locomotor's shadow point (wave 20b,
// lower range), read in the disassembly of 0x4DB0D0.
#include "foot/footclass.h"

#include "locomotion/locomotionclass.h"

// gamemd 0x4DB0D0 FootClass::DrawLocomotorShadow(VoxelStruct const *, int, int, IndexClass<VoxelCacheStruct *> *, RectangleStruct const *, Point2D const *, Matrix3D const *, bool, Surface *, Point2D) (?)
// (Ghidra's FUN_004DB0D0; 11 stack words, `ret 0x2C`.)
void FootClass::DrawLocomotorShadow(VoxelStruct const * voxel, int section, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, bool draw, Surface * surface, Point2D point)
{
	// The executable compares the answer's byte with 1.
	if (Locomotor == nullptr || !Locomotor->Is_To_Have_Shadow()) { // +0x674; ILocomotion slot 8
		return;
	}
	// (The executable tests the locomotor again here, keeping `location`
	// as it is without one; there always is one by now.)
	Point2D const offset = Locomotor->Shadow_Point(); // ILocomotion slot 12
	Point2D const at{location->X + offset.X, location->Y + offset.Y};
	DrawVoxelShadow(voxel, section, key, cache, bounds, &at, matrix, draw, surface, point); // 0x706BD0
}
