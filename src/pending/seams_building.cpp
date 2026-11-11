#include "pending/seams_building.h"

#include "runtime/pending.h"

namespace Seam {

bool MapByte_880CF4 = false; // 0x880CF4

// pending 0x705E00 TechnoClass::DrawObject(SHPStruct *, int, Point2D *, RectangleStruct *, int, int, int, ZGradient, int, int, int, SHPStruct *, int, int, int, int)
void TechnoClass_DrawObject(TechnoClass const * self, SHPStruct * shape, int frame, Point2D const * location,
	RectangleStruct const * bounds, int unknown5, int unknown6, int zAdjust, int zGradient, int unknown9,
	int brightness, int tint, SHPStruct * zShape, int zFrame, int zOffsetX, int zOffsetY, int unknown16)
{
	Pending::Call<void>(0x705E00, self, shape, frame, location, bounds, unknown5, unknown6, zAdjust, zGradient,
		unknown9, brightness, tint, zShape, zFrame, zOffsetX, zOffsetY, unknown16);
}

// pending 0x656580 RadarClass::GetFoundationPixels(BuildingTypeClass *) (?)
DynamicVectorClass<Point2D> * RadarClass_GetFoundationPixels(RadarClass * self, BuildingTypeClass * type)
{
	return Pending::Call<DynamicVectorClass<Point2D> *>(0x656580, self, type);
}

// pending 0x554A60 LightSourceClass::Activate(DWORD)
void LightSourceClass_Activate(LightSourceClass * self, unsigned unknown)
{
	Pending::Call<void>(0x554A60, self, unknown);
}

// pending 0x554A80 LightSourceClass::Deactivate(DWORD)
void LightSourceClass_Deactivate(LightSourceClass * self, unsigned unknown)
{
	Pending::Call<void>(0x554A80, self, unknown);
}

// pending 0x50DB00 HouseClass::sub_50DB00(BuildingClass *)
int HouseClass_sub_50DB00(HouseClass * self, BuildingClass * building)
{
	return Pending::Call<int>(0x50DB00, self, building);
}

} // namespace Seam
