// Library Beta 4 to Beta 6: NPatch Extended's ground fixes (69 Tanya and
// SEALs do not go prone on water, 72 NavalTargeting=6 attacks no open
// water, 77 LandTargeting=1 attacks no tree); beta4.h.

#include "library/beta4.h"

#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "map/mapclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

namespace Library {
namespace Beta4 {

namespace {

// Whether the ground under `target` is water (or a beach).
bool On_Water(AbstractClass * target)
{
	CoordStruct buffer;
	CoordStruct const * const at = target->GetCoords(&buffer);
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{at->X, at->Y});
	return cell != nullptr && (cell->Land == LandType::Water || cell->Land == LandType::Beach);
}

} // namespace

bool Ground_Illegal(TechnoClass const * techno, AbstractClass * target)
{
	if ((!Fix(72) && !Fix(77)) || techno == nullptr || target == nullptr) {
		return false;
	}
	AbstractType const kind = target->WhatAmI();
	if (kind != AbstractType::Cell && kind != AbstractType::Terrain) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (!On_Water(target)) {
		return Fix(77) && kind == AbstractType::Terrain && type->LandTargeting == 1;
	}
	return Fix(72) && type->NavalTargeting == 6;
}

bool No_Prone(InfantryClass * infantry)
{
	return Fix(69) && infantry != nullptr && !infantry->OnBridge && On_Water(infantry);
}

} // namespace Beta4
} // namespace Library
