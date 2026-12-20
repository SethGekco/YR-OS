// Library Delta 6 (Phobos 0.5): "Weapon range finding in cylinder";
// delta6.h.
//
// TechnoClass::IsCloseEnough measures an airborne techno in a cylinder:
// it counts itself at its target's height, so only the distance across
// matters. [General] CylinderRangefinding= (no) and a weapon's own (the
// [General] value when not given): yes, every techno firing that weapon
// is measured so. No is "as gamemd": an airborne techno still is.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

bool cylinderGeneral = false; // [General] CylinderRangefinding=
std::unordered_map<WeaponTypeClass const *, bool> cylinderWeapons;

} // namespace

void Read_Range_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	cylinderGeneral = ini->ReadBool("General", "CylinderRangefinding", cylinderGeneral);
}

void Read_Range_Weapon(WeaponTypeClass * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "CylinderRangefinding")) {
		return;
	}
	auto const found = cylinderWeapons.find(weapon);
	cylinderWeapons[weapon] = ini->ReadBool(weapon->ID, "CylinderRangefinding",
		found != cylinderWeapons.end() ? found->second : cylinderGeneral);
}

bool Cylinder_Range(WeaponTypeClass const * weapon)
{
	if (!In_Series()) {
		return false;
	}
	auto const found = weapon != nullptr ? cylinderWeapons.find(weapon) : cylinderWeapons.end();
	return found != cylinderWeapons.end() ? found->second : cylinderGeneral;
}

void Reset_Range()
{
	cylinderGeneral = false;
	cylinderWeapons.clear();
}

} // namespace Delta6
} // namespace Library
