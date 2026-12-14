// Library Gamma 10 (Ares 0.E to 1.0p1): the fixes (bugfixes/type1,
// type2; ui-features/savegames; gamma10.h).

#include "library/gamma10.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "runtime/crc.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstring>

namespace Library {
namespace Gamma10 {

void Conyard_Captured(BuildingClass const * building, HouseClass * old)
{
	if (!In_Series() || building == nullptr || old == nullptr || building->Type == nullptr
		|| building->Type->Factory != AbstractType::BuildingType) {
		return;
	}
	// The five building factories, each read when its turn comes (a
	// production given up clears its own), as BuildingClass::Disappear
	// gives them up.
	FactoryClass * HouseClass::* const slots[] = {&HouseClass::Primary_ForBuildings, &HouseClass::Primary_Unused1,
		&HouseClass::Primary_Unused2, &HouseClass::Primary_Unused3, &HouseClass::Primary_ForDefenses};
	for (FactoryClass * HouseClass::* const slot : slots) {
		FactoryClass * const factory = old->*slot;
		if (factory == nullptr) {
			continue;
		}
		TechnoClass * const object = factory->GetObject();
		if (object != nullptr && object->GetTechnoType()->FindFactory(true, false, false, old) == nullptr) {
			old->AbandonProduction(AbstractType::BuildingType, object->GetTechnoType()->GetArrayIndex(), false, false);
		}
	}
}

bool Voxel_Damage(ObjectClass * object, VoxelAnimTypeClass const * type, int distance)
{
	if (!In_Series() || object == nullptr || type == nullptr) {
		return false;
	}
	if (type->Warhead != nullptr) {
		int damage = type->Damage;
		object->ReceiveDamage(&damage, distance, type->Warhead, nullptr, false, false, nullptr);
	}
	return true;
}

bool Stays_Cloaked(bool healing, int damage)
{
	return In_Series() && (healing || damage <= 0);
}

unsigned Save_Magic(unsigned stock)
{
	if (!In_Series()) {
		return stock;
	}
	CRCEngine crc(stock);
	char const * const name = Gamma6::Mod_Name();
	char const * const version = Gamma6::Mod_Version();
	crc(name, static_cast<int>(std::strlen(name)));
	crc("|", 1);
	crc(version, static_cast<int>(std::strlen(version)));
	int const series = Gamma_Series();
	crc(&series, static_cast<int>(sizeof series));
	unsigned const magic = crc();
	return magic != stock ? magic : stock ^ 0xA10u;
}

bool Keeps_Crates()
{
	return In_Series();
}

WeaponTypeClass * Listed_Weapon(char const * name)
{
	if (name == nullptr) {
		return nullptr;
	}
	for (int i = 0; i < WeaponTypeClass::Array.Count; ++i) {
		WeaponTypeClass * const weapon = WeaponTypeClass::Array.Items[i];
		if (weapon != nullptr && Platform_Stricmp(weapon->ID, name) == 0) {
			return weapon;
		}
	}
	return nullptr;
}

bool Building_Launcher(TechnoClass const * owner)
{
	return In_Series() && owner != nullptr && (owner->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0;
}

} // namespace Gamma10
} // namespace Library
