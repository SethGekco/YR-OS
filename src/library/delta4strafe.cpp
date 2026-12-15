// Library Delta 4 (Phobos 0.4): strafing aircraft weapons (docs/
// LIBRARIES.md "Delta 4": "Allow customizing Aircraft weapon strafing
// regardless of ROT and Strafing.Shots values beyond 5", "Allow strafing
// weapons to deduct ammo per shot instead of per strafing run", "Strafing
// is now disabled by default when using Trajectory"); delta4.h.
//
// rulesmd.ini [Weapon]:
// - Strafing= (the first weapon's; AircraftClass::Is_Strafe): whether the
//   aircraft strafes; without it gamemd's (a projectile of ROT= 1 or less,
//   not Inviso=), but none for a projectile with a Trajectory= (Delta 3's).
// - Strafing.Shots= (Delta 2 reads it; the weapon fired at the target):
//   any number of shots a run. Delta 4 counts the run itself
//   (AircraftClass::Mission_Attack: Strafe_First_Shot after step 4's
//   shot, Strafe_Shot after each of steps 6 to 9's), step 6 again until
//   the last; Delta 2's Strafing.SimulateBurst= numbers the shots by that
//   count. The last shot of any run (one shot too) ends it at step 3 after
//   Strafing.EndDelay= (frames) or gamemd's end delay (the first weapon's
//   Range plus 0x400 over the type's Speed); Delta 2's one-shot run ended
//   at once.
// - Strafing.UseAmmoPerShot= (no): each shot of the run spends one round
//   (not below 0); gamemd spends one when the run is over.
// - A spy plane (the SpyplaneApproach and SpyplaneOverfly missions) whose
//   first weapon gives Strafing.Shots= takes no more pictures than that
//   (Picture_Allowed, before each).
// Modelled: a run with no count noted (a game loaded mid-run) counts from
// its first shot; a Speed of 0 ends a run after 1 frame.

#include "library/delta4.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct StrafeKeys
{
	int Strafe = -1;       // Strafing= (-1: not given)
	bool PerShot = false;  // Strafing.UseAmmoPerShot=
	int EndDelay = -1;     // Strafing.EndDelay= (-1: not given)
};

std::unordered_map<WeaponTypeClass const *, StrafeKeys> strafeKeys;
std::unordered_map<TechnoClass const *, int> runs;     // the shots fired this run
std::unordered_map<TechnoClass const *, int> pictures; // a spy plane's pictures

StrafeKeys const * Keys_Of(WeaponTypeClass const * weapon)
{
	if (strafeKeys.empty() || weapon == nullptr) {
		return nullptr;
	}
	auto const found = strafeKeys.find(weapon);
	return found != strafeKeys.end() ? &found->second : nullptr;
}

// The weapon fired at the target (Delta 2's choice for Strafing.Shots=).
WeaponTypeClass const * Fired_Weapon(AircraftClass * aircraft)
{
	if (aircraft->Target == nullptr) {
		return nullptr;
	}
	WeaponStruct * const slot = aircraft->GetWeapon(aircraft->SelectWeapon(aircraft->Target));
	return slot != nullptr ? slot->WeaponType : nullptr;
}

void Spend(AircraftClass * aircraft, WeaponTypeClass const * weapon)
{
	StrafeKeys const * const keys = Keys_Of(weapon);
	if (keys == nullptr || !keys->PerShot) {
		return;
	}
	aircraft->ShouldLoseAmmo = false; // +0x6C8: none at the run's end
	if (aircraft->Ammo > 0) {         // +0x2FC
		--aircraft->Ammo;
	}
}

int Shots(WeaponTypeClass const * weapon)
{
	int const shots = Delta2::Strafe_Shots_Of(weapon, nullptr);
	return shots > 1 ? shots : 1;
}

} // namespace

void Read_Strafe_Keys(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	if (!ini->Exists(section, "Strafing") && !ini->Exists(section, "Strafing.UseAmmoPerShot")
		&& !ini->Exists(section, "Strafing.EndDelay")) {
		return;
	}
	StrafeKeys & keys = strafeKeys[weapon];
	if (ini->Exists(section, "Strafing")) {
		keys.Strafe = ini->ReadBool(section, "Strafing", false) ? 1 : 0;
	}
	keys.PerShot = ini->ReadBool(section, "Strafing.UseAmmoPerShot", keys.PerShot);
	if (ini->Exists(section, "Strafing.EndDelay")) {
		keys.EndDelay = ini->ReadInteger(section, "Strafing.EndDelay", 0);
	}
}

int Strafe_Override(AircraftClass * aircraft)
{
	if (!In_Series() || aircraft == nullptr) {
		return -1;
	}
	WeaponStruct const * const slot = aircraft->GetWeapon(0);
	if (slot == nullptr || slot->WeaponType == nullptr) {
		return -1;
	}
	StrafeKeys const * const keys = Keys_Of(slot->WeaponType);
	if (keys != nullptr && keys->Strafe >= 0) {
		return keys->Strafe;
	}
	return Delta3::Has_Trajectory(slot->WeaponType->Projectile) ? 0 : -1;
}

int Strafe_First_Shot(AircraftClass * aircraft)
{
	if (!In_Series() || aircraft == nullptr) {
		return 0;
	}
	WeaponTypeClass const * const weapon = Fired_Weapon(aircraft);
	Spend(aircraft, weapon);
	if (Shots(weapon) <= 1) {
		runs.erase(aircraft);
		return 2;
	}
	runs[aircraft] = 1;
	return 1;
}

int Strafe_Shot(AircraftClass * aircraft)
{
	if (!In_Series() || aircraft == nullptr) {
		return 0;
	}
	WeaponTypeClass const * const weapon = Fired_Weapon(aircraft);
	Spend(aircraft, weapon);
	auto const found = runs.find(aircraft);
	int const fired = (found != runs.end() ? found->second : 1) + 1;
	if (fired < Shots(weapon)) {
		runs[aircraft] = fired;
		return 1;
	}
	runs.erase(aircraft);
	return 2;
}

int Strafe_Count(AircraftClass const * aircraft)
{
	if (runs.empty()) {
		return 1;
	}
	auto const found = runs.find(aircraft);
	return found != runs.end() ? found->second : 1;
}

int Strafe_End_Delay(AircraftClass * aircraft)
{
	WeaponStruct const * const first = aircraft->GetWeapon(0);
	WeaponTypeClass const * const fired = Fired_Weapon(aircraft);
	StrafeKeys const * const keys = Keys_Of(fired);
	if (keys != nullptr && keys->EndDelay >= 0) {
		return keys->EndDelay;
	}
	int const speed = aircraft->Type->Speed; // +0x6C4; +0x678
	if (speed == 0 || first == nullptr || first->WeaponType == nullptr) {
		return 1;
	}
	return (first->WeaponType->Range + 0x400) / speed; // +0xB4
}

bool Picture_Allowed(AircraftClass * aircraft)
{
	if (!In_Series() || aircraft == nullptr) {
		return true;
	}
	WeaponStruct const * const slot = aircraft->GetWeapon(0);
	bool given = false;
	int const most = Delta2::Strafe_Shots_Of(slot != nullptr ? slot->WeaponType : nullptr, &given);
	if (!given) {
		return true;
	}
	int & taken = pictures[aircraft];
	if (taken >= most) {
		return false;
	}
	++taken;
	return true;
}

void Forget_Strafe(TechnoClass const * techno)
{
	if (!runs.empty()) {
		runs.erase(techno);
	}
	if (!pictures.empty()) {
		pictures.erase(techno);
	}
}

void Reset_Strafe()
{
	strafeKeys.clear();
	runs.clear();
	pictures.clear();
}

} // namespace Delta4
} // namespace Library
