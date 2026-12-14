#include "buildinglight/buildinglightclass.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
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
	// 3x3 cells around the light's cell, X outer ([esp+0xC] is added to
	// the X word), Y inner (EBX to the Y word), both -1..1; among objects
	// at the same distance the first in this order is kept.
	CellStruct buffer;
	CellStruct const centre = *GetMapCoords(&buffer); // slot 110, its answer read
	HouseClass const * const owner = OwnerObject->Owner;
	int nearest = 9999999; // 0x98967F
	ObjectClass * found = nullptr;
	for (int dx = -1; dx < 2; ++dx) {
		for (int dy = -1; dy < 2; ++dy) {
			CellStruct const cell{static_cast<short>(centre.X + dx), static_cast<short>(centre.Y + dy)};
			for (ObjectClass * object = MapClass::Instance.GetCellAt(cell)->FirstObject; object != nullptr; object = object->NextObject) {
				if (object->WhatAmI() != AbstractType::Infantry && object->WhatAmI() != AbstractType::Unit) {
					continue;
				}
				if (owner->IsAlliedWith(object)) {
					continue;
				}
				// The distance from the light's Location to the object's
				// GetCoords (slot 18, its answer read): the square root of
				// the sum of squares (X, then Z, then Y, as the x87 stack
				// adds them), truncated.
				CoordStruct coordsBuffer;
				CoordStruct const coords = *object->GetCoords(&coordsBuffer);
				double const dyl = static_cast<double>(coords.Y - Location.Y);
				double const dzl = static_cast<double>(coords.Z - Location.Z);
				double const dxl = static_cast<double>(coords.X - Location.X);
				double sum = FPU::Chop_Add(FPU::Chop_Multiply(dxl, dxl), FPU::Chop_Multiply(dzl, dzl));
				sum = FPU::Chop_Add(sum, FPU::Chop_Multiply(dyl, dyl));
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
long OPENYR_SYSTEM_CALL BuildingLightClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x54822258, 0x11D1D8A8, 0x600062B4, 0x79A9C697.
	*id = ClassIds::BuildingLight;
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
		bool keep = false;
		if constexpr (Library::Points) {
			// LIBRARY Gamma8 (Ares 0.C): a cloaking owner keeps its light.
			keep = Library::Gamma8::Light_Outlasts_Cloak(OwnerObject, removed);
		}
		if (!keep) {
			OwnerObject = nullptr;
		}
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

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BuildingLightClass *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF760 VectorClass<BuildingLightClass *>::~VectorClass() (deleting)
// gamemd 0x4EF7B0 DynamicVectorClass<BuildingLightClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BuildingLightClass *>::~VectorClass();
// gamemd 0x4E9B80 VectorClass<BuildingLightClass *>::operator==(VectorClass<BuildingLightClass *> const &) const
template bool VectorClass<BuildingLightClass *>::operator==(VectorClass<BuildingLightClass *> const &) const;
// gamemd 0x4E9BC0 VectorClass<BuildingLightClass *>::SetCapacity(int, BuildingLightClass * *)
template bool VectorClass<BuildingLightClass *>::SetCapacity(int, BuildingLightClass * *);
// gamemd 0x4E9D00 DynamicVectorClass<BuildingLightClass *>::SetCapacity(int, BuildingLightClass * *)
template bool DynamicVectorClass<BuildingLightClass *>::SetCapacity(int, BuildingLightClass * *);
// gamemd 0x4E9C70 VectorClass<BuildingLightClass *>::Clear()
template void VectorClass<BuildingLightClass *>::Clear();
// gamemd 0x4E8410 DynamicVectorClass<BuildingLightClass *>::Clear()
template void DynamicVectorClass<BuildingLightClass *>::Clear();
// gamemd 0x4E9CA0 VectorClass<BuildingLightClass *>::FindItemIndex(BuildingLightClass * const &) const
template int VectorClass<BuildingLightClass *>::FindItemIndex(BuildingLightClass * const &) const;
// gamemd 0x4E9DB0 DynamicVectorClass<BuildingLightClass *>::FindItemIndex(BuildingLightClass * const &) const
template int DynamicVectorClass<BuildingLightClass *>::FindItemIndex(BuildingLightClass * const &) const;
// gamemd 0x4E9CE0 VectorClass<BuildingLightClass *>::GetItemIndex(BuildingLightClass * const *) const
// gamemd 0x4E8440 VectorClass<BuildingLightClass *>::GetItemIndex(BuildingLightClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BuildingLightClass *>::GetItemIndex(BuildingLightClass * const *) const;
// gamemd 0x4E8460 VectorClass<BuildingLightClass *>::GetItem(int) const
template BuildingLightClass * VectorClass<BuildingLightClass *>::GetItem(int) const;
