#include "trajectory/trajectoryhelper.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"

// gamemd 0x4CC6D0 TrajectoryHelper::IsWallHit(CellClass const*, CellClass const*, CellClass const*, HouseClass const*)
bool TrajectoryHelper::IsWallHit(CellClass const * source, CellClass const * cell, CellClass const * target, HouseClass const * house)
{
	bool const wall = cell->OverlayTypeIndex != -1 && OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]->Wall;
	if (cell != target && wall && source->Level <= target->Level) {
		if (RulesClass::Instance->AlliedWallTransparency) {
			HouseClass const * const owner = cell->WallOwnerIndex >= 0 ? HouseClass::ArrayItems[cell->WallOwnerIndex] : nullptr;
			if (owner != nullptr && owner->IsAlliedWith(house)) {
				return false;
			}
		}
		return true;
	}
	return false;
}
