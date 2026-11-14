#include "pending/seams_render.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x47C060 CellClass::GetRadarColors(ColorStruct *, ColorStruct *) (?)
void CellClass_GetRadarColors(CellClass * self, ColorStruct * left, ColorStruct * right)
{
	Pending::Call<void>(0x47C060, self, left, right);
}

// pending 0x4CA170 FactoryClass::GetSpecialItem() const (?)
int FactoryClass_GetSpecialItem(FactoryClass const * self)
{
	return Pending::Call<int>(0x4CA170, self);
}

// pending 0x4FB840 HouseClass::sub_4FB840(BuildingClass *, TechnoClass *)
bool HouseClass_sub_4FB840(HouseClass * self, BuildingClass * factory, TechnoClass * object)
{
	return Pending::Call<bool>(0x4FB840, self, factory, object);
}

// pending 0x5353D0 sub_5353D0(CellStruct const *, ObjectClass *)
ObjectClass * sub_5353D0(CellStruct const * cell, ObjectClass * target)
{
	return Pending::Call<ObjectClass *>(0x5353D0, cell, target);
}

// pending 0x639DA0 sub_639DA0()
int sub_639DA0()
{
	return Pending::Call<int>(0x639DA0);
}

// pending 0x4AAE90 DisplayClass::ConvertAction(CellStruct const &, bool, ObjectClass *, Action, bool)
bool DisplayClass_ConvertAction(DisplayClass * self, CellStruct const * cell, bool shrouded, ObjectClass * object,
	int action, bool unknown)
{
	return Pending::Call<bool>(0x4AAE90, self, cell, shrouded, object, action, unknown);
}

// pending 0x4AB9B0 DisplayClass::LeftMouseButtonUp(CoordStruct const &, CellStruct const &, ObjectClass *, Action, unsigned)
void DisplayClass_LeftMouseButtonUp(DisplayClass * self, CoordStruct const * coords, CellStruct const * cell,
	ObjectClass * object, int action, unsigned unknown)
{
	Pending::Call<void>(0x4AB9B0, self, coords, cell, object, action, unknown);
}

} // namespace Seam
