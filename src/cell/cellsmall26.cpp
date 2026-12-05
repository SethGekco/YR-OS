// CellClass: small members no caller in the executable reaches (wave 26,
// batch w26a03), the out-of-line copies of steps other code inlines.

#include "cell/cellclass.h"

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
