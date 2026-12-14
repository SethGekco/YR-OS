// Library Gamma 12 (Ares 3.0): detached railguns (IsDetachedRailgun=;
// new/detachedrailgun); gamma12.h.

#include "library/gamma12.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "types/weapontypeclass.h"

#include <unordered_set>

namespace Library {
namespace Gamma12 {

namespace {

std::unordered_set<WeaponTypeClass const *> Detached;

} // namespace

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "IsDetachedRailgun")) {
		return;
	}
	if (ini->ReadBool(weapon->ID, "IsDetachedRailgun", false)) {
		Detached.insert(weapon);
	} else {
		Detached.erase(weapon);
	}
}

bool Detached_Railgun(WeaponTypeClass const * weapon)
{
	return In_Series() && !Detached.empty() && weapon != nullptr && Detached.count(weapon) != 0;
}

void Reset_Weapons()
{
	Detached.clear();
}

} // namespace Gamma12
} // namespace Library
