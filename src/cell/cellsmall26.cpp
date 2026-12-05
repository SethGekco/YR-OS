// CellClass: small members no caller in the executable reaches (wave 26,
// batch w26a03), the out-of-line copies of steps other code inlines.

#include "cell/cellclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "locomotion/locomotionclass.h"
#include "foot/footclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "lighting/lightconvertclass.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"

// gamemd 0x454D70 CellClass::SenseTechnosHere() (?)
void CellClass::SenseTechnosHere()
{
	// Laid out among BuildingClass's code (0x454D70), but `this` is the
	// cell: FirstObject (+0xE4) and NextObject (+0x30).
	for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
		AbstractType const kind = object->WhatAmI(); // slot 11
		if (kind == AbstractType::Unit || kind == AbstractType::Infantry || kind == AbstractType::Aircraft) {
			static_cast<TechnoClass *>(object)->Sensed(); // slot 264
		}
	}
}

// gamemd 0x4814A0 CellClass::GetGate() const (?)
BuildingClass * CellClass::GetGate() const
{
	BuildingClass * building = nullptr;
	if (Game::IsActive) { // 0xA8E9A0
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
			if (object->WhatAmI() == AbstractType::Building) { // slot 11
				building = static_cast<BuildingClass *>(object);
				break;
			}
		}
	}
	if (building != nullptr && !building->Type->Gate) { // +0x520, +0x16B7
		building = nullptr;
	}
	return building;
}

// gamemd 0x483610 CellClass::IsBridgeHead() const (?)
bool CellClass::IsBridgeHead() const
{
	return ((Flags >> 8) & 1) != 0; // +0x140, CellFlag::BridgeHead
}

// gamemd 0x484A80 CellClass::ReferenceLightConvert(LightConvertClass *) (?)
void CellClass::ReferenceLightConvert(LightConvertClass * convert)
{
	++convert->RefCount; // +0x194
}

// gamemd 0x484A90 CellClass::DereferenceLightConvert(LightConvertClass *) (?)
void CellClass::DereferenceLightConvert(LightConvertClass * convert)
{
	if (Game::IsActive) { // 0xA8E9A0
		--convert->RefCount; // +0x194
	}
}

// gamemd 0x484F50 CellClass::ReslopeObjects() (?)
void CellClass::ReslopeObjects()
{
	// The chain gathered into ten stack slots first; a longer chain's rest
	// is not visited.
	ObjectClass * objects[10];
	int count = 0;
	for (ObjectClass * object = FirstObject; object != nullptr && count < 10; object = object->NextObject) { // +0xE4, +0x30
		objects[count++] = object;
	}
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = objects[i];
		object->SetHeight(0); // slot 115
		// WhatAmI (slot 11) asked again for the second kind.
		if (object->WhatAmI() == AbstractType::Unit || object->WhatAmI() == AbstractType::Aircraft) {
			FootClass * const foot = static_cast<FootClass *>(object);
			if constexpr (Fixes::Enabled) {
				// FIX CellReslopeNoLocomotor: the executable raises E_POINTER
				// (0x7DC720, the game ends) for a unit or aircraft without a
				// locomotor; this leaves that object alone.
				if (foot->Locomotor == nullptr) {
					continue;
				}
			}
			if (foot->Locomotor == nullptr) { // +0x674
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			foot->Locomotor->Force_New_Slope(SlopeIndex); // ILocomotion slot 31; +0x11C
		}
	}
}
