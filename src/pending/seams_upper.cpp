#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4BA5A0 DSurface::DSurface(int, int, bool, bool)
Surface * DSurface_New(int width, int height, bool system, bool video)
{
	return Pending::Call<Surface *>(0x4BA5A0, width, height, system, video);
}

// pending 0x5FF850 SpotlightClass::Draw()
void SpotlightClass_Draw(SpotlightClass * self)
{
	Pending::Call<void>(0x5FF850, self);
}

// pending 0x45EE70 BuildingTypeClass::FlushForPlacement(CellStruct *, HouseClass *)
int BuildingTypeClass_FlushForPlacement(BuildingTypeClass * self, CellStruct * cell, HouseClass * owner)
{
	return Pending::Call<int>(0x45EE70, self, cell, owner);
}

// pending 0x4CBC40 FootClass::sub_4CBC40(CellStruct *, CellStruct const *, CellStruct const *, int, int)
CellStruct * FootClass_sub_4CBC40(FootClass * self, CellStruct * result, CellStruct const * from, CellStruct const * to,
	int nearest, int farthest)
{
	return Pending::Call<CellStruct *>(0x4CBC40, self, result, from, to, nearest, farthest);
}

// pending 0x580BC0 MapClass::sub_580BC0(AbstractClass*)
CellClass * MapClass_sub_580BC0(MapClass * self, AbstractClass * object)
{
	return Pending::Call<CellClass *>(0x580BC0, self, object);
}

// pending 0x4D97A0 FootClass::sub_4D97A0(TechnoClass *)
int FootClass_sub_4D97A0(FootClass * self, TechnoClass * attacker)
{
	return Pending::Call<int>(0x4D97A0, self, attacker);
}

// pending 0x4690B0 BulletClass::Detonate(CoordStruct const &)
void BulletClass_Detonate(BulletClass * self, CoordStruct const & coords)
{
	Pending::Call<void>(0x4690B0, self, &coords);
}

// pending 0x438720 BombClass::Detonate()
void BombClass_Detonate(BombClass * self)
{
	Pending::Call<void>(0x438720, self);
}

// pending 0x44D760 BuildingClass::Destroyed(ObjectClass *)
void BuildingClass_Destroyed(BuildingClass * self, ObjectClass * killer)
{
	Pending::Call<void>(0x44D760, self, killer);
}

// pending 0x4D98C0 FootClass::Destroyed(ObjectClass *)
void FootClass_Destroyed(FootClass * self, ObjectClass * killer)
{
	Pending::Call<void>(0x4D98C0, self, killer);
}

// pending 0x560BF0 sub_560BF0(int, int)
bool sub_560BF0(int width, int height)
{
	return Pending::Call<bool>(0x560BF0, width, height);
}

} // namespace Seam
