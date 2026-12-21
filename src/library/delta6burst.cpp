// Library Delta 6 (Phobos 0.5): "Burst without delay"; delta6.h.
//
// gamemd fires a vehicle's or soldier's weapon once a frame at most
// (UnitClass::UpdateFiring, InfantryClass's firing frame), a burst's
// shots apart by Burst.Delays=, BurstDelay0-3= or 3 to 5 frames
// (TechnoClass::GetROF). From Delta 6 a [Weapon] with Burst.NoDelay=yes
// has no delay within its burst (No_Burst_Delay, ahead of Burst.Delays=)
// and, from a vehicle or a soldier, fires the rest of the burst in the
// frame of its first shot (Fire_Burst).
//
// Modelled: the rest of the burst fires while the weapon may fire
// (GetFireError OK) at the same target, at most Burst= - 1 shots more; a
// building's or an aircraft's burst only loses its delays (the notes:
// useless for them).

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<WeaponTypeClass const *, bool> weapons; // Burst.NoDelay=

} // namespace

void Read_Burst_Weapon(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "Burst.NoDelay")) {
		return;
	}
	auto const found = weapons.find(weapon);
	weapons[weapon] = ini->ReadBool(weapon->ID, "Burst.NoDelay", found != weapons.end() && found->second);
}

bool No_Burst_Delay(WeaponTypeClass const * weapon)
{
	if (weapons.empty() || !In_Series() || weapon == nullptr) {
		return false;
	}
	auto const found = weapons.find(weapon);
	return found != weapons.end() && found->second;
}

void Fire_Burst(TechnoClass * techno, int weaponIndex)
{
	if (weapons.empty() || !In_Series() || techno == nullptr) {
		return;
	}
	WeaponStruct const * const slot = techno->GetWeapon(weaponIndex);
	WeaponTypeClass const * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
	if (!No_Burst_Delay(weapon)) {
		return;
	}
	for (int shot = 1; shot < weapon->Burst && techno->CurrentBurstIndex != 0; ++shot) {
		AbstractClass * const target = techno->Target;
		if (target == nullptr || techno->GetFireError(target, weaponIndex, true) != 0) {
			break;
		}
		techno->Fire(target, weaponIndex);
	}
}

void Reset_Burst()
{
	weapons.clear();
}

} // namespace Delta6
} // namespace Library
