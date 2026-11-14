#include "pending/seams_render.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "object/objectclass.h"


namespace Seam {

// CellClass::GetRadarColors (0x47C060) is converted (wave 15b).
void CellClass_GetRadarColors(CellClass * self, ColorStruct * left, ColorStruct * right)
{
	self->GetRadarColors(left, right);
}

// FactoryClass::GetSpecialItem (0x4CA170) is converted (wave 15b).
int FactoryClass_GetSpecialItem(FactoryClass const * self)
{
	return self->GetSpecialItem();
}

// HouseClass::BeginPlacement (0x4FB840) is converted (wave 15b).
bool HouseClass_sub_4FB840(HouseClass * self, BuildingClass * factory, TechnoClass * object)
{
	return self->BeginPlacement(factory, object);
}

// ObjectClass::SelectedObjectFor (0x5353D0) is converted (wave 15b).
ObjectClass * sub_5353D0(CellStruct const * cell, ObjectClass * target)
{
	return ObjectClass::SelectedObjectFor(cell, target);
}

// DisplayClass::ConvertAction (0x4AAE90) is converted (wave 15b).
bool DisplayClass_ConvertAction(DisplayClass * self, CellStruct const * cell, bool shrouded, ObjectClass * object,
	int action, bool unknown)
{
	return self->ConvertAction(*cell, shrouded, object, action, unknown);
}

// DisplayClass::LeftMouseButtonUp (0x4AB9B0) is converted (wave 15b). The
// last argument reaches the cursor calls, which read its low byte.
void DisplayClass_LeftMouseButtonUp(DisplayClass * self, CoordStruct const * coords, CellStruct const * cell,
	ObjectClass * object, int action, unsigned unknown)
{
	self->LeftMouseButtonUp(*coords, *cell, object, action, (unknown & 0xFF) != 0);
}

} // namespace Seam
