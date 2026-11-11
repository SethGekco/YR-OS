#include "buildinglight/buildinglightclass.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"  // ClassID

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

// gamemd 0x436910 BuildingLightClass::GetClassID(ClassID *) const
long BuildingLightClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x54822258, 0x11D1D8A8, 0x600062B4, 0x79A9C697.
	*id = ClassID{0x54822258, 0xD8A8, 0x11D1, {0xB4, 0x62, 0x00, 0x60, 0x97, 0xC6, 0xA9, 0x79}};
	return 0;
}

// gamemd 0x436A00 BuildingLightClass::PointerExpired(AbstractClass *, bool)
void BuildingLightClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed);
	if (FollowingObject == object) {
		FollowingObject = nullptr;
	}
	if (static_cast<AbstractClass *>(OwnerObject) == object) {
		OwnerObject = nullptr;
	}
}

#include "layer/logicclass.h"

// gamemd 0x437050 BuildingLightClass::Unlimbo(CoordStruct const &, DirType)
bool BuildingLightClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	if (ObjectClass::Unlimbo(coords, facing)) {
		LogicClass::Instance.AddObject(this, false);
		return true;
	}
	return false;
}
