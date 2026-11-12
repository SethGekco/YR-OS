#include "pending/seams_lower.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x74EF10 VeinholeMonsterClass::RemoveFrom(CellClass *)
void VeinholeMonsterClass_RemoveFrom(VeinholeMonsterClass * self, CellClass * cell)
{
	Pending::Call<void>(0x74EF10, self, cell);
}

// pending 0x704E40 ObjectClass::DrawALinkTo(int, int, int, int, int, int, ColorStruct)
void ObjectClass_DrawALinkTo(ObjectClass * self, int srcX, int srcY, int srcZ, int dstX, int dstY, int dstZ, ColorStruct color)
{
	Pending::Call<void>(0x704E40, self, srcX, srcY, srcZ, dstX, dstY, dstZ, color);
}

// pending 0x4FAA10 HouseClass::AbandonProduction(AbstractType, int, bool, bool) (?)
int HouseClass_AbandonProduction(HouseClass * self, AbstractType rtti, int arrayIndex, bool naval, bool all)
{
	return Pending::Call<int>(0x4FAA10, self, rtti, arrayIndex, naval, all);
}

// pending 0x50AF10 HouseClass::UpdateSuperWeaponsUnavailable() (?)
void HouseClass_UpdateSuperWeaponsUnavailable(HouseClass * self)
{
	Pending::Call<void>(0x50AF10, self);
}

// pending 0x6F4AB0 TechnoClass::ReceiveCommand(TechnoClass *, RadioCommand, AbstractClass *&)
RadioCommand TechnoClass_ReceiveCommand(TechnoClass * self, TechnoClass * from, RadioCommand command, AbstractClass ** data)
{
	return Pending::Call<RadioCommand>(0x6F4AB0, self, from, command, data);
}

// pending 0x754BE0 Matrix3D::GetVoxelDefaultMatrix() (?)
Matrix3D * Matrix3D_GetVoxelDefaultMatrix(Matrix3D * result)
{
	return Pending::Call<Matrix3D *>(0x754BE0, result);
}

// pending 0x706640 TechnoClass::DrawVoxel(VoxelStruct const &, int, int, IndexClass<VoxelCacheStruct *> &, RectangleStruct &, Point2D &, Matrix3D &, int, int, int)
void TechnoClass_DrawVoxel(TechnoClass * self, VoxelStruct const * voxel, int frame, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, int intensity, int tint, int unknown10)
{
	Pending::Call<void>(0x706640, self, voxel, frame, key, cache, bounds, location, matrix, intensity, tint, unknown10);
}

// pending 0x6F6AC0 TechnoClass::Limbo()
bool TechnoClass_Limbo(TechnoClass * self)
{
	return Pending::Call<bool>(0x6F6AC0, self);
}

// pending 0x50A490 HouseClass::ForgetBaseNode(BuildingClass *) (?)
void HouseClass_ForgetBaseNode(HouseClass * self, BuildingClass * building)
{
	Pending::Call<void>(0x50A490, self, building);
}

// pending 0x585F40 MapClass::ZoneThreat(HouseClass *, int, unsigned, unsigned) (?)
int MapClass_ZoneThreat(MapClass * self, HouseClass * house, int level, unsigned from, unsigned to)
{
	return Pending::Call<int>(0x585F40, self, house, level, from, to);
}

// pending 0x5840C0 MapClass::FloodSubzone(CellClass *, int, DynamicVectorClass<unsigned short> &, FootClass *) (?)
bool MapClass_FloodSubzone(MapClass * self, CellClass * cell, int level, DynamicVectorClass<unsigned short> * neighbours,
	FootClass * foot)
{
	return Pending::Call<bool>(0x5840C0, self, cell, level, neighbours, foot);
}

} // namespace Seam
