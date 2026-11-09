#include "buildinglight/buildinglightclass.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"

// gamemd 0x436BE0 BuildingLightClass::SetBehaviour(SpotlightBehaviour)
void BuildingLightClass::SetBehaviour(SpotlightBehaviour mode)
{
	Speed = 0.0;
	BehaviourMode = mode;
	if (mode != SpotlightBehaviour::Follow) {
		return;
	}
	// From the disassembly where the pseudocode loses the cell offsets: the
	// 3x3 cells around the light's cell, Y outer, X inner, both -1..1.
	CellStruct centre;
	GetMapCoords(&centre); // slot 110
	HouseClass const * const owner = OwnerObject->Owner;
	int nearest = 9999999; // 0x98967F
	ObjectClass * found = nullptr;
	for (int dy = -1; dy < 2; ++dy) {
		for (int dx = -1; dx < 2; ++dx) {
			CellStruct const cell{static_cast<short>(centre.X + dx), static_cast<short>(centre.Y + dy)};
			for (ObjectClass * object = MapClass::Instance.GetCellAt(cell)->FirstObject; object != nullptr; object = object->NextObject) {
				if (object->WhatAmI() != AbstractType::Infantry && object->WhatAmI() != AbstractType::Unit) {
					continue;
				}
				if (owner->IsAlliedWith(object)) {
					continue;
				}
				// The distance from the light's Location to the object's
				// GetCoords (slot 18): the table square root of the sum of
				// squares (Y, then Z, then X), truncated.
				CoordStruct coords;
				object->GetCoords(&coords);
				double const dyl = static_cast<double>(coords.Y - Location.Y);
				double const dzl = static_cast<double>(coords.Z - Location.Z);
				double const dxl = static_cast<double>(coords.X - Location.X);
				double sum = FPU::Chop_Add(FPU::Chop_Multiply(dyl, dyl), FPU::Chop_Multiply(dzl, dzl));
				sum = FPU::Chop_Add(sum, FPU::Chop_Multiply(dxl, dxl));
				int const distance = FPU::Ftol(Math::sqrt(sum));
				if (distance < nearest) {
					nearest = distance;
					found = object;
				}
			}
		}
	}
	if (found != nullptr) {
		FollowingObject = found;
	}
}
